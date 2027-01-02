#pragma once
// A car on its way to another PC. It takes a few files to see, feel and hear it there (CarFiles.hpp), and they go in two steps. First comes the package:
// one block of bytes with everything that is small, and a list of the rest. It is there in no time, and with it the game knows the car. The 3D models
// follow one by one, as files. They are nearly all of it.

#include <array>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace addon {

class PieceReader;

/// SHA-256. The same car has the same one on every PC, and nothing else has it.
using Hash = std::array<std::uint8_t, 32>;

Hash hashOf(std::span<const char> data);
/// Of a whole file.
Hash hashOf(PieceReader& file);

/// The first digits of it, for names of folders.
std::string shortText(const Hash& hash);

/// A file that comes after the package.
struct LateFile {
    std::string name; ///< models\vehicles\roadster.model
    std::uint32_t size = 0;
    Hash hash{};
};

struct Package {
    std::vector<char> bytes;
    std::vector<LateFile> late;

    std::uint64_t total() const; ///< bytes of all of it
};

/// Throws std::runtime_error when the add-on can't be read, or when another PC wouldn't take it.
Package makePackage(const std::filesystem::path& addOn);

/// A file with data that the game reads from memory.
struct DataPack {
    std::string file;
    std::vector<char> bytes;
};

/// The car of another player: here to be seen, not to stay.
struct Visitor {
    std::filesystem::path folder; ///< its files, which the game reads from there
    std::vector<DataPack> packs;  ///< what the game has to know about it. This is nowhere on the disk
    std::vector<LateFile> late;   ///< these are in the folder already, but there is nothing in them yet
};

/// Writes the files into a folder, in the place of older ones. Every file is checked first (checkCarFile). Throws std::runtime_error when there is
/// anything in the package that isn't a part of a car, or when all of it together would have more than `most` bytes.
Visitor unpackPackage(std::span<const char> package, const std::filesystem::path& folder, std::uint64_t most);

} // namespace addon
