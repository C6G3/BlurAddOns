#include "CarFiles.hpp"

#include "Bytes.hpp"
#include "DataPack.hpp"
#include "OwnSettings.hpp"
#include "SettingsTree.hpp"
#include "Source.hpp"
#include "Text.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <iterator>
#include <stdexcept>
#include <string_view>

namespace addon {
namespace {

using settings::takeUntil;
using settings::trimmed;

constexpr std::size_t kLongestName = 120;

bool isLetterOrDigit(char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0; }

/// Letters, digits and what else is common in the names of files. Windows does something special with others, with
/// names that start or end with a dot, and with names like NUL.
bool isPlainName(std::string_view name)
{
    constexpr std::string_view kReserved[] = {"con", "prn", "aux", "nul", "com", "lpt", "conin$", "conout$"};
    std::string_view rest = name;
    std::string_view stem = takeUntil(rest, '.');
    while (!stem.empty() && std::isdigit(static_cast<unsigned char>(stem.back())) != 0)
        stem.remove_suffix(1);
    return !name.empty() && name.front() != '.' && name.front() != '_' && name.front() != ' ' && name.back() != '.' && name.back() != ' '
        && std::ranges::all_of(name, [](char c) { return isLetterOrDigit(c) || std::string_view(" ._-").find(c) != std::string_view::npos; })
        && std::ranges::none_of(kReserved, [&](std::string_view word) { return compareNoCase(stem, word) == 0; });
}

/// How a file starts, by which the game's formats can be told from each other and from programs.
void checkStart(std::span<const char> content, std::string_view start)
{
    if (content.size() < kFirstBytes || !std::ranges::equal(content.first(start.size()), start))
        throw std::runtime_error("it isn't what its name says");
}

void checkModel(std::span<const char> content, std::uint64_t size)
{
    constexpr std::string_view kStart("  CPModel\0\0\0", 12);
    checkStart(content, kStart);
    if (ByteReader(content.subspan(kStart.size())).get<std::uint32_t>() > size)
        throw std::runtime_error("it is cut off");
}

/// A movement of parts, which only another plugin reads. There is no such file that is long.
void checkClip(std::span<const char> content, std::uint64_t size)
{
    constexpr std::uint64_t kLongest = 1'000'000;
    const auto version = size > 100 ? ByteReader(content).get<std::uint32_t>() : 0;
    if ((version != 14 && version != 15) || size > kLongest)
        throw std::runtime_error("it isn't an animation");
}

/// The sound of a door or a motor, which only another plugin plays.
void checkWave(std::span<const char> content, std::uint64_t size)
{
    constexpr std::uint64_t kLongest = 2'000'000;
    checkStart(content, "RIFF");
    if (!std::ranges::equal(content.subspan(8, 4), std::string_view("WAVE")) || size > kLongest)
        throw std::runtime_error("it isn't a short sound");
}

/// Names and numbers in a text. Whoever reads them (OwnSettings.hpp) checks each one.
void checkSettings(std::span<const char> content, std::uint64_t size)
{
    constexpr std::uint64_t kLongest = 100'000;
    if (size > kLongest || std::ranges::find(content, '\0') != content.end())
        throw std::runtime_error("these aren't settings");
}

void checkSounds(std::span<const char> content, std::uint64_t) { checkStart(content, "BANK"); }
void checkSoundGraph(std::span<const char> content, std::uint64_t) { checkStart(content, "JBOA"); }
void checkData(std::span<const char> content, std::uint64_t) { checkDataPack(content); }

/// On every line a sound graph and the banks it plays from: "roadster_engine.dat,roadster.baf,Car_Common.baf,;", or "nil"
/// in place of the banks.
void checkBankList(std::span<const char> content, std::uint64_t)
{
    std::string_view text(content.data(), content.size());
    bool good = !trimmed(text).empty();
    while (!text.empty()) {
        std::string_view line = trimmed(takeUntil(text, '\n'));
        if (line.empty())
            continue;
        const std::string_view graph = takeUntil(line, ',');
        good = good && isPlainName(graph) && graph.ends_with(".dat") && line.ends_with(';');
        for (std::string_view bank = takeUntil(line, ','); bank != ";" && good; bank = takeUntil(line, ','))
            good = bank == "nil" || (isPlainName(bank) && bank.ends_with(".baf"));
    }
    if (!good)
        throw std::runtime_error("it isn't a list of sound banks");
}

struct Kind {
    std::string_view folder, ending;
    void (*check)(std::span<const char> content, std::uint64_t size);
    bool canBeLate = false; ///< then it is enough for the check to have the first bytes
};
constexpr Kind kKinds[] = {{"", ".bin", &checkData},
                           {"models\\vehicles", ".model", &checkModel, true},
                           {"models\\vehicles\\wheels", ".model", &checkModel, true},
                           {"audio", ".baf", &checkSounds, true},
                           {"audio", ".wbl", &checkBankList},
                           {"audio\\dat", ".dat", &checkSoundGraph},
                           {"audio", ".wav", &checkWave, true},
                           {"animations", ".cycle", &checkClip}};

constexpr Kind kSettings{"", "", &checkSettings};

bool isSettings(const std::string& file) { return compareNoCase(file, kSettingsFile) == 0; }

const Kind* kindOf(const std::string& file)
{
    if (isSettings(file))
        return &kSettings;
    const std::string name = std::filesystem::path(file).filename().string();
    if (file.size() > kLongestName || !isPlainName(name) || compareNoCase(name, "showroom.wav") == 0) // nobody else has it in his showroom
        return nullptr;
    const auto kind = std::ranges::find_if(kKinds, [&](const Kind& one) { return isKind(file, one.folder, one.ending); });
    return kind != std::end(kKinds) ? &*kind : nullptr;
}

} // namespace

bool isCarFile(const std::string& file) { return kindOf(file) != nullptr; }

bool isExtra(const std::string& file) { return isSettings(file) || isKind(file, "animations", ".cycle") || isKind(file, "audio", ".wav"); }

bool isLate(const std::string& file, const std::vector<std::string>& all)
{
    if (!isKind(file, "audio", ".baf"))
        return isKind(file, "audio", ".wav") || compareNoCase(std::filesystem::path(file).extension().string(), ".model") == 0;
    const std::string forOthers = file.substr(0, file.size() - std::string_view(".baf").size()) + "_ai.baf";
    return std::ranges::any_of(all, [&](const std::string& other) { return compareNoCase(other, forOthers) == 0; });
}

bool canBeLate(const std::string& file)
{
    const Kind* kind = kindOf(file);
    return kind != nullptr && kind->canBeLate;
}

static void check(const std::string& file, std::span<const char> content, std::uint64_t size)
{
    const Kind* kind = kindOf(file);
    if (kind == nullptr || (content.size() != size && !kind->canBeLate))
        throw std::runtime_error("a car doesn't need the file " + file.substr(0, kLongestName));
    try {
        kind->check(content, size);
    } catch (const std::runtime_error& error) {
        throw std::runtime_error(file + ": " + error.what());
    }
}

void checkCarFile(const std::string& file, std::span<const char> content) { check(file, content, content.size()); }

void checkLateFile(const std::string& file, PieceReader& content)
{
    std::vector<char> start(static_cast<std::size_t>(std::min<std::uint64_t>(kFirstBytes, content.size())));
    content.read(0, start);
    check(file, start, content.size());
}

} // namespace addon
