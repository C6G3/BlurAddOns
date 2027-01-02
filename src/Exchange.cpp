#include "Exchange.hpp"

#include "Bytes.hpp"
#include "CarFiles.hpp"
#include "ComingFiles.hpp"
#include "Log.hpp"
#include "Source.hpp"

#include <winsock2.h>

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <fstream>
#include <mutex>
#include <random>
#include <set>
#include <stdexcept>
#include <thread>
#include <utility>

namespace addon {
namespace {

using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

// A packet begins with a Head. What follows depends on its kind:
//   Cars   how many, and for each: player, user, car, stand-in, whether it is packed, hash, size, size of all, name, title
//   Want   the hash of a package or a file, the number of a block, and a bit for each of the blocks from there on: 1 for those that are missing
//   Block  that hash, its number, its bytes
enum class Kind : std::uint8_t { Cars = 1, Want = 2, Block = 3 };

constexpr std::uint32_t kMagic = 0x58434142; // "BACX"
constexpr std::uint8_t kVersion = 4; // until 0.16 all of a car came as one block, and only in the lobby; until 0.17 without its settings

struct Head {
    std::uint32_t magic;
    std::uint8_t version;
    Kind kind;
    std::uint16_t unused;
    std::uint64_t sender; ///< a random number, for every PC and every time
};
static_assert(sizeof(Head) == 16);

constexpr std::size_t kBlock = 1200;    // bytes: with everything around it, a packet stays below the usual 1,500
constexpr std::size_t kMapBlocks = 256; // one Want speaks of so many
using Map = std::array<std::uint8_t, kMapBlocks / 8>;

constexpr std::size_t kAtOnce = 128;    // blocks that are on their way at the same time
constexpr auto kPatience = 60ms;        // after that, a block is asked for again
constexpr auto kSayEvery = 1000ms;
constexpr auto kForgetAfter = 8s;       // a PC that says nothing any more
constexpr auto kWantedFor = 3s;         // a package, after somebody has asked for it
constexpr auto kOpenFor = 5s;           // a file of ours that nobody asks for any more
constexpr std::size_t kMostCars = 8;    // of one PC; in split screen it has 4 players
constexpr std::size_t kMostSenders = 40;
constexpr std::size_t kLongestName = 40;

/// The name of an add-on comes from another PC and becomes a part of a folder's name.
std::string plainName(std::string name)
{
    name.resize(std::min(name.size(), kLongestName));
    std::ranges::replace_if(name, [](char c) { return std::isalnum(static_cast<unsigned char>(c)) == 0 && c != ' ' && c != '-'; }, '_');
    return name.empty() || name.front() == ' ' ? "car" + name : name;
}

/// The title of a car is only shown.
std::string plainTitle(std::string title)
{
    title.resize(std::min(title.size(), kLongestName));
    std::erase_if(title, [](unsigned char c) { return c < ' '; });
    return title;
}

/// Nothing is in it any more, but it is still there. False when somebody has it open.
bool empty(const std::filesystem::path& file)
{
    std::error_code problem;
    std::filesystem::resize_file(file, 0, problem);
    return !problem;
}

/// Something that comes in blocks: a package into memory, a file into its place on the disk.
class Transfer {
public:
    explicit Transfer(std::uint32_t size) : Transfer(size, {}) { m_memory.resize(size); }

    Transfer(std::uint32_t size, std::filesystem::path place) : m_size(size), m_place(std::move(place)), m_here((size + kBlock - 1) / kBlock), m_asked(m_here.size())
    {
        if (m_place.empty())
            return;
        std::filesystem::resize_file(m_place, size); // so there is room for all of it, or it fails now
        m_file.open(m_place, std::ios::binary | std::ios::in | std::ios::out);
        if (!m_file)
            throw std::runtime_error("cannot write " + m_place.string());
    }

    /// Its file is empty again, unless all of it has come.
    ~Transfer()
    {
        m_file.close();
        if (!m_place.empty() && !m_isDone)
            empty(m_place);
    }
    Transfer(const Transfer&) = delete;
    Transfer& operator=(const Transfer&) = delete;

