#include "Lan.hpp"

#include "AddOns.hpp"
#include "Exchange.hpp"
#include "Hook.hpp"
#include "Log.hpp"
#include "Source.hpp"
#include "Text.hpp"
#include "WaitForFiles.hpp"
#include "game/Addresses.hpp"
#include "game/Network.hpp"

#include <windows.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace addon {
namespace {

using blur::memoryAt;

/// What others see in the place of an add-on car.
struct StandIn {
    int car = 0;
    std::uint8_t content = 0;
};

/// The car of another player that is in the game. What the game has heard of it stays until the end; its 3D models only while somebody drives it.
struct Guest {
    std::filesystem::path folder;
    std::vector<int> cars;
    Hash hash{}; ///< of the package it came with
    std::vector<LateFile> late;
};

Settings g_settings;
std::unique_ptr<Exchange> g_exchange; ///< only while there is a LAN session
bool g_noExchange = false;            ///< it couldn't be opened; others see stand-ins then
std::vector<Guest> g_guests;
std::set<Hash> g_tried;               ///< packages that were brought into the game, or couldn't be
std::set<std::string> g_told;         ///< what the player has been told in this session
std::map<std::uint64_t, ULONGLONG> g_met; ///< since when the others are in this session, by their numbers

/// An add-on car in the lobby. The game itself only knows its stand-in there.
struct Shown {
    int standIn = 0;
    std::u16string title;
};
std::map<int, Shown> g_shown; ///< by the number of the player. Only for the thread that runs the menus

std::mutex g_mutex; // for the next two: messages may be written on another thread
std::map<int, StandIn> g_standIns;
std::size_t g_addOnsSeen = 0;

// Stand-ins --------------------------------------------------------------------------------------

std::span<const blur::Car* const> allCars()
{
    return {memoryAt<const blur::Car* const*>(blur::address::kCars), static_cast<std::size_t>(memoryAt<int>(blur::address::kCarCount))};
}

/// The car that its BlurAddOns.json names, or else the first one of the game in the same class.
StandIn standInFor(const AddOn& addOn, const blur::Car& car)
{
    const auto isOurs = [](const blur::Car* one) {
        return std::ranges::any_of(addOns(), [&](const AddOn& other) { return std::ranges::find(other.cars, one->number) != other.cars.end(); });
    };
    const blur::Car* sameClass = nullptr;
    const blur::Car* any = nullptr;
    for (const blur::Car* one : allCars()) {
        if (isOurs(one))
            continue;
        if (!addOn.standIn.empty() && compareNoCase(one->name, addOn.standIn) == 0)
            return {one->number, one->content};
        if (one->content != 0) // others may not have it
            continue;
        if (any == nullptr)
            any = one;
        if (sameClass == nullptr && one->carClass == car.carClass)
            sameClass = one;
    }
    const blur::Car* found = sameClass != nullptr ? sameClass : any;
    return found != nullptr ? StandIn{found->number, found->content} : StandIn{};
}

/// To be called on the thread that runs the menus, after add-ons have come into the game.
void findStandIns()
{
    const std::scoped_lock lock(g_mutex);
    for (; g_addOnsSeen < addOns().size(); ++g_addOnsSeen) {
        const AddOn& addOn = addOns()[g_addOnsSeen];
        for (const int number : addOn.cars)
            if (const blur::Car* car = blur::findCar(number))
                g_standIns.try_emplace(number, standInFor(addOn, *car));
    }
}

std::map<int, StandIn> standIns()
{
    const std::scoped_lock lock(g_mutex);
    return g_standIns;
}

int standInOf(int car)
{
    const std::scoped_lock lock(g_mutex);
    const auto found = g_standIns.find(car);
    return found != g_standIns.end() ? found->second.car : 0;
}

bool isAddOnCar(int car)
{
    const std::scoped_lock lock(g_mutex);
    return g_standIns.contains(car);
}

void setCar(blur::CarChoice& choice, int car, std::uint8_t content)
{
    choice.car = car;
    choice.content = static_cast<std::uint16_t>((choice.content & 0x8000) | content);
}

// Players ----------------------------------------------------------------------------------------

/// A number for who somebody is. His number in the session alone would do, if there was only one session in the network. (It stops after
/// the first letter: names have two bytes for each, and the second one is 0. The PCs of a session have to agree about it, whichever version
/// they have, so it stays that way.)
std::uint64_t numberOf(const blur::UserInfo& user)
{
    std::uint64_t number = 0xCBF29CE484222325; // FNV-1a
    for (std::size_t i = blur::Player::kNameInUser; i < sizeof(user.bytes) && user.bytes[i] != 0; ++i)
        number = (number ^ user.bytes[i]) * 0x100000001B3;
    return number;
}

template <class Action>
void forEachPlayer(Action action)
{
    const blur::Session* session = blur::session();
    if (session == nullptr)
        return;
    int left = session->count;
    for (const blur::Player* player = session->first; player != nullptr && left > 0; player = player->next, --left)
        action(*player);
}

const blur::Player* playerWith(std::uint8_t number)
{
    const blur::Player* found = nullptr;
    forEachPlayer([&](const blur::Player& player) {
        if (player.number == number && player.state != blur::Player::kGone)
            found = &player;
    });
    return found;
}

/// The name of whoever drives this, or nothing when he isn't in our session.
std::string driverOf(const DrivenCar& car)
{
    const blur::Player* player = playerWith(car.player);
    return player != nullptr && !player->isHere() && numberOf(player->user) == car.user ? utf8(player->name()) : "";
}

// Patience ---------------------------------------------------------------------------------------

/// One of the game's times until it gives up somebody who says nothing.
struct Patience {
    std::uintptr_t place;
    float usual = 0; ///< seconds: what stood there at first

