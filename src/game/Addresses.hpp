#pragma once
// Every place in Blur.exe that the plugin touches, apart from the Lua functions (Lua.hpp). Blur.exe is always
// loaded at 0x00400000, so these addresses never move. They belong to one build of the game: GameCheck.cpp
// compares the code at each of them before the plugin changes anything.

#include "Math.hpp"
#include "game/Lua.hpp"

#include <cstddef>
#include <cstdint>

namespace blur::address {

/// The program itself, with what it says about the functions of Windows that it calls. (No function: see kPatienceOfHost.)
inline constexpr std::uintptr_t kProgram = 0x400000;

/// C_Ui: runs the text in the developers' (disconnected) script console. Called once per UI frame with the
/// UI object in ECX - the place where the plugin does its work.
inline constexpr std::uintptr_t kRunConsole = 0x0073C220;

/// Where the UI object keeps the Lua state of the menus.
inline constexpr std::uintptr_t kUiLuaStateOffset = 0x2790;

/// Here stands the address of the game object, null until the game has started.
inline constexpr std::uintptr_t kGame = 0x011AA04C;

/// Reads the 18 data files (gamedata\Xt\Amax.bin and so on) that were lined up before. Called once, while the
/// game starts, with the object that holds the line in ECX.
inline constexpr std::uintptr_t kLoadDataFiles = 0x00BCE070;

/// Reads one data pack: (database, data, size, messages), null when it is refused. The database of records
/// belongs to the game object.
inline constexpr std::uintptr_t kLoadPack = 0x00585C30;
inline constexpr std::uintptr_t kDatabaseOffset = 0xCA0;

/// The game's file system. It looks for a file in a list of places, the newest first: the archives in cache\,
/// and at the end the game's folder on the disk. kAddPlace puts one more on the list (file system in ECX):
/// where its files appear, what reads them, where they really are, flags, 0, a name. kFindFile tells whether
/// there is a file (file system in ECX): place on the disk, list, path, 0; null when there is none.
inline constexpr std::uintptr_t kFileSystem = 0x0124B4B8;
inline constexpr std::uintptr_t kDisk = 0x01123F38;
inline constexpr std::uintptr_t kAddPlace = 0x00CB54C0;
inline constexpr std::uintptr_t kFindFile = 0x00CB4BC0;

/// Here stands what opens the files of that list (Files.hpp), and this reads from one that is open (file in ECX, where to, how many bytes) and says whether
/// it had so many.
inline constexpr std::uintptr_t kFiles = 0x011364FC;
inline constexpr std::uintptr_t kReadFile = 0x00402F50;

/// Opens an archive (.pak), so that it can be what reads the files of a place: (disk, path, signature or null,
/// settings), null when that fails.
inline constexpr std::uintptr_t kOpenArchive = 0x00CB61B0;

/// zlib 1.2.3, which is part of the game: inflateInit2_, inflate and inflateEnd.
inline constexpr std::uintptr_t kInflateStart = 0x00ADD570;
inline constexpr std::uintptr_t kInflate = 0x00ADD770;
inline constexpr std::uintptr_t kInflateEnd = 0x00ADEAB0;

/// The sounds of cars and so on. kMakeSoundList makes their list, if it isn't there yet: records of sounds put
/// themselves on it, and without it, loading one crashes the game. When the game starts its sound, it reads
/// AudioEntities.bin (kReadSoundPack: holder in ECX, path, database), joins the graphs of every sound as its
/// wiring says (kPrepareSounds), notes the files each one needs (kNoteSoundFiles, both with the list in ECX), and
/// lets go of AudioEntities.bin again (kDropSoundPack: holder in ECX, database).
inline constexpr std::uintptr_t kSoundList = 0x0113FABC;
inline constexpr std::uintptr_t kMakeSoundList = 0x005492A0;
inline constexpr std::uintptr_t kReadSoundPack = 0x00548420;
inline constexpr std::uintptr_t kPrepareSounds = 0x00549AE0;
inline constexpr std::uintptr_t kNoteSoundFiles = 0x00549CD0;
inline constexpr std::uintptr_t kDropSoundPack = 0x00547C50;

/// A sound graph (audio\dat\*.dat) plays sounds from banks (audio\*.baf). Which banks one needs stands in
/// audio\DatBankLists.wbl. kReadBankLists reads that file (lists in ECX, the folder), as a part of
/// kNoteSoundFiles; kReadBankList reads any such file and adds it to the lists (lists in ECX, path).
inline constexpr std::uintptr_t kReadBankLists = 0x00537930;
inline constexpr std::uintptr_t kReadBankList = 0x00537660;

/// The list of all cars: every AmaxVehicle record puts itself on it. The records' addresses, how many there
/// are, and a function that finds one by its number (list in ECX), or null.
inline constexpr std::uintptr_t kCarList = 0x01222130;
inline constexpr std::uintptr_t kCars = 0x0122213C;
inline constexpr std::uintptr_t kCarCount = 0x01222144;
inline constexpr std::uintptr_t kFindCar = 0x004809E0;

/// Begins to load a car for the showroom of the menus, in the place of the one that stands there (Showroom in ECX; Car or null, whether
/// it is locked, its paint).
inline constexpr std::uintptr_t kShowCar = 0x0049D840;

/// The sounds of the menus hear that one of them is to be played (MenuSounds in ECX, MenuSound).
inline constexpr std::uintptr_t kMenuSound = 0x00C91A30;

/// Puts the makers of the cars in the order of their names (makers in ECX). The game does it once, after it has
/// loaded its data.
inline constexpr std::uintptr_t kMakers = 0x01222100;
inline constexpr std::uintptr_t kSortMakers = 0x00BA5EB0;

/// The pictures of the menus: a list of files, UI\Data\ui_common.bpr first. kAddPictures adds one more (list in
/// ECX; its path without .bpr) and returns its place on the list, or -1.
inline constexpr std::uintptr_t kPictures = 0x010C61B4;
inline constexpr std::uintptr_t kPicturesLengthOffset = 0x1C;
inline constexpr std::uintptr_t kAddPictures = 0x0077B690;

/// The texts of the menus: a list of tables, gamedata\xt\Loc\*.loc. kAddTexts adds one more (list in ECX): path,
/// language, 0, a number for the table; nothing happens when that number is taken. When the player changes the
/// language, the game empties the list and adds its own tables again.
inline constexpr std::uintptr_t kTexts = 0x01160B1C;
inline constexpr std::uintptr_t kTextsLengthOffset = 0x10;
inline constexpr std::uintptr_t kAddTexts = 0x00740080;
/// The text with a number, in the player's language (list in ECX): UTF-16, and an empty one when there is none.
inline constexpr std::uintptr_t kTextOf = 0x0073F8E0;

/// Returns the name of the game's language, for kAddTexts (kLanguage in ECX).
inline constexpr std::uintptr_t kLanguage = 0x0115EBE8;
inline constexpr std::uintptr_t kLanguageName = 0x00739250;

/// Finds a gadget, one of the pieces a menu consists of, by the number that the natives use (stdcall), or null.
/// Every gadget knows its layer; a shape also has the number of lines and areas to draw.
inline constexpr std::uintptr_t kFindGadget = 0x00748B90;
inline constexpr std::uintptr_t kGadgetLayerOffset = 0xA8;
inline constexpr std::uintptr_t kShapeLengthOffset = 0x1A4;
/// Its colour at each of the four corners, now and as it is in general, as bytes: how solid, red, green, blue. 0x66 of a colour is all of it,
/// more glows.
inline constexpr std::uintptr_t kGadgetColoursOffset = 0xD0;
inline constexpr std::size_t kGadgetColoursSize = 8 * 4;

/// The files with shapes (.ipf) that the menus use (Shapes in ECX, see Shapes.hpp): reads one more, "Ui\\Data\\ipf\\car_icons_a.ipf", and says
/// whether that went well; and lets go of one, "car_icons_a".
inline constexpr std::uintptr_t kReadShapes = 0x00773C20;
inline constexpr std::uintptr_t kDropShapes = 0x007714F0;

/// Playing with others (Network.hpp): is it running at all, the players of the session, the race and the party.
inline constexpr std::uintptr_t kNetworkRunning = 0x011B4528;
inline constexpr std::uintptr_t kSession = 0x011B4530;
inline constexpr std::uintptr_t kNetworkRace = 0x011B4550;
inline constexpr std::uintptr_t kNetworkParty = 0x011B4554;

/// The rules of a race, with its grid; and all of the network.
inline constexpr std::uintptr_t kRules = 0x0111EDBC;
inline constexpr std::uintptr_t kNetwork = 0x011B452C;
/// Once per picture, between receiving and sending (what stands at kNetworkRace in ECX, seconds).
inline constexpr std::uintptr_t kNetStep = 0x00B3EAF0;
/// Sends a message once to a player (player in ECX, message, for the party or for the race, network). It says whether he is connected.
inline constexpr std::uintptr_t kSendOnce = 0x00B42320;
/// Such a message has come from another PC (what stands at kNetworkRace in ECX, message, its kind, from where, the sender's number, another thing). It
/// says whether anybody knew what to do with it. The game's kinds are below 0x22, and with others it does nothing.
inline constexpr std::uintptr_t kHearOnce = 0x00B33E00;

/// What the lobby shows in the place of a variable text (LobbyTexts in ECX; its name): "PLAYER_INFO7" is the line below the name of player 7, and says
/// what he drives or does. UTF-16, in LobbyTexts::text.
inline constexpr std::uintptr_t kLobbyText = 0x00C48450;

/// Puts bytes into a message for the other PCs: message in ECX, bytes, how many.
inline constexpr std::uintptr_t kWriteMessage = 0x00B2E400;

/// Every PC fills the grid of a race from what the host has sent (rules in ECX, race settings, a number). Where
/// that is: kRaceData gets it from a part of the game object (in ECX): a bool, and 8 bytes further the data.
inline constexpr std::uintptr_t kFillGrid = 0x00BF9D60;
inline constexpr std::uintptr_t kRaceData = 0x0042B6E0;
inline constexpr std::uintptr_t kRaceDataOffset = 0xC80;

/// So many seconds (float) a PC may say nothing until the others go on without it: for the host, and for everybody else. They are in
/// memory that can only be read. (No functions, so tools/make_game_bytes.py has to leave them out: no zeros in front.)
inline constexpr std::uintptr_t kPatienceOfHost = 0xEC5C1C;
inline constexpr std::uintptr_t kPatienceOfOthers = 0xEC5C20;

/// Chooses a car for a player who comes into a lobby, or back into it: the one he had last, when it is in the game's list, or else any
/// (rules of the race in ECX, which controller, CarChoice, one more thing). Whether the race allows a car (kNetworkRace in ECX, car).
inline constexpr std::uintptr_t kPickCar = 0x00BF8F50;
inline constexpr std::uintptr_t kIsCarAllowed = 0x00B33FE0;

/// The profile of the player here (kProfiles in ECX), or null; the paint he chose for a car, for races with others or alone (profile in
/// ECX, car, with others); and to remember that he had this car last (profile in ECX, car).
inline constexpr std::uintptr_t kProfiles = 0x012134D8;
inline constexpr std::uintptr_t kProfileOf = 0x00B9FEA0;
inline constexpr std::uintptr_t kPaintOf = 0x00B9FE50;
inline constexpr std::uintptr_t kRememberCar = 0x00BA0180;

/// Once per picture for the world that is on the screen, or is being loaded (world in ECX): when its scenery is there, the game goes on.
inline constexpr std::uintptr_t kUpdateWorld = 0x00422340;
inline constexpr std::uintptr_t kModeOffset = 0xC90; ///< in kGame: Mode, a race or the menus
/// The world goes (World in ECX).
inline constexpr std::uintptr_t kUnloadWorld = 0x00419FB0;
/// Here stands the address of what loads the files of a world, on a thread of its own; and what lets that go on after it was held up (that in ECX).
inline constexpr std::uintptr_t kLoader = 0x011A9F90;
inline constexpr std::uintptr_t kLetLoaderGo = 0x008474E0;
/// Shows the world, after there was only the loading screen (what stands at kGame in ECX).
inline constexpr std::uintptr_t kShowWorld = 0x0084D400;

/// Takes the name of a part of a car apart, "e_headlight_topleft", and says what it is and where (names in ECX; the name, two numbers to write
/// to). It writes nothing when it doesn't know the name.
inline constexpr std::uintptr_t kReadPartName = 0x00710370;

/// Where a text has another one in it (blur::Text in ECX; that text, from which letter on), or -1. When the game builds a car, it gives the parts with
/// certain words in their names a brightness of their own; the last of these words is e_licenseplate, and it stands only there.
inline constexpr std::uintptr_t kFindInText = 0x004D1400;
inline constexpr std::uintptr_t kLastOfLamps = 0xE9C17C;

/// Reads a texture out of a 3D model (stream, texture; cdecl). Afterwards the texture has its name and its picture.
inline constexpr std::uintptr_t kReadTexture = 0x006E1510;

/// Draws what is behind the player's car, for the mirror in the middle of the screen (MirrorView in ECX, his view). Once per picture, before the
/// picture itself.
inline constexpr std::uintptr_t kDrawMirror = 0x0042B0A0;

/// The cameras of the race, and the car behind the number that they keep (pointer to the number, cdecl), or null.
inline constexpr std::uintptr_t kCamerasOfRace = 0x0040AAD0;
inline constexpr std::uintptr_t kVehicleOf = 0x00410080;

/// Here stands the address of the object that shows the pictures, null until the game has started. It keeps the game's
/// IDirect3DDevice9.
inline constexpr std::uintptr_t kDisplay = 0x01143798;
inline constexpr std::uintptr_t kDeviceInDisplay = 0xC60;

/// Tells the scripts of the menus something (kMenuPost in ECX, MenuMessage, -1).
inline constexpr std::uintptr_t kTellMenus = 0x0074AD00;
inline constexpr std::uintptr_t kMenuPost = 0x01160B58;

/// Once per picture for every damaged lamp (DamagedLamp in ECX, a number, seconds): it flickers for a while after a hit. See Lamps.hpp.
inline constexpr std::uintptr_t kFlicker = 0x00720C70;

/// How fast time goes for the cars, in kGame.
inline constexpr std::uintptr_t kSpeedInGame = 0xCB0;

/// Here stands the address of the list of all drivers, see Electrics.cpp.
inline constexpr std::uintptr_t kDrivers = 0x01132CD4;

/// The cameras of the race, once per picture: afterwards every camera is where the picture is taken from, and every car where it is in it (cameras
/// in ECX, seconds).
inline constexpr std::uintptr_t kShowCameras = 0x00409710;

/// What Windows tells the game's window (window in ECX, handle, message, two numbers).
inline constexpr std::uintptr_t kWindowMessage = 0x0084AE70;

/// Gets a drawn car ready for the next picture (drawn car in ECX): here the game switches its lamps.
inline constexpr std::uintptr_t kReadyCar = 0x006FEBD0;
/// Works out what the lamps of a car throw on the road and on what is around it (vehicle in ECX), right after the game has switched them.
inline constexpr std::uintptr_t kThrowLight = 0x0043F3E0;

/// The light that falls on the road and on what stands there (RoadLights.hpp): moves that of the headlights, once per car and picture (vehicle in ECX),
/// and lets go of all that belongs to a car when it goes (vehicle in ECX). What the lights of a car belong to (vehicle in ECX).
inline constexpr std::uintptr_t kMoveHeadlight = 0x00449C10;
inline constexpr std::uintptr_t kTidyUpCar = 0x0043D1B0;
inline constexpr std::uintptr_t kSceneOf = 0x00401A00;
/// Lights that throw a picture: makes one (LightHandle to write to, scene, 1; cdecl), lets go of it (scene, light, its id; cdecl), and says where it is
/// (light in ECX; frame, reach, two angles). The same for those that shine to all sides (the last one: light in ECX; place, reach). And something that
/// each new one needs (light in ECX, 9).
inline constexpr std::uintptr_t kMakeThrowingLight = 0x007A3050;
inline constexpr std::uintptr_t kDropThrowingLight = 0x007A3070;
inline constexpr std::uintptr_t kPlaceThrowingLight = 0x007A09B0;
inline constexpr std::uintptr_t kMakeRoundLight = 0x007A3010;
inline constexpr std::uintptr_t kDropRoundLight = 0x007A3030;
inline constexpr std::uintptr_t kPlaceRoundLight = 0x0079EDD0;
inline constexpr std::uintptr_t kGiveLightRooms = 0x007A0EB0;
/// The flares of the game's own (Flares.hpp): moves those at the lamps of a car, once per car and picture (vehicle in ECX); makes one (flares of the race in
/// ECX; FlareHandle to write to, what it looks like, 7 numbers, FlareSeat, its colour, its brightness, 0), and lets go of it (the same in ECX; flare). What
/// stands at the beginning of each FlareSeat is no function (so without zeros in front).
inline constexpr std::uintptr_t kMoveFlares = 0x0044CC30;
inline constexpr std::uintptr_t kMakeFlare = 0x005D3A50;
inline constexpr std::uintptr_t kDropFlare = 0x005D4730;
inline constexpr std::uintptr_t kFunctionsOfSeat = 0xEBD7AC;
/// The list of all places where there are races, as kCarList.
inline constexpr std::uintptr_t kPlacesOfRaces = 0x011B48D0;

/// The drivers: what each one gets to know of his car, once per picture (driver in ECX, the car's numbers). And for every person, from any thread: each bone
/// is turned against the one it hangs on, and now all of them get their places (places in ECX; bones, skeleton). See Driver.cpp.
inline constexpr std::uintptr_t kTellDriver = 0x0048D060;
inline constexpr std::uintptr_t kPlaceBones = 0x0083F090;

/// How much more a wheel may spin while a car is slow: a number for CarState.cpp.
inline constexpr std::uintptr_t kSpinWhenSlow = 0x010DB0DC;

/// How a kind of part looks in a car (the looks of all in ECX; two lists of looks, kind, place): a record, or null. That of a lamp is a LampRecord.
inline constexpr std::uintptr_t kLookOfPart = 0x00722860;

/// The halos of far lamps ("AuxFlares"), for each view of the world: what of them can be seen in there (halos in ECX, view), and drawing them when
/// everything solid is there (halos in ECX, view, two lists, range). kDrawLater puts a thing on the list of a view (view in ECX; the thing, the
/// number of a material, 0, its place in the order, 0). Every thing says at its beginning by what it is drawn.
inline constexpr std::uintptr_t kCollectHalos = 0x00B26840;
inline constexpr std::uintptr_t kDrawHalos = 0x00B269E0;
inline constexpr std::uintptr_t kDrawLater = 0x007A5490;
inline constexpr std::uintptr_t kNumberOfHalos = 0x10;
inline constexpr std::uintptr_t kMaterialOfHalos = 0x60;

/// Counts a race with others towards a challenge of the car ("win with it"): the player's progress in ECX, the number of
/// the car, which challenge, how much. For a car that isn't one of the game's own it reads from an address near 0.
inline constexpr std::uintptr_t kCountForCar = 0x00BBB960;

} // namespace blur::address

