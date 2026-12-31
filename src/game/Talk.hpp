#pragma once
// How the game sends something to the other PCs of a race once, and which car is whose there. The comments say where each thing is.

#include "game/Cars.hpp"
#include "game/Network.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>

namespace blur {

/// The grid of a race. On every PC its cars stand there in another order, so for the others a car is its number.
struct Grid {
    struct Entry {
        std::byte unknown000[0x423];
        std::uint8_t number; // 423  that of its player, or one of its own
        std::byte unknown424[0x11C];
    };
    static_assert(sizeof(Entry) == 0x540);

    std::byte unknown000[0x298];
    std::uint32_t count; // 298
    std::byte unknown29C[4];
    Entry cars[20];      // 2A0
};
static_assert(offsetof(Grid, count) == 0x298 && offsetof(Grid, cars) == 0x2A0 && offsetof(Grid::Entry, number) == 0x423);

/// The number of a car of the race, by its place in RaceCars. 0: there is none.
inline std::uint8_t numberInRace(std::size_t place)
{
    constexpr std::size_t kGridInRules = 8;
    const auto* rules = memoryAt<const std::byte*>(address::kRules);
    const auto* grid = rules != nullptr ? reinterpret_cast<const Grid*>(rules + kGridInRules) : nullptr;
    return grid != nullptr && place < std::min<std::size_t>(grid->count, std::size(grid->cars)) ? grid->cars[place].number : std::uint8_t{0};
}

/// Something that goes to another PC once, and may get lost.
struct NetMessage {
    const void* functions;    // 00
    bool isReady;             // 04
    bool isKept;              // 05  it isn't one of these: the game sends it again until it has arrived
    bool hasHead;             // 06
    bool isComplete;          // 07
    std::byte* bytes;         // 08  how many follow, less 2; the sender's number and 2 bits; its kind. Then what it says
    std::uint16_t room, size; // 0C
    std::uint16_t read;       // 10
    int state;                // 14  0: nobody reads or writes it
};
static_assert(sizeof(NetMessage) == 0x18 && offsetof(NetMessage, bytes) == 0x08 && offsetof(NetMessage, size) == 0x0E && offsetof(NetMessage, state) == 0x14);

inline constexpr std::size_t kNetHead = 4, kNetMost = 0x200; ///< bytes

/// What it says, without its head.
inline std::span<const std::byte> contentOf(const NetMessage& message)
{
    const bool isPlain = message.isReady && !message.isKept && message.hasHead && message.bytes != nullptr && message.size >= kNetHead;
    return isPlain ? std::span<const std::byte>(message.bytes + kNetHead, message.size - kNetHead) : std::span<const std::byte>();
}

/// Sends something to a player the way the game sends him how its cars move. False: he isn't connected.
inline bool send(Player& player, std::uint8_t kind, std::uint8_t sender, std::span<const std::byte> content)
{
    std::array<std::byte, kNetHead + kNetMost> bytes;
    void* const network = memoryAt<void*>(address::kNetwork);
    if (network == nullptr || content.size() > kNetMost)
        return false;
    const auto size = static_cast<std::uint16_t>(kNetHead + content.size()), follow = static_cast<std::uint16_t>(size - 2);
    std::memcpy(bytes.data(), &follow, sizeof(follow));
    bytes[2] = static_cast<std::byte>((sender & 0x3F) << 2);
    bytes[3] = static_cast<std::byte>(kind);
    std::memcpy(bytes.data() + kNetHead, content.data(), content.size());
    const NetMessage message{nullptr, true, false, true, true, bytes.data(), static_cast<std::uint16_t>(bytes.size()), size, 0, 0};
    constexpr bool kOfTheParty = false;
    return reinterpret_cast<bool(__thiscall*)(Player*, const NetMessage*, bool, void*)>(address::kSendOnce)(&player, &message, kOfTheParty, network);
}

/// To everybody else in this race over the players' own network. Nothing happens without one.
inline void sendToOthers(std::uint8_t kind, std::span<const std::byte> content)
{
    const Session* const all = isLan() ? session() : nullptr;
    if (all == nullptr)
        return;
    constexpr int kMost = 64; // the list is never that long
    std::uint8_t own = 0;
    int count = 0;
    for (const Player* player = all->first; player != nullptr && own == 0 && count < kMost; player = player->next, ++count)
        own = player->isHere() && !player->isSecond ? player->number : std::uint8_t{0};
    count = 0;
    for (Player* player = all->first; player != nullptr && count < kMost; player = player->next, ++count)
        if (!player->isHere() && player->state != Player::kGone && !player->isSecond)
            send(*player, kind, own, content);
}

} // namespace blur
