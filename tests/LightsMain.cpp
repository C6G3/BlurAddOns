// The values that all languages share, what a car's BlurAddOns.json says about its lamps, horn and siren, the keys for them, the siren of the game, and what goes
// from PC to PC.

#include "Electrics.hpp"
#include "GameSiren.hpp"
#include "Keys.hpp"
#include "LightTalk.hpp"
#include "OwnSettings.hpp"
#include "PartNames.hpp"
#include "SoundBank.hpp"
#include "Value.hpp"
#include "WavSounds.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

using addon::Value;

int g_failed = 0;

void check(bool good, const char* what)
{
    std::printf("%s  %s\n", good ? "ok    " : "WRONG ", what);
    if (!good)
        ++g_failed;
}

void checkValues()
{
    const std::string json = R"({"speed":12.5,"on":true,"name":"B\u00fcg \"x\" \n","list":[1,2,[3]],"in":{"deep":{"er":-1e-3}}})";
    const std::optional<Value> value = Value::fromJson(json);
    check(value && value->at("speed")->number() == 12.5 && value->at("on")->isOn() && value->at("list")->at("3")->at("1")->number() == 3, "it reads JSON");
    check(value && *value->at("name")->as<std::string>() == "B\xC3\xBCg \"x\" \n", "also letters of other languages");
    check(value && Value::fromJson(value->json()) == value, "and writes the same");
    bool isRefused = true;
    for (const char* bad : {"", "{", "[1,", "{\"a\"}", "tru", "1 2", "\"x", "{\"a\":}", "[1 2]", "nan"})
        isRefused = isRefused && !Value::fromJson(bad);
    check(isRefused && !Value::fromJson(std::string(100000, '[')), "but nothing broken, and nothing without an end");

    check(addon::setElectric("boost", 0.8) == addon::Wrote::Yes && addon::electric("boost")->number() == 0.8, "a new value is there");
    std::uint32_t version = 0;
    addon::electricsSince(version);
    check(addon::setElectric("beacon.speed", 360) == addon::Wrote::Yes && addon::setElectric("beacon.on", true) == addon::Wrote::Yes
              && addon::electric("beacon")->json() == R"({"speed":360,"on":true})" && addon::electric("beacon.speed")->number() == 360, "a dot goes into a table");
    addon::setElectric("boost", Value());
    check(!addon::electric("boost") && addon::electricsSince(version).json() == R"({"beacon":{"speed":360,"on":true},"boost":null})", "one hears what has changed, and what is gone");
    check(addon::electricsSince(version).json() == "{}", "and nothing twice");
    check(addon::setElectric("", 1) == addon::Wrote::NoRoom && addon::setElectric(std::string(300, 'x'), 1) == addon::Wrote::NoRoom, "names have to make sense");
    check(addon::setElectric("hazard", true) == addon::Wrote::ReadOnly, "without a car there are no lamps to switch");
}

using addon::CarLightSetup;
using addon::IndicatorSetup;
using addon::LampGroup;

/// What a file of a car says.
std::optional<addon::OwnSettings> settingsIn(std::string_view text, std::vector<std::string>& problems)
{
    return addon::ownSettingsIn(std::string(text), [&](const std::string& problem) { problems.push_back(problem); });
}

