# BlurAddOns

BlurAddOns is a plugin for Blur (2010, PC). It adds new cars to the game, and it lets add-ons use the files of each other. It does not change the files
of the game.

![An add-on car in the showroom of the game](docs/showroom.jpg)

These words have a special meaning in the guides:

| Word | Meaning |
| --- | --- |
| **plugin** | A file with the extension `.asi`. It gives the game new functions. BlurAddOns is a plugin. |
| **add-on** | A folder, or one `.pak` file, with new items for the game: a car, sounds, scripts, animations or web pages. |
| `[game folder]` | The folder that contains `Blur.exe`. |

## What the plugin does

| | |
| --- | --- |
| **New cars** | Each car has its own 3D model, name, picture, handling, colors, rims and engine sound. You find it in the showroom and in the lists of cars before a race. It is available from the start. |
| **Shared files** | An add-on can use the scripts, sounds, animations and web pages of a different add-on. See [Shared files](docs/SHARED-FILES.md). |
| **Local network** | The other players see, feel and hear your add-on car, also when they do not have it. |
| **Mirrors** | The mirrors of an add-on car can show what is behind the car. |
| **Lights in the cabin** | An add-on car can have lamps that you set to on or off. |
| **Indicators and hazard lights** | All cars have them, also the cars of the game. See [Indicators, lights, horn and siren](docs/LIGHTS-AND-SIREN.md). |
| **Switches for the lights** | You can set the low beams, the high beams, the fog lights and the tail lights to on or off. You hear the lever and the click of the indicators. |
| **Flares and cookies** | Each lamp can have a flare, which is a star or a glow around it, and a cookie, which is its light on the road. The two can have the color and the brightness of the lamp. |
| **Underglow** | A light on the road below the car, in the color of the car or in a color of your own. |
| **Horn and siren** | All cars have them. The siren has three sounds, and its lamps can have their own patterns. |
| **Paddles** | The driver can pull paddles behind the steering wheel. In the game, all drivers use a gear lever. |
| **Shared values** | Scripts, web pages and plugins use one table for the values of the car. See [Shared values](docs/SHARED-VALUES.md). |
| **More parts that move** | Engines, needles and other parts of an add-on car can move. |

## Install the plugin

Version 1.2 of Blur is necessary.