    void take(std::size_t number, std::span<const char> bytes)
    {
        const std::uint64_t at = std::uint64_t{number} * kBlock;
        if (number >= m_here.size() || m_here[number] != 0 || bytes.size() != std::min<std::uint64_t>(kBlock, m_size - at))
            return;
        if (m_place.empty())
            std::ranges::copy(bytes, m_memory.begin() + static_cast<std::ptrdiff_t>(at));
        else {
            if (at != std::exchange(m_at, at + bytes.size()))
                m_file.seekp(static_cast<std::streamoff>(at));
            if (!m_file.write(bytes.data(), static_cast<std::streamsize>(bytes.size())))
                throw std::runtime_error("cannot write " + m_place.string());
        }
        m_here[number] = 1;
        m_isNews = true;
        m_answered = std::max(m_answered, m_asked[number]);
        while (m_first < m_here.size() && m_here[m_first] != 0)
            ++m_first;
    }

    /// Whether something has come since the last question.
    bool hasNews() { return std::exchange(m_isNews, false); }
    bool isComplete() const { return m_first == m_here.size(); }
    const std::filesystem::path& place() const { return m_place; }
    const std::vector<char>& memory() const { return m_memory; }

    /// All of it is in the file now. `isGood`: it stays there.
    void close() { m_file.close(); }
    void keep() { m_isDone = true; }

    /// Which blocks to ask for next, and the first one that this speaks of; none when enough is on its way.
    std::optional<std::pair<std::uint32_t, Map>> missing()
    {
        const auto now = Clock::now();
        const std::size_t end = std::min(m_first + kMapBlocks, m_here.size());
        std::size_t onTheWay = 0;
        std::vector<std::size_t> blocks;
        for (std::size_t i = m_first; i < end; ++i) {
            if (m_here[i] != 0)
                continue;
            if (now - m_asked[i] < kPatience && m_asked[i] >= m_answered) // packets hardly ever overtake each other: what was asked for earlier is lost
                ++onTheWay;
            else
                blocks.push_back(i);
        }
        blocks.resize(std::min(blocks.size(), kAtOnce - std::min(onTheWay, kAtOnce)));
        if (blocks.empty() || (blocks.size() < kAtOnce / 4 && onTheWay > 0)) // a few at a time are not worth a packet
            return std::nullopt;
        Map map{};
        for (const std::size_t i : blocks) {
            map[(i - m_first) / 8] |= static_cast<std::uint8_t>(1 << ((i - m_first) % 8));
            m_asked[i] = now;
        }
        return std::pair(static_cast<std::uint32_t>(m_first), map);
    }

private:
    const std::uint32_t m_size;
    std::vector<char> m_memory;
    const std::filesystem::path m_place;
    std::fstream m_file;
    std::uint64_t m_at = 0; ///< in the file
    bool m_isDone = false;
    bool m_isNews = false;
    std::vector<char> m_here;                 ///< for each block: 1 when it has arrived
    std::vector<Clock::time_point> m_asked;   ///< for each block
    Clock::time_point m_answered{};           ///< when the newest one of those that have arrived was asked for
    std::size_t m_first = 0;                  ///< the first one that is missing
};

class Socket {
public:
    explicit Socket(const Address& address)
    {
        WSADATA about;
        if (WSAStartup(MAKEWORD(2, 2), &about) != 0)
            throw std::runtime_error("Windows has no network");
        m_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        const sockaddr_in here = placeOf(address);
        if (m_socket == INVALID_SOCKET || bind(m_socket, reinterpret_cast<const sockaddr*>(&here), sizeof(here)) != 0) {
            const int error = WSAGetLastError();
            close();
            throw std::runtime_error(std::format("UDP port {} can't be used (Windows error {})", address.port, error));
        }
        constexpr int kRoom = 1 << 20; // for a burst of blocks, also while this thread writes a file
        constexpr BOOL kYes = TRUE;
        setsockopt(m_socket, SOL_SOCKET, SO_RCVBUF, reinterpret_cast<const char*>(&kRoom), sizeof(kRoom));
        setsockopt(m_socket, SOL_SOCKET, SO_SNDBUF, reinterpret_cast<const char*>(&kRoom), sizeof(kRoom));
        setsockopt(m_socket, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char*>(&kYes), sizeof(kYes));
        u_long dontWait = 1;
        ioctlsocket(m_socket, FIONBIO, &dontWait);
        constexpr DWORD kConnectionReset = _WSAIOW(IOC_VENDOR, 12); // SIO_UDP_CONNRESET, which not every SDK has
        BOOL tellAboutClosedPorts = FALSE; // otherwise reading fails after a packet to a PC without the plugin
        DWORD unused = 0;
        WSAIoctl(m_socket, kConnectionReset, &tellAboutClosedPorts, sizeof(tellAboutClosedPorts), nullptr, 0, &unused, nullptr, nullptr);
    }
    ~Socket() { close(); }
    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;