void checkSetup()
{
    std::vector<std::string> problems;
    const addon::OwnSettings nothing = addon::ownSettingsIn(std::nullopt, [&](const std::string& problem) { problems.push_back(problem); }).value_or(addon::OwnSettings{});
    const CarLightSetup usual = nothing.lights;
    check(problems.empty() && usual == CarLightSetup{} && !usual.underglow.isThere && nothing.isShared && !nothing.shift, "no file: all as usual");
    check(settingsIn("{}", problems)->lights == usual && problems.empty(), "nothing in the file: the same");

    const std::optional<addon::OwnSettings> read = settingsIn(R"({
    "addon": { "id": "chiron", "share": false, "stand_in": "Koenigsegg_CCXR_Stock" },
    "lights": {
        "lever": { "sound": "stalk.wav" },
        "headlights": { "cookie": { "intensity": 1.5, "reach": 30 } },
        "low_beam": { "flare": false },
        "high_beam": { "flare": { "picture": "fogLight", "intensity": 2 }, "cookie": { "reach": 50 } },
        "brake_lights": { "cookie": true },
        "reversing_lights": { "flare": { "picture": "glow", "size": 0.4 }, "cookie": { "picture": "my light.png" } },
        "indicators": {
            "per_minute": 120, "step": 0.05,
            "sounds": { "off": "none", "volume": 0.2 },
            "flare": { "size": 0.5, "intensity": 2, "colour": "FF9A00" },
            "cookie": { "size": 1.5 },
            "front": { "flare": { "size": 0.12 } },
            "rear": { "left": ["BrakeLight Left", "RearLight Left"], "flare": { "colour": "auto" }, "cookie": false },
            "mirrors": { "flare": false }
        },
        "underglow": { "colour": "00A8FF", "length": 1.5, "on": true },
        "siren": {
            "sounds": [],
            "cookie": { "intensity": 3 },
            "patterns": {
                "Left": { "lamps": ["Siren 1", "HeadLight Left"], "pattern": "1100 1", "per_second": 4, "while": "warning", "flare": { "colour": "FF0000" } },
                "Right": { "lamps": "BrakeLight Right", "flare": { "picture": "headLight", "colour": "auto" }, "cookie": false }
            }
        },
        "cabin": { "Arc": { "brightness": 3, "on": true, "cookie": { "from": [0, 0.75, 0.3], "reach": 1.3 } } }
    },
    "horn": { "sound": "my horn.wav", "with_siren": "none" },
    "turning_parts": { "Beacon": { "part": "Siren 5", "speed": "beacon_speed", "axis": [0, 2, 0] } },
    "mirrors": { "Left": { "texture": "chiron_mirror_left", "look": [-15, 0], "see": [17, 12] } },
    "driver": { "shift": "paddles reversed" },
    "values": { "boost": 0.5, "beacon": { "speed": 360 }, "name": "Max" },
})", problems);
    check(problems.empty() && read, "it understands every line of the guide");
    for (const std::string& problem : problems)
        std::printf("      %s\n", problem.c_str());
    if (!read)
        return;
    const CarLightSetup& setup = read->lights;
    check(read->id == "chiron" && !read->isShared && read->standIn == "Koenigsegg_CCXR_Stock" && read->shift == addon::ShiftStyle::PaddlesReversed, "what the add-on is called, and how its driver shifts");
    check(setup.indicators.instead[addon::kRearLeft].size() == 2 && setup.indicators.instead[addon::kRearRight].empty() && setup.indicators.perMinute == 120 && setup.indicators.step == 0.05f, "which lamps blink, and how often");
    const auto& [front, rear, mirrors] = setup.indicators.shines;
    check(front.flare.size == 0.12f && front.flare.intensity == 2 && front.flare.colour && rear.flare.size == 0.5f && !rear.flare.colour && !mirrors.flare.isOn, "each corner takes over what all indicators have, and changes what it likes");
    check(front.cookie.isOn && front.cookie.size == 1.5f && !rear.cookie.isOn && mirrors.cookie.isOn, "the same for the light that they throw");
    check(setup.indicators.on == addon::SoundSetup{"indicator on.wav", 0.2f} && setup.indicators.off.file.empty() && setup.lever.file == "stalk.wav", "what one hears in the cabin");
    check(setup.of(LampGroup::Headlights).cookie.intensity == 1.5f && setup.of(LampGroup::Headlights).cookie.picture == "game" && setup.of(LampGroup::HighBeam).cookie.reach == 50, "the light of the headlights, and of the high beam");
    check(setup.of(LampGroup::BrakeLights).cookie.isOn && setup.of(LampGroup::ReversingLights).cookie.picture == "my light.png" && !setup.of(LampGroup::TailLights).cookie.isOn, "and of the other lamps");

    using addon::FlareSetup, addon::GameFlare;
    const auto flareOf = [](const CarLightSetup& of, LampGroup group) -> const FlareSetup& { return of.of(group).flare; };
    const auto isUsual = [&](LampGroup group, GameFlare flare) { return flareOf(usual, group) == FlareSetup{.isOn = true, .picture = flare, .followsLamp = false}; };
    check(isUsual(LampGroup::Headlights, GameFlare::HeadLight) && isUsual(LampGroup::LowBeam, GameFlare::HeadLight) && isUsual(LampGroup::HighBeam, GameFlare::HeadLight) && isUsual(LampGroup::FogLights, GameFlare::FogLight)
              && isUsual(LampGroup::TailLights, GameFlare::RearLight) && isUsual(LampGroup::BrakeLights, GameFlare::BrakeLight) && isUsual(LampGroup::ReversingLights, GameFlare::ReverseLight),
          "each kind of lamp has the flare that the game gives it");
    check(flareOf(usual, LampGroup::RunningLights) == FlareSetup{} && !usual.indicators.shines[0].flare.picture && !addon::Sequence{}.shine.flare.picture, "where the game has none, it is a glow or nothing");
    check(flareOf(setup, LampGroup::BrakeLights) == flareOf(usual, LampGroup::BrakeLights) && !flareOf(setup, LampGroup::LowBeam).isOn && flareOf(setup, LampGroup::LowBeam).isWritten, "one that nobody wrote stays the game's, and one can take it away");
    const FlareSetup &high = flareOf(setup, LampGroup::HighBeam), &reversing = flareOf(setup, LampGroup::ReversingLights);
    check(high == FlareSetup{.isOn = true, .isWritten = true, .picture = GameFlare::FogLight, .intensity = 2, .followsLamp = false}, "another one of the game's, which keeps the colours of its textures");
    check(reversing == FlareSetup{.isOn = true, .isWritten = true, .size = 0.4f}, "or the glow, which has the colour of the lamp");
    check(setup.underglow.isThere == true && setup.underglow.colour && (*setup.underglow.colour)[2] == 1 && setup.underglow.length == 1.5f && setup.underglow.isOn, "the light below the car");
    check(settingsIn(R"({ "lights": { "underglow": false } })", problems)->lights.underglow.isThere == false && settingsIn(R"({ "lights": { "underglow": true } })", problems)->lights.underglow.isThere == true, "or none, or the usual one");
    check(setup.horn.file == "my horn.wav" && setup.hornWithSiren == "" && setup.sirens.empty(), "its sounds, and none");
    check(setup.sequences.size() == 2 && setup.sequences[0].pattern == std::vector<bool>{true, true, false, false, true} && setup.sequences[0].when == "warning" && setup.sequences[1].when == "siren", "patterns");
    check(setup.sequences.size() == 2 && setup.sequences[0].shine.flare.colour && setup.sequences[0].shine.cookie.intensity == 3 && !setup.sequences[1].shine.cookie.isOn && setup.sequences[1].shine.flare.isOn, "each with what the siren has, and what it changes");
    check(setup.sequences.size() == 2 && setup.sequences[1].shine.flare.picture == GameFlare::HeadLight && setup.sequences[1].shine.flare.followsLamp && !setup.sequences[1].shine.flare.colour, "the star of a headlight, in the colour of the lamp");
    check(setup.sequences.size() == 2 && addon::isOwnLamp(setup.sequences[0].lamps.at(0)) && !addon::isOwnLamp(setup.sequences[0].lamps.at(1)), "with lamps of ours and of the game's");
    check(setup.rotations.size() == 1 && setup.rotations[0].speedOf == "beacon_speed" && setup.rotations[0].axis.y == 1, "a part that turns as fast as a value says");
    check(read->cabin.size() == 1 && read->cabin[0].reach == 1.3f && read->cabin[0].point == addon::Vec3{0, 0.75f, 0.3f} && read->mirrors.size() == 1 && read->mirrors[0].right == -15, "lamps in the cabin, and mirrors");
    check(read->values.size() == 3 && read->values[1].second.at("speed")->number() == 360, "and the first values of electrics");

    using Sounds = std::vector<addon::SoundSetup>;
    const auto sirensIn = [&](const std::string& siren) { return settingsIn("{ \"lights\": { \"siren\": { " + siren + " } } }", problems)->lights.sirens; };
    check(usual.sirens == Sounds{{"game siren 1", 1}, {"game siren 2", 1}, {"game siren 3", 1}}, "three sirens of the game, as loud as they can be");
    check(sirensIn(R"("volume": 0.3, "sounds": ["wail.wav", "my siren.wav"])") == Sounds{{"wail.wav", 0.3f}, {"my siren.wav", 0.3f}}, "or others, one after the other");
    check(sirensIn(R"("sounds": ["yelp.wav", "Game Siren 2"])") == Sounds{{"yelp.wav", 0.5f}, {"Game Siren 2", 1}} && addon::isGameSiren("Game Siren 2") && !addon::isGameSiren("game siren 4"), "each with the loudness that is usual for it");
    check(problems.empty(), "all of that without a word");

    settingsIn(R"({
    "lights": {
        "siren": { "sounds": ["a", "b", "c", "d", "e"], "patterns": { "X": { "pattern": "102", "lamps": ["Nonsense 7"] } } },
        "underglow": { "colour": "blue sky" },
        "brake_lights": { "flare": { "picture": "star" } },
        "high_beam": { "flare": { "size": 0.4 } }
    },
    "horn": { "loud": 1 },
    "turning_parts": { "Y": { "speed": 5 } },
    "driver": { "shift": "feet" },
})", problems);
    check(problems.size() == 10, "every mistake is named, and the rest goes on");
    for (const std::string& problem : problems)
        std::printf("      %s\n", problem.c_str());
    problems.clear();
    check(!settingsIn("{ \"horn\": ", problems) && problems.size() == 1, "a file that can't be read is nothing");
}