namespace blur {

/// What stands at one of these addresses.
template <class T>
T& memoryAt(std::uintptr_t address)
{
    return *reinterpret_cast<T*>(address);
}

inline lua::State* uiLuaState(void* ui)
{
    return *reinterpret_cast<lua::State**>(static_cast<char*>(ui) + address::kUiLuaStateOffset);
}

/// A car as the game has it in memory: the parts the plugin looks at.
struct Car {
    char unknown0[0x10];
    const char* name; ///< Koenigsegg_CCXR_Stock
    int number;       ///< what the game's functions want: Amax.LoadCar(number)
    char unknown1[4];
    std::uint32_t title; ///< the number of a text: CCXR Edition
    char unknown4[0x1BE];
    std::uint8_t content; ///< which download it belongs to, 0: the game itself
    char unknown2;
    int carClass;
    char unknown3[0x54];
    float showroomEngine; ///< AudioGarageID: which of the 42 engines one hears there
};
static_assert(offsetof(Car, number) == 0x14 && offsetof(Car, title) == 0x1C && offsetof(Car, content) == 0x1DE && offsetof(Car, carClass) == 0x1E0);
static_assert(offsetof(Car, showroomEngine) == 0x238);

/// What the menus tell their sounds.
struct MenuSound {
    static constexpr std::uint32_t kPlay = 0xA219300D;
    enum Which : int { kNewCar = 67, kLeavesShowroom = 70, kNewLockedCar = 158 }; ///< in the scripts: UIEnums.SoundEffect