    /// Until a packet comes, but not longer than this.
    void wait(std::chrono::milliseconds longest) const
    {
        fd_set sockets;
        FD_ZERO(&sockets);
        FD_SET(m_socket, &sockets);
        const timeval time{0, static_cast<long>(longest.count() * 1000)};
        select(0, &sockets, nullptr, nullptr, &time);
    }

    /// Returns the bytes of the next packet, or nothing. They are valid until the next call.
    std::span<const char> receive(Address& from)
    {
        sockaddr_in place{};
        int length = sizeof(place);
        const int size = recvfrom(m_socket, m_packet.data(), static_cast<int>(m_packet.size()), 0, reinterpret_cast<sockaddr*>(&place), &length);
        if (size <= 0)
            return {};
        std::memcpy(from.ip.data(), &place.sin_addr, from.ip.size());
        from.port = ntohs(place.sin_port);
        return std::span(m_packet).first(static_cast<std::size_t>(size));
    }

    void send(const std::vector<char>& packet, const Address& to) const
    {
        const sockaddr_in place = placeOf(to);
        sendto(m_socket, packet.data(), static_cast<int>(packet.size()), 0, reinterpret_cast<const sockaddr*>(&place), sizeof(place));
    }

private:
    static sockaddr_in placeOf(const Address& address)
    {
        sockaddr_in place{};
        place.sin_family = AF_INET;
        place.sin_port = htons(address.port);
        std::memcpy(&place.sin_addr, address.ip.data(), address.ip.size());
        return place;
    }

    void close()
    {
        if (m_socket != INVALID_SOCKET)
            closesocket(m_socket);
        WSACleanup();
    }

    SOCKET m_socket = INVALID_SOCKET;
    std::array<char, 2048> m_packet{};
};

} // namespace

class Exchange::Worker {
public:
    Worker(Options options, ComingFiles& coming) : m_options(std::move(options)), m_coming(coming), m_socket(m_options.here), m_thread([this] { run(); }) { m_coming.setBrought(true); }

    ~Worker()
    {
        m_coming.setBrought(false);
        m_stop = true;
        m_thread.join();
        for (const auto& [file, wished] : m_files) {
            m_coming.add(file);
            empty(file);
        }
    }

    // For the thread of the game --------------------------------------------------------------------

    void update(std::vector<Address> others, std::vector<DrivenCar> ours, Stage stage)
    {
        m_coming.setBrought(stage != Stage::Race);
        const std::scoped_lock lock(m_mutex);
        m_others = std::move(others);
        m_isNews = m_isNews || m_driven != ours;
        m_driven = std::move(ours);
        m_stage = stage;
    }

    std::vector<DrivenCar> theirs() const
    {
        const std::scoped_lock lock(m_mutex);
        std::vector<DrivenCar> cars;
        for (const auto& [number, sender] : m_senders)
            if (Clock::now() - sender.heard < kForgetAfter)
                cars.insert(cars.end(), sender.cars.begin(), sender.cars.end());
        return cars;
    }

    std::optional<Visitor> visitor(const DrivenCar& car, const std::filesystem::path& folder)
    {
        const std::scoped_lock lock(m_mutex);
        if (const auto ready = m_ready.find(car.hash); ready != m_ready.end())
            return std::move(m_ready.extract(ready).mapped());
        if (m_options.receive && car.size > 0 && car.total <= m_options.maxSize && car.size <= car.total && !m_refused.contains(car.hash))
            m_wanted.insert_or_assign(car.hash, Wanted{car, folder, Clock::now()});
        return std::nullopt;
    }

