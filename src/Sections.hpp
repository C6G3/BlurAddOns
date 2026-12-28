#pragma once
// The sections of an add-on's .ini file, and what can stand behind a "=" in there.

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace addon {

/// [Mirror Left] and the lines below it.
struct Section {
    std::string name; ///< "Left"
    std::vector<std::pair<std::string, std::string>> lines; ///< before the "=" and behind it
};

/// All sections whose names begin with this word, small or large. Lines with a ";" in front are none, and what follows one doesn't count.
std::vector<Section> sectionsOf(std::string_view ini, std::string_view kind);

/// So many numbers with spaces in between. Throws std::runtime_error when there are more or fewer, or when one makes no sense.
void readNumbers(std::string_view text, float* numbers, std::size_t count, float least, float most);

template <std::size_t Count>
std::array<float, Count> numbersIn(std::string_view text, float least, float most)
{
    std::array<float, Count> numbers{};
    readNumbers(text, numbers.data(), Count, least, most);
    return numbers;
}

inline float numberIn(std::string_view text, float least, float most) { return numbersIn<1>(text, least, most)[0]; }

/// "FFC8A0": red, green and blue from 0 to 1, as on web pages. Throws std::runtime_error.
std::array<float, 3> colourIn(std::string_view text);

} // namespace addon
