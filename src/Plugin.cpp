// BlurAddOns.asi: a plugin for Blur (2010, PC) that brings new cars into the game. An .asi file is an ordinary DLL;
// the ASI loader (winmm.dll) loads it into the game and calls InitializeASI().

#include "AddOns.hpp"
#include "CarLights.hpp"
#include "Controls.hpp"
#include "Driver.hpp"
#include "Electrics.hpp"
#include "GameCheck.hpp"
#include "Glow.hpp"
#include "Hook.hpp"
#include "Horns.hpp"
#include "LampFlares.hpp"
#include "Lamps.hpp"
#include "Lan.hpp"
#include "Lights.hpp"
#include "Loading.hpp"
#include "LobbyCar.hpp"
#include "Log.hpp"
#include "Menus.hpp"
#include "Mirrors.hpp"
#include "OnlineLock.hpp"
#include "PartNames.hpp"
#include "RoadLights.hpp"
#include "Settings.hpp"
#include "Showroom.hpp"
#include "Silhouettes.hpp"
#include "game/Addresses.hpp"
#include "resource.h"
#include "version.h"

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <exception>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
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
    addon::tellWhenOnline();
    addon::updateLan();
    addon::updateLights();
    addon::quietHorns();
    addon::updateShowroom(blur::uiLuaState(ui));
    g_menus->onFrame(blur::uiLuaState(ui));
    onlinelock::everyPicture(ui);
    g_runConsole(ui, unused);
}

/// A text file that is built into the plugin (plugin.rc).
std::string_view builtInText(int id)
{
    const HRSRC place = FindResourceW(g_module, MAKEINTRESOURCEW(id), RT_RCDATA);
    const HGLOBAL data = place != nullptr ? LoadResource(g_module, place) : nullptr;
    return data != nullptr ? std::string_view(static_cast<const char*>(LockResource(data)), SizeofResource(g_module, place)) : std::string_view();
}

