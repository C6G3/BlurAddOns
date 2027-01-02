#pragma once
// The files of an add-on, whether it is a folder, an archive (.pak) or a single data pack (.bin).

#include "PakFile.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace addon {

class Source {
public:
    /// Throws std::runtime_error when it can't be read.
    explicit Source(const std::filesystem::path& place);

    /// Folder and name of every file, sorted: roadster.bin, models\vehicles\roadster.model... What starts with _ is
    /// switched off and not among them.
    [[nodiscard]] const std::vector<std::string>& files() const { return m_files; }

    /// How long a file is. These two throw std::runtime_error when it can't be read.
    [[nodiscard]] std::uint64_t size(const std::string& file) const;
    [[nodiscard]] std::vector<char> read(const std::string& file);

    /// The same for a file that doesn't have to be there. Upper and lower case are the same.
    [[nodiscard]] std::optional<std::vector<char>> readIfThere(std::string_view file);

    [[nodiscard]] bool isArchive() const { return m_archive.has_value(); }

private:
    std::filesystem::path m_place;
    std::optional<PakFile> m_archive;
    std::vector<std::string> m_files;
};

/// Reads one file of an add-on piece by piece, so that a big one doesn't have to be in memory as a whole.
class PieceReader {
public:
    /// Throws std::runtime_error when it can't be read, as read() does.
    PieceReader(const std::filesystem::path& addOn, const std::string& file);

    [[nodiscard]] std::uint64_t size() const { return m_size; }
    /// What stands from `at` on, as much as there is room for. Quick when it goes on where the last one has ended.
    void read(std::uint64_t at, std::span<char> into);

private:
    void load(std::uint64_t number);

    std::ifstream m_in; ///< in a folder
    std::optional<PakFile> m_archive;
    std::vector<std::uint64_t> m_blocks; ///< in the archive
    std::uint64_t m_size = 0;
    std::vector<char> m_piece; ///< the one that was read last
    std::uint64_t m_number = ~std::uint64_t{0};
};

/// Whether a file lies in this folder ("": in none) and has this ending.
bool isKind(const std::filesystem::path& file, std::string_view folder, std::string_view ending);

/// As with scripts, a name that starts with _ is switched off.
bool switchedOn(const std::filesystem::path& path);

} // namespace addon
