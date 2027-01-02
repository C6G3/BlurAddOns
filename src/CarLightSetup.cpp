#include "CarLightSetup.hpp"

#include <format>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace addon {
namespace {

using settings::Group;
using settings::Node;

constexpr std::size_t kMostNamed = 32; ///< patterns, and parts that go round: other PCs are told with a bit for each which of them are on

std::vector<PartNumbers> partsIn(const Node& node)
{
    std::vector<PartNumbers> parts;
    for (const std::string& name : settings::textsIn(node)) {
        const std::optional<PartNumbers> part = numbersOfPart(name);
        if (!part)
            throw std::runtime_error(std::format("no part of a car is called \"{}\"", name));
        parts.push_back(*part);
    }
    return parts;
}

/// "none", or false, is silence.
std::string soundIn(const Node& node)
{
    if (node.kind == Node::Kind::Bool && !node.is)
        return "";
    const std::string file = settings::textIn(node);
    return settings::lettersOf(file) == "none" ? "" : file;
}

void readColour(Group& from, std::optional<Colour>& colour, std::string_view wordForNone)
{
    from.with("colour", [&](const Node& node) {
        const std::string text = settings::textIn(node);
        colour = settings::lettersOf(text) == wordForNone ? std::nullopt : std::optional(colourIn(text));
    });
}

/// Something that is false, true, or a group with more about it: then it is on. Nothing: there is no such group.
std::optional<Group> readSwitch(Group& from, std::string_view name, bool& isOn)
{
    const Node* const node = from.find(name);
    if (node == nullptr)
        return std::nullopt;
    if (!node->isTable()) {
        from.read(name, isOn);
        return std::nullopt;
    }
    isOn = true;
    return from.group(name);
}

/// "glow", or one of those in the "... flares.bin" of the car, as it is called there: "headLight".
std::optional<GameFlare> flareCalled(const std::string& name)
{
    constexpr std::pair<std::string_view, GameFlare> kNames[] = {
        {"headlight", GameFlare::HeadLight}, {"showroomheadlight", GameFlare::HeadLightInShowroom}, {"rearlight", GameFlare::RearLight}, {"foglight", GameFlare::FogLight},
        {"brakelight", GameFlare::BrakeLight}, {"centrebrakelight", GameFlare::CentreBrakeLight}, {"reverselight", GameFlare::ReverseLight}};
    const std::string letters = settings::lettersOf(name);
    if (letters == "glow")
        return std::nullopt;
    for (const auto& [known, flare] : kNames)
        if (letters == known)
            return flare;
    throw std::runtime_error(std::format("there is no flare \"{}\". It can be glow, headLight, rearLight, fogLight, brakeLight, centreBrakeLight or reverseLight", name));
}

void readFlare(Group& from, FlareSetup& flare)
{
    std::optional<Group> group = readSwitch(from, "flare", flare.isOn);
    flare.isWritten = flare.isWritten || from.find("flare") != nullptr;
    if (!group)
        return;
    group->with("picture", [&](const Node& node) {
        flare.picture = flareCalled(settings::textIn(node));
        flare.followsLamp = !flare.picture;
        flare.colour.reset();
    });
    if (group->find("size") != nullptr && flare.picture)
        group->complain("\"size\" is only for the picture \"glow\". The dimensions of this flare are in the file flares.bin of the car");
    group->read("size", flare.size, 0, 10);
    group->read("intensity", flare.intensity, 0, 20);
    group->with("colour", [&](const Node& node) {
        const std::string text = settings::textIn(node);
        flare.followsLamp = settings::lettersOf(text) == "auto";
        flare.colour = flare.followsLamp ? std::nullopt : std::optional(colourIn(text));
    });
    group->finish();
    flare.isOn = flare.picture || flare.size > 0;
}

/// What is there changes what `shine` has: so a corner takes over what all indicators have.
void readShine(Group& from, Shine& shine)
{
    readFlare(from, shine.flare);
    if (std::optional<Group> cookie = readSwitch(from, "cookie", shine.cookie.isOn)) {
        cookie->read("size", shine.cookie.size, 0.05f, 20);
        cookie->read("intensity", shine.cookie.intensity, 0, 20);
        cookie->read("reach", shine.cookie.reach, 0.2f, 200);
        readColour(*cookie, shine.cookie.colour, "auto");
        cookie->read("picture", shine.cookie.picture);
        cookie->finish();
    }
}

void readSound(Group& from, SoundSetup& sound)
{
    from.with("sound", [&](const Node& node) { sound.file = soundIn(node); });
    from.read("volume", sound.volume, 0, 1);
}

void readLampGroups(Group& lights, CarLightSetup& setup)
{
    constexpr std::string_view kNames[kLampGroups] = {"headlights", "low_beam", "high_beam", "fog_lights", "running_lights", "tail_lights", "brake_lights", "reversing_lights"};
    for (std::size_t i = 0; i < kLampGroups; ++i) {
        Group group = lights.group(kNames[i]);
        readShine(group, setup.lamps[i]);
        group.finish();
    }
}

void readIndicators(Group group, IndicatorSetup& setup)
{
    struct Place {
        std::string_view name;
        SignalPlace left, right;
    };
    constexpr Place kPlaces[IndicatorSetup::kCorners] = {{"front", kFrontLeft, kFrontRight}, {"rear", kRearLeft, kRearRight}, {"mirrors", kSideLeft, kSideRight}};

    group.read("per_minute", setup.perMinute, 10, 600);
    group.read("step", setup.step, 0, 2);
    group.read("dim", setup.dim, 0, 2);
    Group sounds = group.group("sounds");
    sounds.with("on", [&](const Node& node) { setup.on.file = soundIn(node); });
    sounds.with("off", [&](const Node& node) { setup.off.file = soundIn(node); });
    sounds.read("volume", setup.on.volume, 0, 1);
    setup.off.volume = setup.on.volume;
    sounds.finish();
    for (Shine& shine : setup.shines)
        readShine(group, shine);
    for (std::size_t i = 0; i < IndicatorSetup::kCorners; ++i) {
        Group corner = group.group(kPlaces[i].name);
        corner.with("left", [&](const Node& node) { setup.instead[kPlaces[i].left] = partsIn(node); });
        corner.with("right", [&](const Node& node) { setup.instead[kPlaces[i].right] = partsIn(node); });
        readShine(corner, setup.shines[i]);
        corner.finish();
    }
    group.finish();
}

void readUnderglow(Group& lights, UnderglowSetup& setup)
{
    bool isThere = setup.isThere.value_or(false);
    std::optional<Group> group = readSwitch(lights, "underglow", isThere);
    if (lights.find("underglow") != nullptr)
        setup.isThere = isThere;
    if (!group)
        return;
    group->read("on", setup.isOn);
    readColour(*group, setup.colour, "paint");
    group->read("intensity", setup.intensity, 0, 20);
    group->read("reach", setup.reach, 0.1f, 10);
    group->read("length", setup.length, 0, 5);
    group->read("picture", setup.picture);
    group->finish();
}

/// "11001100", also with blanks in it.
std::vector<bool> patternIn(const Node& node)
{
    if (node.kind != Node::Kind::Text) // (as a number it would lose every 0 in front)
        throw std::runtime_error("a pattern stands in quotation marks: \"11001100\"");
    std::vector<bool> pattern;
    for (const char letter : node.text) {
        if (letter == ' ')
            continue;
        if (letter != '0' && letter != '1')
            throw std::runtime_error("a pattern is made of 1 and 0: \"11001100\"");
        pattern.push_back(letter == '1');
    }
    if (pattern.empty() || pattern.size() > 256)
        throw std::runtime_error("a pattern has 1 to 256 steps");
    return pattern;
}

Sequence sequenceIn(Group& group, std::string name, const Shine& usual)
{
    Sequence sequence{.name = std::move(name), .shine = usual};
    group.with("lamps", [&](const Node& node) { sequence.lamps = partsIn(node); });
    group.with("pattern", [&](const Node& node) { sequence.pattern = patternIn(node); });
    group.read("per_second", sequence.perSecond, 0.1f, 60);
    group.read("brightness", sequence.brightness, 0, 10);
    group.read("while", sequence.when);
    readShine(group, sequence.shine);
    return sequence;
}

Rotation rotationIn(Group& group, std::string name)
{
    constexpr float kFastest = 36000; // degrees per second
    Rotation rotation{.name = std::move(name)};
    group.with("part", [&](const Node& node) {
        const std::vector<PartNumbers> parts = partsIn(node);
        if (parts.size() != 1)
            throw std::runtime_error("it should be one part");
        rotation.part = parts[0];
    });
    group.with("speed", [&](const Node& node) { // a number, or the name of a value
        const bool isName = node.kind == Node::Kind::Text && !settings::numberFrom(node.text);
        rotation.speedOf = isName ? node.text : std::string();
        rotation.speed = isName ? 0 : static_cast<float>(settings::numberIn(node, -kFastest, kFastest));
    });
    group.readNumbers<3>("axis", rotation.axis, -1000, 1000, [](const std::array<float, 3>& way) { return normalized({way[0], way[1], way[2]}, {0, 1, 0}); });
    group.readNumbers<3>("point", rotation.point, -20, 20, [](const std::array<float, 3>& place) { return Vec3{place[0], place[1], place[2]}; });
    group.read("while", rotation.when);
    return rotation;
}

/// Everything in a group whose names are free. `read` makes one of it, and `isUseful` says whether that does anything.
template <class One, class Read, class IsUseful>
void readNamed(Group from, std::vector<One>& all, std::string_view whatIsMissing, Read read, IsUseful isUseful)
{
    for (auto& [name, group] : from.groups()) {
        One one = read(group, name);
        group.finish();
        if (!isUseful(one))
            group.complain(whatIsMissing);
        else if (all.size() == kMostNamed)
            group.complain(std::format("it is left out: there are more than {}", kMostNamed));
        else
            all.push_back(std::move(one));
    }
}

void readSiren(Group group, CarLightSetup& setup)
{
    std::optional<float> volume;
    group.with("sounds", [&](const Node& node) {
        std::vector<SoundSetup> sirens;
        const bool isSilent = node.kind != Node::Kind::List && soundIn(node).empty();
        for (std::string& file : isSilent ? std::vector<std::string>() : settings::textsIn(node))
            sirens.push_back({std::move(file)});
        if (sirens.size() > CarLightSetup::kMostSirens)
            throw std::runtime_error(std::format("a siren has up to {} sounds", CarLightSetup::kMostSirens));
        setup.sirens = std::move(sirens);
    });
    group.with("volume", [&](const Node& node) { volume = static_cast<float>(settings::numberIn(node, 0, 1)); });
    for (SoundSetup& siren : setup.sirens) // those of the game are quieter than the others
        siren.volume = volume.value_or(isGameSiren(siren.file) ? 1 : 0.5f);
    Shine usual = Sequence{}.shine;
    readShine(group, usual);
    readNamed(group.group("patterns"), setup.sequences, "it has no \"lamps\"", [&](Group& one, const std::string& name) { return sequenceIn(one, name, usual); },
              [](const Sequence& one) { return !one.lamps.empty(); });
    group.finish();
}

} // namespace

CarLightSetup carLightsIn(Group& lights, Group& file)
{
    CarLightSetup setup;
    Group lever = lights.group("lever");
    readSound(lever, setup.lever);
    lever.finish();
    readLampGroups(lights, setup);
    readIndicators(lights.group("indicators"), setup.indicators);
    readUnderglow(lights, setup.underglow);
    readSiren(lights.group("siren"), setup);

    Group horn = file.group("horn");
    readSound(horn, setup.horn);
    horn.with("with_siren", [&](const Node& node) { setup.hornWithSiren = soundIn(node); });
    horn.finish();
    readNamed(file.group("turning_parts"), setup.rotations, "it has no \"part\"", [](Group& one, const std::string& name) { return rotationIn(one, name); },
              [](const Rotation& one) { return one.part != PartNumbers{}; });
    return setup;
}

} // namespace addon
