#include "CarSounds.hpp"

#include "Log.hpp"

#include <dsound.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <utility>

namespace addon {
namespace {

constexpr float kSilent = 0.001f;

/// What Direct Sound calls a volume: hundredths of a decibel, 0 is full.
LONG volumeOf(float volume)
{
    return volume <= kSilent ? DSBVOLUME_MIN : std::clamp(static_cast<LONG>(2000 * std::log10(volume)), DSBVOLUME_MIN + 0L, 0L);
}

/// How much quieter the other side is, in the same unit.
LONG sideOf(float side)
{
    const float quieter = -2000 * std::log10(1 - 0.85f * std::min(std::abs(side), 1.0f));
    return static_cast<LONG>(side < 0 ? -quieter : quieter);
}

void set(IDirectSoundBuffer* buffer, Heard heard)
{
    buffer->SetVolume(volumeOf(heard.volume));
    buffer->SetPan(sideOf(heard.side));
    WAVEFORMATEX format{};
    if (SUCCEEDED(buffer->GetFormat(&format, sizeof(format), nullptr)))
        buffer->SetFrequency(static_cast<DWORD>(std::clamp(static_cast<float>(format.nSamplesPerSec) * heard.pitch, float{DSBFREQUENCY_MIN}, float{DSBFREQUENCY_MAX})));
}

void release(IDirectSoundBuffer*& buffer)
{
    if (buffer != nullptr)
        buffer->Release();
    buffer = nullptr;
}

} // namespace

Heard heardFrom(const Frame& camera, const Vec3& place, float volume)
{
    constexpr float kNear = 8; // metres. Twice as far away it is half as loud
    const Vec3 way = place - camera.place;
    return {volume * std::min(kNear / std::max(length(way), kNear), 1.0f), dot(normalized(way, camera.forward), camera.right)};
}

bool CarSounds::begin()
{
    if (m_sound != nullptr || m_failed)
        return m_sound != nullptr;
    if (FAILED(DirectSoundCreate8(nullptr, &m_sound, nullptr)) || FAILED(m_sound->SetCooperativeLevel(ownWindow(), DSSCL_PRIORITY))) {
        m_failed = true;
        if (m_sound != nullptr)
            m_sound->Release();
        m_sound = nullptr;
        warning("There is no sound: Windows has no device for it.");
    }
    return m_sound != nullptr;
}

/// Null when Windows can't play it.
IDirectSoundBuffer* CarSounds::bufferFor(const Wave& wave)
{
    WAVEFORMATEX format = wave.format;
    DSBUFFERDESC about{};
    about.dwSize = sizeof(about);
    about.dwFlags = DSBCAPS_CTRLVOLUME | DSBCAPS_CTRLPAN | DSBCAPS_CTRLFREQUENCY | DSBCAPS_STATIC;
    about.dwBufferBytes = static_cast<DWORD>(wave.samples.size());
    about.lpwfxFormat = &format;
    IDirectSoundBuffer* buffer = nullptr;
    void *first = nullptr, *second = nullptr;
    DWORD firstSize = 0, secondSize = 0;
    if (FAILED(m_sound->CreateSoundBuffer(&about, &buffer, nullptr))
        || FAILED(buffer->Lock(0, 0, &first, &firstSize, &second, &secondSize, DSBLOCK_ENTIREBUFFER))) {
        release(buffer);
        return nullptr;
    }
    std::memcpy(first, wave.samples.data(), firstSize);
    buffer->Unlock(first, firstSize, second, secondSize);
    return buffer;
}

void CarSounds::add(const std::string& name, std::span<const char> file)
{
    const std::optional<Wave> wave = waveFrom(file);
    if (!wave && !file.empty())
        warning("the sound {} is no .wav file with 8 or 16 bits", name);
    m_buffers.emplace(name, wave && begin() ? bufferFor(*wave) : nullptr);
}

void CarSounds::forget(std::string_view beginning)
{
    std::erase_if(m_buffers, [beginning](auto& entry) {
        const bool isMeant = entry.first.starts_with(beginning);
        if (isMeant)
            release(entry.second);
        return isMeant;
    });
}

IDirectSoundBuffer* CarSounds::copyOf(const std::string& name)
{
    const auto found = m_buffers.find(name);
    IDirectSoundBuffer* copy = nullptr;
    if (found != m_buffers.end() && found->second != nullptr)
        m_sound->DuplicateSoundBuffer(found->second, &copy);
    return copy;
}

void CarSounds::keepPlaying(const void* owner, const std::string& name, Heard heard)
{
    Loop& loop = m_loops[owner];
    if (loop.name != name) {
        release(loop.buffer);
        loop.name = name;
    }
    const bool isNew = loop.buffer == nullptr;
    if (isNew && heard.volume > kSilent)
        loop.buffer = copyOf(name);
    if (loop.buffer == nullptr)
        return;
    loop.isWanted = true;
    loop.volume = heard.volume;
    set(loop.buffer, heard);
    if (isNew)
        loop.buffer->Play(0, 0, DSBPLAY_LOOPING);
}

void CarSounds::playOnce(const std::string& name, Heard heard)
{
    constexpr std::size_t kMost = 8;
    IDirectSoundBuffer* const click = heard.volume > kSilent && m_clicks.size() < kMost ? copyOf(name) : nullptr;
    if (click == nullptr)
        return;
    set(click, heard);
    click->Play(0, 0, 0);
    m_clicks.push_back(click);
}

void CarSounds::update()
{
    std::erase_if(m_clicks, [](IDirectSoundBuffer*& click) {
        DWORD state = 0;
        const bool isOver = FAILED(click->GetStatus(&state)) || (state & DSBSTATUS_PLAYING) == 0;
        if (isOver)
            release(click);
        return isOver;
    });
    std::erase_if(m_loops, [](auto& entry) {
        Loop& loop = entry.second;
        if (std::exchange(loop.isWanted, false))
            return false;
        loop.volume *= 0.6f; // a motor stops within a few pictures, without a crackle
        if (loop.buffer != nullptr && loop.volume > 0.02f) {
            loop.buffer->SetVolume(volumeOf(loop.volume));
            return false;
        }
        release(loop.buffer);
        return true;
    });
}

} // namespace addon
