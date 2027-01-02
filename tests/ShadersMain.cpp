// shaders_test: puts the lamps of a cabin into every pixel shader of the game, and lets the graphics card check them. Also tries what the settings of
// lights say. tests/shaders.py gets the game's files (.fxb) for it.
//
//   shaders_test <folder with these files> [a folder, for the changed shaders]

#include "Lights.hpp"
#include "LightSetup.hpp"
#include "ShaderPatch.hpp"

#include <windows.h>

#include <d3d9.h>
#include <wrl/client.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <exception>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

using namespace addon;
using Microsoft::WRL::ComPtr;

namespace {

int g_failures = 0;

void check(bool good, const std::string& what, const std::string& instead = {})
{
    std::printf("%s  %s%s%s\n", good ? "ok  " : "FAIL", what.c_str(), good || instead.empty() ? "" : ": ", good ? "" : instead.c_str());
    g_failures += good ? 0 : 1;
}

using Shader = std::vector<std::uint32_t>;

/// All pixel shaders in a file of effects. They begin anywhere in it.
std::vector<Shader> shadersIn(const std::vector<char>& file)
{
    const auto wordAt = [&file](std::size_t at) {
        std::uint32_t word = 0;
        std::memcpy(&word, file.data() + at, sizeof(word));
        return word;
    };
    std::vector<Shader> found;
    for (std::size_t at = 0; at + 12 <= file.size(); ++at) {
        if (wordAt(at) != 0xFFFF0300 || std::memcmp(file.data() + at + 8, "CTAB", 4) != 0)
            continue;
        std::size_t end = at + 4;
        for (std::uint32_t word = 0; end + 4 <= file.size() && (word = wordAt(end)) != 0x0000FFFF;)
            end += 4 + 4 * ((word & 0xFFFF) == 0xFFFE ? word >> 16 & 0x7FFF : word >> 24 & 0xF);
        if (end + 4 > file.size())
            continue;
        Shader& shader = found.emplace_back((end + 4 - at) / 4);
        std::memcpy(shader.data(), file.data() + at, shader.size() * 4);
    }
    return found;
}

ComPtr<IDirect3DDevice9> makeDevice()
{
    const HWND window = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 16, 16, nullptr, nullptr, nullptr, nullptr);
    ComPtr<IDirect3D9> direct3d;
    direct3d.Attach(Direct3DCreate9(D3D_SDK_VERSION));
    D3DPRESENT_PARAMETERS wanted{};
    wanted.Windowed = TRUE;
    wanted.SwapEffect = D3DSWAPEFFECT_DISCARD;
    ComPtr<IDirect3DDevice9> device;
    if (direct3d == nullptr || FAILED(direct3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, window, D3DCREATE_SOFTWARE_VERTEXPROCESSING, &wanted, &device)))
        throw std::runtime_error("there is no Direct3D device");
    return device;
}

void shaders(const std::filesystem::path& folder, const std::optional<std::filesystem::path>& target)
{
    const ComPtr<IDirect3DDevice9> device = makeDevice();
    struct Count {
        int all = 0, changed = 0;
    };
    std::map<std::string, Count> kinds; // veh_paint, cs_default, road...
    int refused = 0, most = 0;
    bool isOnce = true;
    for (const std::filesystem::path& file : std::filesystem::directory_iterator(folder)) {
        const std::string name = file.stem().string();
        std::ifstream in(file, std::ios::binary);
        int number = 0;
        for (const Shader& shader : shadersIn({std::istreambuf_iterator<char>(in), {}})) {
            const std::size_t second = name.find('_', name.find('_') + 1);
            Count& count = kinds[name.starts_with("veh_") || name.starts_with("default_") ? name.substr(0, second) : name.substr(0, name.find('_'))];
            ++count.all;
            if (!withLamps(shader, 1))
                continue;
            ++count.changed;
            ++number;
            for (std::size_t lamps = 1; lamps <= kMostLamps; ++lamps) {
                const Shader changed = withLamps(shader, lamps).value();
                most = std::max(most, static_cast<int>(changed.size() - shader.size()));
                isOnce = isOnce && !withLamps(changed, lamps); // the registers are taken now
                ComPtr<IDirect3DPixelShader9> made;
                refused += FAILED(device->CreatePixelShader(reinterpret_cast<const DWORD*>(changed.data()), &made)) ? 1 : 0;
                if (target)
                    std::ofstream(*target / std::format("{} {} with {}.bin", name, number, lamps), std::ios::binary).write(reinterpret_cast<const char*>(changed.data()), static_cast<std::streamsize>(changed.size() * 4));
            }
        }
    }
    int all = 0, changed = 0;
    for (const auto& [name, count] : kinds) {
        if (count.changed > 0)
            std::printf("        %-18s %4d of %4d\n", name.c_str(), count.changed, count.all);
        all += count.all;
        changed += count.changed;
    }
    check(changed > 1000 && changed < all, std::format("{} of {} pixel shaders get lamps", changed, all));
    check(refused == 0, std::format("the graphics card takes all of them, with 1 to {} lamps ({} refused), {} words more at most", kMostLamps, refused, most));
    check(isOnce, "none gets them twice");
    check(kinds["veh_paint"].changed > 0 && kinds["veh_default"].changed > 0 && kinds["veh_matt"].changed > 0 && kinds["default_skin"].changed > 0, "paint, plain and matt things, and the driver are among them");
    check(kinds["road"].changed == 0 && kinds["veh_shadow"].changed == 0 && kinds["veh_glass"].changed == 0, "the road, shadows and glass aren't");
    check(!withLamps({}, 1) && !withLamps(Shader{0xFFFF0300}, 1) && !withLamps(Shader{0xFFFF0300, 0x02000001, 0x800F0000}, 1), "half a shader is none");
}