/// A sound for a bank, with its record and what is in it.
struct Banked {
    std::string name;
    std::uint32_t kind, rate, channels, count;
    std::vector<char> data;
};

std::vector<char> bankOf(const std::vector<Banked>& sounds)
{
    constexpr std::size_t kHead = 0x34, kRecord = 80;
    std::vector<char> bank(kHead + sounds.size() * kRecord);
    const auto put = [&bank](std::size_t at, std::uint32_t number) { std::memcpy(bank.data() + at, &number, sizeof(number)); };
    std::memcpy(bank.data(), "BANK", 4);
    put(4, kHead);
    put(8, 4);
    put(12, static_cast<std::uint32_t>(sounds.size()));
    for (std::size_t i = 0; i < sounds.size(); ++i) {
        const Banked& sound = sounds[i];
        const std::size_t at = kHead + i * kRecord;
        const bool isPlain = sound.kind == 3;
        std::memcpy(bank.data() + at, "WAVE", 4);
        put(at + 4, kRecord);
        put(at + 8, sound.kind);
        std::memcpy(bank.data() + at + 12, sound.name.data(), sound.name.size());
        put(at + 44, static_cast<std::uint32_t>(bank.size()));
        put(at + 48, static_cast<std::uint32_t>(sound.data.size()));
        put(at + (isPlain ? 60 : 64), sound.rate);
        put(at + 68, isPlain ? sound.channels : sound.count);
        if (!isPlain)
            bank[at + 75] = static_cast<char>(sound.channels);
        bank.insert(bank.end(), sound.data.begin(), sound.data.end());
    }
    return bank;
}

