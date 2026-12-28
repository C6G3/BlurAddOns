#include "Silhouettes.hpp"

#include "Hook.hpp"
#include "Text.hpp"
#include "game/Addresses.hpp"
#include "game/Shapes.hpp"

#include <algorithm>
#include <span>
#include <string_view>

namespace addon {
namespace {

bool(__fastcall* g_readShapes)(blur::Shapes*, void*, const char*) = nullptr;
void(__fastcall* g_dropShapes)(blur::Shapes*, void*, const char*) = nullptr;

/// "Ui\\Data\\ipf\\car_icons_a.ipf" is "car_icons_a".
std::string_view nameOf(std::string_view file)
{
    file.remove_prefix(file.find_last_of("\\/") + 1); // npos + 1 is 0
    return file.substr(0, file.find('.'));
}

bool isRead(const blur::Shapes& shapes, std::string_view name)
{
    return std::ranges::any_of(std::span(shapes.files, static_cast<std::size_t>(std::max(shapes.count, 0))),
                               [name](const blur::Shapes::File& file) { return file.name != nullptr && compareNoCase(file.name, name) == 0; });
}

bool __fastcall onReadShapes(blur::Shapes* shapes, void* unused, const char* file)
{
    if (file != nullptr && hasSilhouettes(file) && isRead(*shapes, nameOf(file)))
        return true;
    return g_readShapes(shapes, unused, file);
}

void __fastcall onDropShapes(blur::Shapes* shapes, void* unused, const char* name)
{
    if (name == nullptr || !hasSilhouettes(name))
        g_dropShapes(shapes, unused, name);
}

} // namespace

bool hasSilhouettes(std::string_view file)
{
    constexpr std::string_view kNames[] = {"car_icons_a", "car_icons_b", "car_icons_c", "car_icons_d"};
    return std::ranges::any_of(kNames, [name = nameOf(file)](std::string_view known) { return compareNoCase(known, name) == 0; });
}

bool hookSilhouettes() { return hook(blur::address::kReadShapes, &onReadShapes, g_readShapes) && hook(blur::address::kDropShapes, &onDropShapes, g_dropShapes); }

} // namespace addon
