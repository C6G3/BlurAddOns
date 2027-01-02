#pragma once
// A value that every language here knows: nothing, true or false, a number, a text, a list, or a table with names. Between the languages it goes as
// JSON, RFC 8259.

#include "SettingsTree.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace addon {

class Value {
public:
    using List = std::vector<Value>;
    using Table = std::vector<std::pair<std::string, Value>>; ///< in the order in which the names came

    Value() = default;
    Value(bool is) : m_content(is) {}
    Value(double number) : m_content(number) {}
    Value(float number) : m_content(static_cast<double>(number)) {}
    Value(int number) : m_content(static_cast<double>(number)) {}
    Value(std::string text) : m_content(std::move(text)) {}
    Value(const char* text) : m_content(std::string(text)) {}
    Value(List list) : m_content(std::move(list)) {}
    Value(Table table) : m_content(std::move(table)) {}

    bool isNothing() const { return std::holds_alternative<std::monostate>(m_content); }
    template <class Kind>
    const Kind* as() const { return std::get_if<Kind>(&m_content); }
    template <class Kind>
    Kind* as() { return std::get_if<Kind>(&m_content); }

    /// What counts as on: true, a number that isn't 0, and any text, list or table.
    bool isOn() const;
    /// A number; true is 1 and false 0. Nothing for all others.
    std::optional<double> number() const;

    /// Of a table: what has this name, or null. Of a list: the item with this number, counted from 1.
    const Value* at(std::string_view name) const;
    Value* at(std::string_view name) { return const_cast<Value*>(std::as_const(*this).at(name)); }

    std::string json() const;
    /// Nothing when it is no JSON, or nested too deep.
    static std::optional<Value> fromJson(std::string_view json);
    /// The same of what has been read already.
    static Value from(const settings::Node& node);

    friend bool operator==(const Value&, const Value&) = default;

private:
    void write(std::string& json) const;

    std::variant<std::monostate, bool, double, std::string, List, Table> m_content;
};

} // namespace addon
