#include "Rev.hpp"

#include "Log.hpp"

#include <dsound.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <utility>

namespace addon {
namespace {

constexpr float kFades = 0.08f; ///< seconds, about, until nothing is left of it

/// What Direct Sound calls a volume: hundredths of a decibel, 0 is full.
LONG volumeOf(float volume)
{
    return volume < 0.001f ? DSBVOLUME_MIN : std::clamp(static_cast<LONG>(2000 * std::log10(volume)), DSBVOLUME_MIN + 0L, 0L);
}

/// The window of the game: Windows only lets a program be heard that has one.
HWND ownWindow()
{
    HWND found = nullptr;
    const auto look = [](HWND window, LPARAM result) -> BOOL {
        DWORD process = 0;
        GetWindowThreadProcessId(window, &process);
        if (process != GetCurrentProcessId() || !IsWindowVisible(window) || GetWindow(window, GW_OWNER) != nullptr)
            return TRUE;
        *reinterpret_cast<HWND*>(result) = window;
        return FALSE;
    };
    EnumWindows(look, reinterpret_cast<LPARAM>(&found));
    return found;
}

} // namespace

std::optional<Wave> waveFrom(std::span<const char> file)
{
    const auto number = [&](std::size_t at) {
        std::uint32_t value = 0;
        std::memcpy(&value, file.data() + at, sizeof(value));
        return value;
    };
    const auto says = [&](std::size_t at, const char* word) { return std::memcmp(file.data() + at, word, 4) == 0; };
    if (file.size() < 12 || !says(0, "RIFF") || !says(8, "WAVE"))
        return std::nullopt;

    Wave wave;
    for (std::size_t at = 12; at + 8 <= file.size();) {
        const std::span<const char> content = file.subspan(at + 8, std::min<std::size_t>(number(at + 4), file.size() - at - 8));
        if (says(at, "fmt ") && content.size() >= 16)
            std::memcpy(&wave.format, content.data(), 16);
        if (says(at, "data"))
            wave.samples = content;
        at += 8 + content.size() + content.size() % 2;
    }
    WAVEFORMATEX& format = wave.format;
    const bool isPlain = format.wFormatTag == WAVE_FORMAT_PCM && (format.wBitsPerSample == 8 || format.wBitsPerSample == 16)
                      && (format.nChannels == 1 || format.nChannels == 2) && format.nSamplesPerSec >= DSBFREQUENCY_MIN
                      && format.nSamplesPerSec <= DSBFREQUENCY_MAX && format.nBlockAlign == format.nChannels * format.wBitsPerSample / 8;
    if (!isPlain)
        return std::nullopt;
    format.cbSize = 0;
    format.nAvgBytesPerSec = format.nSamplesPerSec * format.nBlockAlign;
    wave.samples = wave.samples.first(wave.samples.size() - wave.samples.size() % format.nBlockAlign);
    return wave.samples.size() >= DSBSIZE_MIN && wave.samples.size() <= DSBSIZE_MAX ? std::optional(wave) : std::nullopt;
}

bool Rev::begin()
{
    if (m_sound != nullptr || m_failed)
        return m_sound != nullptr;
    const HWND window = ownWindow();
    if (window == nullptr)
        return false;
    if (FAILED(DirectSoundCreate8(nullptr, &m_sound, nullptr)) || FAILED(m_sound->SetCooperativeLevel(window, DSSCL_PRIORITY))) {
        m_failed = true;
        if (m_sound != nullptr)
            m_sound->Release();
        m_sound = nullptr;
        warning("Cars with a sound of their own are silent in the showroom: Windows has no device for it.");
    }
    return m_sound != nullptr;
}

void Rev::end()
{
    if (IDirectSoundBuffer* const buffer = std::exchange(m_buffer, nullptr))
        buffer->Release();
    m_fades = false;
}

bool Rev::play(std::span<const char> file, float volume)
{
    end();
    const std::optional<Wave> wave = waveFrom(file);
    if (!wave || !begin())
        return false;
    WAVEFORMATEX format = wave->format;
    DSBUFFERDESC about{};
    about.dwSize = sizeof(about);
    about.dwFlags = DSBCAPS_CTRLVOLUME | DSBCAPS_STATIC | DSBCAPS_GLOBALFOCUS; // the game doesn't fall silent behind other windows either
    about.dwBufferBytes = static_cast<DWORD>(wave->samples.size());
    about.lpwfxFormat = &format;
    void *first = nullptr, *second = nullptr;
    DWORD firstSize = 0, secondSize = 0;
    if (FAILED(m_sound->CreateSoundBuffer(&about, &m_buffer, nullptr)) || FAILED(m_buffer->Lock(0, 0, &first, &firstSize, &second, &secondSize, DSBLOCK_ENTIREBUFFER))) {
        end();
        return false;
    }
    std::memcpy(first, wave->samples.data(), firstSize);
    m_buffer->Unlock(first, firstSize, second, secondSize);
    m_volume = volume;
    m_last = Clock::now();
    m_buffer->SetVolume(volumeOf(volume));
    m_buffer->Play(0, 0, 0);
    return true;
}

void Rev::update()
{
    if (m_buffer == nullptr)
        return;
    const Clock::time_point now = Clock::now();
    const float seconds = std::chrono::duration<float>(now - std::exchange(m_last, now)).count();
    DWORD status = 0;
    const bool isOver = FAILED(m_buffer->GetStatus(&status)) || (status & DSBSTATUS_PLAYING) == 0;
    if (m_fades) {
        m_volume *= std::exp(-seconds * 4 / kFades);
        m_buffer->SetVolume(volumeOf(m_volume));
    }
    if (isOver || (m_fades && m_volume < 0.01f))
        end();
}

} // namespace addon
