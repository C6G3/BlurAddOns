# Build BlurAddOns

This guide is for developers. A player does not build the plugin: the [Releases](https://github.com/C6G3/BlurAddOns/releases) contain all files.

`[game folder]` is the folder that contains `Blur.exe`.

## Build and install

Visual Studio 2022 with **Desktop development with C++** is necessary.

1. Open PowerShell in the folder of the project.
2. Build the plugin:

   ```powershell
   .\build.ps1
   ```

   The plugin and the ASI loader are then in the folder `dist`.
3. Close the game.
4. Put the files into the game:

   ```powershell
   .\install.ps1 -Game "[game folder]"
   ```

To remove the plugin, close the game, and use this command:

```powershell
.\install.ps1 -Game "[game folder]" -Remove
```

The game is a 32-bit program. Thus all files must be 32-bit. If a file is not 32-bit, the build stops with an error.

## Do the tests

These items are also necessary for the tests:

- [Python](https://www.python.org/) with NumPy and Pillow
- a graphics card

Use this command:

```powershell
.\build.ps1 -Test -Game "[game folder]"
```

The test programs load the code of your `Blur.exe`, and call the functions that the plugin uses. They also examine all add-ons in
`[game folder]\addons`. No file in `[game folder]` changes, and the game does not start.

## The folders of the project

| Folder or file | Contents |
| --- | --- |
| `src` | the plugin |
| `sdk/BlurFiles.hpp` | the shared files for other plugins. See [Shared files](SHARED-FILES.md#for-your-own-plugin-c). |
| `sdk/BlurElectrics.hpp` | the shared values for other plugins. See [Shared values](SHARED-VALUES.md#example-6-your-own-plugin-in-c). |
| `tools` | programs that make files for a car |
| `tests` | the test programs |
| `third_party` | [MinHook](https://github.com/TsudaKageyu/minhook), and the license of the ASI loader |

These are the most important files in `src`:

| File | Function |
| --- | --- |
| `AddOns` | Puts the cars into the game. |
| `Menus`, `lua/addon_cars.lua` | Put the cars into the menus of the game. |
| `Pictures`, `Silhouettes` | Give the menus a picture and a silhouette of each new car. |
| `Showroom` | Plays the engine sound of a new car in the showroom. |
| `FileTree` | Contains the tree of shared files. |
| `Lan`, `Exchange` | Send the cars from PC to PC in a local network. |
| `CarFiles`, `DataPack` | Examine all data that comes from a different PC. |
| `LobbyCar` | Keeps the add-on car of the player after a race. |
| `Loading` | Corrects three faults of the game. Two of them stop it on the loading screen. One shows a race with a black picture. |
| `BlurAddOns.json` | The settings of the player. The build puts them into the plugin. |
| `SettingsTree.hpp` | Reads `.json` files, and tells the user which line has an error. This file is the same in all five plugins. If you change it, copy it into the others. |
| `Settings`, `OwnSettings` | Read the `BlurAddOns.json` of the player, and of an add-on. |
| `CarLightSetup`, `CarLights` | Know which lamps are on: indicators, beams, underglow and siren. |
| `LampLook`, `Shine` | Look at the color of a lamp, and calculate its flare and its cookie. |
| `LampFlares`, `Glow`, `RoadLights` | Make them: flares of the game, the soft glow, and the light on the road. |
| `Controls`, `Keys` | The keys for the lights, the horn and the siren. |
| `Horns`, `GameSiren`, `SoundBank`, `WavSounds.hpp` | Play the horn, the siren and the clicks. `SoundBank` reads the sirens of the game. |
| `Driver` | Moves the hands of the driver to the gear lever, or the fingers to the paddles. |
| `Electrics`, `Value` | Contain the table `electrics.values`. |
| `LightTalk`, `NetTalk` | Tell the other PCs in a local network which lamps are on. |
| `Mirrors`, `Lights` | Operate the mirrors of an add-on car, and the lights in its cabin. |
| `Device`, `ShaderPatch` | Change what the game sends to the graphics card. `ShaderPatch` adds the lights to the pixel shaders of the car and its driver. |
| `Lamps` | Corrects a fault of the game with lamps that have damage. |
| `OnlineLock.hpp` | Prevents online play while plugins are active. |

## Functions for other plugins

`src/Plugin.cpp` contains all functions that `BlurAddOns.asi` exports:

| Functions | For |
| --- | --- |
| `BlurFiles…` | The shared files. Use them through [`sdk/BlurFiles.hpp`](../sdk/BlurFiles.hpp). |
| `BlurElectrics…` | The shared values. Use them through [`sdk/BlurElectrics.hpp`](../sdk/BlurElectrics.hpp). |
| `BlurAddOnsRead`, `BlurAddOnsList` | The files of the add-on of one car. BlurTriggers uses them to read `BlurTriggers.json`. |
| `BlurAddOnsLight` | The lights in the cabin of an add-on car. BlurScriptHook uses it for `car.light`. |
| `BlurAddOnsSwitch` | The indicators, the other lamps, the underglow, the horn and the siren of the car of the player. |
| `BlurAddOnsPart` | The number of a part that only an add-on car has. |

## Make a release

1. Write the new version into `CMakeLists.txt`.
2. Write the changes into `docs/releases/v<version>.md`. GitHub shows this text on the page of the release.
3. Commit the files, and push them to `main`.
4. Push a tag with the name of the version, for example `v0.18.0`.

`.github/workflows/release.yml` then makes the `.zip` file and the release.

## The ASI loader

The ASI loader is not in this repository. `tools/get_loader.ps1` gets the 32-bit version from an official release of
[Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader), and compares its checksum. Then it changes the name from `dinput8.dll` to
`winmm.dll`. Other mods for Blur use the name `dinput8.dll`, and AMAX uses the name `d3d9.dll`.
