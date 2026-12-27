// Reads .wav files like the one an add-on brings for the showroom. Nothing is played.

#include "Rev.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace {

int g_failed = 0;

void check(bool good, const char* what)
{
    std::printf("%s  %s\n", good ? "ok    " : "WRONG ", what);
    if (!good)
        ++g_failed;
}

template <class Number>
void add(std::string& file, Number number)
{
    file.append(reinterpret_cast<const char*>(&number), sizeof(number));
}

std::string part(const char* name, const std::string& content)
{
    std::string result = name;
    add(result, static_cast<std::uint32_t>(content.size()));
    return result + content + std::string(content.size() % 2, '\0');
}

struct Kind {
    std::uint16_t format = WAVE_FORMAT_PCM, channels = 2;
    std::uint32_t rate = 48000;
    std::uint16_t bits = 16;
};

/// A file with so many bytes of sound, and a part in front of them that says who made it.
std::string wav(const Kind& kind, std::size_t bytes)
{
    std::string format;
    const auto size = static_cast<std::uint16_t>(kind.channels * kind.bits / 8);
    add(format, kind.format);
    add(format, kind.channels);
    add(format, kind.rate);
    add(format, kind.rate * size);
    add(format, size);
    add(format, kind.bits);
    const std::string content = "WAVE" + part("fmt ", format) + part("LIST", "me!") + part("data", std::string(bytes, 'x'));
    return part("RIFF", content);
}

} // namespace

int main()
{
    const std::string good = wav({}, 4002);
    const std::optional<addon::Wave> wave = addon::waveFrom(good);
    check(wave && wave->format.nChannels == 2 && wave->format.nSamplesPerSec == 48000 && wave->format.nBlockAlign == 4, "it knows what kind of sound it is");
    check(wave && wave->samples.size() == 4000 && wave->samples.front() == 'x', "and where that begins, without half a sample at its end");
    const std::string small = wav({.channels = 1, .rate = 22050, .bits = 8}, 501);
    check(addon::waveFrom(small).has_value(), "a small one will do");
    check(!addon::waveFrom(wav({.format = 2, .bits = 4}, 4000)), "one that is packed doesn't");
    check(!addon::waveFrom(wav({.bits = 24}, 6000)), "nor one with 24 bits");
    check(!addon::waveFrom(wav({}, 0)) && !addon::waveFrom(std::string("RIFF")) && !addon::waveFrom(std::string(500, 'x')), "nor something that is no sound");
    const std::string head = good.substr(0, 40), half = good.substr(0, 2000);
    check(!addon::waveFrom(head), "nor one that was cut off before its sound");
    const std::optional<addon::Wave> rest = addon::waveFrom(half);
    check(rest && rest->samples.size() < 2000, "from half a file it takes what is there");

    std::printf(g_failed == 0 ? "\nEverything works.\n" : "\n%d things are wrong.\n", g_failed);
    return g_failed == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
