#pragma once
// One tree for the files that plugins, scripts and add-ons share. It is only there in memory: nothing is unpacked, and nothing is copied. What kind
// of file it is comes first, then the add-on:
//
//     lua\roof.lua                     the player's own one, out of scripts\BlurScriptHook
//     lua\roadster\roof.lua            lua\roof.lua in the add-on roadster, which can be a folder or roadster.pak
//     animations\roadster\roof.cycle   animations\roof.cycle in there
//     audio\doors\metal\open.wav       audio\metal\open.wav in the add-on doors, which has nothing but sounds
//     addons\roadster\roadster.bin     every other file, too: below "addons" each add-on is as it is, with all its folders
//
// So two files of the same name are never in each other's way, and an add-on can use what another one has. What doesn't belong to an add-on is the
// base: folders on the disk that a plugin has mounted (BlurFilesMount in Plugin.cpp).

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace addon {

/// An add-on in the tree.
class Mount {
public:
    /// `name`: what it is called in the tree.
    Mount(std::string name, std::filesystem::path place);

    /// What an add-on is called without a name of its own: like its folder, or its file without the ending.
    static std::string usualName(const std::filesystem::path& place);
    /// Whether it can be a name in the tree.
    static bool isName(std::string_view name);

    [[nodiscard]] const std::string& name() const { return m_name; }
    [[nodiscard]] const std::filesystem::path& place() const { return m_place; }
    /// Whether this means it: its name, or that of its folder or file. Upper and lower case are the same.
    [[nodiscard]] bool isCalled(std::string_view name) const;
    /// "lua\roof.lua", as a single file has it written. Nothing when there is no such file, or when that is switched off with a _.
    [[nodiscard]] std::optional<std::string> find(std::string_view file) const;
    /// Everything in it.
    [[nodiscard]] std::vector<std::string> files() const;
    /// How long a file is. These two throw std::runtime_error when it can't be read.
    [[nodiscard]] std::uint64_t size(const std::string& file) const;
    [[nodiscard]] std::vector<char> read(const std::string& file) const;

private:
    std::string m_name;
    std::filesystem::path m_place;
    bool m_isFolder = false;
    std::vector<std::string> m_files; ///< of a single file, which nobody changes while the game has it open. In a folder somebody may be at work
};

/// Something that wants to be in the tree.
struct Candidate {
    std::string label; ///< for the log: "roadster.pak"
    std::filesystem::path place;
    std::string id;    ///< the name it wants; empty: that of its folder or file
};
/// All of them with their names. When two want the same one, the second is called like its folder or file.
std::vector<Mount> mounted(const std::vector<Candidate>& candidates);

/// Whether a folder can be put into the tree here: "lua", or "lua\my plugin". Not below "addons", which has the add-ons and nothing else.
bool isTreeFolder(std::string_view place);

/// A folder on the disk in the tree.
struct Base {
    std::string where; ///< "lua", or further down: "lua\my plugin"
    std::filesystem::path folder;
};

class FileTree {
public:
    /// Of two add-ons with the same name, the first one gets it.
    FileTree(std::vector<Mount> mounts, std::vector<Base> bases);

    /// The place in the tree that `name` means to somebody who looks for a file of this kind. `own` is who asks: a file, "lua\roadster\doors\left.lua", or
    /// an add-on, "roadster". Empty: nobody. It is looked for in
    ///   1. the folder of the file that asks: what lies beside it
    ///   2. its add-on: "roof.lua" in the folder of that kind, or else as it is called from the add-on's folder: "lua/roof.lua"
    ///   3. the folder of that kind: "roof.lua" is the one of the base, and "roadster/roof.lua" the one of roadster
    ///   4. the whole tree, where "addons" in front can be left out: "lua/roadster/roof.lua", "roadster/roadster.bin", "roadster/lua/roof.lua"
    /// With a / in front of it only 3 and 4 count: "/lua/roof.lua" is the one of the base, whatever the own add-on has. The kind can be empty, too.
    /// Upper and lower case are the same, / and \ too. A file has one place only, however it was asked for.
    [[nodiscard]] std::optional<std::string> find(std::string_view own, std::string_view kind, std::string_view name) const;

    /// The file at a place, and how long it is. "addons" in front can be left out. Nothing when there is none. Throws std::runtime_error when it
    /// can't be read.
    [[nodiscard]] std::optional<std::vector<char>> read(std::string_view place) const;
    [[nodiscard]] std::optional<std::uint64_t> size(std::string_view place) const;

    /// The places of all files in this folder and the folders in it: "animations", "animations\roadster", or "addons\roadster" for all that is in an
    /// add-on; "addons" in front can be left out. The base comes first, then the add-ons by their names. Empty: all there are. What is switched off
    /// with a _ in front of its name isn't among them.
    [[nodiscard]] std::vector<std::string> list(std::string_view folder) const;

    /// What this add-on is called in the tree. Empty when it isn't in there.
    [[nodiscard]] std::string nameOf(const std::filesystem::path& place) const;

    /// The name of the add-on that the file at a place belongs to. Empty for one of the base, and nothing when there is no such file.
    [[nodiscard]] std::optional<std::string> ownerOf(std::string_view place) const;

private:
    /// Where a place in the tree really is.
    struct Real {
        std::string place;            ///< as it is written
        const Mount* mount = nullptr; ///< null: in the base
        std::string file;             ///< in the add-on
        std::filesystem::path onDisk; ///< in the base
    };
    [[nodiscard]] std::optional<Real> at(std::string_view place) const;
    [[nodiscard]] std::optional<Real> look(std::string_view place) const; ///< also without "addons" in front
    [[nodiscard]] const Mount* mountCalled(std::string_view name) const;
    /// All files of the base in this folder.
    [[nodiscard]] std::vector<std::string> ofBase(std::string_view folder) const;

    std::vector<Mount> m_mounts; ///< by their names
    std::vector<Base> m_bases;   ///< the deepest ones first
};

} // namespace addon
