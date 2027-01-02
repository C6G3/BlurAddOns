#include "Value.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <exception>
#include <system_error>

namespace addon {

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
        json += settings::jsonOf(*text);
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
            json += settings::jsonOf(name);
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

Value Value::from(const settings::Node& node)
{
    using Kind = settings::Node::Kind;
    switch (node.kind) {
    case Kind::Bool: return node.is;
    case Kind::Number: return node.number;
    case Kind::Text: return node.text;
    case Kind::List: {
        List items;
        for (const settings::Node& one : node.items)
            items.push_back(from(one));
        return items;
    }
    case Kind::Table: {
        Table entries;
        for (const settings::Node& one : node.items)
            entries.emplace_back(one.name, from(one));
        return entries;
    }
    default: return {};
    }
}

std::optional<Value> Value::fromJson(std::string_view json)
{
    try {
        return from(settings::fromJson(json));
    } catch (const std::exception&) {
        return std::nullopt;
    }
}

} // namespace addon
