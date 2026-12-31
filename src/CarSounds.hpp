#pragma once
// Plays horns and sirens, from the side where the car is. They are what is in ordinary .wav files.

#include "Math.hpp"
#include "Rev.hpp"

#include <windows.h>

#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

struct IDirectSound8;
struct IDirectSoundBuffer;

namespace addon {

/// How a sound arrives at the camera.
struct Heard {
    float volume = 1; ///< 0 to 1
    float side = 0;   ///< -1 (left) to 1 (right)
    float pitch = 1;  ///< 2 is an octave higher
};

/// `volume` is that of a sound which is near.
Heard heardFrom(const Frame& camera, const Vec3& place, float volume);

class CarSounds {
public:
    CarSounds() = default;
    CarSounds(const CarSounds&) = delete;
    CarSounds& operator=(const CarSounds&) = delete;

    bool has(const std::string& name) const { return m_buffers.contains(name); }
    /// `file` is what is in the .wav file. When it is empty or can't be played, this name stays silent.
    void add(const std::string& name, std::span<const char> file);
    /// All whose names begin like this.
    void forget(std::string_view beginning);

    /// Goes on for as long as it is asked for in every picture; `owner` tells apart what sounds at the same time.
    void keepPlaying(const void* owner, const std::string& name, Heard heard);

    /// Plays it to its end, once.
    void playOnce(const std::string& name, Heard heard);

    /// Once per picture, after everything has been asked for.
    void update();

private:
    struct Loop {
        std::string name;
        IDirectSoundBuffer* buffer = nullptr;
        bool isWanted = false;
        float volume = 0;
    };

    bool begin();
    IDirectSoundBuffer* bufferFor(const Wave& wave);
    IDirectSoundBuffer* copyOf(const std::string& name);

    IDirectSound8* m_sound = nullptr;
    bool m_failed = false;
    std::map<std::string, IDirectSoundBuffer*> m_buffers; ///< each time one is heard, Direct Sound plays a copy of it
    std::map<const void*, Loop> m_loops;
    std::vector<IDirectSoundBuffer*> m_clicks; ///< those of playOnce()
};

} // namespace addon