    void wish(std::vector<Wish> wishes)
    {
        const std::scoped_lock lock(m_mutex);
        m_wishes = std::move(wishes);
    }

    bool isHere(const Wish& wish) const
    {
        const std::scoped_lock lock(m_mutex);
        return std::ranges::all_of(wish.files, [&](const LateFile& file) { return m_files.contains(wish.folder / file.name); });
    }

    Contact contactWith(std::span<const Address> places) const
    {
        const auto isOneOf = [&](const Address& address) { return std::ranges::find(places, address.ip, &Address::ip) != places.end(); };
        const std::scoped_lock lock(m_mutex);
        const auto now = Clock::now();
        if (std::ranges::any_of(m_senders, [&](const auto& entry) { return now - entry.second.heard < kForgetAfter && isOneOf(entry.second.address); }))
            return Contact::Good;
        return std::ranges::any_of(m_strangers, [&](const auto& entry) { return now - entry.second < kForgetAfter && isOneOf(entry.first); }) ? Contact::OtherVersion : Contact::None;
    }

    std::atomic<double> loss = 0;

private:
    struct Sender {
        Address address;
        std::vector<DrivenCar> cars;
        Clock::time_point heard;
    };
    struct Wanted {
        DrivenCar car;
        std::filesystem::path folder;
        Clock::time_point since;
    };
    struct Ours { ///< an add-on of this PC, as others get it
        Package package;
        Hash hash{};
        bool isOffered = false;
        std::filesystem::file_time_type changed; ///< when one of its big files was changed last
    };
    struct Open { ///< a file of ours that is being sent
        PieceReader reader;
        std::string addOn;
        std::filesystem::path place; ///< of the file, or of the archive it is in
        std::filesystem::file_time_type changed;
        Clock::time_point used;
    };

    void run()
    {
        Clock::time_point said{};
        bool isBusy = false;
        while (!m_stop) {
            m_socket.wait(isBusy ? 5ms : 50ms);
            try {
                receiveAll();
                if (hasNews() || Clock::now() - said >= kSayEvery) {
                    said = Clock::now();
                    sayCars(); // at once
                    if (packAll())
                        sayCars(); // and now also what it takes to see them
                    tidyUp();
                }
                isBusy = fetch();
            } catch (const std::exception& error) {
                failure("LAN: {}.", error.what());
                std::this_thread::sleep_for(kSayEvery);
            }
        }
        m_transfers.clear();
    }

    bool hasNews()
    {
        const std::scoped_lock lock(m_mutex);
        return std::exchange(m_isNews, false);
    }

    Stage stage() const
    {
        const std::scoped_lock lock(m_mutex);
        return m_stage;
    }

    ByteWriter packet(Kind kind) const
    {
        ByteWriter out;
        out.put(Head{kMagic, kVersion, kind, 0, m_number});
        return out;
    }

    // What comes in ------------------------------------------------------------------------------------

    void receiveAll()
    {
        Address from;
        for (int i = 0; i < 500; ++i) { // then it's time for other things
            const std::span<const char> bytes = m_socket.receive(from);
            if (bytes.empty())
                return;
            if (loss > 0 && std::uniform_real_distribution<>()(m_random) < loss)
                continue;
            try {
                ByteReader in(bytes);
                const auto head = in.get<Head>();
                if (head.magic != kMagic || head.sender == m_number)
                    continue;
                if (head.version != kVersion) {
                    hearStranger(from);
                    continue;
                }
                switch (head.kind) {
                case Kind::Cars: hearCars(head.sender, from, in); break;
                case Kind::Want: sendBlocks(from, in); break;
                case Kind::Block: takeBlock(in); break;
                }
            } catch (const std::runtime_error&) { // a damaged packet is like one that never came
            }
        }
    }

    void hearStranger(const Address& from)
    {
        const std::scoped_lock lock(m_mutex);
        if (m_strangers.size() < kMostSenders || m_strangers.contains(from))
            m_strangers.insert_or_assign(from, Clock::now());
    }

