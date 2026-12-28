// BlurAddOns.asi: a plugin for Blur (2010, PC) that brings new cars into the game. An .asi file is an ordinary DLL;
// the ASI loader (dinput8.dll) loads it into the game and calls InitializeASI().

#include "AddOns.hpp"
#include "GameCheck.hpp"
#include "Hook.hpp"
#include "Lights.hpp"
#include "Lamps.hpp"
#include "Lan.hpp"
#include "Loading.hpp"
#include "LobbyCar.hpp"
#include "Log.hpp"
#include "Menus.hpp"
#include "Mirrors.hpp"
#include "PartNames.hpp"
#include "Settings.hpp"
#include "Showroom.hpp"
#include "Silhouettes.hpp"
#include "game/Addresses.hpp"
#include "resource.h"
#include "version.h"

#include <windows.h>

#include <algorithm>
#include <exception>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

HMODULE g_module = nullptr;
addon::Settings g_settings;
addon::Menus* g_menus = nullptr;

int(__fastcall* g_loadDataFiles)(void* files, void*) = nullptr;
void(__fastcall* g_runConsole)(void* ui, void*) = nullptr;

/// Until 0.7, the plugin BlurScriptHook brought the cars in itself. With both of them, one is in the other's way.
void warnOfOldScriptHook()
{
    const HMODULE scriptHook = GetModuleHandleW(L"BlurScriptHook.asi");
    if (scriptHook != nullptr && GetProcAddress(scriptHook, "BlurScriptHookNotify") == nullptr) // new in 0.8
        addon::failure("Your BlurScriptHook.asi is older than 0.8 and brings cars in itself; the two get in each other's way. "
                       "Please update it: https://github.com/C6G3/BlurScriptHook/releases");
}

/// The cars of other players only stay until the next start. Until 0.9 there was a folder that kept them.
void emptyCache()
{
    std::error_code ignored;
    std::filesystem::remove_all(g_settings.cache, ignored);
    std::filesystem::remove_all(g_settings.cache.parent_path() / "_received", ignored);
}

int __fastcall onLoadDataFiles(void* files, void* unused)
{
    const int result = g_loadDataFiles(files, unused);
    warnOfOldScriptHook();
    for (const std::filesystem::path& folder : g_settings.addOns)
        addon::loadAddOns(folder);
    return result;
}

/// Once per frame of the menus, where the developers' own script console was.
void __fastcall onRunConsole(void* ui, void* unused)
{
    addon::updateMenus();
    addon::updateLan();
    addon::updateLights();
    addon::updateShowroom(blur::uiLuaState(ui));
    g_menus->onFrame(blur::uiLuaState(ui));
    g_runConsole(ui, unused);
}

/// A text file that is built into the plugin (plugin.rc).
std::string_view builtInText(int id)
{
    const HRSRC place = FindResourceW(g_module, MAKEINTRESOURCEW(id), RT_RCDATA);
    const HGLOBAL data = place != nullptr ? LoadResource(g_module, place) : nullptr;
    return data != nullptr ? std::string_view(static_cast<const char*>(LockResource(data)), SizeofResource(g_module, place)) : std::string_view();
}

void start()
{
    wchar_t file[MAX_PATH];
    GetModuleFileNameW(g_module, file, MAX_PATH);
    const std::filesystem::path plugin(file);
    addon::openLog(std::filesystem::path(plugin).replace_extension(L".log"));
    addon::info("BlurAddOns {}", ADDONS_VERSION);
    if (!addon::isKnownGame())
        return;
    g_settings = addon::loadSettings(plugin);
    emptyCache();
    g_menus = new addon::Menus(builtInText(ID_ADDON_CARS), g_settings.anyEvent); // never deleted: the game calls into it until the very end

    // The last one is what brings the cars, so it only comes when everything they need is there.
    if (MH_Initialize() == MH_OK && addon::startLan(g_settings) && addon::hookSounds() && addon::hookShowroom() && addon::hookLoading() && addon::hookLobbyCar()
        && addon::hookLamps() && addon::hook(blur::address::kRunConsole, &onRunConsole, g_runConsole)
        && addon::hook(blur::address::kLoadDataFiles, &onLoadDataFiles, g_loadDataFiles)) {
        // The cars are complete without these.
        if (!addon::hookPartNames())
            addon::warning("The plugin can't step in where the game reads the names of parts. Engines and needles stay still.");
        if (!addon::hookMirrors())
            addon::warning("The plugin can't step in where the game draws its mirror. Those of the cars show the picture of the 3D model.");
        if (!addon::hookLights())
            addon::warning("The plugin can't step in where the game reads the pictures of 3D models. Lamps in the cabins look as in there, and shine on nothing.");
        if (!addon::hookSilhouettes())
            addon::warning("The plugin can't step in where the game reads its silhouettes. After a race those of other classes can be missing.");
        return;
    }
    addon::failure("The plugin can't step into the game's functions. There won't be any add-ons.");
}

