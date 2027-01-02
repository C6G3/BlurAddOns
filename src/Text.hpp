#pragma once
// Small helpers for text.

#include <string>
#include <string_view>

namespace addon {

/// Negative, zero or positive, like strcmp, but upper and lower case are the same.
int compareNoCase(std::string_view a, std::string_view b);

/// The same text in UTF-8, and the other way round.
std::string utf8(std::u16string_view text);
std::u16string utf16(std::string_view text);

} // namespace addon