    void hearCars(std::uint64_t number, const Address& from, ByteReader& in)
    {
        std::vector<DrivenCar> cars(std::min<std::size_t>(in.get<std::uint8_t>(), kMostCars));
        for (DrivenCar& car : cars) {
            car.player = in.get<std::uint8_t>();
            car.user = in.get<std::uint64_t>();
            car.car = in.get<std::int32_t>();
            car.standIn = in.get<std::int32_t>();
            car.isPacked = in.get<std::uint8_t>() != 0;
            car.hash = in.get<Hash>();
            car.size = in.get<std::uint32_t>();
            car.total = in.get<std::uint64_t>();
            car.name = plainName(in.getText());
            car.title = plainTitle(in.getText());
        }
        const std::scoped_lock lock(m_mutex);
        std::erase_if(m_senders, [](const auto& entry) { return Clock::now() - entry.second.heard > kForgetAfter; });
        if (m_senders.size() < kMostSenders || m_senders.contains(number))
            m_senders.insert_or_assign(number, Sender{from, std::move(cars), Clock::now()});
    }

    void takeBlock(ByteReader& in)
    {
        const auto hash = in.get<Hash>();
        const std::size_t number = in.get<std::uint32_t>();
        if (const auto found = m_transfers.find(hash); found != m_transfers.end())
            found->second.take(number, in.rest());
    }

    // What goes out ------------------------------------------------------------------------------------

    void sayCars()
    {
        std::vector<DrivenCar> ours;
        std::vector<Address> places;
        {
            const std::scoped_lock lock(m_mutex);
            ours = m_driven;
            places = m_others;
            for (const auto& [number, sender] : m_senders)
                places.push_back(sender.address);
        }
        places.push_back({{255, 255, 255, 255}, m_options.here.port}); // whoever is there
        std::ranges::sort(places);
        places.erase(std::unique(places.begin(), places.end()), places.end());

        ours.resize(std::min(ours.size(), kMostCars));
        ByteWriter out = packet(Kind::Cars);
        out.put(static_cast<std::uint8_t>(ours.size()));
        for (const DrivenCar& car : ours) {
            const auto packed = m_ours.find(car.name);
            const bool isOffered = packed != m_ours.end() && packed->second.isOffered;
            out.put(car.player);
            out.put(car.user);
            out.put(static_cast<std::int32_t>(car.car));
            out.put(static_cast<std::int32_t>(car.standIn));
            out.put(static_cast<std::uint8_t>(packed != m_ours.end() ? 1 : 0));
            out.put(isOffered ? packed->second.hash : Hash{});
            out.put(isOffered ? static_cast<std::uint32_t>(packed->second.package.bytes.size()) : std::uint32_t{0});
            out.put(isOffered ? packed->second.package.total() : std::uint64_t{0});
            out.putText(plainName(car.name));
            out.putText(plainTitle(car.title));
        }
        for (const Address& place : places)
            m_socket.send(out.bytes(), place);
    }

    /// Makes the packages of the add-ons that are driven here now and have none yet. Returns whether there was one.
    bool packAll()
    {
        std::vector<DrivenCar> driven;
        {
            const std::scoped_lock lock(m_mutex);
            driven = m_driven;
        }
        bool hasPacked = false;
        for (const DrivenCar& car : driven) {
            const auto [entry, isNew] = m_ours.try_emplace(car.name);
            if (!isNew)
                continue;
            hasPacked = true;
            const auto place = m_options.ours.find(car.name);
            if (!m_options.send || place == m_options.ours.end())
                continue;
            Ours& ours = entry->second;
            try {
                ours.package = makePackage(place->second);
                ours.hash = hashOf(ours.package.bytes);
                ours.changed = lastChange(place->second, ours.package.late);
                ours.isOffered = ours.package.total() <= m_options.maxSize;
                if (!ours.isOffered)
                    info("LAN: \"{}\" isn't sent to others, it has {} MB (MaxSize).", car.name, ours.package.total() >> 20);
            } catch (const std::exception& error) {
                failure("LAN: \"{}\" can't be sent to others: {}.", car.name, error.what());
            }
        }
        return hasPacked;
    }

