# The settings of an add-on

An add-on can contain the file `BlurAddOns.json`. It has the settings of this add-on for the plugin BlurAddOns. This guide describes all names that you
can use in it.

The file `[game folder]\scripts\BlurAddOns.json` has the same name, but it contains the settings of the player.

- [How to write the file](#how-to-write-the-file)
- [Name and local network](#name-and-local-network)
- [Lamps, indicators, underglow, horn and siren](#lamps-indicators-underglow-horn-and-siren)
- [Lamps in the cabin](#lamps-in-the-cabin)
- [Mirrors](#mirrors)
- [How the driver changes the gear](#how-the-driver-changes-the-gear)
- [First values for scripts and pages](#first-values-for-scripts-and-pages)
- [Parts with new names](#parts-with-new-names)
- [For your own plugin (C++)](#for-your-own-plugin-c)

26Viewer makes this file for each new add-on. The top of the file describes each name in one line.

## How to write the file

The file is a text file in the JSON format. Open it with a text editor. This is a full file with two settings:

```json
{
    // This line is a comment.
    "addon": { "id": "my_car", "share": true },
    "horn": { "sound": "my horn.wav", "volume": 0.7 }
}
```

| Item | Rule |
| --- | --- |
| `{ }` | A group. It contains names with their values. Put a comma between them. A comma after the last one is permitted. |
| `"addon":` | A name, in quotation marks, and then `:`. Capital letters, spaces and `_` are not important: `"stand_in"` and `"Stand In"` are the same name. |
| `"my horn.wav"` | A text, in quotation marks. |
| `0.7`, `true`, `false` | A number, and the words for yes and no. They have no quotation marks. |
| `[-15, 0]` | A list, with a comma between its items. |
| `// …` | A comment. The plugin ignores it. |

- **You can change the file while you are in the car.** The plugin reads it again when you save it. Only for the group `addon`, start the game again.
- **If there is an error,** `[game folder]\scripts\BlurAddOns.log` shows the number of the line and the names that are possible there. The plugin then uses the usual
  value for this name. If a `}` or a quotation mark is missing, the plugin cannot read the file, and ignores all of it.

## Name and local network

```json
"addon": { "id": "my_car", "share": true, "stand_in": "Dodge_ViperACR_Stock" }
```

| Name | Function | If it is not there |
| --- | --- | --- |
| `id` | The permanent name of the add-on. Other add-ons use it to find your files: `my_car/roof.cycle`. See [Shared files](SHARED-FILES.md#the-name-of-your-add-on). | The name is the name of the folder or of the `.pak` file. |
| `share` | `true`: the other players in your local network get your car from your PC. `false`: they see the car from `stand_in`. | `true` |
| `stand_in` | A car of the game. Other players see this car when they cannot get your car. | The first car of the game in the same class. |

For `stand_in`, use the name of the 3D model in the folder `models\vehicles` of the game, without `.model`. 26Viewer shows these names.

## Lamps, indicators, underglow, horn and siren

These groups have a guide of their own: [Indicators, lights, horn and siren](LIGHTS-AND-SIREN.md).

| Group | Function |
| --- | --- |
| `lights` / `headlights`, `low_beam`, `high_beam`, `fog_lights`, `running_lights`, `tail_lights`, `brake_lights`, `reversing_lights` | The flare around these lamps, and their light on the road. |
| `lights` / `indicators` | The same for the indicators. Also how frequently they are bright, and their sounds. |
| `lights` / `underglow` | The light on the road below the car. |
| `lights` / `siren` | The sounds of the siren, and the patterns of its lamps. |
| `lights` / `lever` | The sound of the lever when you set lights to on or off. |
| `horn` | The sound of the horn. |
| `turning_parts` | Parts that turn, for example a beacon. |

## Lamps in the cabin

A car can have lamps in its cabin that a player sets to on or off. They are lamps as all others. The plugin can also put their light on the seats, on the dashboard and on the driver.

> [!NOTE]
> This is a function of the plugin, not of the game. The game has no lamps in the cabin. Without the plugin, these lamps stay dark.

**In the 3D model:** make the lamp as [all other lamps](https://github.com/C6G3/Blur-Model-Tools/blob/main/docs/MATERIALS.md#how-lights-work): with the material `veh_Light_c_h` and its four UV maps. Give
its part a name that starts with `e_CabinLight_`. The words after it are your decision, and they are the name of the lamp:

| Name of the part | Name of the lamp |
| --- | --- |
| `e_CabinLight_Reading_Left` | `Reading Left` |
| `e_CabinLight_Footwell` | `Footwell` |

You write no line for the lamp. It is off at the start, and a script sets it to on. See [below](#set-a-lamp-to-on-or-off-with-a-click).

**In `BlurAddOns.json`:** each lamp can have a group in `cabin`. The name of the lamp is the name of its group. This group is necessary only if you change a value, or if the lamp must put light into the cabin:

```json
"lights": {
    "cabin": {
        "Reading Left": {
            "brightness": 2,
            "on": false,
            "fade": 0.25,
            "cookie": { "towards": [-0.4, 0.05, 0.22], "angle": 72, "reach": 1.3, "colour": "FFE4BC", "intensity": 1 }
        }
    }
}
```

| Name | Function | Permitted values | If it is not there |
| --- | --- | --- | --- |
| `"Reading Left"` | The name of the lamp. Scripts use this name. | | |
| `brightness` | How bright the lamp is when it is on. `1` is as bright as the other lamps of the car. | 0 to 50 | `1` |
| `on` | `true`: the lamp is on from the start. | `true`, `false` | `false` |
| `fade` | The time to go on or off, in seconds. | 0 to 10 | `0.2` |
| `cookie` | The light of the lamp in the cabin. | a group, see below | The lamp is bright, but it does not put light on other items. |

| Name in `cookie` | Function | Permitted values | If it is not there |
| --- | --- | --- | --- |
| `from` | The position of the light in the car, in meters from the center of the car: right, up, forward. | -20 to 20 | the position of the lamp |
| `towards` | A position in the car. The light points to it. | -20 to 20 | `[0, -1, 0]`: down |
| `angle` | The width of the light, in degrees. | 1 to 170 | `75` |
| `reach` | How far the light goes, in meters. This name is necessary. | 0 to 20 | `0`: no light |
| `colour` | The color of the light: red, green and blue, as on web pages. | `"000000"` to `"FFFFFF"` | a warm white |
| `intensity` | How strong the light is. `1` is a usual reading lamp. | 0 to 100 | `1` |

- **You can set this light in Blender.** The add-on [Blur Model Tools](https://github.com/C6G3/Blur-Model-Tools/blob/main/docs/PARTS.md#light-in-the-cabin-plugin-bluraddons) shows the light in the cabin,
  and writes these lines for you.
- A maximum of three lights can put light into the cabin at the same time.
- With `from`, a light is also possible without a lamp.

### Set a lamp to on or off with a click

Two more files are necessary. They use the plugins [BlurTriggers](https://github.com/C6G3/BlurTriggers) and
[BlurScriptHook](https://github.com/C6G3/BlurScriptHook).

`BlurTriggers.json` in your add-on makes the button:

```json
{
    "triggers": {
        "Reading Left": {
            "point": [-0.013, 0.752, 0.32], "view": "inside", "reach": 0.018,
            "text": "Reading light", "script": "lights.lua", "function": "light"
        }
    }
}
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
| `"Reading Left"` | The name of the trigger. Here, it is also the name of the lamp. Thus one function is sufficient for all lamps. |
| `point` | The position of the button in the car, in the same units as above. |
| `"view": "inside"` | The button is available only when you sit in the car. |
| `reach` | How near the pointer must be to the button, in meters. |
| `text` | The first text near the pointer. |
| `script` | The script that contains the function. The plugin finds it in the folder `lua` of your add-on. |
| `function` | The function in this script. You write this function, thus its name is your decision. |
| `part, event, amount, trigger` | The values that your function gets with each click. `trigger` is the name of the trigger. |
| [`car.light(name)`](https://c6g3.github.io/BlurScriptHook/#car.light) | Sets the lamp to on when it is off, and to off when it is on. It gives you `true` when the lamp is then on. |
| [`car.label(trigger, text)`](https://c6g3.github.io/BlurScriptHook/#car.label) | Changes the text near the pointer. |

Here, `"function": "open"` is not possible. `open` is the function of BlurTriggers for doors and animations, and it does not know lamps.

These functions are related:

| Function | Difference |
| --- | --- |
| `car.light("Reading Left", true)` | Always sets the lamp to on. With `false`, it always sets it to off. |
| [`car.is_lit("Reading Left")`](https://c6g3.github.io/BlurScriptHook/#car.is_lit) | Tells you if the lamp is on. It does not change it. |

## Mirrors

A mirror of your car can show what is behind the car. The game makes one picture for the mirror at the top of the screen. The plugin shows a part of this
picture on each mirror of your car. Thus the mirrors have almost no effect on the speed of the game.

**In the 3D model:** give the glass of each mirror a texture of its own. Do not use this texture for a different part.
The texture must be a new one. The plugin does not find the textures of the cars of the game.

**In `BlurAddOns.json`:** write one group for each mirror. Its name is your decision.

```json
"mirrors": {
    "Left": { "texture": "my_car_mirror_left", "look": [-15, 0], "see": [17, 12], "brightness": 1 },
    "Right": { "texture": "my_car_mirror_right", "look": [15, 0], "see": [17, 12], "brightness": 1 }
}
```

| Name | Function | Permitted values | If it is not there |
| --- | --- | --- | --- |
| `texture` | The name of the texture on the glass, without the extension. This name is necessary. | | |
| `look` | The direction in which the mirror looks, in degrees. The first number is to the right, and the second number is up. `[0, 0]` is directly to the rear. Use a negative number for left or down. | -70 to 70 | `[0, 0]` |
| `see` | How much you see in the mirror, in degrees: the width, then the height. A smaller number makes all items larger. | 1 to 90 | `[20, 12]` |
| `brightness` | The brightness. `1` is the brightness of the world. | 0 to 10 | `1` |

To find the correct values, sit in the car and look at the mirror. Change the numbers in the file, save it, and go back to the game.

## How the driver changes the gear

In the game, the right hand of each driver goes to a gear lever. If your car has paddles behind the steering wheel, the hands of the driver can stay on the wheel. For each
gear, one hand reaches behind the wheel and pulls its paddle. This is also correct when the steering wheel is turned.

```json
"driver": { "shift": "paddles" }
```

| Value | Movement of the driver |
| --- | --- |
| `"stick"` | The right hand goes to the gear lever, as in the game. |
| `"paddles"` | The right hand pulls for a higher gear, and the left hand pulls for a lower gear. |
| `"paddles_reversed"` | The left hand pulls for a higher gear, and the right hand pulls for a lower gear. |
| `"right_paddle"` | The right hand pulls for all gears. |
| `"left_paddle"` | The left hand pulls for all gears. |

**If this group is not there, the plugin looks at the 3D model:**

| Parts in the 3D model | Value |
| --- | --- |
| `e_PaddleShift_Left` and `e_PaddleShift_Right` | `"paddles"` |
| only one of them | the paddle on this side |
| none of them | `"stick"` |

The game knows the names of these two parts, but it does not move them. The script `living_cars.lua`, which comes with BlurScriptHook, moves the paddles together with the hands. Your
own script can do this also: `electrics.values.paddle_left` and `electrics.values.paddle_right` go from 0 (not pulled) to 1 (fully pulled).

**To make the paddles in the 3D model:**

1. Make each paddle a part by itself: `e_PaddleShift_Left` and `e_PaddleShift_Right`.
2. If the paddles turn with the steering wheel, make `e_SteeringWheel` their parent. If they stay on the steering column, make `e_interior` their parent.

A hinge is not necessary. Each paddle turns around a line that is 5 cm from its inner edge, nearer to the center of the steering wheel. This line leans to the front as the
steering wheel does: `SteeringWheelTilt` in the data of the car.

## First values for scripts and pages

`electrics.values` is a table that scripts, web pages and plugins use together. The group `values` writes the first values into it:

```json
"values": { "beacon_speed": 360, "theme": "blue" }
```

`beacon_speed` is then `electrics.values.beacon_speed` in a script and in a page. The names are your decision. A value can be a number, a text, `true`, `false`, a list or a
group. [Shared values](SHARED-VALUES.md) describes the table, with examples.

## Parts with new names

The name of a part in the 3D model tells the game what the part does. For example, `e_door_left` is a door. BlurAddOns adds new types of names.

**The names in this table are not names of the game.** They operate only with the plugin BlurAddOns. Without it, the game shows these parts, but the lamps stay dark and no
part moves.

| Name in the 3D model | Use it for | Name in a script |
| --- | --- | --- |
| `e_EngineBlock` | the engine | `"Engine Block"` |
| `e_Needle_Speed` | the needle of an instrument | `"Needle Speed"` |
| `e_MirrorSurface_Left` | the glass of a mirror | `"MirrorSurface Left"` |
| `e_Extra_Flap` | all other parts that a script moves | `"Extra Flap"` |
| lamps, for example `e_LowBeam_Left` or `e_Siren_1` | [The names of the lamps](LIGHTS-AND-SIREN.md#the-names-of-the-lamps) | `"LowBeam Left"`, `"Siren 1"` |

Except for the engine and the lamps, the word after the last `_` is your decision. Capital letters are not important.

> [!NOTE]
> All cars together can have a maximum of 52 of these names. If there are more, the other parts do not move, and `BlurAddOns.log` tells you about it.

The [add-on for Blender](https://github.com/C6G3/Blur-Model-Tools/blob/main/docs/PARTS.md) gives a part its name. Its guide shows all names of the game.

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
| `int BlurAddOnsSwitch(const char* what, int how)` | Sets `left`, `right`, `hazard`, `headlights`, `high beams`, `fog lights`, `taillights`, `underglow`, `siren`, `horn` or `flash` (the key **M**). `how` and the result are as for `BlurAddOnsLight`. |
| `int BlurAddOnsLight(int car, const char* light, int how)` | Sets a light in the cabin. `how` is `1` for on, `0` for off, `2` for a change, and `-1` for a question. You get `1` when the light is then on, `0` when it is off, and `-1` when the car has no such light. |

For all other files, use the header in [Shared files](SHARED-FILES.md#for-your-own-plugin-c). For `electrics.values`, use the header in
[Shared values](SHARED-VALUES.md#example-6-your-own-plugin-in-c).

All guides for an add-on: [Make your own add-on](../README.md#make-your-own-add-on).
