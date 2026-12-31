#include "CarLightSetup.hpp"

#include "Sections.hpp"
#include "Text.hpp"

#include <exception>
#include <format>
#include <stdexcept>
#include <utility>

namespace addon {
namespace {

/// "BrakeLight Left, RearLight Left"
std::vector<PartNumbers> partsIn(std::string_view text)
{
    std::vector<PartNumbers> parts;
    while (!text.empty()) {
        const std::string_view name = trimmed(takeUntil(text, ','));
        const std::optional<PartNumbers> part = numbersOfPart(name);
        if (!part)
            throw std::runtime_error(std::format("no part of a car is called \"{}\"", name));
        parts.push_back(*part);
    }
    return parts;
}

std::string soundIn(std::string_view text) { return compareNoCase(text, "none") == 0 ? std::string() : std::string(text); }

void setIndicators(CarLightSetup& setup, std::string_view key, std::string_view value)
{
    constexpr std::pair<std::string_view, SignalPlace> kPlaceNames[] = {{"Front Left", kFrontLeft}, {"Front Right", kFrontRight}, {"Rear Left", kRearLeft},
                                                                        {"Rear Right", kRearRight}, {"Left", kSideLeft},          {"Right", kSideRight}};
    const auto is = [key](std::string_view name) { return compareNoCase(key, name) == 0; };
    for (const auto& [name, place] : kPlaceNames)
        if (is(name)) {
            setup.instead[place] = partsIn(value);
            return;
        }
    if (is("PerMinute"))
        setup.perMinute = numberIn(value, 10, 600);
    else if (is("Step"))
        setup.step = numberIn(value, 0, 2);
    else if (is("Tick"))
        setup.tick.file = soundIn(value);
    else if (is("Tock"))
        setup.tock.file = soundIn(value);
    else if (is("Volume"))
        setup.tick.volume = setup.tock.volume = numberIn(value, 0, 1);
    else if (is("Dim"))
        setup.dim = numberIn(value, 0, 2);
    else if (is("Colour"))
        setup.haloColour = colourIn(value);
    else if (is("Halo"))
        setup.haloFront = setup.haloRear = setup.haloSide = numberIn(value, 0, 5);
    else if (is("Halo Front"))
        setup.haloFront = numberIn(value, 0, 5);
    else if (is("Halo Rear"))
        setup.haloRear = numberIn(value, 0, 5);
    else if (is("Halo Side"))
        setup.haloSide = numberIn(value, 0, 5);
    else
        throw std::runtime_error("it should be Front Left, Front Right, Rear Left, Rear Right, Left, Right, PerMinute, Step, Dim, Colour, Halo, Halo Front, Halo Rear, Halo Side, Tick, Tock or Volume");
}

void setUnderglow(CarLightSetup& setup, std::string_view key, std::string_view value)
{
    const auto is = [key](std::string_view name) { return compareNoCase(key, name) == 0; };
    if (is("Colour") && compareNoCase(value, "Paint") == 0)
        setup.underglow.reset();
    else if (is("Colour"))
        setup.underglow = colourIn(value);
    else if (is("Strength"))
        setup.underglowStrength = numberIn(value, 0, 10);
    else if (is("Reach"))
        setup.underglowReach = numberIn(value, 0.1f, 10);
    else if (is("Length"))
        setup.underglowLength = numberIn(value, 0, 5);
    else if (is("On"))
        setup.isUnderglowOn = numberIn(value, 0, 1) != 0;
    else
        throw std::runtime_error("it should be Colour, Strength, Reach, Length or On");
}

void setHeadlights(CarLightSetup& setup, std::string_view key, std::string_view value)
{
    if (compareNoCase(key, "High Beam") != 0)
        throw std::runtime_error("it should be High Beam");
    setup.highBeams = partsIn(value);
}

void setLever(CarLightSetup& setup, std::string_view key, std::string_view value)
{
    const auto is = [key](std::string_view name) { return compareNoCase(key, name) == 0; };
    if (is("Sound"))
        setup.lever.file = soundIn(value);
    else if (is("Volume"))
        setup.lever.volume = numberIn(value, 0, 1);
    else
        throw std::runtime_error("it should be Sound or Volume");
}

void setHorn(CarLightSetup& setup, std::string_view key, std::string_view value)
{
    const auto is = [key](std::string_view name) { return compareNoCase(key, name) == 0; };
    if (is("Sound"))
        setup.horn.file = soundIn(value);
    else if (is("Police"))
        setup.policeHorn.file = soundIn(value);
    else if (is("Volume"))
        setup.horn.volume = setup.policeHorn.volume = numberIn(value, 0, 1);
    else
        throw std::runtime_error("it should be Sound, Police or Volume");
}

void setSiren(CarLightSetup& setup, std::string_view key, std::string_view value)
{
    const auto is = [key](std::string_view name) { return compareNoCase(key, name) == 0; };
    if (is("Sound"))
        setup.siren.file = soundIn(value);
    else if (is("Volume"))
        setup.siren.volume = numberIn(value, 0, 1);
    else
        throw std::runtime_error("it should be Sound or Volume. Lamps with a pattern need a section with a name, [Siren Left]");
}

std::vector<bool> patternIn(std::string_view text)
{
    std::vector<bool> pattern;
    for (const char letter : text) {
        if (letter == ' ')
            continue;
        if (letter != '0' && letter != '1')
            throw std::runtime_error("a pattern is made of 1 and 0: 11001100");
        pattern.push_back(letter == '1');
    }
    if (pattern.empty() || pattern.size() > 256)
        throw std::runtime_error("a pattern has 1 to 256 steps");
    return pattern;
}

void set(Sequence& sequence, std::string_view key, std::string_view value)
{
    const auto is = [key](std::string_view name) { return compareNoCase(key, name) == 0; };
    if (is("Lamps"))
        sequence.lamps = partsIn(value);
    else if (is("Pattern"))
        sequence.pattern = patternIn(value);
    else if (is("PerSecond"))
        sequence.perSecond = numberIn(value, 0.1f, 60);
    else if (is("Brightness"))
        sequence.brightness = numberIn(value, 0, 10);
    else if (is("Colour"))
        sequence.colour = colourIn(value);
    else if (is("Halo"))
        sequence.halo = numberIn(value, 0, 10);
    else if (is("While"))
        sequence.when = value;
    else
        throw std::runtime_error("it should be Lamps, Pattern, PerSecond, Brightness, Colour, Halo or While");
}

void set(Rotation& rotation, std::string_view key, std::string_view value)
{
    constexpr float kFastest = 36000; // degrees per second
    const auto is = [key](std::string_view name) { return compareNoCase(key, name) == 0; };
    if (is("Part")) {
        const std::vector<PartNumbers> parts = partsIn(value);
        if (parts.size() != 1)
            throw std::runtime_error("it should be one part");
        rotation.part = parts[0];
    } else if (is("Speed")) {
        const bool isNumber = !value.empty() && value.find_first_not_of("+-.0123456789") == std::string_view::npos;
        rotation.speedOf = isNumber ? std::string() : std::string(value);
        rotation.speed = isNumber ? numberIn(value, -kFastest, kFastest) : 0;
    } else if (is("Axis")) {
        const auto [x, y, z] = numbersIn<3>(value, -1000, 1000);
        rotation.axis = normalized({x, y, z}, {0, 1, 0});
    } else if (is("Point")) {
        const auto [x, y, z] = numbersIn<3>(value, -20, 20);
        rotation.point = Vec3{x, y, z};
    } else if (is("While")) {
        rotation.when = value;
    } else {
        throw std::runtime_error("it should be Part, Speed, Axis, Point or While");
    }
}

} // namespace

CarLightSetup carLightsIn(std::string_view ini, const std::function<void(const std::string&)>& complain)
{
    CarLightSetup setup;
    const auto read = [&](std::string_view kind, void (*set)(CarLightSetup&, std::string_view, std::string_view)) {
        for (const Section& section : sectionsOf(ini, kind))
            for (const auto& [key, value] : section.name.empty() ? section.lines : decltype(section.lines){}) {
                try {
                    set(setup, key, value);
                } catch (const std::exception& error) {
                    complain(std::format("[{}] {}={}: {}", kind, key, value, error.what()));
                }
            }
    };
    read("Indicators", &setIndicators);
    read("Underglow", &setUnderglow);
    setup.hasUnderglow = !sectionsOf(ini, "Underglow").empty();
    read("Headlights", &setHeadlights);
    read("Switch", &setLever);
    read("Horn", &setHorn);
    read("Siren", &setSiren);
    const auto readNamed = [&](std::string_view kind, auto made, auto& all) {
        for (const Section& section : sectionsOf(ini, kind)) {
            if (section.name.empty())
                continue;
            auto one = made;
            one.name = section.name;
            for (const auto& [key, value] : section.lines) {
                try {
                    set(one, key, value);
                } catch (const std::exception& error) {
                    complain(std::format("[{} {}] {}={}: {}", kind, section.name, key, value, error.what()));
                }
            }
            if (all.size() < 32)
                all.push_back(std::move(one));
            else
                complain(std::format("[{} {}] is left out: there are more than 32", kind, section.name));
        }
    };
    readNamed("Siren", Sequence{}, setup.sequences);
    readNamed("Rotate", Rotation{}, setup.rotations);
    std::erase_if(setup.sequences, [&](const Sequence& one) {
        if (one.lamps.empty())
            complain(std::format("[Siren {}] has no Lamps=", one.name));
        return one.lamps.empty();
    });
    std::erase_if(setup.rotations, [&](const Rotation& one) {
        if (one.part == PartNumbers{})
            complain(std::format("[Rotate {}] has no Part=", one.name));
        return one.part == PartNumbers{};
    });
    return setup;
}

} // namespace addon