    static std::filesystem::file_time_type lastChange(const std::filesystem::path& addOn, const std::vector<LateFile>& late)
    {
        std::error_code ignored;
        std::filesystem::file_time_type last = std::filesystem::last_write_time(addOn, ignored);
        if (std::filesystem::is_directory(addOn, ignored))
            for (const LateFile& file : late)
                last = std::max(last, std::filesystem::last_write_time(addOn / file.name, ignored));
        return last;
    }

    void sendBlocks(const Address& to, ByteReader& in)
    {
        const auto hash = in.get<Hash>();
        const auto first = in.get<std::uint32_t>();
        const auto missing = in.get<Map>();
        if (stage() == Stage::Race)
            return;
        std::uint64_t size = 0;
        const std::vector<char>* const package = packageWith(hash);
        PieceReader* const file = package == nullptr ? fileWith(hash) : nullptr;
        if (package == nullptr && file == nullptr)
            return;
        size = package != nullptr ? package->size() : file->size();
        std::array<char, kBlock> bytes{};
        std::size_t sent = 0;
        for (std::size_t i = 0; i < kMapBlocks && sent < kAtOnce; ++i) {
            const std::uint64_t at = (std::uint64_t{first} + i) * kBlock;
            if ((missing[i / 8] >> (i % 8) & 1) == 0 || at >= size)
                continue;
            const std::span block = std::span(bytes).first(static_cast<std::size_t>(std::min<std::uint64_t>(kBlock, size - at)));
            if (package != nullptr)
                std::ranges::copy(std::span(*package).subspan(static_cast<std::size_t>(at), block.size()), block.begin());
            else
                file->read(at, block);
            ByteWriter out = packet(Kind::Block);
            out.put(hash);
            out.put(static_cast<std::uint32_t>(first + i));
            out.putBytes(block);
            m_socket.send(out.bytes(), to);
            ++sent;
        }
    }

    const std::vector<char>* packageWith(const Hash& hash) const
    {
        const auto found = std::ranges::find_if(m_ours, [&](const auto& entry) { return entry.second.isOffered && entry.second.hash == hash; });
        return found != m_ours.end() ? &found->second.package.bytes : nullptr;
    }

    /// One of the files that come after a package of ours. Nothing when there is none, or when its owner has changed it meanwhile: then the add-on is packed
    /// anew, and the others hear of that.
    PieceReader* fileWith(const Hash& hash)
    {
        const auto packAnew = [&](const std::string& name) {
            m_ours.erase(name);
            const std::scoped_lock lock(m_mutex);
            m_isNews = true;
            return nullptr;
        };
        std::error_code problem;
        if (const auto open = m_open.find(hash); open != m_open.end()) {
            Open& file = open->second;
            if (std::filesystem::last_write_time(file.place, problem) == file.changed) {
                file.used = Clock::now();
                return &file.reader;
            }
            const std::string name = file.addOn;
            m_open.erase(open);
            return packAnew(name);
        }
        for (const auto& [name, ours] : m_ours) {
            const auto file = std::ranges::find(ours.package.late, hash, &LateFile::hash);
            if (!ours.isOffered || file == ours.package.late.end())
                continue;
            const std::filesystem::path& addOn = m_options.ours.at(name);
            if (lastChange(addOn, ours.package.late) != ours.changed)
                return packAnew(std::string(name));
            const std::filesystem::path place = std::filesystem::is_directory(addOn, problem) ? addOn / file->name : addOn;
            return &m_open.try_emplace(hash, Open{PieceReader(addOn, file->name), name, place, std::filesystem::last_write_time(place, problem), Clock::now()}).first->second.reader;
        }
        return nullptr;
    }

    // What is fetched ----------------------------------------------------------------------------------

