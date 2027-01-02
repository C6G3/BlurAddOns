#include "Text.hpp"

#include <windows.h>

#include <algorithm>
#include <cctype>

namespace addon {
namespace {

char lower(char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); }

} // namespace

int compareNoCase(std::string_view a, std::string_view b)
{
    const std::size_t count = std::min(a.size(), b.size());
    for (std::size_t i = 0; i < count; ++i)
        if (const int difference = lower(a[i]) - lower(b[i]); difference != 0)
            return difference;
    return static_cast<int>(a.size()) - static_cast<int>(b.size());
}

std::string utf8(std::u16string_view text)
{
    const auto* letters = reinterpret_cast<const wchar_t*>(text.data());
    const int count = static_cast<int>(text.size());
    std::string result(static_cast<std::size_t>(WideCharToMultiByte(CP_UTF8, 0, letters, count, nullptr, 0, nullptr, nullptr)), '\0');
    WideCharToMultiByte(CP_UTF8, 0, letters, count, result.data(), static_cast<int>(result.size()), nullptr, nullptr);
    return result;
}

std::u16string utf16(std::string_view text)
{
    const int count = static_cast<int>(text.size());
    std::u16string result(static_cast<std::size_t>(MultiByteToWideChar(CP_UTF8, 0, text.data(), count, nullptr, 0)), u'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), count, reinterpret_cast<wchar_t*>(result.data()), static_cast<int>(result.size()));
    return result;
}

} // namespace addon
