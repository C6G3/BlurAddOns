#pragma once
// Steps between the game and the graphics card, for what is shown in the place of a picture of a 3D model, in a mirror, and for lamps that shine on
// things.

struct IDirect3DBaseTexture9;
struct IDirect3DDevice9;
struct IDirect3DPixelShader9;

namespace blur {
struct Texture;
}

namespace addon {

/// A picture that is drawn in the place of another one. For what glows by itself, also how bright: 1 is as bright as the picture.
struct Instead {
    IDirect3DBaseTexture9* picture = nullptr;
    float brightness = 1;
};

/// A part of the plugin that wants to know of all that. Null: it has nothing to do with this.
struct DeviceWatcher {
    /// A 3D model has been read, and this is one of its pictures. On a thread of its own.
    void (*onRead)(const blur::Texture& texture) = nullptr;
    /// The game draws with this picture now. That happens thousands of times per picture. False: it is none of ours.
    bool (*find)(IDirect3DBaseTexture9* picture, Instead& instead) = nullptr;
    /// The player has changed to another program or to another size of the picture. That only works when nobody holds on to anything that is only
    /// in the memory of the graphics card.
    void (*letGo)() = nullptr;
    /// The game draws with this shader now. Returns the one to take: this one, or another in its place.
    IDirect3DPixelShader9* (*shade)(IDirect3DDevice9& graphics, IDirect3DPixelShader9* shader) = nullptr;
};

/// The game's graphics card, or null until the game has started.
IDirect3DDevice9* gameDevice();

/// From now on this one is asked, too. False when the plugin can't step in.
bool watchDevice(const DeviceWatcher& watcher);

/// Once per picture, by whoever has something to show. False: there is no way in, and it won't get better.
bool stepIntoDevice(IDirect3DDevice9& graphics);

} // namespace addon
