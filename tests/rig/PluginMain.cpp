// blur_plugin: loads the finished BlurAddOns.asi through the real ASI loader into the game's code, without starting the
// game, and runs its script for the menus in the game's own Lua. When BlurScriptHook.asi is in the same folder, both
// have to get along. tests/plugin.py prepares the folder it runs in.
//
//   blur_plugin <Blur.exe>

#include "BlurFiles.hpp"
#include "BlurImage.hpp"
#include "GameData.hpp"
#include "GameUi.hpp"

#include "game/Addresses.hpp"

#include <windows.h>

#include <chrono>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <format>
#include <fstream>
#include <memory>
#include <string>

namespace {

using rig::check;

std::string ask(void* ui, const std::string& code)
{
    lua::State* L = blur::uiLuaState(ui);
    if (lua::loadbuffer(L, code.data(), code.size(), "=question") != 0 || lua::pcall(L, 0, 1, 0) != 0)
        return std::string("error: ") + (lua::tostring(L, -1) != nullptr ? lua::tostring(L, -1) : "?");
    const char* text = lua::tostring(L, -1);
    const std::string answer = text != nullptr ? text : "nil";
    lua::settop(L, 0);
    return answer;
}

bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

/// The players meet in their own network, or online, or not at all.
enum class Session { None, Lan, Online };
void meet(Session session)
{
    static unsigned char race[0x500] = {};
    *reinterpret_cast<unsigned char**>(blur::address::kNetworkRace) = race;
    *reinterpret_cast<bool*>(blur::address::kNetworkRunning) = session != Session::None;
    race[0x411] = session == Session::Online;
    race[0x412] = session != Session::None;
}

/// The files that all plugins share, by the header that other plugins use for it.
void shareFiles(void* ui)
{
    std::filesystem::create_directories("scripts/mine/lib");
    std::ofstream("scripts/mine/one.lua") << "one";
    std::ofstream("scripts/mine/lib/two.lua") << "two";
    check(blurfiles::isThere() && blurfiles::mount("lua", std::filesystem::absolute("scripts/mine")), "a plugin can put its folder into the tree");
    check(!blurfiles::mount("addons/mine", std::filesystem::absolute("scripts/mine")) && !blurfiles::mount("../lua", "C:\\"), "  but not anywhere");
    const auto isOpen = [] {
        const auto content = blurfiles::read("lua/lib/two.lua");
        return blurfiles::find("lua", "one.lua") == "lua\\one.lua" && content && std::string(content->begin(), content->end()) == "two" && blurfiles::size("lua/one.lua") == 3
            && blurfiles::owner("lua/one.lua") == "" && blurfiles::list("lua").size() == 2;
    };
    const auto isClosed = [] {
        return !blurfiles::find("lua", "one.lua") && !blurfiles::read("lua/lib/two.lua") && !blurfiles::size("lua/one.lua") && !blurfiles::owner("lua/one.lua")
            && blurfiles::list("").empty();
    };
    check(isOpen(), "everybody finds its files");
    check(!blurfiles::ofCar(1) && blurfiles::carsOf("nobody").empty(), "a car of the game has no add-on");
    meet(Session::Lan);
    rig::runUiFrame(ui);
    check(isOpen(), "in a local network, too");
    meet(Session::Online);
    rig::runUiFrame(ui);
    check(isClosed(), "in an online session nobody finds anything");
    meet(Session::None);
    rig::runUiFrame(ui);
    check(isOpen(), "afterwards everything is there again");
    const std::string log = rig::contentOf("scripts/BlurAddOns.log");
    check(has(log, "Online session: the shared folders are closed") && has(log, "the shared folders are open again"), "and the log says so");
}

void run()
{
    void* ui = rig::createGameUi();
    check(LoadLibraryW(std::filesystem::absolute("winmm.dll").c_str()) != nullptr, "the ASI loader (winmm.dll) loads");
    // The loader waits until the game calls one of a few Windows functions.
    GetModuleHandleA("kernel32.dll");
    GetStartupInfoA(std::make_unique<STARTUPINFOA>().get());
    GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "Sleep");
    check(GetModuleHandleA("BlurAddOns.asi") != nullptr, "the loader loads BlurAddOns.asi");
    const bool both = std::filesystem::exists("scripts/BlurScriptHook.asi");
    if (both)
        check(GetModuleHandleA("BlurScriptHook.asi") != nullptr, "and BlurScriptHook.asi beside it");
    for (int i = 0; i < 20; ++i)
        rig::runUiFrame(ui);
    std::string log = rig::contentOf("scripts/BlurAddOns.log");
    check(has(log, "BlurAddOns ") && !has(log, "ERROR") && !has(log, "!"), "it starts without a complaint");
    check(std::filesystem::exists("addons") && !std::filesystem::exists("addons/_cache") && !std::filesystem::exists("addons/_received"), "nothing is left of other players' cars");
    if (both) {
        const std::string other = rig::contentOf("scripts/BlurScriptHook.log");
        check(has(other, "BlurScriptHook ") && !has(other, "ERROR") && !has(other, "different code"), "so does BlurScriptHook");
    }

    shareFiles(ui);
    check(ask(ui, "return type(addon_cars) .. #addon_cars()") == "function0", "scripts can ask for the add-on cars");
    check(ask(ui, "return tostring(SinglePlayer.VehicleInfo())") == "nil", "the garage without a player gives what the game gives");
    check(ask(ui, "return tostring(UIShape.ChangeObjectName('nothing'))") == "nil", "so does a silhouette that isn't there");
    const std::string source = "local source = [==[" + rig::contentOf("addon_cars.lua") + "]==]\n";
    const std::string menus = ask(ui, source + rig::contentOf("addon_cars_test.lua"));
    check(menus == "all good", "add-on cars in an imitation of the menus: " + menus);
    const std::string garage = ask(ui, source + rig::contentOf("garage_test.lua"));
    check(garage == "all good", "an add-on car in the game's own garage, before a LAN race: " + garage);

    static char noFiles[0x300] = {};
    reinterpret_cast<int(__thiscall*)(void*)>(blur::address::kLoadDataFiles)(noFiles); // the game's "read all data files"
    log = rig::contentOf("scripts/BlurAddOns.log");
    const std::string complaint = "the game has no database yet"; // blur_packs tests the reading itself
    const std::size_t first = log.find(complaint);
    check(first != std::string::npos && log.find(complaint, first + 1) != std::string::npos, "it looks into both folders: addons and scripts\\addons");

    constexpr int kFrames = 2000;
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < kFrames; ++i)
        rig::runUiFrame(ui);
    const double cost = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() / kFrames;
    check(cost < (both ? 200 : 60), std::format("it costs little: {:.1f} millionths of a second per frame", cost));
}

} // namespace

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::puts("blur_plugin <Blur.exe>");
        return 2;
    }
    try {
        if (int exitCode = 0; rig::ranInFreshProcess(exitCode))
            return exitCode;
        std::setvbuf(stdout, nullptr, _IONBF, 0);
        rig::mapBlur(argv[1]);
        rig::resolveImports();
        rig::runAllInitialisers();
        rig::reportCrashes();
        run();
    } catch (const std::exception& error) {
        check(false, error.what());
    }
    std::printf("\n%s: %d failed\n", rig::failures() == 0 ? "PASSED" : "FAILED", rig::failures());
    TerminateProcess(GetCurrentProcess(), rig::failures() == 0 ? 0 : 1); // the game's code has no orderly end here
}
