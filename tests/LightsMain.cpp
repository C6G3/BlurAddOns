// The values that all languages share, what a car's BlurAddOns.ini says about its lamps, horn and siren, the keys for them, and what goes from PC to PC.

#include "CarLightSetup.hpp"
#include "Electrics.hpp"
#include "Keys.hpp"
#include "LightTalk.hpp"
#include "PartNames.hpp"
#include "Value.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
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

void checkSetup()
{
    std::vector<std::string> problems;
    const auto complain = [&](const std::string& problem) { problems.push_back(problem); };
    const addon::CarLightSetup usual = addon::carLightsIn("", complain);
    check(problems.empty() && usual == addon::CarLightSetup{} && !usual.hasUnderglow, "nothing in the file: all as usual");

    const addon::CarLightSetup setup = addon::carLightsIn(R"(
[Indicators]
Rear Left=BrakeLight Left, RearLight Left
PerMinute=120
Step=0.05
Tock=none
Volume=0.2
Halo=0.5
Halo Front=0
[Underglow]
Colour=00A8FF
Length=1.5
On=1
[Headlights]
High Beam=FogLight Left, FogLight Right
[Switch]
Sound=stalk.wav
[Horn]
Sound=my horn.wav
[Siren]
Sound=none
[Siren Left]
Lamps=Siren 1, HeadLight Left
Pattern=1100 1
PerSecond=4
Colour=FF0000
While=warning
[Rotate Beacon]
Part=Siren 5
Speed=beacon_speed
Axis=0 2 0
)", complain);
    check(problems.empty(), "it understands every line of the guide");
    check(setup.instead[addon::kRearLeft].size() == 2 && setup.instead[addon::kRearRight].empty() && setup.perMinute == 120, "which lamps blink, and how often");
    check(setup.haloFront == 0 && setup.haloRear == 0.5f && setup.haloSide == 0.5f, "each group of indicators has its halo");
    check(setup.step == 0.05f && setup.tick.file == "indicator on.wav" && setup.tick.volume == 0.2f && setup.tock.file.empty() && setup.lever.file == "stalk.wav", "what one hears in the cabin");
    check(setup.hasUnderglow && setup.underglow && (*setup.underglow)[2] == 1 && setup.underglowLength == 1.5f && setup.isUnderglowOn, "the light below the car");
    check(setup.highBeams == std::vector{addon::PartNumbers{28, 5}, addon::PartNumbers{28, 6}}, "the lamps of the high beam");
    check(setup.horn.file == "my horn.wav" && setup.siren.file.empty() && setup.siren.volume == 0.5f, "its sounds, and none");
    check(setup.sequences.size() == 1 && setup.sequences[0].pattern == std::vector<bool>{true, true, false, false, true} && setup.sequences[0].when == "warning", "a pattern");
    check(setup.sequences.size() == 1 && addon::isOwnLamp(setup.sequences[0].lamps.at(0)) && !addon::isOwnLamp(setup.sequences[0].lamps.at(1)), "with lamps of ours and of the game's");
    check(setup.rotations.size() == 1 && setup.rotations[0].speedOf == "beacon_speed" && setup.rotations[0].axis.y == 1, "a part that turns as fast as a value says");

    addon::carLightsIn("[Siren X]\nPattern=102\nLamps=Nonsense 7\n[Rotate Y]\nSpeed=5\n[Underglow]\nColour=blue sky\n[Horn]\nLoud=1\n", complain);
    check(problems.size() == 6, "every mistake is named, and the rest goes on");
}

void checkNames()
{
    using addon::numbersOfPart;
    check(numbersOfPart("e_HeadLight_Left") == addon::PartNumbers{26, 5} && !addon::isOwnLamp({26, 5}), "a lamp without a number is the game's");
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
    check(isUnique && count == 52 - 5, "there is room for 52 names in all, each with numbers of its own"); // five were asked for before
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
    own.switches.underglowColour = std::array<float, 3>{0, 0.5f, 1};
    own.switches.sequences = 5;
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
    check(sent.size() == 4 && there.hear(3, sent.at(0)) && there.hear(3, sent.at(0))->switches == addon::Switches{}, "that all is off is said, too, and then it is quiet");
    check(!there.hear(3, old), "an old message that comes late changes nothing");
    check(there.hear(4, old).has_value(), "every player has his own order");

    bool isRefused = !there.hear(5, {});
    for (std::size_t length = 1; length < old.size(); ++length)
        isRefused = isRefused && !there.hear(5, std::span(old).first(length));
    std::vector<std::byte> wrong = old;
    wrong.at(7) = std::byte{9};
    isRefused = isRefused && !there.hear(5, wrong);
    const float noNumber = std::nanf("");
    wrong = old;
    std::copy_n(reinterpret_cast<const std::byte*>(&noNumber), sizeof(noNumber), wrong.begin() + 10);
    check(isRefused && !there.hear(5, wrong), "half a message and nonsense are refused");
}

} // namespace

int main()
{
    checkValues();
    checkSetup();
    checkNames();
    checkKeys();
    checkTalk();
    std::printf(g_failed == 0 ? "All is as it should be.\n" : "%d things are wrong.\n", g_failed);
    return g_failed == 0 ? 0 : 1;
}