    void set(float seconds) const
    {
        DWORD before = 0;
        void* const target = reinterpret_cast<void*>(place);
        if (usual == 0 || memoryAt<float>(place) == seconds || VirtualProtect(target, sizeof(seconds), PAGE_READWRITE, &before) == FALSE)
            return;
        std::memcpy(target, &seconds, sizeof(seconds));
        VirtualProtect(target, sizeof(seconds), before, &before);
    }
};

Patience g_patience[] = {{blur::address::kPatienceOfHost}, {blur::address::kPatienceOfOthers}};

void learnPatience()
{
    for (Patience& one : g_patience)
        if (const float seconds = memoryAt<float>(one.place); seconds >= 1 && seconds <= 100)
            one.usual = seconds;
}

/// Who says nothing for 4 seconds is given up by the host, and after 6 by everybody else: "Lost connection to session". But a PC says
/// nothing either while it reads the last files of a race, and with a slow disk, or a car that is still on its way, that takes longer. So as
/// long as somebody loads, they all have more time. Online it stays as it is: there the plugin leaves the game alone.
void givePatience()
{
    constexpr float kWhileLoading = 90; // seconds: longer than the game waits for files (ComingFiles::Patience)
    bool isLoading = false;
    if (blur::isLan())
        forEachPlayer([&](const blur::Player& player) { isLoading = isLoading || player.isLoading(); });
    for (const Patience& one : g_patience)
        one.set(isLoading ? std::max(one.usual, kWhileLoading) : one.usual);
}

/// Writes something into the log, once in a session.
bool note(const std::string& text)
{
    const bool isNew = g_told.insert(text).second;
    if (isNew)
        info("LAN: {}", text);
    return isNew;
}

/// ... and shows it on the screen as well, when BlurScriptHook is there. Only for what the player can do something about: he wants to see the game.
void warn(const std::string& text)
{
    if (!note(text))
        return;
    using Notify = void(__cdecl*)(const char* text, float seconds);
    const HMODULE other = GetModuleHandleW(L"BlurScriptHook.asi");
    if (const auto notify = other != nullptr ? reinterpret_cast<Notify>(GetProcAddress(other, "BlurScriptHookNotify")) : nullptr)
        notify(text.c_str(), 6.0f);
}

// The game's functions ---------------------------------------------------------------------------

void waitForCars();

bool(__fastcall* g_writeMessage)(void* message, void*, const void* bytes, int size) = nullptr;
int(__fastcall* g_fillGrid)(void* rules, void*, void* settings, int number) = nullptr;
void(__fastcall* g_countForCar)(void* progress, void*, int car, int challenge, int amount) = nullptr;
const char16_t*(__fastcall* g_lobbyText)(blur::LobbyTexts* texts, void*, const char* name) = nullptr;

bool __fastcall onWriteMessage(void* message, void* unused, const void* bytes, int size)
{
    if (size == sizeof(blur::CarChoice) || size == sizeof(blur::RaceStart)) {
        alignas(8) char copy[sizeof(blur::RaceStart)];
        std::memcpy(copy, bytes, static_cast<std::size_t>(size));
        if (hideAddOnCars(copy, size))
            return g_writeMessage(message, unused, copy, size);
    }
    return g_writeMessage(message, unused, bytes, size);
}

int __fastcall onFillGrid(void* rules, void* unused, void* settings, int number)
{
    void* part = *reinterpret_cast<void**>(memoryAt<char*>(blur::address::kGame) + blur::address::kRaceDataOffset);
    char* data = reinterpret_cast<char*(__thiscall*)(void*)>(blur::address::kRaceData)(part);
    if (data != nullptr && *data != 0) { // there is something the host has sent, or this PC as the host
        try {
            waitForCars();
        } catch (const std::exception& error) {
            failure("LAN: {}.", error.what());
        }
        showAddOnCars(*reinterpret_cast<blur::RaceStart*>(data + 8));
    }
    return g_fillGrid(rules, unused, settings, number);
}

/// Below the name of every player in the lobby there is his car, or what he does. An add-on car of somebody else would have the name of its stand-in.
const char16_t* __fastcall onLobbyText(blur::LobbyTexts* texts, void* unused, const char* name)
{
    constexpr std::string_view kInfo = "PLAYER_INFO"; // and then his number
    const char16_t* const text = g_lobbyText(texts, unused, name);
    if (g_shown.empty() || text != texts->text || name == nullptr || !std::string_view(name).starts_with(kInfo))
        return text;
    const auto shown = g_shown.find(std::atoi(name + kInfo.size()));
    const blur::Car* const standIn = shown != g_shown.end() ? blur::findCar(shown->second.standIn) : nullptr;
    if (standIn != nullptr && std::u16string_view(text) == blur::titleOf(*standIn)) {
        const std::size_t length = shown->second.title.copy(texts->text, std::size(texts->text) - 1);
        texts->text[length] = 0;
    }
    return text;
}

/// The game has challenges only for its own cars, and crashes when it looks for those of another one.
void __fastcall onCountForCar(void* progress, void* unused, int car, int challenge, int amount)
{
    if (!isAddOnCar(car))
        g_countForCar(progress, unused, car, challenge, amount);
}

std::unique_ptr<Exchange> openExchange()
{
    std::map<std::string, std::filesystem::path> ours; // for the thread of the exchange, so it's a copy
    for (const AddOn& addOn : addOns())
        if (addOn.shared && !addOn.received)
            ours.emplace(addOn.name, addOn.place);
    return std::make_unique<Exchange>(
        Exchange::Options{.here = {g_settings.network, g_settings.port}, .ours = std::move(ours), .maxSize = g_settings.maxSize, .send = g_settings.send, .receive = g_settings.receive}, comingFiles());
}

// The cars of others -----------------------------------------------------------------------------

Guest* guestWith(int car)
{
    const auto found = std::ranges::find_if(g_guests, [&](const Guest& guest) { return std::ranges::find(guest.cars, car) != guest.cars.end(); });
    return found != g_guests.end() ? &*found : nullptr;
}

double megabytes(std::uint64_t bytes) { return static_cast<double>(bytes) / 1048576; }

/// What a car of others is called in what the player is told.
const std::string& titleOf(const DrivenCar& car) { return !car.title.empty() ? car.title : car.name; }

/// ... and the one of an add-on here, as the menus have it.
std::string titleOf(const blur::Car& car, const AddOn& addOn)
{
    const std::string title = utf8(blur::titleOf(car));
    return !title.empty() ? title : addOn.place.stem().string();
}

/// Which files the car needs, and in which order the game opens them. The rest of its add-on only comes when the game asks for it: the 3D models of the
/// other cars in there, and sounds for whoever drives this one himself.
Exchange::Wish wishFor(const Guest& guest, int number)
{
    const auto isModelOf = [](const LateFile& file, int car) {
        const blur::Car* one = blur::findCar(car);
        return one != nullptr && isKind(file.name, "models\\vehicles", ".model") && compareNoCase(std::filesystem::path(file.name).stem().string(), one->name) == 0;
    };
    const auto rank = [&](const LateFile& file) {
        return isModelOf(file, number) ? 0 : isKind(file.name, "models\\vehicles", ".model") ? 1 : isKind(file.name, "models\\vehicles\\wheels", ".model") ? 2 : 3;
    };
    Exchange::Wish wish{.car = guest.hash, .folder = guest.folder, .files = {}, .others = {}};
    for (const LateFile& file : guest.late) {
        const bool isOfOther = !isModelOf(file, number) && std::ranges::any_of(guest.cars, [&](int other) { return isModelOf(file, other); });
        (isOfOther || isKind(file.name, "audio", ".baf") ? wish.others : wish.files).push_back(file);
    }
    std::ranges::stable_sort(wish.files, {}, rank);
    return wish;
}

/// Whether this PC still has to hear more about the car before it can show it.
bool isOnItsWay(const DrivenCar& car)
{
    if (driverOf(car).empty() || !g_settings.receive || g_tried.contains(car.hash))
        return false;
    const Guest* guest = guestWith(car.car);
    const bool isKnown = guest != nullptr ? guest->hash == car.hash : blur::findCar(car.car) != nullptr;
    return !isKnown && (!car.isPacked || (car.size > 0 && car.total <= g_settings.maxSize));
}

/// The package of a car is here: the game hears of it.
void receive(const DrivenCar& car, const std::string& driver, Visitor visitor, Guest* guest)
{
    g_tried.insert(car.hash);
    if (guest != nullptr) {
        info("LAN: {} has changed \"{}\" since it was here. You see its new 3D models, and the rest of it after the next start of Blur.", driver, car.name);
        guest->hash = car.hash;
        guest->late = std::move(visitor.late);
        return;
    }
    Guest fresh{.folder = visitor.folder, .cars = {}, .hash = car.hash, .late = visitor.late};
    if (!loadVisitor(std::move(visitor)))
        return;
    fresh.cars = addOns().back().cars;
    if (const blur::Car* standIn = blur::findCar(car.standIn)) { // the same as on his PC
        setStandIn(fresh.folder, standIn->name);
        const std::scoped_lock lock(g_mutex);
        g_standIns.try_emplace(car.car, StandIn{standIn->number, standIn->content});
    }
    findStandIns();
    g_guests.push_back(std::move(fresh));
}

/// Brings the car of another player into the game, or asks his PC for it first.
void bring(const DrivenCar& car)
{
    const std::string driver = driverOf(car);
    if (driver.empty())
        return;
    Guest* const guest = guestWith(car.car);
    if (guest == nullptr && blur::findCar(car.car) != nullptr) // it is on this PC, too
        return;
    if (guest != nullptr && guest->hash == car.hash) {
        if (g_exchange->isHere(wishFor(*guest, car.car)))
            note(std::format("\"{}\" of {} is here", titleOf(car), driver));
        return;
    }
    if (!car.isPacked || g_tried.contains(car.hash))
        return;
    if (!isOnItsWay(car)) {
        note(std::format("{} drives \"{}\", which isn't here. You see another car", driver, titleOf(car)));
        return;
    }
    note(std::format("{} drives \"{}\" ({:.1f} MB), it is on its way", driver, titleOf(car), megabytes(car.total)));
    if (std::optional<Visitor> visitor = g_exchange->visitor(car, guest != nullptr ? guest->folder : g_settings.cache / (car.name + "-" + shortText(car.hash))))
        receive(car, driver, std::move(*visitor), guest);
}

/// The names of the add-on cars of others that one is going to see here.
void nameCars()
{
    g_shown.clear();
    for (const DrivenCar& car : g_exchange->theirs())
        if (!driverOf(car).empty() && (blur::findCar(car.car) != nullptr || isOnItsWay(car)))
            g_shown.insert_or_assign(car.player, Shown{car.standIn, utf16(titleOf(car))});
}

/// The big files of all of them that somebody drives now.
void wishForFiles()
{
    std::vector<Exchange::Wish> wishes;
    for (const DrivenCar& car : g_exchange->theirs())
        if (const Guest* guest = guestWith(car.car); guest != nullptr && guest->hash == car.hash && !driverOf(car).empty())
            wishes.push_back(wishFor(*guest, car.car));
    g_exchange->wish(std::move(wishes));
}

/// A race begins. Somebody may have taken his car in the last moment. What the game has to know about it is small, so it waits for that a little; the big
/// files can still come while it loads.
void waitForCars()
{
    if (!g_exchange)
        return;
    constexpr ULONGLONG kLongest = 3000; // milliseconds
    const ULONGLONG start = GetTickCount64();
    bool isWaiting = true;
    for (; isWaiting && GetTickCount64() - start < kLongest; Sleep(isWaiting ? 10 : 0)) {
        const std::vector<DrivenCar> theirs = g_exchange->theirs();
        std::ranges::for_each(theirs, bring);
        isWaiting = std::ranges::any_of(theirs, isOnItsWay);
    }
    wishForFiles();
}

/// Tells the player when somebody can't see his add-on car, and why.
void tellAboutContact(const blur::Player& player, std::span<const Address> places, bool isOursAnAddOn)
{
    constexpr ULONGLONG kTimeToAnswer = 12'000; // milliseconds: his PC may be busy at first
    const ULONGLONG met = g_met.try_emplace(numberOf(player.user), GetTickCount64()).first->second;
    const Exchange::Contact contact = g_exchange->contactWith(places);
    if (contact == Exchange::Contact::Good || GetTickCount64() - met < kTimeToAnswer)
        return;
    const std::string name = utf8(player.name());
    if (contact == Exchange::Contact::OtherVersion)
        warn(std::format("{} has another version of BlurAddOns. With the same one on both PCs you see each other's cars", name));
    else if (isOursAnAddOn)
        warn(std::format("{} sees another car in the place of yours: BlurAddOns isn't on that PC, or a firewall is in between (UDP port {})", name, g_settings.port));
}

// Every picture of the menus -----------------------------------------------------------------------

/// How far this PC is. It is the slowest player here who counts, and that is one who loads.
Exchange::Stage stageOf(int state)
{
    if (state == blur::Player::kInLobby || state == blur::Player::kReady)
        return Exchange::Stage::Lobby;
    return state == blur::Player::kInRace ? Exchange::Stage::Race : Exchange::Stage::Loading;
}

void frame()
{
    if (!blur::isLan()) {
        if (g_exchange) {
            g_exchange.reset();
            g_told.clear();
            g_met.clear();
            g_shown.clear();
        }
        return;
    }
    static ULONGLONG s_next = 0;
    if (GetTickCount64() < s_next)
        return;
    s_next = GetTickCount64() + 100;
    if (g_noExchange)
        return;
    if (!g_exchange) {
        g_noExchange = true; // unless the next line works
        g_exchange = openExchange();
        g_noExchange = false;
    }

    std::vector<Address> others;
    std::vector<DrivenCar> ours;
    std::vector<std::pair<const blur::Player*, std::vector<Address>>> players;
    Exchange::Stage stage = Exchange::Stage::Lobby;
    const std::map<int, StandIn> known = standIns();
    forEachPlayer([&](const blur::Player& player) {
        if (player.state == blur::Player::kGone)
            return;
        if (!player.isHere()) {
            std::vector<Address> places;
            for (const blur::NetAddress& place : player.local)
                if (Address address{{place.ip[0], place.ip[1], place.ip[2], place.ip[3]}, g_settings.port}; address.ip != Address{}.ip)
                    places.push_back(address);
            others.insert(others.end(), places.begin(), places.end());
            players.emplace_back(&player, std::move(places));
            return;
        }
        if (const Exchange::Stage his = stageOf(player.state); stage == Exchange::Stage::Lobby || his == Exchange::Stage::Loading)
            stage = his;
        const auto standIn = known.find(player.choice.car);
        const auto addOn = std::ranges::find_if(addOns(), [&](const AddOn& one) { return !one.received && std::ranges::find(one.cars, player.choice.car) != one.cars.end(); });
        const blur::Car* const car = blur::findCar(player.choice.car);
        if (standIn != known.end() && addOn != addOns().end() && car != nullptr)
            ours.push_back({.player = player.number, .user = numberOf(player.user), .car = car->number, .standIn = standIn->second.car, .name = addOn->name, .title = titleOf(*car, *addOn)});
    });
    const bool isOursAnAddOn = !ours.empty();
    g_exchange->update(std::move(others), std::move(ours), stage);
    if (stage == Exchange::Stage::Lobby) {
        for (const DrivenCar& car : g_exchange->theirs())
            bring(car);
        nameCars();
        for (const auto& [player, places] : players)
            tellAboutContact(*player, places, isOursAnAddOn);
    }
    wishForFiles();
}

} // namespace

