# BlurAddOns

New cars for Blur (2010, PC), next to the game's own. No file of the game is changed.

Each car has its own 3D model, name, maker's logo, picture, handling, colours, rims and engine sound. You find it in the
showroom and wherever you choose a car before a race, in its class and unlocked from the start. It works in races over your
local network, too.

## Install

1. Get the newest `BlurAddOns-….zip` from the [Releases](https://github.com/C6G3/BlurAddOns/releases) page.
2. Close Blur and unpack the zip into `[game folder]`, the folder where `Blur.exe` is. If Windows asks whether to replace
   `dinput8.dll`, say yes.

That's all. These are there now:

| | |
| --- | --- |
| `[game folder]\dinput8.dll` | the ASI loader, which loads plugins into the game |
| `[game folder]\scripts\BlurAddOns.asi` | the plugin |
| `[game folder]\addons` | the folder for your cars |

The ASI loader comes with the zip because it is easy to get the wrong one: Blur is a 32-bit game, and with a 64-bit
`dinput8.dll` nothing happens at all.

You need version 1.2 of Blur.

To take the plugin out again, delete `BlurAddOns.asi` and `BlurAddOns.ini` in `[game folder]\scripts`, and the folder
`addons`.

## Cars

A car is a folder or a single `.pak` file. Put it into `[game folder]\addons` and start the game. To take it out, delete it; to
switch it off, put a `_` in front of its name. There are no cars in the zip. Take them only from people you trust, like
everything you download.

[26Viewer](https://github.com/C6G3/26Viewer) has tools for them: with Blur open in it, **Tools → Addon Tools** lists your cars, makes a `.pak` file of a
folder or a folder of a `.pak` file, and turns a `.blurcar` file from Blur Map Builder into an add-on.

Where the game draws its own cars as blue silhouettes, each of yours shows its picture, or a silhouette of its own that lights up like
theirs. There is room for the pictures of about 170 cars.

**Live mirrors:** a car can show in its mirrors what is behind it, inside and on both doors, each its own part of it. It is what the game
draws for the mirror at the top of the screen, so it costs next to nothing.

**Lights in the cabin:** a car can have lamps inside that one switches on and off while driving: strips that glow like neon, and
reading lamps whose light falls on the seats, the console and the driver. BlurTriggers and BlurScriptHook let you click their buttons.

An add-on car can drive in every event, also where the event doesn't allow its class; `AnyEvent=0` in
`[game folder]\scripts\BlurAddOns.ini` changes that.

## Other plugins

They all work side by side, and none of them has to be there. An add-on car can bring something for each of them:

| | |
| --- | --- |
| [BlurAdvancedCamera](https://github.com/C6G3/BlurAdvancedCamera) | more views on your car, also from the driver's seat. The car says where your eyes belong; where you move the camera yourself comes first |
| [BlurTriggers](https://github.com/C6G3/BlurTriggers) | opens doors and lids with the mouse. The car can have things to click, movements and sounds that only it has: a roof that folds itself away, for example (0.4 or newer) |
| [BlurCef](https://github.com/C6G3/BlurCEF) | web pages in the game. The car can have live dials and displays on its dashboard |
| [BlurScriptHook](https://github.com/C6G3/BlurScriptHook) | a console and Lua scripts. The car can have scripts of its own, which run while you drive it (0.12 or newer), and parts that move by themselves: the needle of its speedometer, an engine that shakes (0.14 or newer, with BlurTriggers 0.5). From 0.15 on they also switch the lights in its cabin. In any case it has to be **0.8 or newer** |

In the folder of a car, the settings for a plugin stand in a file called like the plugin, for example `BlurTriggers.ini`.

## If something is wrong

Look into `[game folder]\scripts\BlurAddOns.log`. The plugin writes it anew whenever the game starts: which cars came along,
and what is wrong with the others.

- **There is no such file, or it is an old one:** the plugin wasn't loaded. Take `dinput8.dll` from the zip once more, it
  belongs next to `Blur.exe`. Security software sometimes removes it.
- **"This is not the Blur.exe the plugin was made for":** the game isn't version 1.2. The plugin stays switched off then.
- **A car sounds like another one in the showroom:** it doesn't bring a sound for it, so it borrows one of the game's
  engines there. In races it has its own.
- **"Lost connection to session" before a race over the network starts, or a loading screen that never ends after it:** both are
  mistakes of the game that 0.13 puts right. Every player should have the newest version.
- **Lamps that stay lit after a hit, also once the car is repaired:** another mistake of the game. 0.14 puts it right, in the game's own
  cars, too.
- **"Retry event", and the list of cars has no silhouettes:** for a race the game only keeps those of your car's class, and with a new car
  that can be another one than the event's. 0.15 keeps all of them.

## What is tested

In the running game, in December 2026: a new car chosen in the showroom, with its model, name, maker's logo, picture and the sound of
its engine, and driven in races with its own handling and engine sound. Races over the local network between two copies of the game
on one PC, of which only one had the car, from the lobby to the results. Also a car as a `.pak` file, with the places of its doors
for BlurTriggers and a wing that shakes after a crash. A roof that opens with a click, which the other player of a race sees and hears
as well. The lamps after a hit, in an add-on car and in one of the game's. Mirrors that show what is behind the car, three of them in one
car. Silhouettes of new cars in the lists, next to the game's own, also after "Retry event" in a race for another class. Lights in a cabin:
a strip and two reading lamps, switched by clicking the buttons in the roof, in three races one after the other and after a visit to the
desktop. One reading lamp cost nothing that could be measured, two of them 3 pictures per second out of 40 on that PC.

Not tried in the running game yet: such a race with more than two players, the choice of cars in split screen, and 100 add-ons with
pictures at once. If you try one of these, please [say how it went](https://github.com/C6G3/BlurAddOns/issues).

## Thanks

- [ThirteenAG](https://github.com/ThirteenAG/Ultimate-ASI-Loader) for Ultimate ASI Loader, the `dinput8.dll` in the zip, and
  [TsudaKageyu](https://github.com/TsudaKageyu/minhook) for MinHook.
- The people who took Blur apart before: Aib0t (Bluriest, AMAX-EMU), tobii-dev (blur-lua-loader,
  blur-d3d9-hooks) and 7tg (blur-tr), who showed that `.asi` plugins work in Blur.

Blur belongs to Activision. This project contains no files of the game, and no cars. To build the plugin yourself, see
[docs/BUILDING.md](docs/BUILDING.md).