/// POLICE_HORN in there is "police horn.wav" for everybody else.
BOOL CALLBACK rememberSound(HMODULE, const wchar_t* type, wchar_t* name, LONG_PTR sounds)
{
    std::string file;
    for (const wchar_t* letter = name; *letter != 0; ++letter)
        file += *letter == L'_' ? ' ' : static_cast<char>(std::tolower(static_cast<unsigned char>(*letter)));
    const HRSRC place = FindResourceW(g_module, name, type);
    if (const HGLOBAL data = place != nullptr ? LoadResource(g_module, place) : nullptr)
        reinterpret_cast<addon::BuiltInSounds*>(sounds)->emplace(file + ".wav", std::span(static_cast<const char*>(LockResource(data)), SizeofResource(g_module, place)));
    return TRUE;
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
    g_settings = addon::loadSettings(plugin, builtInText(ID_SETTINGS));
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
            addon::warning("The plugin can't step in where the game draws its cars. Lamps in a cabin shine on nothing.");
        if (!addon::hookCarLights(g_settings.lamps))
            addon::warning("The plugin can't step in where the game switches the lamps of its cars. There are no indicators.");
        if (!addon::hookRoadLights())
            addon::warning("The plugin can't step in where the game moves the light of the headlights. Other lamps throw none, and there is none below the cars.");
        if (!addon::hookDriver())
            addon::warning("The plugin can't step in where the game moves the drivers. All of them shift with a gear lever.");
        addon::BuiltInSounds sounds;
        EnumResourceNamesW(g_module, L"WAVE", &rememberSound, reinterpret_cast<LONG_PTR>(&sounds));
        addon::useBuiltInSounds(std::move(sounds));
        if (!addon::hookControls(g_settings.keys))
            addon::warning("The plugin can't hear the keys for indicators, lamps, the horn and the siren. Scripts still can switch them.");
        if (!addon::hookGlow())
            addon::warning("The plugin can't step in where the game draws the glow of far lamps. Indicators and sirens have none.");
        if (!addon::hookLampFlares())
            addon::warning("The plugin can't step in where the game moves the flares of lamps. Only the lamps that the game knows have one.");
        if (!addon::hookSilhouettes())
            addon::warning("The plugin can't step in where the game reads its silhouettes. After a race those of other classes can be missing.");
        if (!onlinelock::install([](std::uintptr_t place, auto* detour, auto*& original) { return addon::hook(place, detour, original); },
                                 [](const std::string& line) { addon::info("{}", line); }, true))
            addon::warning("The menu can't say that there is no online play with plugins.");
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

/// For other plugins: a file of the add-on that brings this car, for example "BlurTriggers.json". Whether the add-on is a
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

namespace {

/// Copies as much as there is room for, and returns how long all of it is.
template <class Content>
int given(const Content& content, char* buffer, int room)
{
    if (buffer != nullptr && room > 0)
        std::copy_n(content.begin(), std::min(content.size(), static_cast<std::size_t>(room)), buffer);
    return static_cast<int>(content.size());
}

} // namespace

// The files that plugins, scripts and add-ons share are in one tree (FileTree.hpp), which every plugin can look into and add to. The easy way there
// is the header sdk/BlurFiles.hpp. As above, these copy as much as there is room for and return how long all of it is, or -1 when there is nothing.
// In an online session there is nothing at all. Text is in the encoding of Windows, as the game has it. From any thread.

/// What the add-on that brings this car is called in the tree: "roadster".
extern "C" __declspec(dllexport) int __cdecl BlurFilesOfCar(int car, char* name, int room)
{
    try {
        const std::string found = addon::nameInTree(car);
        return !found.empty() ? given(found, name, room) : -1;
    } catch (const std::exception& error) {
        addon::warning("The add-on of a car can't be looked for: {}.", error.what());
        return -1;
    }
}

/// The numbers of the cars that an add-on brings, as many as there is room for, by its name in the tree. Returns how many there are, or -1 when there is
/// no such add-on.
extern "C" __declspec(dllexport) int __cdecl BlurFilesCars(const char* addOn, int* cars, int room)
{
    try {
        const std::optional<std::vector<int>> found = addOn != nullptr ? addon::carsOf(addOn) : std::nullopt;
        if (found && cars != nullptr && room > 0)
            std::copy_n(found->begin(), std::min(found->size(), static_cast<std::size_t>(room)), cars);
        return found ? static_cast<int>(found->size()) : -1;
    } catch (const std::exception& error) {
        addon::warning("The cars of {} can't be looked for: {}.", addOn, error.what());
        return -1;
    }
}

/// The place in the tree of a file of this kind. `kind` "lua" and `name` "roof.lua" give "lua\\roadster\\roof.lua" when `own` is "roadster" and has it,
/// or else "lua\\roof.lua". `own` can also be the place of the file that asks, "lua\\roadster\\doors\\left.lua": then what lies beside that one comes first. It
/// can be null. Names with an add-on in front, "roadster/roof.lua", and whole places, "lua/roadster/roof.lua", work as well.
/// With an empty `kind` it can be any file: "roadster/roadster.bin" gives "addons\\roadster\\roadster.bin".
extern "C" __declspec(dllexport) int __cdecl BlurFilesFind(const char* own, const char* kind, const char* name, char* place, int room)
{
    try {
        const std::optional<std::string> found = kind != nullptr && name != nullptr ? addon::fileTree()->find(own != nullptr ? own : "", kind, name) : std::nullopt;
        return found ? given(*found, place, room) : -1;
    } catch (const std::exception& error) {
        addon::warning("{} can't be looked for: {}.", name, error.what());
        return -1;
    }
}

/// The name of the add-on that the file at a place belongs to. Of a file in the base it is empty, and the answer 0.
extern "C" __declspec(dllexport) int __cdecl BlurFilesOwner(const char* place, char* name, int room)
{
    try {
        const std::optional<std::string> found = place != nullptr ? addon::fileTree()->ownerOf(place) : std::nullopt;
        return found ? given(*found, name, room) : -1;
    } catch (const std::exception& error) {
        addon::warning("{} can't be looked for: {}.", place, error.what());
        return -1;
    }
}

/// The file at a place. Without a buffer it only says how long it is.
extern "C" __declspec(dllexport) int __cdecl BlurFilesRead(const char* place, char* buffer, int room)
{
    try {
        if (place != nullptr && (buffer == nullptr || room <= 0))
            return static_cast<int>(addon::fileTree()->size(place).value_or(static_cast<std::uint64_t>(-1)));
        const std::optional<std::vector<char>> content = place != nullptr ? addon::fileTree()->read(place) : std::nullopt;
        return content ? given(*content, buffer, room) : -1;
    } catch (const std::exception& error) {
        addon::warning("{} can't be read: {}.", place, error.what());
        return -1;
    }
}

/// The places of all files in a folder of the tree, "animations", "animations/roadster" or "addons/roadster", and in the folders in it; with a line break
/// after each.
extern "C" __declspec(dllexport) int __cdecl BlurFilesList(const char* folder, char* places, int room)
{
    try {
        std::string list;
        for (const std::string& place : addon::fileTree()->list(folder != nullptr ? folder : ""))
            list += place + '\n';
        return given(list, places, room);
    } catch (const std::exception& error) {
        addon::warning("The folder {} can't be listed: {}.", folder != nullptr ? folder : "", error.what());
        return -1;
    }
}

/// Puts a folder on the disk into the tree at `where`, "lua" or "lua/my plugin": everybody finds its files there from then on. Returns 1 when that
/// worked.
extern "C" __declspec(dllexport) int __cdecl BlurFilesMount(const char* where, const wchar_t* folder)
{
    try {
        std::string place(where != nullptr ? where : "");
        std::ranges::replace(place, '/', '\\');
        if (folder == nullptr || !addon::isTreeFolder(place))
            return 0;
        addon::mountFolder(place, folder);
        return 1;
    } catch (const std::exception& error) {
        addon::warning("A folder can't be mounted as {}: {}.", where, error.what());
        return 0;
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

/// For other plugins and their scripts: a light in the cabin of a car, by its name: "Reading Left" for the part e_CabinLight_Reading_Left.
/// `how`: 1 switches it on, 0 off, 2 the other way round, and -1 only asks. Returns 1 when it is on afterwards, 0 when it is off, -1 when the car
/// has no such light. From any thread.
extern "C" __declspec(dllexport) int __cdecl BlurAddOnsLight(int car, const char* light, int how)
{
    if (light == nullptr || how < -1 || how > 2)
        return -1;
    return addon::switchLight(car, light, static_cast<addon::Switch>(how));
}

/// For other plugins and their scripts: what the driver of the player's own car can switch: "left", "right", "hazard", "headlights", "high beams",
/// "fog lights", "taillights", "underglow", "siren", "horn" and "flash" (the high beam for as long as it is on). `how`: 1 switches it on, 0 off, 2 the other way round, and -1 only asks. Returns 1 when it
/// is on afterwards, 0 when it is off, -1 when there is nothing of this name. From any thread.
extern "C" __declspec(dllexport) int __cdecl BlurAddOnsSwitch(const char* what, int how)
{
    if (what == nullptr || how < -1 || how > 2)
        return -1;
    return addon::switchInCar(what, static_cast<addon::Switch>(how));
}

// electrics.values, one table for all languages: Electrics.hpp. The easy way there is the header sdk/BlurElectrics.hpp. A value goes as JSON, in UTF-8.
// Names can lead into tables: "beacon.speed". From any thread.

/// Copies as much of the value as there is room for, and returns how long all of it is; -1 when there is none of this name.
extern "C" __declspec(dllexport) int __cdecl BlurElectricsGet(const char* name, char* json, int room)
{
    try {
        const std::optional<addon::Value> value = name != nullptr ? addon::electric(name) : std::nullopt;
        return value ? given(value->json(), json, room) : -1;
    } catch (const std::exception& error) {
        addon::warning("The value {} can't be read: {}.", name, error.what());
        return -1;
    }
}

/// Returns 1. 0: only the game writes this one. -1: it is no JSON. -2: there are too many values, or the name is too long. "null" takes it out.
extern "C" __declspec(dllexport) int __cdecl BlurElectricsSet(const char* name, const char* json)
{
    try {
        std::optional<addon::Value> value = name != nullptr && json != nullptr ? addon::Value::fromJson(json) : std::nullopt;
        if (!value)
            return -1;
        const addon::Wrote wrote = addon::setElectric(name, std::move(*value));
        return wrote == addon::Wrote::Yes ? 1 : wrote == addon::Wrote::ReadOnly ? 0 : -2;
    } catch (const std::exception& error) {
        addon::warning("The value {} can't be written: {}.", name, error.what());
        return -2;
    }
}

/// The quick way for numbers, and for true (1) and false (0). Returns 1, or 0 when there is no such number.
extern "C" __declspec(dllexport) int __cdecl BlurElectricsNumber(const char* name, double* number)
{
    const std::optional<addon::Value> value = name != nullptr ? addon::electric(name) : std::nullopt;
    const std::optional<double> found = value ? value->number() : std::nullopt;
    if (found && number != nullptr)
        *number = *found;
    return found ? 1 : 0;
}

/// A table with all that has changed after `version`, null for what is gone. When there was room for all of it, `version` is the newest one
/// afterwards. 0 gives everything.
extern "C" __declspec(dllexport) int __cdecl BlurElectricsSince(unsigned* version, char* json, int room)
{
    try {
        std::uint32_t newest = version != nullptr ? *version : 0;
        const std::string news = addon::electricsSince(newest).json();
        const int length = given(news, json, room);
        if (version != nullptr && length <= room)
            *version = newest;
        return length;
    } catch (const std::exception& error) {
        addon::warning("The values can't be read: {}.", error.what());
        return -1;
    }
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
