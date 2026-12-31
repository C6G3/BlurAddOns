#include "Source.hpp"

#include "Text.hpp"

#include <algorithm>
#include <fstream>
#include <stdexcept>

namespace addon {

Source::Source(const std::filesystem::path& place) : m_place(place)
{
    std::error_code ignored;
    if (compareNoCase(place.extension().string(), ".bin") == 0) { // nothing but data
        m_place = place.parent_path();
        m_files = {place.filename().string()};
        return;
    }
    if (!std::filesystem::is_directory(place, ignored)) {
        m_archive.emplace(place);
        for (const PakFile::Entry& entry : m_archive->entries())
            m_files.push_back(entry.path);
        return;
    }
    for (std::filesystem::recursive_directory_iterator entry(place, ignored), end; entry != end; entry.increment(ignored)) {
        if (!switchedOn(entry->path()))
            entry.disable_recursion_pending();
        else if (!entry->is_directory(ignored))
            m_files.push_back(entry->path().lexically_relative(place).string());
    }
    std::ranges::sort(m_files);
}

/// Throws std::runtime_error when it isn't in there.
static const PakFile::Entry& entryOf(const PakFile& archive, const std::string& file)
{
    const auto entry = std::ranges::find(archive.entries(), file, &PakFile::Entry::path);
    if (entry == archive.entries().end())
        throw std::runtime_error("it has no " + file);
    return *entry;
}

std::uint64_t Source::size(const std::string& file) const { return m_archive ? entryOf(*m_archive, file).size : std::filesystem::file_size(m_place / file); }

std::vector<char> Source::read(const std::string& file)
{
    if (m_archive)
        return m_archive->read(entryOf(*m_archive, file));
    std::ifstream in(m_place / file, std::ios::binary);
    std::error_code ignored;
    std::vector<char> data(in ? static_cast<std::size_t>(std::filesystem::file_size(m_place / file, ignored)) : 0);
    if (!in.read(data.data(), static_cast<std::streamsize>(data.size())))
        throw std::runtime_error("cannot read " + file);
    return data;
}

std::optional<std::vector<char>> Source::readIfThere(std::string_view file)
{
    const auto found = std::ranges::find_if(m_files, [&](const std::string& one) { return compareNoCase(one, file) == 0; });
    return found != m_files.end() ? std::optional(read(*found)) : std::nullopt;
}

PieceReader::PieceReader(const std::filesystem::path& addOn, const std::string& file)
{
    std::error_code ignored;
    if (std::filesystem::is_directory(addOn, ignored)) {
        m_in.open(addOn / file, std::ios::binary);
        m_size = std::filesystem::file_size(addOn / file, ignored);
        if (!m_in || ignored)
            throw std::runtime_error("cannot read " + file);
        return;
    }
    m_archive.emplace(addOn);
    const PakFile::Entry& entry = entryOf(*m_archive, file);
    m_blocks = m_archive->blocksOf(entry);
    m_size = entry.size;
}

void PieceReader::load(std::uint64_t number)
{
    if (number == m_number)
        return;
    const std::uint64_t at = number * PakFile::kBlock;
    m_number = ~std::uint64_t{0}; // until it is there
    m_piece.resize(static_cast<std::size_t>(std::min<std::uint64_t>(PakFile::kBlock, m_size - at)));
    if (m_archive)
        m_archive->readBlock(m_blocks[static_cast<std::size_t>(number)], m_piece);
    else if (!m_in.seekg(static_cast<std::streamoff>(at)) || !m_in.read(m_piece.data(), static_cast<std::streamsize>(m_piece.size())))
        throw std::runtime_error("it can't be read to its end");
    m_number = number;
}

void PieceReader::read(std::uint64_t at, std::span<char> into)
{
    if (at > m_size || into.size() > m_size - at)
        throw std::runtime_error("it is shorter than that");
    while (!into.empty()) {
        load(at / PakFile::kBlock);
        const std::span<const char> part = std::span<const char>(m_piece).subspan(static_cast<std::size_t>(at % PakFile::kBlock));
        const std::size_t count = std::min(part.size(), into.size());
        std::ranges::copy(part.first(count), into.begin());
        into = into.subspan(count);
        at += count;
    }
}

bool isKind(const std::filesystem::path& file, std::string_view folder, std::string_view ending)
{
    return compareNoCase(file.parent_path().string(), folder) == 0 && compareNoCase(file.extension().string(), ending) == 0;
}

bool switchedOn(const std::filesystem::path& path) { return !path.filename().string().starts_with('_'); }

} // namespace addon