    std::uint32_t kind;
    char unknown0[0x2C];
    int which; ///< when it is kPlay
};
static_assert(offsetof(MenuSound, which) == 0x30);

struct MenuSounds {
    char unknown0[0xC0];
    bool isInShowroom; ///< otherwise a new car makes no sound
};
static_assert(offsetof(MenuSounds, isInShowroom) == 0xC0);

struct LastCars {
    int car = 0;
    int ofClass[5] = {};
};

struct Profile {
    char unknown0[0x194];
    LastCars last;
};
static_assert(offsetof(Profile, last) == 0x194);

/// The scenery: that of a race, or the one behind the menus.
struct World {
    char unknown0[0x1CD4];
    bool holdsLoader; ///< nothing is loaded while the graphics card gets everything
    bool hasLetItGo;  ///< ... and that is over
    char unknown1;
    bool isReady; ///< and the rest of the game has heard of it
};
static_assert(offsetof(World, holdsLoader) == 0x1CD4 && offsetof(World, hasLetItGo) == 0x1CD5 && offsetof(World, isReady) == 0x1CD7);

/// What is on the screen: a street with its cars.
struct Scene {
    static constexpr int kRuns = 2;

    char unknown0[0xA14];
    int stage; ///< of its loading
    char unknown1[4];
    bool hasCars;
};
static_assert(offsetof(Scene, stage) == 0xA14 && offsetof(Scene, hasCars) == 0xA1C);

struct Mode {
    static constexpr int kRace = 3;