void checkLights()
{
    std::string complaints;
    const settings::Complain complain = [&complaints](const std::string& problem) { complaints += problem + "\n"; };
    const auto lightsOf = [&complain](std::string_view json) {
        const settings::Node cabin = settings::fromJson(json);
        return lightsIn(settings::Group(&cabin, "cabin", complain));
    };
    const std::vector<LightSetup> lights = lightsOf(R"({
        "Arc": { "brightness": 3, "on": true }, // the strip
        "reading left": { "fade": 0, "cookie": { "from": [0, 0.75, 0.27], "towards": [0, 0, 0.27], "angle": 60, "reach": 2, "colour": "#FF8000", "intensity": 2 } }
    })");
    check(complaints.empty() && lights.size() == 2, "the settings of two lights are understood", complaints);
    check(lights[0].name == "Arc" && lights[0].isOn && lights[0].brightness == 3 && lights[0].reach == 0 && !lights[0].point, "  a lamp that only glows");
    check(lights[1].name == "reading left" && lights[1].point == Vec3{0, 0.75f, 0.27f} && lights[1].reach == 2 && !lights[1].isOn && lights[1].colour[2] == 0, "  and one that shines");
    check(lightsOf(R"({ "X": {}, "Y": { "cookie": { "reach": "far" } }, "Z": { "fade": 1, "shine": 1 } })").size() == 3, "a light has its usual values");
    check(std::ranges::count(complaints, '\n') == 2, "  and what is wrong is said", complaints);

    // A car that stands somewhere, turned to the left.
    const Frame car{{0, 0, 1}, {0, 1, 0}, {-1, 0, 0}, {100, 5, 50}};
    const LampNumbers lamp = lampIn(car, lights[1], 0.5f);
    const auto isNear = [](float a, float b) { return std::abs(a - b) < 1e-4f; };
    check(isNear(lamp.place[0], 100 - 0.27f) && isNear(lamp.place[1], 5.75f) && isNear(lamp.place[2], 50), "a lamp hangs in the car, wherever that stands");
    check(isNear(lamp.direction[1], -1) && isNear(lamp.edge, std::cos(30 * 3.14159265f / 180)) && isNear(lamp.perReach, 0.25f), "  it is aimed at something below it");
    check(isNear(lamp.light[0], 3) && isNear(lamp.light[1], 3 * 128 / 255.0f) && lamp.light[2] == 0, "  and half of its light is on");

    // The lamps themselves: which ones there are, and how bright each one is.
    constexpr int kCar = 7;
    addon::rememberLights(kCar, lightsOf(R"({ "Arc": { "brightness": 3, "on": true, "fade": 0 }, "Reading Left": { "fade": 0 } })"));
    check(addon::cabinLamp(kCar, "arc", {}) == 3 && addon::cabinLamp(kCar, "readingleft", {}) == 0 && addon::lightsThatNeedLamp(kCar).size() == 2, "a lamp is as bright as its settings say");
    check(addon::switchLight(kCar, "arc", addon::Switch::Ask) == 1 && addon::switchLight(kCar, "reading_left", addon::Switch::Other) == 1 && addon::switchLight(kCar, "Glove Box", addon::Switch::On) == -1, "  and has a switch");
    check(addon::cabinLamp(kCar, "glovebox", {0, 0.4f, 0.8f}) == 0 && addon::switchLight(kCar, "Glove Box", addon::Switch::On) == 1, "  also without any settings");
    addon::rememberLights(kCar, lightsOf(R"({ "Arc": { "brightness": 2 } })"));
    check(addon::cabinLamp(kCar, "Arc", {}) == 2 && addon::switchLight(kCar, "Glove Box", addon::Switch::Ask) == 1, "  and stays on when somebody changes the settings");
}

} // namespace

int main(int argc, char** argv)
{
    if (argc != 2 && argc != 3) {
        std::puts("shaders_test <folder with .fxb> [a folder, for the changed shaders]");
        return 2;
    }
    try {
        checkLights();
        shaders(argv[1], argc == 3 ? std::optional<std::filesystem::path>(argv[2]) : std::nullopt);
    } catch (const std::exception& error) {
        check(false, error.what());
    }
    std::printf("\n%s: %d failed\n", g_failures == 0 ? "PASSED" : "FAILED", g_failures);
    return g_failures == 0 ? 0 : 1;
}
