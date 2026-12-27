#include "CarFiles.hpp"

#include "Bytes.hpp"
#include "DataPack.hpp"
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
    if (content.size() < 64 || !std::ranges::equal(content.first(start.size()), start))
        throw std::runtime_error("it isn't what its name says");
}

void checkModel(std::span<const char> content)
{
    constexpr std::string_view kStart("  CPModel\0\0\0", 12);
    checkStart(content, kStart);
    if (ByteReader(content.subspan(kStart.size())).get<std::uint32_t>() > content.size())
        throw std::runtime_error("it is cut off");
}

/// A movement of parts, which only another plugin reads. There is no such file that is long.
void checkClip(std::span<const char> content)
{
    constexpr std::size_t kLongest = 1'000'000;
    const auto version = content.size() > 100 ? ByteReader(content).get<std::uint32_t>() : 0;
    if ((version != 14 && version != 15) || content.size() > kLongest)
        throw std::runtime_error("it isn't an animation");
}

/// The sound of a door or a motor, which only another plugin plays.
void checkWave(std::span<const char> content)
{
    constexpr std::size_t kLongest = 2'000'000;
    checkStart(content, "RIFF");
    if (!std::ranges::equal(content.subspan(8, 4), std::string_view("WAVE")) || content.size() > kLongest)
        throw std::runtime_error("it isn't a short sound");
}

void checkSounds(std::span<const char> content) { checkStart(content, "BANK"); }
void checkSoundGraph(std::span<const char> content) { checkStart(content, "JBOA"); }

/// On every line a sound graph and the banks it plays from: "chiron_engine.dat,chiron.baf,Car_Common.baf,;", or "nil"
/// in place of the banks.
void checkBankList(std::span<const char> content)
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
    void (*check)(std::span<const char> content);
};
constexpr Kind kKinds[] = {{"", ".bin", &checkDataPack},
                           {"models\\vehicles", ".model", &checkModel},
                           {"models\\vehicles\\wheels", ".model", &checkModel},
                           {"audio", ".baf", &checkSounds},
                           {"audio", ".wbl", &checkBankList},
                           {"audio\\dat", ".dat", &checkSoundGraph},
                           {"audio", ".wav", &checkWave},
                           {"animations", ".cycle", &checkClip}};

const Kind* kindOf(const std::string& file)
{
    const std::string name = std::filesystem::path(file).filename().string();
    if (file.size() > kLongestName || !isPlainName(name) || compareNoCase(name, "showroom.wav") == 0) // nobody else has it in his showroom
        return nullptr;
    const auto kind = std::ranges::find_if(kKinds, [&](const Kind& one) { return isKind(file, one.folder, one.ending); });
    return kind != std::end(kKinds) ? &*kind : nullptr;
}

} // namespace

bool isCarFile(const std::string& file) { return kindOf(file) != nullptr; }

bool isExtra(const std::string& file) { return isKind(file, "animations", ".cycle") || isKind(file, "audio", ".wav"); }

void checkCarFile(const std::string& file, std::span<const char> content)
{
    const Kind* kind = kindOf(file);
    if (kind == nullptr)
        throw std::runtime_error("a car doesn't need the file " + file.substr(0, kLongestName));
    try {
        kind->check(content);
    } catch (const std::runtime_error& error) {
        throw std::runtime_error(file + ": " + error.what());
    }
}

} // namespace addon
