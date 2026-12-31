# Shared files

All add-ons and all scripts can use the files of each other. This guide tells you how to use a file of a different add-on, and how to make an
add-on that gives its files to others.

- [What it is for](#what-it-is-for)
- [The tree](#the-tree)
- [How a name is found](#how-a-name-is-found)
- [Examples](#examples)
- [The name of your add-on](#the-name-of-your-add-on)
- [In a network](#in-a-network)
- [If a file is not found](#if-a-file-is-not-found)
- [For your own plugin (C++)](#for-your-own-plugin-c)

## What it is for

| You want to | Do this |
| --- | --- |
| use the roof animation of a different car | Write `chiron/roof.cycle`. You do not make a copy of the file. |
| make an add-on that contains only sounds | Put the sounds into its folder `audio`. All cars and scripts can play them. |
| use the same Lua functions in many add-ons | Put them into one script. The other scripts get them with `use()`. |
| add items to a different add-on | Make an add-on of your own. It can use all files of the other add-on, also when that is a `.pak` file. |

These versions, or newer versions, are necessary: BlurAddOns 0.17, BlurScriptHook 0.18, BlurTriggers 0.6 and BlurCef 0.4.

## The tree

BlurAddOns makes one list of all shared files when the game starts. Because this list has the structure of folders, these guides call it **the
tree**. The tree is only in the memory of the PC. The plugin does not make copies of the files.

The first folder tells you the type of the file. The second folder is the name of the add-on:

```text
lua
├── my_script.lua                 your own script
└── chiron
    └── roof.lua                  a script of the add-on chiron
animations
└── chiron
    └── roof.cycle                an animation of the add-on chiron
audio
└── chiron
    └── roof motor.wav            a sound of the add-on chiron
BlurCef
└── chiron
    └── dash.html                 a web page of the add-on chiron
addons
└── chiron                        all files of the add-on chiron, as they are in its folder
    ├── chiron.bin
    └── ui\data\chiron.bpr
```

Two files with the same name do not cause a problem, because each add-on has its own folder in the tree.

| Folder in the tree | Files in it | Where they are on the disk |
| --- | --- | --- |
| `lua` | Lua scripts (`.lua`) | your own: `[game folder]\scripts\BlurScriptHook`<br>add-ons: their folder `lua` |
| `animations` | animations (`.cycle`) | your own: `[game folder]\scripts\BlurTriggers`<br>add-ons: their folder `animations` |
| `audio` | sounds (`.wav`) | your own: `[game folder]\scripts\BlurTriggers`<br>add-ons: their folder `audio` |
| `BlurCef` | web pages | add-ons: their folder `BlurCef` |
| `addons` | all files of each add-on | `[game folder]\addons` |

You can make more folders in each of these folders. The file `audio\metal\door open.wav` of the add-on `sound_pack` is
`audio/sound_pack/metal/door open.wav` in the tree.

A file or a folder with the character `_` at the start of its name is off. It is not in the tree.

You can write `/` or `\`. Capital letters and small letters are the same.

## How a name is found

You write a name such as `roof.cycle`. The plugins look for the file in this sequence, and use the first file that they find:

1. In the folder of the file that uses the name.
2. In the same add-on: first in the folder for this type of file, then in the full add-on.
3. In your own files in `[game folder]\scripts`.
4. In a different add-on, if its name is at the start.

These examples are for the add-on `my_car`. A line in its `BlurTriggers.ini` uses the name:

| The line | The file that you get |
| --- | --- |
| `Clip=roof.cycle` | `animations\roof.cycle` in `my_car`. If it is not there, your own `roof.cycle` in `scripts\BlurTriggers`. |
| `Clip=animations/roof.cycle` | `animations\roof.cycle` in `my_car`. This is the full path in the add-on. |
| `Clip=soft/roof.cycle` | `animations\soft\roof.cycle` in `my_car`. |
| `Clip=chiron/roof.cycle` | `animations\roof.cycle` in the add-on `chiron`. |
| `Script=roof.lua` | `lua\roof.lua` in `my_car`. If it is not there, your own `roof.lua` in `scripts\BlurScriptHook`. |
| `Script=/lua/roof.lua` | Always your own `roof.lua`. A `/` at the start tells the plugins to start at the top of the tree. |

You do not write the name of your own add-on. Thus your lines continue to work when the name of the add-on changes.

## Examples

### A trigger plays an animation of its own add-on

A **trigger** is a point on a car that you can click. The plugin [BlurTriggers](https://github.com/C6G3/BlurTriggers) makes them. This is a part of
`addons\my_car\BlurTriggers.ini`:

```ini
[Trigger Roof]
Part=Wing Top
Text=Open roof | Close roof
Clip=roof.cycle
Function=open
```

| Line | Function |
| --- | --- |
| `[Trigger Roof]` | Makes a trigger with the name `Roof`. |
| `Part=Wing Top` | Puts the trigger on this part of the 3D model. In the model, the name of the part is `e_Wing_Top`. |
| `Text=…` | The text near the pointer. The first text shows when the roof is closed, and the second text when it is open. |
| `Clip=roof.cycle` | The animation. Because `my_car` contains `animations\roof.cycle`, the name of the file is sufficient. |
| `Function=open` | What a click does. With `Clip=`, `open` plays the animation to its end. The subsequent click plays it back to its start. |

**Why is there no line `Script=`?** Because `open` is a function of BlurTriggers. It is the only function that the plugin has, and it can do three
things:

| Lines in the trigger | What `Function=open` does |
| --- | --- |
| `Part=` with a door, a lid, a window or a mirror | Opens this part, or closes it. |
| `Clip=` | Plays the animation to its end, or back. |
| `Script=` | Nothing. BlurTriggers then calls the function `open` in your script. |

All other names are functions that you write in a Lua script. For these functions, the line `Script=` is necessary. The
[guide of BlurTriggers](https://github.com/C6G3/BlurTriggers/blob/main/docs/MODDING.md) shows how to write one.

### A trigger plays an animation of a different add-on

Use the same trigger, and change one line:

```ini
Clip=chiron/roof.cycle
```

`chiron` is the name of the other add-on. The animation moves parts by their names. Thus your car must have parts with the same names as the parts of
the Chiron. If a part is not there, it does not move.

If the player does not have the add-on `chiron`, the trigger does nothing. The file `BlurTriggers.log` then tells you which file is missing.

### A script plays a sound of a different add-on

This is the full script `addons\my_car\lua\horn.lua`:

```lua
on_key("F6", function()
    car.sound("sound_pack/metal/horn.wav", "Bonnet", 0.8)
end)
```

| Item | Function |
| --- | --- |
| [`on_key(key, function)`](https://c6g3.github.io/BlurScriptHook/#on_key) | Runs a function each time you press this key. |
| [`car.sound(file, part, volume)`](https://c6g3.github.io/BlurScriptHook/#car.sound) | Plays a `.wav` file one time. The sound comes from the position of the part. A volume of 1 is the usual volume. |
| `sound_pack/metal/horn.wav` | The file `audio\metal\horn.wav` of the add-on `sound_pack`. |

These functions also use a sound:

| Function | Difference |
| --- | --- |
| [`car.loop`](https://c6g3.github.io/BlurScriptHook/#car.loop) | Plays the sound again and again, until you stop it. |
| [`car.open`](https://c6g3.github.io/BlurScriptHook/#car.open), [`car.close`](https://c6g3.github.io/BlurScriptHook/#car.close) | Move a part, and play the sound during the movement. |
| [`car.animate`](https://c6g3.github.io/BlurScriptHook/#car.animate) | Plays an animation, and plays the sound during the movement. |

### A script uses the functions of a different script

The add-on `tool_pack` contains the script `lua\units.lua`:

```lua
function mph(meters_per_second)
    return meters_per_second * 2.237
end
```

A script in a different add-on, or your own script, uses it:

```lua
local units = use("tool_pack/units.lua")

on_frame(function()
    local now = car.now()
    if now then
        draw_text(0.5, 0.9, string.format("%.0f mph", units.mph(now.speed)), { align = "centre" })
    end
end)
```

| Item | Function |
| --- | --- |
| [`use(script)`](https://c6g3.github.io/BlurScriptHook/#use) | Starts the other script if necessary, and gives you its functions. Here, `units.mph` is the function `mph` of `units.lua`. |
| [`on_frame(function)`](https://c6g3.github.io/BlurScriptHook/#on_frame) | Runs a function for each frame, that is, many times each second. |
| [`car.now()`](https://c6g3.github.io/BlurScriptHook/#car.now) | Gives you the values of your car at this moment. `now.speed` is the speed in meters each second. If there is no car, you get `nil`. |
| [`draw_text(x, y, text, options)`](https://c6g3.github.io/BlurScriptHook/#draw_text) | Writes a text on the screen for one frame. `0, 0` is the top left corner, and `1, 1` is the bottom right corner. |

### Do something only when a different add-on is there

```lua
if files.exists("chiron/roof.cycle", "animations") then
    print("The animation of the Chiron is available")
end
```

| Function | What you get |
| --- | --- |
| [`files.exists(name, type)`](https://c6g3.github.io/BlurScriptHook/#files.exists) | `true` when there is such a file. The type is a folder of the tree: `"lua"`, `"animations"`, `"audio"` or `"BlurCef"`. |
| `files.find(name, type)` | The full position of the file in the tree, or `nil`. |
| [`files.list(folder)`](https://c6g3.github.io/BlurScriptHook/#files.list) | The positions of all files in a folder of the tree. |
| [`files.read(name, type)`](https://c6g3.github.io/BlurScriptHook/#files.read) | The contents of a file as text. The maximum is 4 MB. |

A script can read files, but it cannot write files.

### An add-on that contains only sounds

This is the full add-on. No other file is necessary:

```text
[game folder]\addons\sound_pack\audio\metal\door open.wav
[game folder]\addons\sound_pack\audio\metal\door close.wav
```

Other add-ons write `sound_pack/metal/door open.wav`. The procedure for an add-on with only animations, scripts or web pages is the same.

**When do the scripts of an add-on run?**

| Where the script is | When it runs |
| --- | --- |
| in the folder `lua` of an add-on with a car | while the player drives this car |
| in the folder `lua` of an add-on without a car | from the start of the game |
| in a folder in `lua`, for example `lua\tools` | when a trigger, a web page or a different script uses it |

## The name of your add-on

The name of an add-on in the tree is the name of its folder, or the name of its `.pak` file without `.pak`. When a player changes the name of the file,
other add-ons can no longer find it. To prevent this, give the add-on a permanent name in its `BlurAddOns.ini`:

```ini
Id=chiron
```

| | Name in the tree |
| --- | --- |
| `Id=` is empty, or the line is not there | the name of the folder or of the `.pak` file |
| `Id=chiron` | `chiron`, also when the file is `Chiron Pur Sport v2.pak`. The name of the file also continues to work. |
| two add-ons have the same `Id=` | The first add-on gets the name. The second add-on gets the name of its folder. `BlurAddOns.log` tells you about it. |

Use only letters, digits, spaces, `_` and `-` in an `Id=`.

## In a network

| Where you play | What you can use |
| --- | --- |
| single player | All shared files. |
| local network | All shared files. The other players get only the parts that make your car: its data, its 3D model, its animations and its sounds. They do not get scripts or web pages. |
| online | Not possible while plugins are active. See [Online play](../README.md#online-play). |

## If a file is not found

1. Start a race, and press **F8** to open the console of [BlurScriptHook](https://github.com/C6G3/BlurScriptHook).
2. Type `scripts`, and press Enter. You see all scripts, also the scripts of add-ons, and when each of them starts.
3. Type `files.list("animations")`, and press Enter. You see all animations with their positions in the tree. You can also use `"lua"`, `"audio"`,
   `"BlurCef"` or the name of an add-on.
4. Compare the list with the name in your file.

These log files also tell you about files that are missing. They are in `[game folder]\scripts`:

| File | What it tells you |
| --- | --- |
| `BlurAddOns.log` | which add-ons are there, and what they share |
| `BlurTriggers.log` | why a trigger does nothing |
| `BlurScriptHook.log` | errors in scripts |
| `BlurCef.log` | errors in web pages |

## For your own plugin (C++)

Your `.asi` plugin can also use the shared files. Copy [`sdk/BlurFiles.hpp`](../sdk/BlurFiles.hpp) into your project. No library is necessary.

```cpp
#include "BlurFiles.hpp"

blurfiles::mount("my_type", pluginFolder / "items");

for (const std::string& place : blurfiles::list("my_type"))
    if (const auto content = blurfiles::read(place))
        use(*content);
```

| Function | What it does |
| --- | --- |
| `mount(where, folder)` | Puts a folder of the disk into the tree. In this example, all plugins and scripts find your files below `my_type`. |
| `list(folder)` | Gives you the positions of all files in a folder of the tree. `my_type` contains your files, and the files in the folder `my_type` of each add-on. |
| `read(place)` | Gives you the contents of a file. |
| `find(type, name, own)` | Finds a file, as in [How a name is found](#how-a-name-is-found). `own` is the add-on, or the file, that uses the name. |
| `size(place)` | Gives you the number of bytes in a file. |
| `owner(place)` | Gives you the name of the add-on that contains the file. |
| `ofCar(car)`, `carsOf(addOn)` | Give you the add-on of a car, and the cars of an add-on. |
| `isThere()` | Tells you if the tree is available. It is not available without BlurAddOns 0.17 or newer. |

`use(*content)` is not a function of the header. At this position, write the code that uses the file.

You can call all these functions from each thread. Call them after the game shows its first screen, because BlurAddOns finds the add-ons before that time.

## Related guides

| Guide | Subject |
| --- | --- |
| [Make an add-on car](MAKE-A-CAR.md) | The start for a new car. |
| [The settings of an add-on](ADD-ON-SETTINGS.md) | All lines of `BlurAddOns.ini`: name, local network, mirrors and lights. |
| [BlurTriggers](https://github.com/C6G3/BlurTriggers/blob/main/docs/MODDING.md) | Doors, buttons and knobs that you click. |
| [BlurScriptHook](https://github.com/C6G3/BlurScriptHook/blob/main/docs/MODDING.md) | Lua scripts. |
| [BlurCef](https://github.com/C6G3/BlurCEF/blob/main/docs/MODDING.md) | Web pages in the game and in the dashboard. |
| [List of all functions](https://c6g3.github.io/BlurScriptHook/) | Each function of the game and of the plugins, with an example. |
