#pragma once
// The mirror in the middle of the screen, in the game's memory: only what Mirrors.cpp needs. For a player who has the screen for himself the
// game draws, before each picture of a race, what is behind his car; its menus then show that.

#include <cstddef>
#include <cstdint>

struct IDirect3DTexture9;

namespace blur {

/// What it is drawn into. There can be several in turn.
struct MirrorPicture {
    struct Frame {
        std::uint32_t memory, flags;
        IDirect3DTexture9* picture;
    };

    std::byte unknown00[0x68];
    std::uint16_t shown; // 68  which of them it is now
    std::uint16_t count;
    Frame frames[1];     // 6C
};
static_assert(offsetof(MirrorPicture, shown) == 0x68 && offsetof(MirrorPicture, frames) == 0x6C);

/// From where it is drawn: from the middle of the car, straight back.
struct MirrorCamera {
    const MirrorPicture* picture; // 000
    std::byte unknown004[0x760];
    float distance;               // 764  of a plane in front of it, and where the edges of the picture are on that
    std::byte unknown768[4];
    float left, bottom;           // 76C
    float right, top;             // 774
};
static_assert(offsetof(MirrorCamera, distance) == 0x764 && offsetof(MirrorCamera, right) == 0x774);

struct MirrorView {
    const void* scene;          // 00
    const MirrorCamera* camera; // 04
};

} // namespace blur