void startOnce()
{
    static std::once_flag once;
    std::call_once(once, start);
}

DWORD WINAPI startLater(void*)
{
    startOnce();
    return 0;
}

} // namespace

/// For other plugins: a file of the add-on that brings this car, for example "BlurTriggers.ini". Whether the add-on is a
/// folder or a single file makes no difference. Copies as much as there is room for, and returns how long the whole file is;
/// -1 when there is none. From any thread.
extern "C" __declspec(dllexport) int __cdecl BlurAddOnsRead(int car, const char* file, char* buffer, int room)
{
    try {
        const std::optional<std::vector<char>> content = file != nullptr ? addon::fileOf(car, file) : std::nullopt;
        if (!content)
            return -1;
        if (buffer != nullptr && room > 0)
            std::copy_n(content->begin(), std::min(content->size(), static_cast<std::size_t>(room)), buffer);
        return static_cast<int>(content->size());
    } catch (const std::exception& error) {
        addon::warning("{} can't be read: {}.", file, error.what());
        return -1;
    }
}

/// For other plugins: the names of all files in a folder of that add-on, "lua" for example, with a line break after each. Copies as much
/// as there is room for, and returns how long the whole list is; -1 when no add-on of this PC brings the car. From any thread.
extern "C" __declspec(dllexport) int __cdecl BlurAddOnsList(int car, const char* folder, char* buffer, int room)
{
    try {
        const std::optional<std::vector<std::string>> names = folder != nullptr ? addon::filesIn(car, folder) : std::nullopt;
        if (!names)
            return -1;
        std::string list;
        for (const std::string& name : *names)
            list += name + '\n';
        if (buffer != nullptr && room > 0)
            std::copy_n(list.begin(), std::min(list.size(), static_cast<std::size_t>(room)), buffer);
        return static_cast<int>(list.size());
    } catch (const std::exception& error) {
        addon::warning("The folder {} can't be read: {}.", folder, error.what());
        return -1;
    }
}

/// For other plugins: what the game calls a part with a name of our own, "e_EngineBlock" or "Needle Speed": its kind * 256 + its place. -1 when
/// this is no such name. From any thread.
extern "C" __declspec(dllexport) int __cdecl BlurAddOnsPart(const char* name)
{
    std::string word(name != nullptr ? name : "");
    std::ranges::replace(word, ' ', '_');
    const std::optional<addon::PartNumbers> numbers = addon::numbersOfOwnPart(word);
    return numbers ? numbers->kind * 256 + numbers->place : -1;
}

/// For other plugins and their scripts: a light in the cabin of a car, by the name it has in the car's BlurAddOns.ini, "Arc" for [Light Arc].
/// `how`: 1 switches it on, 0 off, 2 the other way round, and -1 only asks. Returns 1 when it is on afterwards, 0 when it is off, -1 when the car
/// has no such light. From any thread.
extern "C" __declspec(dllexport) int __cdecl BlurAddOnsLight(int car, const char* light, int how)
{
    if (light == nullptr || how < -1 || how > 2)
        return -1;
    return addon::switchLight(car, light, static_cast<addon::Switch>(how));
}

/// Ultimate ASI Loader calls this right after loading the file.
extern "C" __declspec(dllexport) void InitializeASI() { startOnce(); }

BOOL WINAPI DllMain(HMODULE module, DWORD reason, void*)
{
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = module;
        DisableThreadLibraryCalls(module);
        // Nothing big may happen in here. Other loaders only load the file, so a thread starts the
        // plugin if InitializeASI() isn't called.
        if (const HANDLE thread = CreateThread(nullptr, 0, &startLater, nullptr, 0, nullptr))
            CloseHandle(thread);
    }
    return TRUE;
}
