#pragma once
// Plays one .wav file, such as the engine of an add-on car in the showroom. Everything here happens on the thread that runs the menus.

#include <windows.h>

#include <mmreg.h>

#include <chrono>
#include <optional>
#include <span>
#include <vector>

struct IDirectSound8;
struct IDirectSoundBuffer;

namespace addon {

struct Wave {
    WAVEFORMATEX format{};
    std::span<const char> samples; ///< a part of the file
};

/// Nothing when it isn't a .wav file, or one that is packed in some way.
std::optional<Wave> waveFrom(std::span<const char> file);

/// The window of the game: Windows only lets a program be heard that has one.
HWND ownWindow();

class Rev {
public:
    Rev() = default;
    Rev(const Rev&) = delete;
    Rev& operator=(const Rev&) = delete;

    /// From its beginning, instead of what is heard now. `volume`: 0 to 1. False: Windows can't play it.
    bool play(std::span<const char> file, float volume);
    /// It goes away within a moment.
    void fade() { m_fades = true; }
    /// Once per picture.
    void update();

private:
    using Clock = std::chrono::steady_clock;

    bool begin();
    void end();

    IDirectSound8* m_sound = nullptr;
    IDirectSoundBuffer* m_buffer = nullptr;
    float m_volume = 0;
    bool m_fades = false, m_failed = false;
    Clock::time_point m_last{};
};

} // namespace addon
