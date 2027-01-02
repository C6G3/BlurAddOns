#pragma once
// Reads an archive of Blur (.pak) that tools/make_pak.py made: what is in it, and its data packs. Models,
// pictures and texts are read by the game itself.

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <vector>

namespace addon {

class PakFile {
public:
    struct Entry {
        std::string path; ///< models\vehicles\roadster.model
        std::uint64_t place;
        std::uint32_t size;
        std::uint32_t packedSize;
    };

    /// Throws std::runtime_error when it isn't such an archive.
    explicit PakFile(const std::filesystem::path& file);

    [[nodiscard]] const std::vector<Entry>& entries() const { return m_entries; }
    [[nodiscard]] std::vector<char> read(const Entry& entry);

    /// A file is packed in blocks of this size; only the last one can be shorter. So one can also have it block by block: where each of them is, and
    /// what is in it.
    static constexpr std::uint32_t kBlock = 0x10000;
    [[nodiscard]] std::vector<std::uint64_t> blocksOf(const Entry& entry);
    void readBlock(std::uint64_t place, std::span<char> block);

private:
    [[nodiscard]] std::vector<char> bytes(std::uint64_t place, std::uint64_t count);

    std::ifstream m_in;
    std::uint64_t m_length = 0;
    std::vector<Entry> m_entries;
};

} // namespace addon