void checkSiren(const char* ofGame)
{
    // Every difference of a packed block is as big as its step: with the first way the samples are just that, with the second they add up.
    std::vector<char> packed(2 * 33, 0x11);
    packed[0] = 0x04;  // the first way, steps of 256
    packed[33] = 0x14; // the second way
    const auto plain = [](std::initializer_list<std::int16_t> samples) {
        std::vector<char> data(samples.size() * 2);
        std::memcpy(data.data(), std::data(samples), data.size());
        return data;
    };
    const std::vector<char> bank = bankOf({{"one", 3, 22050, 2, 0, plain({1, 2, 3, 4, 5, 6})}, {"two", 7, 48000, 1, 70, packed}});
    const auto one = addon::soundIn(bank, "ONE"), two = addon::soundIn(bank, "two");
    check(one && one->rate == 22050 && one->samples == std::vector<std::int16_t>{1, 3, 5}, "a plain sound of a bank, its first channel");
    check(two && two->rate == 48000 && two->samples.size() == 70 && two->samples[0] == 256 && two->samples[63] == 256 && two->samples[64] == 496 && two->samples[65] == 721, "a packed one");
    bool isRefused = !addon::soundIn(bank, "three") && !addon::soundIn({}, "one");
    for (std::size_t length = 0; length < bank.size(); ++length)
        isRefused = isRefused && !addon::soundIn(std::span(bank).first(length), "two");
    check(isRefused, "one that isn't there, and a bank that is cut off");

    const std::vector<char> street = bankOf({{"env_siren_01", 3, 48000, 1, 0, plain({7, 8, 9})}, {"env_siren_02", 3, 48000, 1, 0, plain({1, 2})}});
    const std::vector<char> slow = addon::sirenOf(street, "game siren 1"), fast = addon::sirenOf(street, "GAME SIREN 2");
    const auto endsWith = [&](const std::vector<char>& file, const std::vector<char>& samples) { return file.size() == 44 + samples.size() && std::equal(samples.begin(), samples.end(), file.begin() + 44); };
    check(endsWith(slow, plain({1, 2})) && endsWith(fast, plain({7, 8, 9})), "each siren of the game has its name");
    check(addon::sirenOf(street, "game siren 3").empty() && addon::sirenOf(street, "env_siren_01").empty() && addon::sirenOf({}, "game siren 1").empty(), "and there is nothing when there is none");

    if (ofGame == nullptr)
        return;
    std::ifstream file(ofGame, std::ios::binary);
    const std::vector<char> content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    for (const std::string_view name : addon::kGameSirens) {
        const std::vector<char> siren = addon::sirenOf(content, name);
        const auto heard = wav::waveFrom(siren);
        check(heard && heard->format.nSamplesPerSec == 48000 && heard->samples.size() > 20000 && heard->samples.size() < 600000, "a siren of the game");
        std::ofstream(std::string(ofGame) + " " + std::string(name) + ".wav", std::ios::binary).write(siren.data(), static_cast<std::streamsize>(siren.size()));
    }
}