1. Download the newest `BlurAddOns-….zip` from the [Releases](https://github.com/C6G3/BlurAddOns/releases) page.
2. Close Blur.
3. Unzip the file into `[game folder]`.
4. If Windows shows a message about `winmm.dll`, replace this file.
5. Start Blur.

To install a newer version, do the same steps. Your cars and your settings stay.
Versions before 0.17 used the name `dinput8.dll` for `winmm.dll`. If no other mod uses `dinput8.dll`, delete this file.

> [!NOTE]
> The download of [BlurScriptHook](https://github.com/C6G3/BlurScriptHook) contains this plugin and four other plugins. If you installed it, this
> plugin is in your game.

These files are then in your game:

| File | Function |
| --- | --- |
| `[game folder]\winmm.dll` | Loads plugins into the game. This is the 32-bit version of Ultimate ASI Loader. The 64-bit version does not work with Blur. |
| `[game folder]\scripts\BlurAddOns.asi` | The plugin. |
| `[game folder]\scripts\BlurAddOns.json` | Your settings. The plugin makes this file when the game starts for the first time. |
| `[game folder]\addons` | The folder for your add-ons. |

To remove the plugin, delete `BlurAddOns.asi` and `BlurAddOns.json`. To remove your cars also, delete the folder `addons`.

## Add a car

1. Put the folder or the `.pak` file of the car into `[game folder]\addons`.
2. Start Blur.
3. Go to the showroom, and select the class of the car.

| You want to | Do this |
| --- | --- |
| set a car to off | Put the character `_` at the start of its name, for example `_My Car.pak`. |
| remove a car | Delete its folder or its `.pak` file. |
| drive a car in all events | Set `any_event` to `true` in [your settings](#settings). Usually, an event shows only the cars of its class. |
| give a car to a different person | Give this person the `.pak` file. [26Viewer](https://github.com/C6G3/26Viewer) makes a `.pak` file from a folder. |

There are no cars in the download of the plugin.

> [!CAUTION]
> Use only add-ons from persons that you trust. An add-on can contain scripts, and they run in your game.

## Keys

| Key | Function |
| --- | --- |
| **,** and **.** | indicators, left and right |
| **/** | hazard lights |
| **N** | headlights: low beams, then high beams, then off |
| **M** | high beams, while you hold the key |
| **Alt + N** | fog lights, if the car has them |
| **Shift + N** | underglow, if the car has it |
| **H** | horn. It operates while you hold the key. |
| **Shift + H** | the lamps of the siren, on and off |
| **Alt + H** | the sound of the siren: the subsequent sound, then no sound |

To change the keys, see [Settings](#settings).

## Settings

Open `[game folder]\scripts\BlurAddOns.json` with a text editor. The game reads the file when it starts. The file has three groups: `cars`, `lan` and `keys`.

| Group | Name | Function | Usual value |
| --- | --- | --- | --- |
| `cars` | `any_event` | `true`: you can drive an add-on car in all events. `false`: only in the events for its class. | `false` |
| `lan` | `send` | `true`: other players in your local network get your car. `false`: they see a car of the game. | `true` |
| `lan` | `receive` | `true`: you get the cars of the other players. `false`: you see cars of the game. | `true` |
| `lan` | `lamps` | `true`: the players in a local network see the indicators, the lamps, the underglow and the siren of each other, and hear the horns. `false`: they do not. | `true` |
| `lan` | `max_size` | The maximum number of MB of a car in the network. The plugin does not send or get larger cars. | `100` |
| `lan` | `port` | The UDP port for the cars. It must be the same on all PCs. | `20105` |
| `keys` | `left`, `right`, `hazard`, `headlights`, `flash`, `fog_lights`, `underglow`, `horn`, `siren`, `siren_sound` | The keys. `flash` is the key for the high beams that you hold, `siren` is for the lamps of the siren, and `siren_sound` is for its sound. | [the keys above](#keys) |

**Example.** The horn has the key **B**, the fog lights have **Shift + F**, and there is no key for the siren:

```json
"keys": {
    "horn": "B",
    "fog_lights": "Shift+F",
    "siren": "none"
}
```

| Item | Function |
| --- | --- |
| `"B"` | A letter, a digit, `F1` to `F12`, `COMMA`, `PERIOD`, `SLASH`, `SPACE` or `NUMPAD0`. |
| `"Shift+F"` | `Shift+`, `Ctrl+` or `Alt+` before the key: you hold this key also. |
| `"none"` | There is no key for this function. |
| a name that is not there, for example `"left"` | The plugin uses the usual value. |

If the file contains an error, `BlurAddOns.log` shows the number of the line. [How to write the file](docs/ADD-ON-SETTINGS.md#how-to-write-the-file) shows the rules.

## In a local network

You can drive your add-on car against other players, also when they do not have it. Do these steps on each PC before the race:

1. Install the same version of BlurAddOns on all PCs. Version 0.18 and version 0.17 cannot send cars to each other.
2. If Windows Firewall shows a message about Blur, let Blur use private networks.

This is what occurs then:

1. You select your car. The other PC shows its name in the lobby.
2. If the other PC does not have this car, it sends a request to your PC. Your PC then sends only this car.
3. The small files of the car go first. The 3D model and the sounds come after them.
4. If the race starts before all files are there, the other PC waits on its loading screen. It waits for a maximum of 60 seconds.
5. If a file does not come, the other player sees a car of the game as a replacement. The race continues.
6. The other PC deletes the files of the car when no player drives the car. All files are deleted at the end of the session.

Your PC sends the data, the 3D model, the animations, the sounds of the car and the settings of its lamps. It does not send scripts, web pages, pictures for cookies or the
picture for the menus.

Online play is not possible while plugins are active. See [Online play](#online-play).

## Make your own add-on

Start with the first guide. Each guide has examples, and a table that describes each line of the example.

| Guide | Subject |
| --- | --- |
| [Make an add-on car](docs/MAKE-A-CAR.md) | **Start here.** From a copy of a car to your own car, one step at a time. |
| [How your car drives](docs/HANDLING.md) | The mass, the engine, the gears, the grip and the maximum speed. |
| [Shared files](docs/SHARED-FILES.md) | Use the files of a different add-on. Make an add-on with only sounds or animations. |
| [Indicators, lights, horn and siren](docs/LIGHTS-AND-SIREN.md) | The names of all lamps, flares and cookies, underglow, patterns for a siren, and parts that turn. |
| [Shared values](docs/SHARED-VALUES.md) | `electrics.values`: one table for Lua, HTML, `BlurAddOns.json` and C++. |
| [The settings of an add-on](docs/ADD-ON-SETTINGS.md) | `BlurAddOns.json`: name, local network, mirrors, lights in the cabin, the hands of the driver, and parts with new names. |
| [BlurTriggers](https://github.com/C6G3/BlurTriggers/blob/main/docs/MODDING.md) | Doors, buttons and knobs that you click. Roofs that open. |
| [BlurScriptHook](https://github.com/C6G3/BlurScriptHook/blob/main/docs/MODDING.md) | Lua scripts for the game and for your car. |
| [BlurCef](https://github.com/C6G3/BlurCEF/blob/main/docs/MODDING.md) | Web pages: a dashboard that shows the speed, and windows in the game. |
| [BlurAdvancedCamera](https://github.com/C6G3/BlurAdvancedCamera/blob/main/docs/MODDING.md) | The position of the eyes of the driver in your car. |
| [List of all functions](https://c6g3.github.io/BlurScriptHook/) | All functions and variables of the game for scripts, each with a description. |

These two programs help you:

| Program | Function |
| --- | --- |
| [26Viewer](https://github.com/C6G3/26Viewer) | Makes a new add-on. Shows and changes the files of the game and of add-ons. |
| [Add-on for Blender](https://github.com/C6G3/Blur-Model-Tools) | Opens and saves the 3D models and the animations of Blur in Blender. |

## Online play

You cannot play online while plugins are active. If you select **online** in the multiplayer menu, Blur shows this message:

![The message "ASI loader detected" in the menu of Blur](docs/online.jpg)

To play online:

1. Close Blur.
2. In `[game folder]`, change the name `winmm.dll` to `winmm.dll.bak`. All plugins are then off.
3. Start Blur.

To use the plugins again, close Blur, and remove `.bak` from the name. Single player, split-screen and the local network are always possible.

## If something is incorrect

First, open `[game folder]\scripts\BlurAddOns.log`. The plugin writes this file again each time the game starts. It tells you which add-ons are in the
game, and what is incorrect in the others.

| What you see | Cause | What you do |
| --- | --- | --- |
| There is no log file, or its date is incorrect. | The game did not load the plugin. | Put `winmm.dll` from the zip file next to `Blur.exe` again. Some antivirus programs delete this file. |
| The log tells you: "This is not the Blur.exe the plugin was made for". | Your game does not have version 1.2. | Install version 1.2 of Blur. |
| The car is not in the showroom. | The log tells you the cause. | Do the correction, and start the game again. |
| In the showroom, the car has the sound of a different car. | The add-on contains no `audio\showroom.wav`. | Add this file. In a race, the car has its own sound. |
| Other players see a car of the game. | They have a different version of the plugin, or the firewall stops the connection. | Install the same version on all PCs, and let Blur use private networks. |

If this does not help you, [write to us](https://github.com/C6G3/BlurAddOns/issues), and add the log file.

## Tests

These functions were tested in the game in December 2026 and January 2027:

- a new car in the showroom and in races, as a folder and as a `.pak` file
- shared files: scripts, animations and sounds of a different add-on
- a race in a local network with two copies of the game, where only one copy had the car
- the same race with a slow connection, and with a connection that stopped
- mirrors, lights in the cabin, and parts that move
- indicators, headlights, underglow, horn and siren, alone and in a local network
- flares and cookies in the color of a lamp, also of a lamp that shows a web page
- the driver with a gear lever, with two paddles and with one paddle
- shared values in Lua, HTML and `BlurAddOns.json`

These items were not tested in the game: more than two players, and two players on one screen.

## Thanks

- [ThirteenAG](https://github.com/ThirteenAG/Ultimate-ASI-Loader) made Ultimate ASI Loader, the `winmm.dll` in the zip file.
- [TsudaKageyu](https://github.com/TsudaKageyu/minhook) made MinHook.
- Aib0t (Bluriest, AMAX-EMU), tobii-dev (blur-lua-loader, blur-d3d9-hooks) and 7tg (blur-tr) did the first work on Blur.

Blur is the property of Activision. This project contains no files of the game and no cars. To build the plugin, see
[docs/BUILDING.md](docs/BUILDING.md).