    /// Asks for what is missing. Returns whether something is on its way.
    bool fetch()
    {
        std::vector<Wanted> packages;
        std::vector<Wish> wishes;
        {
            const std::scoped_lock lock(m_mutex);
            if (m_stage != Stage::Race) {
                std::erase_if(m_wanted, [](const auto& entry) { return Clock::now() - entry.second.since > kWantedFor; });
                for (const auto& [hash, entry] : m_wanted)
                    packages.push_back(entry);
                wishes = m_wishes;
            }
        }
        std::set<Hash> wanted; // of all others that have begun nothing stays
        bool isBusy = false;
        for (const Wanted& one : packages) {
            wanted.insert(one.car.hash);
            isBusy = true;
            Transfer& transfer = m_transfers.try_emplace(one.car.hash, one.car.size).first->second;
            if (transfer.isComplete())
                finish(one, transfer);
            else
                askFor(one.car.hash, transfer, one.car.hash);
        }
        const std::vector<std::filesystem::path> waitedFor = m_coming.waitedFor();
        for (const Wish& wish : wishes) {
            for (const std::vector<LateFile>* list : {&wish.files, &wish.others})
                for (const LateFile& file : *list)
                    wanted.insert(file.hash);
            if (const LateFile* file = nextOf(wish, waitedFor)) {
                isBusy = true;
                fetchFile(wish, *file);
            }
        }
        std::erase_if(m_transfers, [&](const auto& entry) { return !wanted.contains(entry.first); });
        return isBusy;
    }

    /// The file that is needed next. What the game is waiting for goes first.
    const LateFile* nextOf(const Wish& wish, const std::vector<std::filesystem::path>& waitedFor) const
    {
        const auto isMissing = [&](const LateFile& file) { return !m_files.contains(wish.folder / file.name) && !m_refused.contains(file.hash); };
        if (!waitedFor.empty())
            for (const std::vector<LateFile>* list : {&wish.files, &wish.others})
                for (const LateFile& file : *list)
                    if (isMissing(file) && std::ranges::find(waitedFor, wish.folder / file.name) != waitedFor.end())
                        return &file;
        const auto next = std::ranges::find_if(wish.files, isMissing);
        return next != wish.files.end() ? &*next : nullptr;
    }

    void fetchFile(const Wish& wish, const LateFile& file)
    {
        const std::filesystem::path place = wish.folder / file.name;
        std::string problem;
        try {
            Transfer& transfer = m_transfers.try_emplace(file.hash, file.size, place).first->second;
            if (transfer.hasNews())
                m_coming.hasNews(place);
            if (!transfer.isComplete()) {
                askFor(file.hash, transfer, wish.car);
                return;
            }
            transfer.close();
            PieceReader content(wish.folder, file.name);
            if (hashOf(content) != file.hash)
                throw std::runtime_error("it arrived damaged");
            checkLateFile(file.name, content);
            transfer.keep();
            const std::scoped_lock lock(m_mutex);
            m_files.insert_or_assign(place, Clock::now());
        } catch (const std::exception& error) {
            problem = error.what();
        }
        m_transfers.erase(file.hash);
        if (problem.empty()) {
            m_coming.remove(place);
            return;
        }
        failure("LAN: {} of another player's car is refused: {}.", file.name, problem);
        const std::scoped_lock lock(m_mutex);
        m_refused.insert(file.hash);
    }

    std::optional<Address> ownerOf(const Hash& car) const
    {
        const std::scoped_lock lock(m_mutex);
        for (const auto& [number, sender] : m_senders)
            if (Clock::now() - sender.heard < kForgetAfter && std::ranges::find(sender.cars, car, &DrivenCar::hash) != sender.cars.end())
                return sender.address;
        return std::nullopt;
    }

    /// `car`: the package of the car that it is a part of.
    void askFor(const Hash& hash, Transfer& transfer, const Hash& car)
    {
        const std::optional<Address> owner = ownerOf(car);
        const auto missing = owner ? transfer.missing() : std::nullopt;
        if (!missing)
            return;
        ByteWriter out = packet(Kind::Want);
        out.put(hash);
        out.put(missing->first);
        out.put(missing->second);
        m_socket.send(out.bytes(), *owner);
    }