    char unknown0[0x30];
    const Scene* scene;
    char unknown1[0x21];
    bool tellsMenus; ///< the loading screen waits for the scenery
    char unknown2[2];
    int kind;
};
static_assert(offsetof(Mode, scene) == 0x30 && offsetof(Mode, tellsMenus) == 0x55 && offsetof(Mode, kind) == 0x58);

struct MenuMessage {
    static constexpr std::uint32_t kSceneReady = 0xA2193081; ///< in the scripts: UIEnums.GameMessage.UISceneReady

    std::uint32_t kind;
    std::uint32_t size;
    char more[0x28];
};
static_assert(sizeof(MenuMessage) == 0x30);

/// How well the tyres of an axle hold, in the handling of a car.
struct Tyres {
    char unknown00[0x20];
    float sideways, along; ///< 20, 24  how far a tyre may slip until it holds best
    char unknown28[0x44];
};
static_assert(sizeof(Tyres) == 0x6C && offsetof(Tyres, along) == 0x24);

struct Handling {
    char unknown000[0x124];
    float mostSpin;      ///< 124  how far a wheel may spin, in the measure of Tyres::along, until the game takes power away from it
    float mostSideways;  ///< 128  ... and the less, the more it slides to the side
    float untilSpeed;    ///< 12C  miles per hour: below that it may spin more
    char unknown130[0x28];
    Tyres axles[2];      ///< 158  front, back
};
static_assert(offsetof(Handling, mostSpin) == 0x124 && offsetof(Handling, axles) == 0x158);

/// A car as the physics have it.
struct Body {
    char unknown0000[0x138];
    addon::Vec3 velocity;      ///< 138
    char unknown0144[0x11E5];
    bool hasTractionControl;   ///< 1329
    bool hasAntiLock;          ///< 132A
    char unknown132B[0x1D];
    float mostSpin;            ///< 1348  never more than that, whatever the handling says
    char unknown134C[0x330];
    const Handling* handling;  ///< 167C
};
static_assert(offsetof(Body, hasTractionControl) == 0x1329 && offsetof(Body, mostSpin) == 0x1348 && offsetof(Body, handling) == 0x167C);

/// A wheel as the physics have it.
struct Turning {
    char unknown00[0x70];
    float speed;         ///< 70  radians per second; less than 0 backwards
    float slipSideways;  ///< 74  how far the tyre slides over the road
    float slipAlong;     ///< 78  more than 0: the wheel is slower than the road, less than 0: faster
    char unknown7C[0x34];
    bool isOnTheGround;  ///< B0
    char unknownB1[0x1F3];
    bool isDriven;       ///< 2A4
    char unknown2A5[3];
    int number;          ///< 2A8  0 and 1 are at the front
    char unknown2AC[8];
    const Body* body;    ///< 2B4
};
static_assert(offsetof(Turning, speed) == 0x70 && offsetof(Turning, isOnTheGround) == 0xB0 && offsetof(Turning, isDriven) == 0x2A4 && offsetof(Turning, body) == 0x2B4);

struct WheelOfCar {
    char unknown000[0x154];
    const Turning* turning;
    char unknown158[0x78];
};
static_assert(sizeof(WheelOfCar) == 0x1D0 && offsetof(WheelOfCar, turning) == 0x154);

struct DrawnCar {
    char unknown0[0x50];
    addon::Frame frame; ///< where it is in this picture
};
static_assert(offsetof(DrawnCar, frame) == 0x50);

/// A car that stands somewhere, or drives.
struct Vehicle {
    char unknown0[0x228];
    const DrawnCar* drawn;
    char unknown1[0xA4];
    int number;           ///< which car it is
    std::uint32_t health; ///< points: a race begins with all of them, and with none it is a wreck
    char unknown2[0x74];
    float thinSmoke;      ///< not 0: it comes out of the engine
    char unknown4[0x10];
    float thickSmoke;
    char unknown5[0xBC];
    const WheelOfCar* wheels; ///< four of them
    char unknown3[0x2D0];
    float showroomEngine; ///< as in Car
};
static_assert(offsetof(Vehicle, health) == 0x2D4 && offsetof(Vehicle, thinSmoke) == 0x34C && offsetof(Vehicle, thickSmoke) == 0x360 && offsetof(Vehicle, wheels) == 0x420);
static_assert(offsetof(Vehicle, drawn) == 0x228 && offsetof(Vehicle, number) == 0x2D0 && offsetof(Vehicle, showroomEngine) == 0x6F4);

/// The cars that are there. In the menus it is one.
struct Showroom {
    char unknown0[0x68];
    Vehicle* first;
    char unknown1[0x134];
    int carCount;
};
static_assert(offsetof(Showroom, first) == 0x68 && offsetof(Showroom, carCount) == 0x1A0);

/// The car with this number, or null.
inline const Car* findCar(int number)
{
    return reinterpret_cast<const Car*(__thiscall*)(std::uintptr_t, int)>(address::kFindCar)(address::kCarList, number);
}

/// What the menus call it. Only for the thread that runs them.
inline const char16_t* titleOf(const Car& car)
{
    return reinterpret_cast<const char16_t*(__thiscall*)(std::uintptr_t, std::uint32_t)>(address::kTextOf)(address::kTexts, car.title);
}

/// See kLobbyText.
struct LobbyTexts {
    char unknown0[0x28];
    char16_t text[0x100];
};
static_assert(offsetof(LobbyTexts, text) == 0x28);

} // namespace blur