void checkNames()
{
    using addon::numbersOfPart;
    check(numbersOfPart("e_HeadLight_Left") == addon::PartNumbers{26, 5} && !addon::isOwnLamp({26, 5}), "a lamp without a number is the game's");
    const auto low = numbersOfPart("e_LowBeam_Left"), high = numbersOfPart("HighBeam Right"), second = numbersOfPart("e_HighBeam_Right_2");
    check(low && high && second && addon::isOwnLamp(*low) && addon::isOwnLamp(*second) && addon::ownPartsCalled("highbeam") == std::vector{*high, *second} && addon::ownPartsCalled("lowbeam") == std::vector{*low}, "those for one beam alone are ours");
    const auto third = numbersOfPart("SignalLight FrontLeft 3"), first = numbersOfPart("e_SignalLight_FrontLeft_1"), brake = numbersOfPart("BrakeLight Left 2");
    check(third && first && brake && third != first && addon::isOwnLamp(*third) && addon::isOwnLamp(*brake), "with a number it is one of ours");
    const auto all = addon::numberedLamps();
    check(all.size() == 3 && all[0].part == *first && all[0].kind == 32 && all[0].place == 1 && all[1].part == *brake && all[1].kind == 29 && all[1].place == 5 && all[2].number == 3, "and it is known what it is, where, and which one");
    check(!numbersOfPart("Door Left 2") && !numbersOfPart("HeadLight Nowhere 1") && !numbersOfPart("HeadLight Left 0") && !numbersOfPart("HeadLight 100"), "only lamps have numbers, and only in places that there are");

    std::vector<addon::PartNumbers> taken;
    bool isUnique = true;
    int count = 0;
    for (int i = 1; i < 90; ++i)
        if (const auto numbers = addon::numbersOfOwnPart("Extra " + std::to_string(i))) {
            isUnique = isUnique && std::ranges::find(taken, *numbers) == taken.end();
            taken.push_back(*numbers);
            ++count;
        }
    check(isUnique && count == 52 - 8, "there is room for 52 names in all, each with numbers of its own"); // eight were asked for before
}