    void finish(const Wanted& wanted, const Transfer& transfer)
    {
        const auto isOlder = [&](const std::filesystem::path& file) { return file.string().starts_with(wanted.folder.string() + "\\"); }; // of the same car
        std::erase_if(m_transfers, [&](const auto& entry) { return isOlder(entry.second.place()); });
        std::string problem = "it arrived damaged";
        std::optional<Visitor> visitor;
        try {
            if (hashOf(transfer.memory()) == wanted.car.hash) {
                visitor = unpackPackage(transfer.memory(), wanted.folder, m_options.maxSize);
                for (const LateFile& file : visitor->late)
                    m_coming.add(visitor->folder / file.name);
            }
        } catch (const std::exception& error) {
            visitor.reset();
            problem = error.what();
        }
        if (!visitor)
            failure("LAN: the car \"{}\" of another player is refused: {}. You see one of the game's cars in its place.", wanted.car.name, problem);
        m_transfers.erase(wanted.car.hash);
        const std::scoped_lock lock(m_mutex);
        std::erase_if(m_files, [&](const auto& entry) { return isOlder(entry.first); });
        m_wanted.erase(wanted.car.hash);
        if (visitor)
            m_ready.insert_or_assign(wanted.car.hash, std::move(*visitor));
        else
            m_refused.insert(wanted.car.hash);
    }

    /// Once a second: closes and deletes what nobody needs any more.
    void tidyUp()
    {
        const auto now = Clock::now();
        std::erase_if(m_open, [&](const auto& entry) { return now - entry.second.used > kOpenFor; });
        const std::scoped_lock lock(m_mutex);
        for (const Wish& wish : m_wishes)
            for (const std::vector<LateFile>* list : {&wish.files, &wish.others})
                for (const LateFile& file : *list)
                    if (const auto found = m_files.find(wish.folder / file.name); found != m_files.end())
                        found->second = now;
        if (m_stage != Stage::Lobby) // the game could be reading them
            return;
        std::erase_if(m_files, [&](const auto& entry) {
            if (now - entry.second <= m_options.keepFor)
                return false;
            m_coming.add(entry.first);
            const bool isGone = empty(entry.first);
            if (!isGone) // somebody has it open: then it is still here
                m_coming.remove(entry.first);
            return isGone;
        });
    }

    const Options m_options;
    ComingFiles& m_coming;
    std::mt19937_64 m_random{(std::uint64_t{std::random_device()()} << 32) + std::random_device()()};
    const std::uint64_t m_number = m_random();

    // Only for the exchange's own thread.
    Socket m_socket;
    std::map<std::string, Ours> m_ours;
    std::map<Hash, Open> m_open;
    std::map<Hash, Transfer> m_transfers;

    mutable std::mutex m_mutex; // for everything down to the thread; the last two of it are only changed by that one
    std::vector<Address> m_others;
    std::vector<DrivenCar> m_driven;
    bool m_isNews = false; ///< somebody here drives another car
    Stage m_stage = Stage::Lobby;
    std::map<std::uint64_t, Sender> m_senders;
    std::map<Address, Clock::time_point> m_strangers; ///< PCs with another version, and when they have said something
    std::map<Hash, Wanted> m_wanted;
    std::vector<Wish> m_wishes;
    std::map<Hash, Visitor> m_ready;
    std::set<Hash> m_refused;
    std::map<std::filesystem::path, Clock::time_point> m_files; ///< the big ones that are here, and when somebody has wished for them

    std::atomic<bool> m_stop = false;
    std::thread m_thread; // last, because it uses all of the above from the start
};

Exchange::Exchange(Options options, ComingFiles& coming) : m_worker(std::make_unique<Worker>(std::move(options), coming)) {}
Exchange::~Exchange() = default;
void Exchange::update(std::vector<Address> others, std::vector<DrivenCar> ours, Stage stage) { m_worker->update(std::move(others), std::move(ours), stage); }
std::vector<DrivenCar> Exchange::theirs() const { return m_worker->theirs(); }
std::optional<Visitor> Exchange::visitor(const DrivenCar& car, const std::filesystem::path& folder) { return m_worker->visitor(car, folder); }
void Exchange::wish(std::vector<Wish> wishes) { m_worker->wish(std::move(wishes)); }
bool Exchange::isHere(const Wish& wish) const { return m_worker->isHere(wish); }
Exchange::Contact Exchange::contactWith(std::span<const Address> places) const { return m_worker->contactWith(places); }
void Exchange::loseSome(double share) { m_worker->loss = share; }

} // namespace addon
