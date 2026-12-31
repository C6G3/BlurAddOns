#include "Value.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <format>
#include <system_error>

namespace addon {
namespace {

void writeText(std::string& json, std::string_view text)
{
    json += '"';
    for (const char letter : text) {
        switch (letter) {
        case '"': json += "\\\""; break;
        case '\\': json += "\\\\"; break;
        case '\n': json += "\\n"; break;
        case '\r': json += "\\r"; break;
        case '\t': json += "\\t"; break;
        default:
            if (static_cast<unsigned char>(letter) < 0x20)
                json += std::format("\\u{:04x}", static_cast<unsigned>(letter));
            else
                json += letter;
        }
    }
    json += '"';
}

/// Reads JSON. As soon as something is wrong, it is at its end, and `isGood` is false.
class Reader {
public:
    explicit Reader(std::string_view json) : m_rest(json) {}

    std::optional<Value> whole()
    {
        Value value = next(0);
        space();
        return isGood && m_rest.empty() ? std::optional(std::move(value)) : std::nullopt;
    }

private:
    static constexpr int kDeepest = 32;

    void space() { m_rest.remove_prefix(std::min(m_rest.find_first_not_of(" \t\r\n"), m_rest.size())); }
    bool takes(std::string_view word)
    {
        space();
        if (!m_rest.starts_with(word))
            return false;
        m_rest.remove_prefix(word.size());
        return true;
    }
    Value fail()
    {
        isGood = false;
        m_rest = {};
        return {};
    }

    Value next(int depth)
    {
        if (depth > kDeepest)
            return fail();
        if (takes("null"))
            return {};
        if (takes("true"))
            return true;
        if (takes("false"))
            return false;
        if (takes("\""))
            return text();
        if (takes("["))
            return list(depth);
        if (takes("{"))
            return table(depth);
        double number = 0;
        const auto [end, error] = std::from_chars(m_rest.data(), m_rest.data() + m_rest.size(), number);
        if (error != std::errc() || !std::isfinite(number))
            return fail();
        m_rest.remove_prefix(static_cast<std::size_t>(end - m_rest.data()));
        return number;
    }

    Value list(int depth)
    {
        Value::List items;
        if (takes("]"))
            return items;
        do
            items.push_back(next(depth + 1));
        while (takes(","));
        return takes("]") ? Value(std::move(items)) : fail();
    }

    Value table(int depth)
    {
        Value::Table entries;
        if (takes("}"))
            return entries;
        do {
            if (!takes("\""))
                return fail();
            std::string name = text();
            if (!takes(":"))
                return fail();
            Value value = next(depth + 1);
            const auto known = std::ranges::find(entries, name, [](const auto& entry) -> const std::string& { return entry.first; });
            if (known != entries.end())
                known->second = std::move(value);
            else
                entries.emplace_back(std::move(name), std::move(value));
        } while (takes(","));
        return takes("}") ? Value(std::move(entries)) : fail();
    }

    /// After its first quotation mark.
    std::string text()
    {
        std::string result;
        while (!m_rest.empty()) {
            const char letter = m_rest.front();
            m_rest.remove_prefix(1);
            if (letter == '"')
                return result;
            if (letter != '\\') {
                result += letter;
                continue;
            }
            const char kind = m_rest.empty() ? '\0' : m_rest.front();
            m_rest.remove_prefix(m_rest.empty() ? 0 : 1);
            constexpr std::string_view kWritten = "\"\\/bfnrt", kMeant = "\"\\/\b\f\n\r\t";
            if (const std::size_t at = kWritten.find(kind); at != std::string_view::npos && kind != '\0')
                result += kMeant[at];
            else if (kind == 'u')
                letterOf(result);
            else
                break;
        }
        fail();
        return {};
    }

    std::uint32_t four()
    {
        std::uint32_t number = 0;
        const std::string_view word = m_rest.substr(0, 4);
        const auto [end, error] = std::from_chars(word.data(), word.data() + word.size(), number, 16);
        if (word.size() != 4 || error != std::errc() || end != word.data() + 4) {
            fail();
            return 0;
        }
        m_rest.remove_prefix(4);
        return number;
    }

    /// \u00e9, also in two halves, as UTF-8.
    void letterOf(std::string& result)
    {
        std::uint32_t letter = four();
        if (letter >= 0xD800 && letter < 0xDC00 && m_rest.starts_with("\\u")) {
            m_rest.remove_prefix(2);
            letter = 0x10000 + ((letter - 0xD800) << 10) + (four() & 0x3FF);
        }
        const auto more = [&](int bits) { result += static_cast<char>(0x80 | (letter >> bits & 0x3F)); };
        if (letter < 0x80) {
            result += static_cast<char>(letter);
        } else if (letter < 0x800) {
            result += static_cast<char>(0xC0 | letter >> 6);
            more(0);
        } else if (letter < 0x10000) {
            result += static_cast<char>(0xE0 | letter >> 12);
            more(6);
            more(0);
        } else {
            result += static_cast<char>(0xF0 | letter >> 18);
            more(12);
            more(6);
            more(0);
        }
    }

    std::string_view m_rest;
    bool isGood = true;
};

} // namespace

bool Value::isOn() const
{
    if (const bool* const is = as<bool>())
        return *is;
    if (const double* const number = as<double>())
        return *number != 0;
    return !isNothing();
}

std::optional<double> Value::number() const
{
    if (const bool* const is = as<bool>())
        return *is ? 1.0 : 0.0;
    const double* const number = as<double>();
    return number != nullptr ? std::optional(*number) : std::nullopt;
}

const Value* Value::at(std::string_view name) const
{
    if (const Table* const table = as<Table>()) {
        const auto entry = std::ranges::find(*table, name, [](const auto& one) { return std::string_view(one.first); });
        return entry != table->end() ? &entry->second : nullptr;
    }
    if (const List* const list = as<List>()) {
        std::size_t number = 0;
        const auto [end, error] = std::from_chars(name.data(), name.data() + name.size(), number);
        return error == std::errc() && end == name.data() + name.size() && number >= 1 && number <= list->size() ? &(*list)[number - 1] : nullptr;
    }
    return nullptr;
}

void Value::write(std::string& json) const
{
    if (const bool* const is = as<bool>()) {
        json += *is ? "true" : "false";
    } else if (const double* const number = as<double>()) {
        char digits[32];
        const auto [end, error] = std::to_chars(digits, digits + sizeof(digits), *number);
        json += std::isfinite(*number) && error == std::errc() ? std::string_view(digits, static_cast<std::size_t>(end - digits)) : "null";
    } else if (const std::string* const text = as<std::string>()) {
        writeText(json, *text);
    } else if (const List* const list = as<List>()) {
        json += '[';
        for (const Value& item : *list) {
            if (json.back() != '[')
                json += ',';
            item.write(json);
        }
        json += ']';
    } else if (const Table* const table = as<Table>()) {
        json += '{';
        bool isFirst = true;
        for (const auto& [name, value] : *table) {
            if (!std::exchange(isFirst, false))
                json += ',';
            writeText(json, name);
            json += ':';
            value.write(json);
        }
        json += '}';
    } else {
        json += "null";
    }
}

std::string Value::json() const
{
    std::string json;
    write(json);
    return json;
}

std::optional<Value> Value::fromJson(std::string_view json) { return Reader(json).whole(); }

} // namespace addon
