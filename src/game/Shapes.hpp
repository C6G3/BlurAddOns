#pragma once
// The files with shapes (.ipf) that the menus have in memory.

#include <cstddef>

namespace blur {

struct Shapes {
    struct File {
        std::byte unknown00[0x80];
        const char* name; // 80  "car_icons_a", or null
        std::byte unknown84[4];
    };
    static_assert(sizeof(File) == 0x88);

    std::byte unknown00[4];
    File* files; // 04
    std::byte unknown08[4];
    int count;   // 0C
};
static_assert(offsetof(Shapes, files) == 4 && offsetof(Shapes, count) == 0xC);

} // namespace blur
