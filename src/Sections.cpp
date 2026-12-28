#include "Sections.hpp"

#include "Text.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <format>
#include <stdexcept>

namespace addon {

std::vector<Section> sectionsOf(std::string_view ini, std::string_view kind)
{
    std::vector<Section> sections;
    bool isMeant = false;
    while (!ini.empty()) {
        std::string_view line = trimmed(takeUntil(ini, '\n'));
        if (line.empty() || line.front() == ';')
            continue;
        if (line.front() == '[') {
            const std::string_view head = trimmed(line.substr(1, line.find(']') - 1));
            isMeant = compareNoCase(head.substr(0, kind.size()), kind) == 0;
            if (isMeant)
                sections.push_back({std::string(trimmed(head.substr(std::min(kind.size(), head.size())))), {}});
        } else if (isMeant) {
            const std::string_view key = trimmed(takeUntil(line, '='));
            sections.back().lines.emplace_back(key, trimmed(takeUntil(line, ';')));
        }
    }
    return sections;
}

void readNumbers(std::string_view text, float* numbers, std::size_t count, float least, float most)
{
    for (std::size_t i = 0; i < count; ++i) {
        const std::string_view word = takeUntil(text = trimmed(text), ' ');
        if (const auto [end, error] = std::from_chars(word.data(), word.data() + word.size(), numbers[i]); error != std::errc() || end != word.data() + word.size())
            throw std::runtime_error(word.empty() ? std::format("there should be {} numbers", count) : std::format("\"{}\" is no number", word));
        if (!(numbers[i] >= least && numbers[i] <= most))
            throw std::runtime_error(std::format("only numbers from {} to {} make sense", least, most));
    }
    if (!trimmed(text).empty())
        throw std::runtime_error(std::format("there should be no more than {} numbers", count));
}

std::array<float, 3> colourIn(std::string_view text)
{
    if (text.starts_with('#'))
        text.remove_prefix(1);
    std::uint32_t value = 0;
    if (const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value, 16); text.size() != 6 || error != std::errc() || end != text.data() + text.size())
        throw std::runtime_error("a colour is written like FFC8A0");
    const auto part = [value](int bits) { return static_cast<float>(value >> bits & 0xFF) / 255; };
    return {part(16), part(8), part(0)};
}

} // namespace addon