bool startLan(const Settings& settings)
{
    g_settings = settings;
    learnPatience();
    return hookFiles(settings.archive, settings.cache / "stand-ins") && hook(blur::address::kWriteMessage, &onWriteMessage, g_writeMessage) && hook(blur::address::kFillGrid, &onFillGrid, g_fillGrid)
        && hook(blur::address::kCountForCar, &onCountForCar, g_countForCar) && hook(blur::address::kLobbyText, &onLobbyText, g_lobbyText);
}

void updateLan()
{
    findStandIns();
    givePatience();
    try {
        frame();
    } catch (const std::exception& error) {
        failure("LAN: {}.{}", error.what(), g_noExchange ? " Players see other cars in the place of add-ons" : "");
    }
}

bool hideAddOnCars(void* message, int size)
{
    const std::scoped_lock lock(g_mutex);
    const auto hide = [](blur::CarChoice& choice) {
        const auto standIn = g_standIns.find(choice.car);
        if (standIn == g_standIns.end())
            return false;
        setCar(choice, standIn->second.car, standIn->second.content);
        return true;
    };
    if (size == sizeof(blur::CarChoice))
        return hide(*static_cast<blur::CarChoice*>(message));
    bool changed = false;
    if (size == sizeof(blur::RaceStart))
        for (blur::RaceStart::Entry& entry : static_cast<blur::RaceStart*>(message)->entries)
            changed = hide(entry.choice) || changed;
    return changed;
}

void showAddOnCars(blur::RaceStart& start)
{
    const std::vector<DrivenCar> theirs = g_exchange ? g_exchange->theirs() : std::vector<DrivenCar>();
    for (blur::RaceStart::Entry& entry : std::span(start.entries).first(std::min<std::size_t>(start.players, std::size(start.entries)))) {
        int real = 0;
        if (const blur::Player* player = playerWith(entry.player); player != nullptr && player->isHere())
            real = standInOf(player->choice.car) == entry.choice.car ? player->choice.car : 0;
        else if (const auto car = std::ranges::find_if(theirs, [&](const DrivenCar& one) {
                     return one.player == entry.player && one.user == numberOf(entry.user) && one.standIn == entry.choice.car;
                 }); car != theirs.end())
            real = car->car;
        if (real == 0)
            continue;
        if (const blur::Car* car = blur::findCar(real))
            setCar(entry.choice, car->number, car->content);
        else
            info("LAN: player {} drives an add-on car that isn't here, you see the stand-in.", entry.player);
    }
}

} // namespace addon