void checkKeys()
{
    using addon::keyPressIn, addon::KeyPress;
    check(keyPressIn("Alt+N") == KeyPress{'N', false, false, true} && keyPressIn("shift + ctrl+f5") == KeyPress{0x74, true, true} && keyPressIn("COMMA") == KeyPress{0xBC}, "keys, alone and together");
    check(keyPressIn("none") == KeyPress{} && !keyPressIn("Shift+") && !keyPressIn("Hello") && !keyPressIn("N+N"), "none, and what is no key");
}

void checkTalk()
{
    std::vector<std::vector<std::byte>> sent;
    const auto send = [&](std::span<const std::byte> message) { sent.emplace_back(message.begin(), message.end()); };
    addon::LightTalk here, there;
    addon::LightNews own;
    own.car = 7;
    const auto drive = [&](float seconds) {
        for (float passed = 0; passed < seconds; passed += 0.02f)
            here.tell(own, 0.02f, send);
    };
    drive(10);
    check(sent.empty(), "nobody has to hear that nothing is on");

    own.switches.signal = addon::Signal::Hazard;
    own.switches.headlights = false;
    own.switches.highBeams = true;
    own.switches.underglow = true;
    own.switches.underglowColour = addon::Colour{0, 0.5f, 1};
    own.switches.sequences = 5;
    own.switches.siren = true;
    own.switches.sirenSound = 4;
    own.switches.speeds[1] = -90;
    own.blinking = 0.4f;
    own.setup = 1234;
    here.tell(own, 0.02f, send);
    check(sent.size() == 1, "a change goes out at once");
    const std::optional<addon::LightNews> heard = there.hear(3, sent.at(0));
    check(heard && heard->car == 7 && heard->switches == own.switches && heard->blinking == 0.4f && heard->setup == 1234, "and all of it arrives");
    sent.clear();
    drive(2);
    check(sent.size() == 4, "it is said four times more, because a message may get lost");
    sent.clear();
    drive(9);
    check(sent.size() >= 2 && sent.size() <= 4, "and then now and again");
    const std::vector<std::byte> old = sent.at(0);
    own.switches = {};
    sent.clear();
    drive(6);
    check(sent.size() == 4 && there.hear(3, sent.at(0)) && there.hear(3, sent.at(0))->switches == own.switches, "that all is off is said, too, and then it is quiet");
    check(!there.hear(3, old), "an old message that comes late changes nothing");
    check(there.hear(4, old).has_value(), "every player has his own order");
    own.switches.sirenSound = 2; // without its lamps
    sent.clear();
    drive(9);
    check(sent.size() > 5 && there.hear(3, sent.at(0))->switches == own.switches, "the sound of a siren is said again and again, also when its lamps are dark");

    bool isRefused = !there.hear(5, {});
    for (std::size_t length = 1; length < old.size(); ++length)
        isRefused = isRefused && !there.hear(5, std::span(old).first(length));
    std::vector<std::byte> wrong = old;
    wrong.at(7) = std::byte{9};
    isRefused = isRefused && !there.hear(5, wrong);
    wrong = old;
    wrong.at(10) = std::byte{5}; // a siren has up to four sounds
    isRefused = isRefused && !there.hear(5, wrong);
    const float noNumber = std::nanf("");
    wrong = old;
    std::copy_n(reinterpret_cast<const std::byte*>(&noNumber), sizeof(noNumber), wrong.begin() + 11);
    check(isRefused && !there.hear(5, wrong), "half a message and nonsense are refused");
}

} // namespace

/// `arguments`: the file env_siren.baf of the game, when it is there. What it sounds like is written beside it.
int main(int count, char** arguments)
{
    checkValues();
    checkSetup();
    checkSiren(count > 1 ? arguments[1] : nullptr);
    checkNames();
    checkKeys();
    checkTalk();
    std::printf(g_failed == 0 ? "All is as it should be.\n" : "%d things are wrong.\n", g_failed);
    return g_failed == 0 ? 0 : 1;
}
