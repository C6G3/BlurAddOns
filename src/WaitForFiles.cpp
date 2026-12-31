#include "WaitForFiles.hpp"

#include "Log.hpp"
#include "PakFile.hpp"
#include "Text.hpp"
#include "game/Addresses.hpp"

#include <windows.h>

#include <algorithm>
#include <exception>
#include <format>
#include <fstream>
#include <map>
#include <mutex>
#include <stdexcept>
#include <string_view>

namespace addon {
namespace {

ComingFiles g_files;
std::filesystem::path g_archive, g_folder;

std::mutex g_mutex; ///< for the next one
std::map<std::string, std::string> g_standIns; ///< by the folder

decltype(&CreateFileA) g_createFile = nullptr;

/// The car that stands for the one in whose folder this file is.
std::string standInFor(std::string_view file)
{
    const std::scoped_lock lock(g_mutex);
    const auto found = std::ranges::find_if(g_standIns, [&](const auto& entry) { return file.size() > entry.first.size() && compareNoCase(file.substr(0, entry.first.size()), entry.first) == 0; });
    return found != g_standIns.end() ? found->second : std::string();
}

/// A race can't load without the 3D model of a car, and one of its wheels. Returns a file with that of a car of the game.
std::filesystem::path modelInstead(const std::filesystem::path& file)
{
    constexpr std::string_view kAny = "dodge_viperacr_stock"; // not every car has wheels of its own
    const std::string folder = compareNoCase(file.parent_path().filename().string(), "wheels") == 0 ? "models\\vehicles\\wheels\\" : "models\\vehicles\\";
    PakFile archive(g_archive);
    for (const std::string& car : {standInFor(file.string()), std::string(kAny)}) {
        const std::string wanted = folder + car + ".model";
        const auto entry = std::ranges::find_if(archive.entries(), [&](const PakFile::Entry& one) { return compareNoCase(one.path, wanted) == 0; });
        if (entry == archive.entries().end())
            continue;
        const std::filesystem::path place = g_folder / std::format("{} of {}.model", folder.ends_with("wheels\\") ? "wheel" : "body", car);
        const std::vector<char> content = archive.read(*entry);
        std::filesystem::create_directories(g_folder);
        std::ofstream out(place, std::ios::binary);
        if (!out.write(content.data(), static_cast<std::streamsize>(content.size())))
            throw std::runtime_error("cannot write " + place.string());
        return place;
    }
    throw std::runtime_error("the game has no model in its place");
}

HANDLE WINAPI onCreateFile(LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security, DWORD how, DWORD flags, HANDLE like)
{
    const ULONGLONG start = GetTickCount64();
    if (name == nullptr || g_files.wait(name)) {
        if (const ULONGLONG waited = GetTickCount64() - start; waited > 200)
            info("LAN: the race has waited {:.1f} seconds for {}.", static_cast<double>(waited) / 1000, name);
        return g_createFile(name, access, share, security, how, flags, like);
    }
    try {
        const std::filesystem::path file(name);
        warning("LAN: {} doesn't come from the other PC, after {:.1f} seconds.", file.string(), static_cast<double>(GetTickCount64() - start) / 1000);
        if (compareNoCase(file.extension().string(), ".model") == 0)
            return g_createFile(modelInstead(file).string().c_str(), access, share, security, how, flags, like);
    } catch (const std::exception& error) {
        failure("LAN: {}: {}.", name, error.what());
    }
    SetLastError(ERROR_FILE_NOT_FOUND);
    return INVALID_HANDLE_VALUE;
}

/// Where a program keeps the address of a function of Windows that it calls. Null when it doesn't call it.
void** placeOf(std::uintptr_t program, std::string_view function)
{
    auto* const base = reinterpret_cast<char*>(program);
    const auto* const head = reinterpret_cast<const IMAGE_NT_HEADERS32*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const IMAGE_DATA_DIRECTORY& imports = head->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (imports.VirtualAddress == 0)
        return nullptr;
    for (const auto* library = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(base + imports.VirtualAddress); library->Name != 0; ++library) {
        if (library->OriginalFirstThunk == 0)
            continue;
        const auto* names = reinterpret_cast<const IMAGE_THUNK_DATA32*>(base + library->OriginalFirstThunk);
        auto* places = reinterpret_cast<void**>(base + library->FirstThunk);
        for (; names->u1.AddressOfData != 0; ++names, ++places)
            if (!IMAGE_SNAP_BY_ORDINAL32(names->u1.Ordinal) && reinterpret_cast<const IMAGE_IMPORT_BY_NAME*>(base + names->u1.AddressOfData)->Name == function)
                return places;
    }
    return nullptr;
}

} // namespace

ComingFiles& comingFiles() { return g_files; }

bool hookFiles(const std::filesystem::path& archive, const std::filesystem::path& folder)
{
    g_archive = archive;
    g_folder = folder;
    void** const place = placeOf(blur::address::kProgram, "CreateFileA");
    DWORD before = 0;
    if (place == nullptr || VirtualProtect(place, sizeof(*place), PAGE_READWRITE, &before) == FALSE)
        return false;
    g_createFile = reinterpret_cast<decltype(g_createFile)>(*place); // also when another plugin was here before
    *place = reinterpret_cast<void*>(&onCreateFile);
    VirtualProtect(place, sizeof(*place), before, &before);
    return true;
}

void setStandIn(const std::filesystem::path& folder, const std::string& car)
{
    const std::scoped_lock lock(g_mutex);
    g_standIns.insert_or_assign(folder.string() + "\\", car);
}

} // namespace addon
