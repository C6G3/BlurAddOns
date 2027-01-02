#include "FileTree.hpp"

#include "Log.hpp"
#include "Source.hpp"
#include "SettingsTree.hpp"
#include "Text.hpp"

#include <algorithm>
#include <exception>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <utility>

namespace addon {
namespace {

using settings::takeUntil;
using settings::trimmed;

constexpr char kInto = '\\'; ///< between the folders
constexpr std::string_view kAddOns = "addons"; ///< below this each add-on is as it is

/// With \ between the folders. Empty when it would lead out of the tree, or when it isn't the only way to write the name: Windows takes no notice of
/// dots and blanks at the end of one.
std::string plain(std::string_view name)
{
    std::string path(trimmed(name));
    std::ranges::replace(path, '/', kInto);
    while (path.starts_with(kInto))
        path.erase(0, 1);
    while (path.ends_with(kInto))
        path.pop_back();
    std::string_view rest = path;
    while (!rest.empty())
        if (const std::string_view part = takeUntil(rest, kInto);
            part.empty() || part.ends_with('.') || part.ends_with(' ') || part.find_first_of(":*?\"<>|") != std::string_view::npos)
            return {};
    return path;
}

/// One path behind the other.
std::string joined(std::string_view a, std::string_view b) { return std::string(a) + kInto + std::string(b); }

/// What comes behind `folder` in `path`; nothing when it isn't in there.
std::optional<std::string_view> behind(std::string_view folder, std::string_view path)
{
    if (path.size() <= folder.size() + 1 || path[folder.size()] != kInto || compareNoCase(path.substr(0, folder.size()), folder) != 0)
        return std::nullopt;
    return path.substr(folder.size() + 1);
}

/// Whether a file or a folder on the way to it is switched off.
bool isOff(std::string_view path)
{
    while (!path.empty())
        if (takeUntil(path, kInto).starts_with('_'))
            return true;
    return false;
}

/// The one place that a file of an add-on has: its folder comes first, and one in no folder is below "addons".
std::string placeOf(const Mount& mount, std::string_view file)
{
    std::string_view rest = file;
    const std::string_view kind = takeUntil(rest, kInto);
    return rest.empty() || compareNoCase(kind, kAddOns) == 0 ? joined(kAddOns, joined(mount.name(), file)) : joined(kind, joined(mount.name(), rest));
}

/// All of a file on the disk.
std::vector<char> contentOf(const std::filesystem::path& file)
{
    std::ifstream in(file, std::ios::binary | std::ios::ate);
    std::vector<char> content(in ? static_cast<std::size_t>(in.tellg()) : 0);
    if (!in || !in.seekg(0) || !in.read(content.data(), static_cast<std::streamsize>(content.size())))
        throw std::runtime_error("it can't be opened");
    return content;
}

} // namespace

bool isTreeFolder(std::string_view place)
{
    std::string_view rest = place;
    return !place.empty() && plain(place) == place && !isOff(place) && compareNoCase(takeUntil(rest, kInto), kAddOns) != 0;
}

// An add-on ------------------------------------------------------------------------------------

Mount::Mount(std::string name, std::filesystem::path place) : m_name(std::move(name)), m_place(std::move(place))
{
    std::error_code ignored;
    m_isFolder = std::filesystem::is_directory(m_place, ignored);
    if (!m_isFolder)
        m_files = Source(m_place).files();
}

std::string Mount::usualName(const std::filesystem::path& place)
{
    std::error_code ignored;
    return (std::filesystem::is_directory(place, ignored) ? place.filename() : place.stem()).string();
}

bool Mount::isName(std::string_view name) { return !name.empty() && name.size() <= 60 && !name.starts_with('_') && name.find(kInto) == std::string_view::npos && plain(name) == name; }

bool Mount::isCalled(std::string_view name) const
{
    return compareNoCase(m_name, name) == 0 || compareNoCase(m_place.filename().string(), name) == 0 || compareNoCase(usualName(m_place), name) == 0;
}

std::optional<std::string> Mount::find(std::string_view file) const
{
    if (isOff(file))
        return std::nullopt;
    if (m_isFolder) {
        std::error_code ignored;
        return std::filesystem::is_regular_file(m_place / file, ignored) ? std::optional<std::string>(file) : std::nullopt;
    }
    const auto found = std::ranges::find_if(m_files, [&](const std::string& one) { return compareNoCase(one, file) == 0; });
    return found != m_files.end() ? std::optional(*found) : std::nullopt;
}

std::vector<std::string> Mount::files() const { return m_isFolder ? Source(m_place).files() : m_files; }

std::uint64_t Mount::size(const std::string& file) const { return m_isFolder ? std::filesystem::file_size(m_place / file) : Source(m_place).size(file); }

std::vector<char> Mount::read(const std::string& file) const { return m_isFolder ? contentOf(m_place / file) : Source(m_place).read(file); }

std::vector<Mount> mounted(const std::vector<Candidate>& candidates)
{
    std::vector<Mount> mounts;
    const auto isTaken = [&mounts](const std::string& name) {
        return std::ranges::any_of(mounts, [&](const Mount& mount) { return compareNoCase(mount.name(), name) == 0; });
    };
    for (const auto& [label, place, id] : candidates) {
        const std::string usual = Mount::usualName(place);
        std::string name = usual;
        if (!id.empty() && !Mount::isName(id))
            warning("Add-on {}: its id \"{}\" can't be a name. It is called {} in the shared folders.", label, id, usual);
        else if (!id.empty() && isTaken(id))
            warning("Add-on {}: another one has the id \"{}\" already. It is called {} in the shared folders.", label, id, usual);
        else if (!id.empty())
            name = id;
        if (isTaken(name)) {
            warning("Add-on {}: another one is called {} already. Its files are not in the shared folders.", label, name);
            continue;
        }
        try {
            mounts.emplace_back(std::move(name), place);
        } catch (const std::exception& error) {
            warning("Add-on {}: its files are not in the shared folders: {}.", label, error.what());
        }
    }
    return mounts;
}

// All of them ----------------------------------------------------------------------------------

FileTree::FileTree(std::vector<Mount> mounts, std::vector<Base> bases) : m_mounts(std::move(mounts)), m_bases(std::move(bases))
{
    std::ranges::stable_sort(m_mounts, [](const Mount& a, const Mount& b) { return compareNoCase(a.name(), b.name()) < 0; });
    std::ranges::stable_sort(m_bases, [](const Base& a, const Base& b) { return a.where.size() > b.where.size(); });
}

const Mount* FileTree::mountCalled(std::string_view name) const
{
    if (name.empty())
        return nullptr;
    const auto byName = std::ranges::find_if(m_mounts, [&](const Mount& mount) { return compareNoCase(mount.name(), name) == 0; });
    const auto found = byName != m_mounts.end() ? byName : std::ranges::find_if(m_mounts, [&](const Mount& mount) { return mount.isCalled(name); });
    return found != m_mounts.end() ? &*found : nullptr;
}

std::optional<FileTree::Real> FileTree::at(std::string_view place) const
{
    std::string_view rest = place;
    const std::string kind(takeUntil(rest, kInto));
    const std::string_view name = takeUntil(rest, kInto);
    const bool isWhole = compareNoCase(kind, kAddOns) == 0;
    if (const Mount* mount = !rest.empty() ? mountCalled(name) : nullptr)
        if (const std::optional<std::string> file = mount->find(isWhole ? std::string(rest) : joined(kind, rest)))
            return Real{isWhole ? placeOf(*mount, *file) : joined(kind, joined(mount->name(), file->substr(kind.size() + 1))), mount, *file, {}};
    for (const Base& base : m_bases)
        if (const auto file = behind(base.where, place)) {
            std::error_code ignored;
            if (const std::filesystem::path onDisk = base.folder / *file; std::filesystem::is_regular_file(onDisk, ignored))
                return Real{joined(base.where, *file), nullptr, {}, onDisk};
        }
    return std::nullopt;
}

std::optional<FileTree::Real> FileTree::look(std::string_view place) const
{
    std::optional<Real> found = at(place);
    return found ? found : at(joined(kAddOns, place));
}

std::optional<std::string> FileTree::find(std::string_view own, std::string_view kind, std::string_view name) const
{
    const std::string wanted = plain(name), folder = plain(kind);
    if (wanted.empty() || (folder.empty() && !trimmed(kind).empty()))
        return std::nullopt;
    constexpr std::string_view kSlashes = "\\/";
    const bool isFromTheTop = trimmed(name).find_first_of(kSlashes) == 0;
    std::vector<std::string> places;
    const Mount* mount = isFromTheTop ? nullptr : mountCalled(own);
    if (const std::optional<Real> asking = !isFromTheTop && own.find_first_of(kSlashes) != std::string_view::npos ? look(plain(own)) : std::nullopt) {
        places.push_back(joined(asking->place.substr(0, asking->place.rfind(kInto)), wanted));
        mount = asking->mount;
    }
    if (mount != nullptr) {
        const std::string addOn = joined(kAddOns, mount->name());
        if (!folder.empty())
            places.push_back(joined(addOn, joined(folder, wanted)));
        places.push_back(joined(addOn, wanted));
    }
    if (!folder.empty() && !behind(folder, wanted))
        places.push_back(joined(folder, wanted));
    places.push_back(wanted);
    places.push_back(joined(kAddOns, wanted));
    for (const std::string& place : places)
        if (std::optional<Real> found = at(place))
            return std::move(found->place);
    return std::nullopt;
}

std::optional<std::vector<char>> FileTree::read(std::string_view place) const
{
    const std::optional<Real> real = look(plain(place));
    return real ? std::optional(real->mount != nullptr ? real->mount->read(real->file) : contentOf(real->onDisk)) : std::nullopt;
}

std::optional<std::uint64_t> FileTree::size(std::string_view place) const
{
    const std::optional<Real> real = look(plain(place));
    return real ? std::optional(real->mount != nullptr ? real->mount->size(real->file) : std::filesystem::file_size(real->onDisk)) : std::nullopt;
}

std::vector<std::string> FileTree::ofBase(std::string_view folder) const
{
    std::vector<std::string> all;
    for (const Base& base : m_bases) {
        if (!folder.empty() && compareNoCase(base.where, folder) != 0 && !behind(folder, base.where) && !behind(base.where, folder))
            continue;
        std::vector<std::string> here;
        std::error_code ignored;
        for (std::filesystem::recursive_directory_iterator entry(base.folder, ignored), end; entry != end; entry.increment(ignored)) {
            if (!switchedOn(entry->path()))
                entry.disable_recursion_pending();
            else if (entry->is_regular_file(ignored))
                here.push_back(joined(base.where, entry->path().lexically_relative(base.folder).string()));
        }
        std::ranges::sort(here);
        for (std::string& place : here) // (a place counts once: an add-on can have it, too, or a folder that is mounted further down)
            if (const std::optional<Real> real = folder.empty() || behind(folder, place) ? at(place) : std::nullopt;
                real && real->onDisk == base.folder / *behind(base.where, place))
                all.push_back(std::move(place));
    }
    return all;
}

std::vector<std::string> FileTree::list(std::string_view folder) const
{
    const std::string wanted = plain(folder);
    if (wanted.empty() && !trimmed(folder).empty())
        return {};
    std::string_view rest = wanted;
    const std::string kind(takeUntil(rest, kInto));
    const bool isWhole = wanted.empty() || compareNoCase(kind, kAddOns) == 0;
    std::vector<std::string> all = ofBase(wanted);
    for (const Mount& mount : m_mounts) {
        std::vector<std::string> files;
        try {
            files = mount.files();
        } catch (const std::exception&) { // the log has it already, from when the add-on was loaded
            continue;
        }
        for (const std::string& file : files) {
            const std::optional<std::string_view> inKind = isWhole ? std::optional<std::string_view>(file) : behind(kind, file);
            std::string place = inKind ? joined(isWhole ? kAddOns : std::string_view(kind), joined(mount.name(), *inKind)) : std::string();
            if (inKind && (wanted.empty() || behind(wanted, place)))
                all.push_back(std::move(place));
        }
    }
    return !all.empty() || isWhole || mountCalled(kind) == nullptr ? all : list(joined(kAddOns, wanted));
}

std::optional<std::string> FileTree::ownerOf(std::string_view place) const
{
    const std::optional<Real> real = look(plain(place));
    return real ? std::optional(real->mount != nullptr ? real->mount->name() : std::string()) : std::nullopt;
}

std::string FileTree::nameOf(const std::filesystem::path& place) const
{
    const auto found = std::ranges::find(m_mounts, place, &Mount::place);
    return found != m_mounts.end() ? found->name() : std::string();
}

} // namespace addon
