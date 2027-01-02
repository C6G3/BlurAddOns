// exchange_test: lets "PCs" that are all on this one see each other's made-up add-on car, and tries to do harm with what
// is sent. Needs no Blur.
//
//   exchange_test <an empty folder>

#include "Bytes.hpp"
#include "CarFiles.hpp"
#include "ComingFiles.hpp"
#include "Exchange.hpp"
#include "Log.hpp"
#include "Package.hpp"
#include "Source.hpp"

#include <winsock2.h>

#include <windows.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <exception>
#include <format>
#include <fstream>
#include <functional>
#include <iterator>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

using namespace addon;
using namespace std::chrono_literals;
namespace fs = std::filesystem;

namespace {

int g_failures = 0;

void check(bool good, const std::string& what)
{
    std::printf("%s  %s\n", good ? "ok  " : "FAIL", what.c_str());
    g_failures += good ? 0 : 1;
}

bool waitUntil(std::chrono::seconds longest, const std::function<bool()>& done)
{
    const auto end = std::chrono::steady_clock::now() + longest;
    while (!done()) {
        if (std::chrono::steady_clock::now() > end)
            return false;
        Sleep(20);
    }
    return true;
}

constexpr std::string_view kModel("  CPModel\0\0\0\x40\0\0\0", 16); // how a 3D model of Blur starts, with the size of what follows

/// Nonsense that starts like something.
std::string file(std::string_view start, std::size_t size)
{
    static std::mt19937 random(1);
    std::string bytes(start);
    while (bytes.size() < size)
        bytes += static_cast<char>(random());
    return bytes;
}

void write(const fs::path& place, const std::string& bytes)
{
    fs::create_directories(place.parent_path());
    std::ofstream(place, std::ios::binary) << bytes;
}

std::string content(const fs::path& file)
{
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

/// What it takes to see and hear the car. (Its data goes along, too, but only the game has data to test that with.)
constexpr const char* kNeeded[] = {"BlurAddOns.json", "models/vehicles/test.model", "models/vehicles/wheels/test.model", "audio/test_ai.baf", "audio/test.wbl", "audio/dat/test_engine.dat",
                                   "audio/roof motor.wav", "animations/roof.cycle"};
constexpr const char* kModel1 = "models/vehicles/test.model";
constexpr const char* kForDriver = "audio/test.baf"; ///< only whoever drives the car himself hears this one

constexpr std::string_view kWave("RIFF\x24\0\0\0WAVEfmt ", 16), kClip("\x0F\0\0\0\0\0\0\0", 8);

/// One PC with the plugin. Every one has an address of its own, as in a real network.
struct Pc {
    Address address;
    fs::path folder;
    ComingFiles coming;
    Exchange exchange;

    Pc(int number, const fs::path& place, const fs::path& addOn, std::uint32_t maxSize = 64 << 20, std::chrono::milliseconds keepFor = 60s)
        : address{{127, 0, 0, static_cast<std::uint8_t>(number)}, 20199}, folder(place / std::format("pc{}", number) / "car"),
          exchange({.here = address, .ours = {{"test car", addOn}}, .maxSize = maxSize, .keepFor = keepFor}, coming)
    {
    }
};

DrivenCar carOf(std::uint8_t player) { return {.player = player, .user = 77, .car = 1000 + player, .standIn = 5, .name = "test car", .title = "A Test Car"}; }

double since(std::chrono::steady_clock::time_point start) { return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count(); }

/// PC 2 hears what PC 1 drives, and gets its package. Nothing when it doesn't come.
std::optional<Visitor> packageOf(Pc& from, Pc& to, Exchange::Stage stage = Exchange::Stage::Lobby)
{
    from.exchange.update({to.address}, {carOf(1)}, stage);
    to.exchange.update({from.address}, {}, stage);
    std::optional<Visitor> visitor;
    waitUntil(30s, [&] {
        const std::vector<DrivenCar> cars = to.exchange.theirs();
        return !cars.empty() && cars.front().isPacked && (visitor = to.exchange.visitor(cars.front(), to.folder)).has_value();
    });
    return visitor;
}

Exchange::Wish wishFor(const Pc& pc, const Visitor& visitor)
{
    Exchange::Wish wish{.car = pc.exchange.theirs().front().hash, .folder = visitor.folder, .files = {}, .others = {}};
    for (const LateFile& file : visitor.late)
        (fs::path(file.name) == fs::path(kForDriver).make_preferred() ? wish.others : wish.files).push_back(file);
    return wish;
}

bool isSame(const fs::path& a, const fs::path& b) { return fs::exists(a) && fs::file_size(a) > 0 && content(a) == content(b); }

/// Lets PC 2 see the car of PC 1.
void show(Pc& from, Pc& to, const fs::path& addOn, const std::string& what)
{
    const auto start = std::chrono::steady_clock::now();
    const std::optional<Visitor> visitor = packageOf(from, to);
    if (!visitor) {
        check(false, what + ": the package doesn't come");
        return;
    }
    const DrivenCar car = to.exchange.theirs().front();
    check(car.car == 1001 && car.title == "A Test Car" && car.total > 14 << 20 && car.size < 3 << 20,
          std::format("{}: first {:.1f} of {:.1f} MB in {:.2f} s", what, car.size / 1048576.0, static_cast<double>(car.total) / 1048576, since(start)));
    check(visitor->late.size() == 4 && fs::exists(to.folder / kModel1) && fs::file_size(to.folder / kModel1) == 0, "  the big files have their places already");
    const Exchange::Wish wish = wishFor(to, *visitor);
    to.exchange.wish({wish});
    const bool isHere = waitUntil(60s, [&] { return to.exchange.isHere(wish); });
    check(isHere && std::ranges::all_of(kNeeded, [&](const char* file) { return isSame(to.folder / file, addOn / file); }), std::format("  all of it is here after {:.2f} s", since(start)));
    std::size_t files = 0;
    for (const auto& entry : fs::recursive_directory_iterator(to.folder))
        files += entry.is_regular_file() ? 1 : 0;
    check(files == std::size(kNeeded) + 1 && fs::file_size(to.folder / kForDriver) == 0, "  nothing else of the add-on goes with it");
}

/// A package with one file, and perhaps with some that come later.
std::vector<char> packageWith(const std::string& name, const std::string& bytes, const std::vector<std::pair<std::string, std::uint32_t>>& late = {})
{
    ByteWriter out;
    out.put(std::uint32_t{0x4E444142});
    out.put(std::uint32_t{1});
    out.putText(name);
    out.putText(bytes);
    out.put(static_cast<std::uint32_t>(late.size()));
    for (const auto& [file, size] : late) {
        out.putText(file);
        out.put(size);
        out.put(Hash{});
    }
    return out.take();
}

bool refuses(const std::vector<char>& package, const fs::path& folder)
{
    try {
        unpackPackage(package, folder, 64 << 20);
        return false;
    } catch (const std::exception&) {
        return true;
    }
}

void tryHarm(const fs::path& place)
{
    const fs::path folder = place / "harm" / "car-12345678";
    const std::string model = file(kModel, 2000);
    const auto refusesFile = [&](const std::string& name, const std::string& bytes) { return refuses(packageWith(name, bytes), folder); };
    check(!refusesFile("models\\vehicles\\good one.model", model) && fs::exists(folder / "models/vehicles/good one.model"), "a harmless car is taken");
    for (const char* name : {"..\\evil.model", "..\\..\\evil.model", "C:\\evil.model", "C:evil.model", "\\evil.model", "/evil.model", "\\\\pc\\share\\evil.model", "models\\vehicles\\..\\..\\..\\evil.model",
                             "models/vehicles/evil.model", "evil.exe", "evil.asi", "evil.dll", "evil.lua", "models\\vehicles\\evil.exe", "models\\vehicles\\evil.model.exe", "models\\vehicles\\evil.model:stream.model",
                             "models\\vehicles\\nul.model", "models\\vehicles\\COM1.model", "models\\vehicles\\_evil.model", "models\\vehicles\\.model", "", "models\\vehicles\\ .model",
                             "models\\vehicles\\evil.model ", "models\\vehicles\\evil.model.", "models\\levels\\evil.model", "ui\\data\\evil.bpr", "loc\\evil.loc", "BlurTriggers.json", "BlurAddOns.json.exe", "lua\\BlurAddOns.json", "..\\BlurAddOns.json", "gamedata\\xt\\amax.bin", "scripts\\evil.lua"})
        check(refusesFile(name, model), std::format("  \"{}\" is refused", name));
    check(refusesFile(std::string("models\\vehicles\\evil\0.model", 27), model), "  a name with a zero in it is refused");

    const std::string program = file("MZ", 2000), archive = file("PK\3\4", 2000), script = file("print('evil')", 200);
    for (const char* name : {"evil.bin", "models\\vehicles\\evil.model", "models\\vehicles\\wheels\\evil.model", "audio\\evil.baf", "audio\\evil.wbl", "audio\\dat\\evil.dat", "audio\\evil.wav",
                             "animations\\evil.cycle"})
        check(refusesFile(name, program) && refusesFile(name, archive) && refusesFile(name, script) && refusesFile(name, "") && refusesFile(name, name == std::string_view("audio\\evil.baf") ? model : file("BANK", 2000)),
              std::format("  a program, an archive, a script or another kind of file that is called \"{}\" is refused", name));
    check(!refusesFile("audio\\door.wav", file(kWave, 90000)) && !refusesFile("animations\\roof.cycle", file(kClip, 1400)), "  the sound of a door and the clip of a roof are taken");
    check(refusesFile("audio\\song.wav", file(kWave, 9000000)) && refusesFile("animations\\film.cycle", file(kClip, 5000000)) && refusesFile("audio\\showroom.wav", file(kWave, 90000)), "  long ones aren't, and nobody needs that for the showroom");
    const std::string settings = R"({ "lights": { "underglow": { "colour": "00A8FF" } } })";
    check(!refusesFile("BlurAddOns.json", settings) && fs::exists(folder / "BlurAddOns.json") && refusesFile("BlurTriggers.json", settings), "  what its lamps do is taken, and no other settings");
    check(refusesFile("BlurAddOns.json", program) && refusesFile("BlurAddOns.json", settings + std::string(200'000, ' ')), "  but no program that is called like that, and nothing endless");
    check(refusesFile("models\\vehicles\\evil.model", model.substr(0, 60)), "  a model that is cut off is refused");
    check(refusesFile("evil.bin", file(std::string_view("KSLF\2\0\0\0", 8), 5000)), "  data that isn't made like the game's is refused");
    check(!fs::exists(place / "harm/evil.model") && !fs::exists(place / "evil.model") && !fs::exists("C:\\evil.model"), "  and nothing has landed elsewhere");
    std::vector<char> cut = packageWith("models\\vehicles\\good.model", model);
    cut.resize(cut.size() - 3);
    check(refuses(cut, folder), "  a package that is cut off is refused");
    const auto refusesLate = [&](const std::string& name, std::uint32_t size) { return refuses(packageWith("models\\vehicles\\good.model", model, {{name, size}}), folder); };
    check(!refusesLate("models\\vehicles\\wheels\\good.model", 5000) && fs::exists(folder / "models/vehicles/wheels/good.model"), "  a model may come later");
    for (const char* name : {"..\\evil.model", "C:\\evil.model", "models\\vehicles\\evil.exe", "evil.bin", "animations\\evil.cycle", "audio\\evil.wbl", "models\\vehicles\\GOOD.model", ""})
        check(refusesLate(name, 5000), std::format("  \"{}\" may not", name));
    check(refusesLate("models\\vehicles\\wheels\\good.model", 0xF0000000) && refusesLate("models\\vehicles\\wheels\\good.model", 5), "  and none of a size that can't be");
    write(place / "harm/late/models/vehicles/evil.model", program);
    PieceReader late(place / "harm/late", "models\\vehicles\\evil.model");
    bool isRefused = false;
    try {
        checkLateFile("models\\vehicles\\evil.model", late);
    } catch (const std::exception&) {
        isRefused = true;
    }
    check(isRefused, "  a program that comes later in the place of a model is refused");
    ByteWriter huge;
    huge.put(std::uint32_t{0x4E444142});
    huge.put(std::uint32_t{1});
    huge.put(std::uint32_t{0xFFFFFFF0});
    check(refuses(huge.take(), folder), "  one with impossible lengths is refused");
}

/// Sends nonsense to a PC: random bytes, and packets that begin like good ones.
void sendNonsense(const Address& to)
{
    std::mt19937 random(2);
    const SOCKET out = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    sockaddr_in place{};
    place.sin_family = AF_INET;
    place.sin_port = htons(to.port);
    std::memcpy(&place.sin_addr, to.ip.data(), 4);
    for (int i = 0; i < 20000; ++i) {
        std::string packet(random() % 1300, '\0');
        for (char& byte : packet)
            byte = static_cast<char>(random());
        if (i % 2 == 0 && packet.size() >= 16) {
            const std::uint32_t magic = 0x58434142;
            std::memcpy(packet.data(), &magic, 4);
            packet[4] = 4;
            packet[5] = static_cast<char>(1 + random() % 4);
        }
        sendto(out, packet.data(), static_cast<int>(packet.size()), 0, reinterpret_cast<const sockaddr*>(&place), sizeof(place));
        if (i % 200 == 0)
            Sleep(1);
    }
    closesocket(out);
}

/// Says something as a plugin of this version does, from another PC.
void speakAs(std::uint8_t version, const Address& from, const Address& to)
{
    const SOCKET out = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    const auto placeOf = [](const Address& address, bool withPort) {
        sockaddr_in place{};
        place.sin_family = AF_INET;
        place.sin_port = htons(withPort ? address.port : 0);
        std::memcpy(&place.sin_addr, address.ip.data(), 4);
        return place;
    };
    const sockaddr_in here = placeOf(from, false), there = placeOf(to, true);
    bind(out, reinterpret_cast<const sockaddr*>(&here), sizeof(here));
    std::string packet("BACX", 4);
    packet += static_cast<char>(version);
    packet += std::string(20, '\1');
    sendto(out, packet.data(), static_cast<int>(packet.size()), 0, reinterpret_cast<const sockaddr*>(&there), sizeof(there));
    closesocket(out);
}

void run(const fs::path& place)
{
    openLog(place / "exchange_test.log");
    const fs::path addOn = place / "addons/test car";
    write(addOn / kModel1, file(kModel, 14 * 1024 * 1024 + 123));
    write(addOn / "models/vehicles/wheels/test.model", file(kModel, 700 * 1024));
    write(addOn / kForDriver, file("BANK", 1200 * 1024));
    write(addOn / "audio/test_ai.baf", file("BANK", 900 * 1024));
    write(addOn / "audio/test.wbl", "test_engine.dat,test.baf,Car_Common.baf,;\r\ntest_controller.dat,nil,;\r\n");
    write(addOn / "audio/dat/test_engine.dat", file("JBOA", 9000));
    write(addOn / "audio/roof motor.wav", file(kWave, 90000));
    write(addOn / "animations/roof.cycle", file(kClip, 1400));
    write(addOn / "BlurAddOns.json", "{ \"addon\": { \"stand_in\": \"Audi_TT_Stock\" } }");
    // All of this stays at home:
    write(addOn / "audio/showroom.wav", file(kWave, 700000));
    write(addOn / "audio/a whole song.wav", file(kWave, 9000000));
    write(addOn / "animations/no clip.cycle", file("MZ", 5000));
    write(addOn / "lua/roof.lua", "function roof() end");
    write(addOn / "BlurTriggers.json", "{}");
    write(addOn / "loc/test.loc", file("OLTX", 400));
    write(addOn / "ui/data/test.bpr", file("2RZB", 500000));
    write(addOn / "gamedata/xt/amax.bin", file("KSLF", 1000));
    write(addOn / "readme.txt", "hello");
    write(addOn / "setup.exe", file("MZ", 5000));

    {
        Pc one(1, place, addOn), two(2, place, addOn);
        show(one, two, addOn, "a PC gets what it takes to show another's car");
        check(two.coming.wait((two.folder / kForDriver).string()) && isSame(two.folder / kForDriver, addOn / kForDriver), "a file that nobody needs comes when the game opens it");
        const auto start = std::chrono::steady_clock::now();
        check(two.coming.wait((two.folder / kModel1).string()) && two.coming.wait("C:\\somewhere\\else.model") && since(start) < 0.05, "nobody waits for what is here, or for other files");
        one.exchange.update({two.address}, {carOf(1), carOf(2)}, Exchange::Stage::Lobby);
        const auto said = std::chrono::steady_clock::now();
        waitUntil(5s, [&] { return two.exchange.theirs().size() == 2; });
        const std::vector<DrivenCar> cars = two.exchange.theirs();
        check(cars.size() == 2 && cars[0].car == 1001 && cars[1].player == 2 && cars[1].standIn == 5 && cars[1].name == "test car" && cars[1].hash == cars[0].hash,
              std::format("two players on one PC; the others hear of it after {:.2f} s", since(said)));
        check(since(said) < 0.5, "  that is at once");
        one.exchange.update({two.address}, {}, Exchange::Stage::Lobby);
        check(waitUntil(5s, [&] { return two.exchange.theirs().empty(); }), "when he takes another car, the others hear of it");
    }
    check(fs::file_size(place / "pc2/car" / kModel1) == 0, "after the session its big files are gone");
    {
        Pc one(1, place, addOn), two(2, place, addOn);
        one.exchange.loseSome(0.2);
        two.exchange.loseSome(0.2);
        show(one, two, addOn, "with a fifth of all packets lost");
    }
    {
        Pc one(1, place, addOn), two(2, place, addOn);
        one.exchange.loseSome(0.02);
        two.exchange.loseSome(0.02);
        const auto start = std::chrono::steady_clock::now();
        show(one, two, addOn, "with one in fifty lost, as without a cable");
        check(since(start) < 4, "  that costs little time");
    }
    {
        Pc one(1, place, addOn), two(2, place, addOn);
        const std::optional<Visitor> visitor = packageOf(one, two);
        check(visitor.has_value(), "in the lobby the package comes");
        two.exchange.update({one.address}, {}, Exchange::Stage::Race);
        const Exchange::Wish wish = visitor ? wishFor(two, *visitor) : Exchange::Wish{};
        two.exchange.wish({wish});
        check(!waitUntil(2s, [&] { return two.exchange.isHere(wish); }) && !two.coming.wait((two.folder / kModel1).string()), "during a race it says who drives what, but carries nothing, and nobody waits");
        for (Pc* pc : {&one, &two})
            pc->exchange.update({pc == &one ? two.address : one.address}, pc == &one ? std::vector{carOf(1)} : std::vector<DrivenCar>(), Exchange::Stage::Loading);
        const auto start = std::chrono::steady_clock::now();
        const bool isHere = two.coming.wait((two.folder / kModel1).string());
        check(isHere && isSame(two.folder / kModel1, addOn / kModel1), std::format("while a race loads, the game waits for the model until it is here ({:.2f} s)", since(start)));
    }
    {
        Pc two(2, place, addOn);
        std::optional<Visitor> visitor;
        {
            Pc one(1, place, addOn);
            visitor = packageOf(one, two);
            one.exchange.loseSome(0.9); // so that it takes a while
            two.exchange.wish({visitor ? wishFor(two, *visitor) : Exchange::Wish{}});
            Sleep(300);
        }
        const auto start = std::chrono::steady_clock::now();
        const bool isHere = two.coming.wait((two.folder / kModel1).string(), {.all = 10s, .withoutNews = 1s});
        check(visitor && !isHere && since(start) < 2, std::format("when the other PC is gone in the middle of it, nobody waits long ({:.1f} s)", since(start)));
    }
    {
        Pc one(1, place, addOn), two(2, place, addOn, 64 << 20, 300ms);
        const std::optional<Visitor> visitor = packageOf(one, two);
        const Exchange::Wish wish = visitor ? wishFor(two, *visitor) : Exchange::Wish{};
        two.exchange.wish({wish});
        check(waitUntil(30s, [&] { return two.exchange.isHere(wish); }), "a car that somebody drives stays here");
        Sleep(1500);
        check(two.exchange.isHere(wish), "  as long as he does");
        two.exchange.wish({});
        check(waitUntil(5s, [&] { return !two.exchange.isHere(wish) && fs::file_size(two.folder / kModel1) == 0; }), "  and is deleted when nobody drives it any more");
        two.exchange.wish({wish});
        check(waitUntil(30s, [&] { return two.exchange.isHere(wish); }) && isSame(two.folder / kModel1, addOn / kModel1), "  when he takes it again, it comes again");
        write(addOn / kModel1, file(kModel, 3 * 1024 * 1024)); // he works on his car
        Pc three(3, place, addOn);
        three.exchange.update({one.address}, {}, Exchange::Stage::Lobby);
        const Hash before = wish.car;
        std::optional<Visitor> changed;
        one.exchange.update({two.address, three.address}, {carOf(1)}, Exchange::Stage::Lobby);
        const bool isNew = waitUntil(30s, [&] {
            const std::vector<DrivenCar> cars = three.exchange.theirs();
            if (cars.empty() || !cars.front().isPacked)
                return false;
            if (!changed)
                changed = three.exchange.visitor(cars.front(), three.folder);
            if (changed && cars.front().hash == before)
                three.exchange.wish({wishFor(three, *changed)}); // it asks for a file that isn't there any more
            return cars.front().hash != before;
        });
        const std::optional<Visitor> again = isNew ? packageOf(one, three) : std::nullopt;
        const Exchange::Wish newWish = again ? wishFor(three, *again) : Exchange::Wish{};
        three.exchange.wish({newWish});
        check(again && waitUntil(30s, [&] { return three.exchange.isHere(newWish); }) && isSame(three.folder / kModel1, addOn / kModel1), "when he changes it meanwhile, the others get the new one");
    }
    {
        Pc one(1, place, addOn), two(2, place, addOn, 1 << 20);
        one.exchange.update({two.address}, {carOf(1)}, Exchange::Stage::Lobby);
        waitUntil(5s, [&] { return !two.exchange.theirs().empty() && two.exchange.theirs().front().isPacked; });
        const std::vector<DrivenCar> cars = two.exchange.theirs();
        check(!cars.empty() && !waitUntil(2s, [&] { return two.exchange.visitor(cars.front(), two.folder).has_value(); }), "a car that is bigger than MaxSize isn't taken");
        const Address old{{127, 0, 0, 9}, 20199}, silent{{127, 0, 0, 10}, 20199};
        speakAs(2, old, two.address);
        check(waitUntil(5s, [&] { return two.exchange.contactWith(std::array{old}) == Exchange::Contact::OtherVersion; }) && two.exchange.contactWith(std::array{silent, one.address}) == Exchange::Contact::Good
                  && two.exchange.contactWith(std::array{silent}) == Exchange::Contact::None, "it knows who has another version, and who doesn't answer");
    }
    {
        Pc one(1, place, addOn), two(2, place, addOn);
        sendNonsense(two.address);
        write(addOn / kModel1, file(kModel, 14 * 1024 * 1024 + 123));
        show(one, two, addOn, "after a lot of nonsense in the network");
    }
    {
        write(addOn / "models/vehicles/another.model", file("MZ", 5000));
        Pc one(1, place, addOn), two(2, place, addOn);
        one.exchange.update({two.address}, {carOf(1)}, Exchange::Stage::Lobby);
        two.exchange.update({one.address}, {}, Exchange::Stage::Lobby);
        waitUntil(5s, [&] { return !two.exchange.theirs().empty() && two.exchange.theirs().front().isPacked; });
        const std::vector<DrivenCar> cars = two.exchange.theirs();
        check(!cars.empty() && cars.front().isPacked && cars.front().size == 0, "an add-on with a program in it isn't sent at all");
    }
    tryHarm(place);
}

} // namespace

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::puts("exchange_test <an empty folder>");
        return 2;
    }
    try {
        run(argv[1]);
    } catch (const std::exception& error) {
        check(false, error.what());
    }
    std::printf("\n%s: %d failed\n", g_failures == 0 ? "PASSED" : "FAILED", g_failures);
    return g_failures == 0 ? 0 : 1;
}
