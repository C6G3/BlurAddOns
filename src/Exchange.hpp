#pragma once
// Lets the PCs in a local network see, feel and hear each other's add-on cars.
//
// Every PC tells the others which add-on cars its players drive: at once when somebody takes another one, and once a second. A PC that hasn't got such a
// car asks for it, first for its package, which is small, and then for one big file after the other (Package.hpp). Nobody gets anything he hasn't asked
// for. When nobody drives the car any more, its files are deleted. All of it goes through one UDP port, on a thread of its own. This part knows nothing of
// the game: Lan.cpp tells it who plays, and brings cars that have arrived into the game.

#include "Package.hpp"

#include <array>
#include <chrono>
#include <compare>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace addon {

class ComingFiles;

/// A PC in the network.
struct Address {
    std::array<std::uint8_t, 4> ip{};
    std::uint16_t port = 0;

    auto operator<=>(const Address&) const = default;
};

/// Which add-on car somebody drives.
struct DrivenCar {
    std::uint8_t player = 0; ///< his number in the session, the same on every PC
    std::uint64_t user = 0;  ///< who he is, as a number
    int car = 0;             ///< the number of the car
    int standIn = 0;         ///< the car of the game that stands for it where it isn't known
    std::string name;        ///< of the add-on
    std::string title;       ///< what the car is called in the menus

    // His PC says this about it.
    bool isPacked = false;   ///< otherwise it is about to be, and the next ones are still missing
    Hash hash{};             ///< of its package
    std::uint32_t size = 0;  ///< of its package; 0: others only see the stand-in
    std::uint64_t total = 0; ///< of everything it takes to see it

    bool operator==(const DrivenCar&) const = default;
};

class Exchange {
public:
    struct Options {
        Address here;                                      ///< the port to use, and 0.0.0.0 for all networks of this PC
        std::map<std::string, std::filesystem::path> ours; ///< the add-ons here that others may see: their names, and where they are
        std::uint32_t maxSize = 0;                         ///< bytes
        bool send = true;
        bool receive = true;
        std::chrono::milliseconds keepFor{60'000}; ///< the files of a car that nobody drives any more: he may take it again
    };

    /// `coming` hears which files are here and which aren't. Throws std::runtime_error when the port can't be used.
    Exchange(Options options, ComingFiles& coming);
    ~Exchange();

    enum class Stage {
        Lobby,
        Loading, ///< a race: files still come
        Race     ///< nothing big goes through the network
    };
    /// What goes on here. `others`: where the other players' PCs may be. `ours`: what is driven here, without what his PC says about it.
    void update(std::vector<Address> others, std::vector<DrivenCar> ours, Stage stage);

    /// What the others drive, as far as they have said so lately.
    std::vector<DrivenCar> theirs() const;

    /// The package of a car of theirs, unpacked into this folder, once it is here and has been checked. Asking for one that isn't is what brings it. One
    /// gets it once.
    std::optional<Visitor> visitor(const DrivenCar& car, const std::filesystem::path& folder);

    /// The big files of a visitor.
    struct Wish {
        Hash car{};                   ///< its package
        std::filesystem::path folder; ///< as in Visitor
        std::vector<LateFile> files;  ///< what is needed first comes first
        std::vector<LateFile> others; ///< these only come when the game wants to open them
    };
    /// Everything that is to be here, until it says something else.
    void wish(std::vector<Wish> wishes);
    /// Whether its files are here. (Not the others.)
    bool isHere(const Wish& wish) const;

    enum class Contact { None, OtherVersion, Good };
    /// Whether the plugin on a PC with one of these addresses has said something lately.
    Contact contactWith(std::span<const Address> places) const;

    /// For the tests: loses this share of all packets.
    void loseSome(double share);

private:
    class Worker;
    std::unique_ptr<Worker> m_worker;
};

} // namespace addon
