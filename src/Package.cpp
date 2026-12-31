#include "Package.hpp"

#include "Bytes.hpp"
#include "CarFiles.hpp"
#include "Log.hpp"
#include "Source.hpp"
#include "Text.hpp"

#include <windows.h>

#include <bcrypt.h>

#include <algorithm>
#include <format>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <utility>

namespace addon {
namespace {

// A package: "BADN"; the number of files, and for each its name and its bytes; the number of those that come later, and for each its name, its size and
// its hash. Names and bytes start with their length.
constexpr std::uint32_t kMagic = 0x4E444142;
constexpr std::uint32_t kMostFiles = 200;

/// Works out SHA-256 of something that comes in pieces.
class Hasher {
public:
    Hasher()
    {
        m_isGood = isGood(BCryptOpenAlgorithmProvider(&m_algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0)) && isGood(BCryptCreateHash(m_algorithm, &m_work, nullptr, 0, nullptr, 0, 0));
    }
    ~Hasher()
    {
        if (m_work != nullptr)
            BCryptDestroyHash(m_work);
        if (m_algorithm != nullptr)
            BCryptCloseAlgorithmProvider(m_algorithm, 0);
    }
    Hasher(const Hasher&) = delete;
    Hasher& operator=(const Hasher&) = delete;

    void add(std::span<const char> data)
    {
        m_isGood = m_isGood && isGood(BCryptHashData(m_work, reinterpret_cast<UCHAR*>(const_cast<char*>(data.data())), static_cast<ULONG>(data.size()), 0));
    }

    Hash finish()
    {
        Hash hash{};
        if (!m_isGood || !isGood(BCryptFinishHash(m_work, hash.data(), static_cast<ULONG>(hash.size()), 0)))
            throw std::runtime_error("Windows can't work out SHA-256");
        return hash;
    }

private:
    static bool isGood(NTSTATUS status) { return status >= 0; }

    BCRYPT_ALG_HANDLE m_algorithm = nullptr;
    BCRYPT_HASH_HANDLE m_work = nullptr;
    bool m_isGood = false;
};

} // namespace

Hash hashOf(std::span<const char> data)
{
    Hasher hasher;
    hasher.add(data);
    return hasher.finish();
}

Hash hashOf(PieceReader& file)
{
    Hasher hasher;
    std::vector<char> piece(0x10000);
    for (std::uint64_t at = 0; at < file.size(); at += piece.size()) {
        const std::span part = std::span(piece).first(static_cast<std::size_t>(std::min<std::uint64_t>(piece.size(), file.size() - at)));
        file.read(at, part);
        hasher.add(part);
    }
    return hasher.finish();
}

std::string shortText(const Hash& hash) { return std::format("{:02x}{:02x}{:02x}{:02x}", hash[0], hash[1], hash[2], hash[3]); }

std::uint64_t Package::total() const
{
    std::uint64_t all = bytes.size();
    for (const LateFile& file : late)
        all += file.size;
    return all;
}

Package makePackage(const std::filesystem::path& addOn)
{
    Source source(addOn);
    Package package;
    std::vector<std::pair<std::string, std::vector<char>>> files;
    for (const std::string& file : source.files()) {
        if (!isCarFile(file))
            continue;
        try {
            if (!isLate(file, source.files())) {
                std::vector<char> content = source.read(file);
                checkCarFile(file, content);
                files.emplace_back(file, std::move(content));
                continue;
            }
            PieceReader reader(addOn, file);
            if (reader.size() > std::numeric_limits<std::uint32_t>::max())
                throw std::runtime_error(file + " is too big");
            checkLateFile(file, reader);
            package.late.push_back({file, static_cast<std::uint32_t>(reader.size()), hashOf(reader)});
        } catch (const std::runtime_error& error) {
            if (!isExtra(file))
                throw;
            warning("The other players do without this: {}.", error.what());
        }
    }
    if (files.size() + package.late.size() > kMostFiles)
        throw std::runtime_error("it has too many files");
    ByteWriter out;
    out.put(kMagic);
    out.put(static_cast<std::uint32_t>(files.size()));
    for (const auto& [file, content] : files) {
        out.putText(file);
        out.put(static_cast<std::uint32_t>(content.size()));
        out.putBytes(content);
    }
    out.put(static_cast<std::uint32_t>(package.late.size()));
    for (const LateFile& file : package.late) {
        out.putText(file.name);
        out.put(file.size);
        out.put(file.hash);
    }
    package.bytes = out.take();
    return package;
}

Visitor unpackPackage(std::span<const char> package, const std::filesystem::path& folder, std::uint64_t most)
{
    ByteReader reader(package);
    if (reader.get<std::uint32_t>() != kMagic)
        throw std::runtime_error("this is not a package");
    Visitor visitor{.folder = folder, .packs = {}, .late = {}};
    std::vector<std::pair<std::string, std::span<const char>>> files;
    std::vector<std::string> names; // no two files are the same one for Windows
    const auto take = [&](const std::string& name) {
        if (std::ranges::any_of(names, [&](const std::string& other) { return compareNoCase(other, name) == 0; }) || names.size() == kMostFiles)
            throw std::runtime_error("the package is damaged");
        names.push_back(name);
    };
    for (auto left = reader.get<std::uint32_t>(); left > 0; --left) { // nothing is written before everything is checked
        const std::string file = reader.getText();
        const std::span<const char> content = reader.getBytes(reader.get<std::uint32_t>());
        take(file);
        checkCarFile(file, content);
        files.emplace_back(file, content);
    }
    std::uint64_t all = package.size();
    for (auto left = reader.get<std::uint32_t>(); left > 0; --left) {
        LateFile file{.name = reader.getText()};
        file.size = reader.get<std::uint32_t>();
        file.hash = reader.get<Hash>();
        take(file.name);
        all += file.size;
        if (!canBeLate(file.name) || file.size < kFirstBytes)
            throw std::runtime_error("the package is damaged");
        visitor.late.push_back(std::move(file));
    }
    if (names.empty() || !reader.rest().empty())
        throw std::runtime_error("the package is damaged");
    if (all > most)
        throw std::runtime_error("it is too big");

    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    const auto write = [&](const std::string& file, std::span<const char> content) {
        std::filesystem::create_directories((folder / file).parent_path());
        std::ofstream out(folder / file, std::ios::binary);
        if (!out.write(content.data(), static_cast<std::streamsize>(content.size())))
            throw std::runtime_error("cannot write " + (folder / file).string());
    };
    for (const auto& [file, content] : files)
        if (isKind(file, "", ".bin"))
            visitor.packs.push_back({file, {content.begin(), content.end()}});
        else
            write(file, content);
    for (const LateFile& file : visitor.late)
        write(file.name, {}); // empty, so that the game finds it already
    return visitor;
}

} // namespace addon
