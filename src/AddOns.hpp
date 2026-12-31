#pragma once
// Add-ons bring new things into the game, for example a car. They stand in the folder "addons" next to Blur.exe,
// each in a folder of its own:
//
//   addons\chiron\chiron.bin                      data that the game reads together with its own
//   addons\chiron\models\vehicles\chiron.model    files, in the same folders as in the game's archives
//   addons\chiron\ui\data\chiron.bpr              pictures for the menus
//   addons\chiron\loc\chiron.loc                  texts for the menus
//   addons\chiron\audio\chiron.wbl                which sound banks its sound graphs need
//   addons\chiron\audio\showroom.wav              how it revs in the showroom; without it one of the game's engines does
//
// What a plugin has to know about the car stands in a file named like that plugin. Where the file is missing, or the plugin,
// all is as usual:
//
//   addons\chiron\BlurAddOns.ini                  for this one: see AddOn, and MirrorSetup.hpp. (Until 0.10 it was called addon.ini)
//   addons\chiron\BlurAdvancedCamera.ini          where the views of that plugin are in this car
//   addons\chiron\BlurTriggers.ini                what can be opened and clicked in it
//   addons\chiron\animations\roof.cycle           ... clips that move its parts
//   addons\chiron\audio\door open.wav             ... and sounds for that. (Until 0.13 they had a folder "trigger sounds")
//   addons\chiron\BlurCef.ini                     which of its screens and dials show a web page
//   addons\chiron\BlurCef\dash.html               ... and the pages, with all that belongs to them
//   addons\chiron\lua\dash.lua                    scripts: BlurScriptHook runs all of them while the player drives the car
//
// The same as one file is addons\chiron.pak; tools/make_pak.py makes it out of the folder, and when both are
// there, the folder counts. An add-on that is nothing but data can also be a single .bin in "addons".
// tools/make_car.py makes the folder of a car.

#include "FileTree.hpp"
#include "Package.hpp"

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace addon {

struct AddOn {
    std::string name;            ///< chiron, or chiron.pak
    std::filesystem::path place; ///< its folder or file
    std::string id;              ///< Id=: what it is called in the tree of files, whatever its folder or file is called. Can be empty
    std::vector<int> cars;       ///< what the game's functions want: Amax.LoadCar(number)
    std::string standIn;         ///< StandIn=: the car of the game that others see who don't have it
    bool shared = true;          ///< Share=: others in a LAN race see it and not the stand-in
    bool received = false;       ///< it is the car of another player, and nobody drives it here
};

/// Everything that is in the game now. Only for the thread that runs the menus.
const std::vector<AddOn>& addOns();

/// A file of the add-on that brings this car: "BlurTriggers.ini", or "audio\\door open.wav". Upper and lower case are the same. Nothing when it
/// isn't there. Of the car of another player there are only the files that he has sent. From any thread.
std::optional<std::vector<char>> fileOf(int car, std::string_view file);

/// When that file was changed last. Nothing when it isn't there, or when the add-on is a single file: nobody changes that while the game runs.
std::optional<std::filesystem::file_time_type> changedAt(int car, std::string_view file);

/// The names of the files in a folder of that add-on, "lua" for example, without those in folders inside it. What is switched off with a
/// _ in front of its name isn't among them. Nothing when no add-on of this PC brings the car.
std::optional<std::vector<std::string>> filesIn(int car, std::string_view folder);

/// The tree with everything that the add-ons of this PC and other plugins share (FileTree.hpp). The cars of other players are not in there: nobody
/// here can ask for what they bring. In an online session it is empty; in a local network it isn't. From any thread.
std::shared_ptr<const FileTree> fileTree();
/// Once per picture: writes into the log when the tree closes, and when it opens again.
void tellWhenOnline();
/// Puts a folder on the disk into it, at this place: "lua". From any thread.
void mountFolder(std::string_view where, const std::filesystem::path& folder);
/// What the add-on that brings this car is called in there. Empty when none does. From any thread.
std::string nameInTree(int car);
/// The other way round: the cars that an add-on brings. Nothing when there is none of this name. From any thread.
std::optional<std::vector<int>> carsOf(std::string_view name);

/// The folders and files of every add-on in there that is switched on. Anything else, a text file say, isn't one.
std::vector<std::filesystem::path> addOnsIn(const std::filesystem::path& folder);

/// Brings every add-on of the folder into the game. To be called right after the game has read its own data,
/// before it makes its lists of cars and so on from them.
void loadAddOns(const std::filesystem::path& folder);

/// The same for the car of another player, while the game runs. Not during a race. It can't take the place of anything
/// that is there. Returns whether it is in the game now.
bool loadVisitor(Visitor visitor);

/// Steps into the game where it reads which sounds need which files, so that it also reads the lists of add-ons.
/// Without this they are silent. Returns false when that fails.
bool hookSounds();

/// Adds the pictures and texts of the add-ons to the game's menus. To be called for every frame of the menus:
/// they are only there after a while, and the game forgets all texts when the language changes.
void updateMenus();

/// Whether the picture of an add-on's car with this name is an outline in one colour, which the menus have in white now (PictureFile::add).
bool isOutline(std::string_view picture);

} // namespace addon
