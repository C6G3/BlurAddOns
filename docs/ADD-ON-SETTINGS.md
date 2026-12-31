# The settings of an add-on

An add-on can contain the file `BlurAddOns.ini`. It has the settings of this add-on for the plugin BlurAddOns. This guide describes all lines that you
can use in it.

The file `[game folder]\scripts\BlurAddOns.ini` has the same name, but it contains the settings of the player.

- [Name and local network](#name-and-local-network)
- [Mirrors](#mirrors)
- [Lights in the cabin](#lights-in-the-cabin)
- [Indicators, underglow, horn and siren](#indicators-underglow-horn-and-siren)
- [First values for scripts and pages](#first-values-for-scripts-and-pages)
- [Parts with new names](#parts-with-new-names)
- [For your own plugin (C++)](#for-your-own-plugin-c)

You can change the file with a text editor. The plugin ignores all lines with `;` at their start. Use them for your notes.

The plugin reads all parts with `[ ]` again when you save the file. Thus you can change them while you are in the car. For the lines above the first `[ ]`,
start the game again.

## Name and local network

These lines are at the top of the file, before the first `[ ]`:

```ini
Id=my_car
Share=1
StandIn=Dodge_ViperACR_Stock
```

| Line | Function | If the line is not there |
| --- | --- | --- |
| `Id=` | The permanent name of the add-on. Other add-ons use it to find your files: `my_car/roof.cycle`. See [Shared files](SHARED-FILES.md#the-name-of-your-add-on). | The name is the name of the folder or of the `.pak` file. |
| `Share=` | `1`: the other players in your local network get your car from your PC. `0`: they see the car from `StandIn=`. | `1` |
| `StandIn=` | A car of the game. Other players see this car when they cannot get your car. | The first car of the game in the same class. |

For `StandIn=`, use the name of the 3D model in the folder `models\vehicles` of the game, without `.model`. 26Viewer shows these names.

## Mirrors

A mirror of your car can show what is behind the car. The game makes one picture for the mirror at the top of the screen. The plugin shows a part of this
picture on each mirror of your car. Thus the mirrors have almost no effect on the speed of the game.

**In the 3D model:** give the glass of each mirror a texture of its own. Do not use this texture for a different part.
The texture must be a new one. The plugin does not find the textures of the cars of the game.

**In `BlurAddOns.ini`:** write one part for each mirror. The name after `Mirror` is your decision.

```ini
[Mirror Left]
Texture=my_car_mirror_left
Look=-15 0
See=17 12
Brightness=1
```

| Line | Function | Permitted values | If the line is not there |
| --- | --- | --- | --- |
| `Texture=` | The name of the texture on the glass, without the extension. This line is necessary. | | |
| `Look=` | The direction in which the mirror looks, in degrees. The first number is to the right, and the second number is up. `0 0` is directly to the rear. Use a negative number for left or down. | -70 to 70 | `0 0` |
| `See=` | How much you see in the mirror, in degrees: the width, then the height. A smaller number makes all items larger. | 1 to 90 | `20 12` |
| `Brightness=` | The brightness. `1` is the brightness of the world. | 0 to 10 | `1` |

To find the correct values, sit in the car and look at the mirror. Change the numbers in the file, save it, and go back to the game.

## Lights in the cabin

Your car can have lamps in its cabin that a player sets to on or off. A lamp can be only a bright strip. It can also put light on the seats and on the
driver.

**In the 3D model:** give the lamp a texture of its own. This texture is the lamp when it is on.
The texture must be a new one. The plugin does not find the textures of the cars of the game.

**In `BlurAddOns.ini`:**

```ini
[Light Reading Left]
Texture=my_car_light_left
Brightness=4
Off=3A3A38
On=0
Fade=0.25
Point=0 0.750 0.274
Towards=-0.40 0.05 0.22
Angle=72
Reach=1.3
Colour=FFE4BC
Strength=1
```

These lines tell the plugin what the lamp looks like:

| Line | Function | Permitted values | If the line is not there |
| --- | --- | --- | --- |
| `[Light Reading Left]` | The name of the light is `Reading Left`. Scripts use this name. | | |
| `Texture=` | The name of the texture on the lamp, without the extension. | | You do not see the lamp. You see only its light on other parts. |
| `Brightness=` | How bright the lamp is when it is on. `1` is as bright as the texture. | 0 to 50 | `2` |
| `Off=` | The color of the lamp when it is off: red, green and blue, as on web pages. | `000000` to `FFFFFF` | almost black |
| `On=` | `1`: the lamp is on from the start. `0`: it is off. | 0 or 1 | `0` |
| `Fade=` | The time to go on or off, in seconds. | 0 to 10 | `0.2` |

These lines tell the plugin where the light goes. They are necessary only when the lamp must put light on other parts:

| Line | Function | Permitted values | If the line is not there |
| --- | --- | --- | --- |
| `Reach=` | How far the light goes, in meters. | 0 to 20 | `0`: no light on other parts |
| `Point=` | The position of the lamp in the car, in meters from the center of the car: right, up, forward. | -20 to 20 | `0 0 0` |
| `Towards=` | A position in the car. The lamp points to it. | -20 to 20 | `0 -1 0`: down |
| `Angle=` | The width of the light, in degrees. | 1 to 170 | `75` |
| `Colour=` | The color of the light. | `000000` to `FFFFFF` | a warm white |
| `Strength=` | How strong the light is. `1` is a usual reading lamp. | 0 to 100 | `1` |

### Set a light to on or off with a click

Two more files are necessary. They use the plugins [BlurTriggers](https://github.com/C6G3/BlurTriggers) and
[BlurScriptHook](https://github.com/C6G3/BlurScriptHook).

`BlurTriggers.ini` in your add-on makes the button:

```ini
[Trigger Reading Left]
Point=-0.013 0.752 0.320
View=inside
Reach=0.018
Text=Reading light
Script=lights.lua
Function=light
```

`lua\lights.lua` in your add-on does the work:

```lua
function light(part, event, amount, trigger)
    local is_on = car.light(trigger)
    car.label(trigger, is_on and "Light off" or "Light on")
end
```

| Item | Function |
| --- | --- |
| `Point=` | The position of the button in the car, in the same units as above. |
| `View=inside` | The button is available only when you sit in the car. |
| `Reach=0.018` | How near the pointer must be to the button, in meters. |
| `Script=lights.lua` | The script that contains the function. The plugin finds it in the folder `lua` of your add-on. |
| `Function=light` | The function in this script. You write this function, thus its name is your decision. |
| `part, event, amount, trigger` | The values that your function gets with each click. `trigger` is the name of the trigger. In this example, the trigger and the light have the same name. |
| [`car.light(name)`](https://c6g3.github.io/BlurScriptHook/#car.light) | Sets the light to on when it is off, and to off when it is on. It gives you `true` when the light is then on. |
| [`car.label(trigger, text)`](https://c6g3.github.io/BlurScriptHook/#car.label) | Changes the text near the pointer. |

Here, `Function=open` is not possible. `open` is the function of BlurTriggers for doors and animations, and it does not know lights.

These functions are related:

| Function | Difference |
| --- | --- |
| `car.light("Reading Left", true)` | Always sets the light to on. With `false`, it always sets it to off. |
| [`car.is_lit("Reading Left")`](https://c6g3.github.io/BlurScriptHook/#car.is_lit) | Tells you if the light is on. It does not change it. |

## Indicators, underglow, horn and siren

These parts of the file have a guide of their own: [Indicators, lights, horn and siren](LIGHTS-AND-SIREN.md).

| Part | Function |
| --- | --- |
| `[Indicators]` | Which lamps are indicators, how frequently they are bright, their halo and their sound. |
| `[Headlights]` | Which lamps are the high beams. |
| `[Switch]` | The sound of the lever when you set lights to on or off. |
| `[Underglow]` | The light on the road below the car. |
| `[Horn]` | The sound of the horn. |
| `[Siren]`, `[Siren …]` | The sound of the siren, and the patterns of its lamps. |
| `[Rotate …]` | A part that turns, for example a beacon. |

## First values for scripts and pages

`electrics.values` is a table that scripts, web pages and plugins use together. The part `[Values]` writes the first values into it:

```ini
[Values]
beacon_speed=360
theme=blue
```

`beacon_speed` is then `electrics.values.beacon_speed` in a script and in a page. The names are your decision.
[Shared values](SHARED-VALUES.md) describes the table, with examples.

## Parts with new names

The name of a part in the 3D model tells the game what the part does. For example, `e_door_left` is a door. BlurAddOns adds new types of names. With
them, a script can move parts for which the game has no name, and the plugin can use more lamps.

| Name in the 3D model | Use it for | Name in a script |
| --- | --- | --- |
| `e_EngineBlock` | the engine | `"Engine Block"` |
| `e_Needle_Speed` | the needle of an instrument | `"Needle Speed"` |
| `e_MirrorSurface_Left` | the glass of a mirror | `"MirrorSurface Left"` |
| `e_Extra_Flap` | all other parts | `"Extra Flap"` |
| `e_HazardButton` | the button for the hazard lights | `"HazardButton"` |
| `e_Siren_1` to `e_Siren_12` | the lamps of a siren | `"Siren 1"` |
| `e_HeadLight_Left_1`, `e_SignalLight_FrontLeft_2` … | more lamps at one position. See [Two or more lamps at one position](LIGHTS-AND-SIREN.md#two-or-more-lamps-at-one-position). | `"HeadLight Left 1"` |
| `e_Underglow_Front`, `_Back`, `_Left`, `_Right` | the positions of the light below the car | |

For the first four types, the word after the last `_` is your decision. Capital letters are not important.

> [!NOTE]
> All cars together can have a maximum of 52 of these names. If there are more, the other parts do not move, and `BlurAddOns.log` tells you about it.

The [add-on for Blender](https://github.com/C6G3/Blender-Blur-Import-export/blob/main/docs/PARTS.md) gives a part its name.

This is a full script that turns the needle of a speedometer. Put it into the folder `lua` of your add-on:

```lua
local CENTER, DIRECTION = { -0.39, 0.47, 0.79 }, { 0, 0.33, -0.94 }

on_frame(function()
    local now = car.now()
    if now then
        car.turn("Needle Speed", now.kmh * 0.56, CENTER, DIRECTION)
    end
end)
```

| Item | Function |
| --- | --- |
| [`on_frame(function)`](https://c6g3.github.io/BlurScriptHook/#on_frame) | Runs the function for each frame. Thus the needle moves smoothly. |
| [`car.now()`](https://c6g3.github.io/BlurScriptHook/#car.now) | Gives you the values of the car at this moment. `now.kmh` is the speed in km/h. |
| [`car.turn(part, degrees, point, direction)`](https://c6g3.github.io/BlurScriptHook/#car.turn) | Turns the part by this number of degrees from its position in the 3D model, and holds it there. |
| `CENTER` | A point on the axis of the needle, in meters from the center of the car: right, up, forward. |
| `DIRECTION` | The direction of the axis. |
| `0.56` | The number of degrees for 1 km/h. It is different for each scale. |

These functions also move a part:

| Function | Use it for |
| --- | --- |
| [`car.shift(part, right, up, forward)`](https://c6g3.github.io/BlurScriptHook/#car.shift) | a movement in a straight line, for example an engine that vibrates |
| [`car.open(part)`](https://c6g3.github.io/BlurScriptHook/#car.open) | doors, lids, windows and mirrors |
| [`car.animate(clip)`](https://c6g3.github.io/BlurScriptHook/#car.animate) | a movement of many parts that you make in Blender |

## For your own plugin (C++)

BlurAddOns exports these functions. Get them with `GetProcAddress`. `car` is the number of a car.

| Function | What it does |
| --- | --- |
| `int BlurAddOnsRead(int car, const char* file, char* buffer, int room)` | Copies a file from the add-on of this car into your buffer. You get the length of the file, or -1. |
| `int BlurAddOnsList(int car, const char* folder, char* buffer, int room)` | Gives you the names of the files in a folder of this add-on, one on each line. |
| `int BlurAddOnsPart(const char* name)` | Gives you the number of a part with a new name: its type × 256 + its position. You get -1 if there is no such name. |
| `int BlurAddOnsSwitch(const char* what, int how)` | Sets `left`, `right`, `hazard`, `headlights`, `high beams`, `fog lights`, `taillights`, `underglow`, `siren` or `horn`. `how` and the result are as for `BlurAddOnsLight`. |
| `int BlurAddOnsLight(int car, const char* light, int how)` | Sets a light in the cabin. `how` is `1` for on, `0` for off, `2` for a change, and `-1` for a question. You get `1` when the light is then on, `0` when it is off, and `-1` when the car has no such light. |

For all other files, use the header in [Shared files](SHARED-FILES.md#for-your-own-plugin-c). For `electrics.values`, use the header in
[Shared values](SHARED-VALUES.md#example-6-your-own-plugin-in-c).

## Related guides

| Guide | Subject |
| --- | --- |
| [Make an add-on car](MAKE-A-CAR.md) | The start for a new car. |
| [Shared files](SHARED-FILES.md) | Use files of a different add-on. |
| [Shared values](SHARED-VALUES.md) | `electrics.values` for scripts, pages and plugins. |
| [Indicators, lights, horn and siren](LIGHTS-AND-SIREN.md) | The lamps of the car, and their keys. |
| [BlurTriggers](https://github.com/C6G3/BlurTriggers/blob/main/docs/MODDING.md) | All lines of `BlurTriggers.ini`. |
| [BlurScriptHook](https://github.com/C6G3/BlurScriptHook/blob/main/docs/MODDING.md) | How to write scripts. |
