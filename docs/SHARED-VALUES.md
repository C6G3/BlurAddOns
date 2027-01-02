# Shared values: electrics.values

`electrics.values` is one table with values for the car that you drive. All languages use the same table:

- a Lua script (BlurScriptHook)
- an HTML page (BlurCef)
- the file `BlurAddOns.json` of an add-on
- a plugin in C++

One of them writes a value, and all others can read it. Thus a script can calculate the pressure of a turbo, and a page can show it. The script and the
page do not have to know each other.

- [What you can do](#what-you-can-do)
- [Example 1: Read a value of the game](#example-1-read-a-value-of-the-game)
- [Example 2: Make a new value and show it on a page](#example-2-make-a-new-value-and-show-it-on-a-page)
- [Example 3: A button that sets the underglow to on or off](#example-3-a-button-that-sets-the-underglow-to-on-or-off)
- [Example 4: A value that contains a table](#example-4-a-value-that-contains-a-table)
- [Example 5: First values in BlurAddOns.json](#example-5-first-values-in-bluraddonsjson)
- [Example 6: Your own plugin in C++](#example-6-your-own-plugin-in-c)
- [All values of the plugin](#all-values-of-the-plugin)
- [Rules](#rules)

BlurAddOns contains the table. For Lua, [BlurScriptHook](https://github.com/C6G3/BlurScriptHook) is also necessary. For HTML,
[BlurCef](https://github.com/C6G3/BlurCEF) is necessary.

## What you can do

| You want to | Lua | HTML (JavaScript) | C++ |
| --- | --- | --- | --- |
| read a value | `electrics.values.speed` | `electrics.values.speed` | `electrics::number("speed")` |
| write a value | `electrics.values.boost = 0.8` | `electrics.values.boost = 0.8` | `electrics::set("boost", 0.8)` |
| change on to off, or off to on | `electrics.toggle("hazard")` | `electrics.toggle("hazard")` | |
| remove a value | `electrics.values.boost = nil` | `delete electrics.values.boost` | `electrics::remove("boost")` |
| run a function when a value changes | | `electrics.on("boost", function)` | |
| get all values | `electrics.all()` | `electrics.values` | `electrics::news(version)` |

If you write a name that is not in the table, you make a new value. A value can be a number, a text, `true`, `false`, a list, or a table that contains other tables.

## Example 1: Read a value of the game

This script shows the text "ABS" while the wheels are almost blocked:

```lua
on_frame(function()
    if electrics.values.abs_active then
        draw_text(0.5, 0.8, "ABS", { size = 2, align = "centre" })
    end
end)
```

| Item | Function |
| --- | --- |
| [`on_frame(function)`](https://c6g3.github.io/BlurScriptHook/#on_frame) | Runs the function for each frame. |
| [`electrics.values.abs_active`](https://c6g3.github.io/BlurScriptHook/#electrics.values) | A value of the plugin. It is `true` only at the moment when the ABS of a real car operates. |
| [`draw_text(x, y, text, options)`](https://c6g3.github.io/BlurScriptHook/#draw_text) | Writes a text on the screen. `0.5, 0.8` is in the center, near the bottom. `size` is the height of the text, and `align` puts its center on this point. |

If you do not sit in a car, each value is `nil`. An `if` with `nil` does nothing, thus this script has no error in the menu.

## Example 2: Make a new value and show it on a page

The script calculates the pressure of a turbo. The game does not know this value, thus the script makes it. Put the script into the folder `lua` of your
add-on:

```lua
on_frame(function(seconds)
    local values = electrics.values
    local target = values.throttle or 0
    local now = values.boost or 0
    values.boost = now + (target - now) * math.min(1, seconds * 3)
end)
```

The page is on a display in the car. See [Example 3 of the guide for pages](https://github.com/C6G3/BlurCEF/blob/main/docs/MODDING.md#example-3-a-display-that-shows-the-speed).

```html
<body style="margin: 0; background: black; color: white; font: 200px sans-serif">
    <div id="boost"></div>
    <script>
        electrics.on("boost", value => {
            document.getElementById("boost").textContent = value.toFixed(1) + " bar";
        });
    </script>
</body>
```

The script:

| Item | Function |
| --- | --- |
| `seconds` | The time since the last frame. |
| `values.throttle or 0` | The position of the throttle, 0 to 1. If there is no value, use 0. |
| `values.boost = …` | Writes the value `boost`. The first time, this makes the value. |
| `(target - now) * math.min(1, seconds * 3)` | Usual Lua: the value moves to its target in small steps. |

The page:

| Item | Function |
| --- | --- |
| `electrics` | This object is available in all pages. You do not add a file for it. |
| [`electrics.on(name, function)`](https://c6g3.github.io/BlurScriptHook/#electrics.on) | Runs the function each time the value changes, and one time at the start. |
| `value.toFixed(1)` | Usual JavaScript: changes a number into text with one decimal digit. |

**Why is there no `window:send()`?** `window:send()` sends a value from one script to its own page. Use `electrics.values` when more than one script or
page must know the value.

## Example 3: A button that sets the underglow to on or off

Some values are switches. If you write them, the car changes. This button is in the cabin. It uses the plugin
[BlurTriggers](https://github.com/C6G3/BlurTriggers).

`BlurTriggers.json` in your add-on:

```json
{
    "triggers": {
        "Underglow": {
            "point": [0, 0.45, 0.62], "view": "inside", "reach": 0.02,
            "text": "Underglow on", "script": "buttons.lua", "function": "underglow"
        }
    }
}
```

`lua\buttons.lua` in your add-on:

```lua
function underglow(part, event, amount, trigger)
    local is_on = electrics.toggle("underglow")
    car.label(trigger, is_on and "Underglow off" or "Underglow on")
end
```

| Item | Function |
| --- | --- |
| `"Underglow"` | The name of the trigger. It is your decision. |
| `"point"` | The position of the button in the car, in meters from the center of the car: right, up, forward. |
| `"view": "inside"` | The button is available only when you sit in the car. |
| `"reach": 0.02` | How near the pointer must be to the button, in meters. |
| `"text"` | The text near the pointer. |
| `"script"`, `"function"` | The script, and the function in it that a click runs. |
| [`electrics.toggle(name)`](https://c6g3.github.io/BlurScriptHook/#electrics.toggle) | Changes `true` to `false`, or `false` to `true`. It gives you the new value. |
| [`car.label(trigger, text)`](https://c6g3.github.io/BlurScriptHook/#car.label) | Changes the text near the pointer. |

To set the underglow always to on, write `electrics.values.underglow = true`.

## Example 4: A value that contains a table

```lua
electrics.values.roof = { is_open = false, position = 0 }
electrics.values.roof.position = 0.5
print(electrics.values.roof.position)
```

| Item | Function |
| --- | --- |
| `{ is_open = false, position = 0 }` | A table with two items. All languages get the same table. |
| `electrics.values.roof.position = 0.5` | Changes one item in it. The others get the change in the subsequent frame. |
| [`print(…)`](https://c6g3.github.io/BlurScriptHook/#print) | Writes into the console. |

In a page, `electrics.values.roof.position` reads the same number. To change it there, write the full table:
`electrics.values.roof = { is_open: true, position: 1 }`.

A function cannot be a value. Scripts get the functions of a different script with [`use()`](https://c6g3.github.io/BlurScriptHook/#use).

## Example 5: First values in BlurAddOns.json

The group `values` in the file `BlurAddOns.json` of your add-on writes values at the moment when a player gets into the car:

```json
"values": {
    "beacon_speed": 360,
    "theme": "blue",
    "limits": [80, 120, 200]
}
```

| Item | Function |
| --- | --- |
| `"beacon_speed": 360` | A number. `true` and `false` are also possible. |
| `"theme": "blue"` | A text, in quotation marks. |
| `"limits": [80, 120, 200]` | A list. A table is also possible, for example `{ "red": 1, "blue": 0 }`. |

Other groups of `BlurAddOns.json` can use a value by its name. For example, a beacon can turn at the speed `beacon_speed`:
[A part that turns](LIGHTS-AND-SIREN.md#a-part-that-turns).

## Example 6: Your own plugin in C++

Copy the file [`sdk/BlurElectrics.hpp`](../sdk/BlurElectrics.hpp) into your project. No library is necessary.

```cpp
#include "BlurElectrics.hpp"

void warn()
{
    const double speed = electrics::number("kmh").value_or(0);
    electrics::set("too_fast", speed > 200);
    if (speed > 200 && !electrics::isOn("hazard"))
        electrics::set("hazard", true);
}
```

| Item | Function |
| --- | --- |
| `electrics::number(name)` | Reads a number. `true` is 1, and `false` is 0. If there is no such number, it contains nothing. |
| `.value_or(0)` | Usual C++: use 0 when there is nothing. |
| `electrics::set(name, value)` | Writes a number, a text, `true` or `false`. It gives you `false` when only the game can write this value. |
| `electrics::isOn(name)` | `true` when the value is `true`, or a number that is not 0. |

The file also contains `electrics::json()`, `electrics::setJson()` and `electrics::news()` for lists and tables. You can call all functions from all
threads.

## All values of the plugin

### Values that only the game writes

| Value | Meaning |
| --- | --- |
| `speed`, `kmh`, `mph` | the speed in meters each second, in km/h, and in mph |
| `revs`, `rev_limit` | the speed of the engine, and its maximum, in revolutions each minute |
| `gear` | the gear. `-1` is reverse. |
| `throttle`, `brake` | the pedals, 0 to 1 |
| `steering` | -1 (left) to 1 (right) |
| `hands` | how much the steering wheel turned, in degrees |
| `engine` | `true` while the engine runs |
| `handbrake` | `true` while the handbrake is on |
| `on_ground` | `true` while all wheels are on the ground |
| `g` | the forces on the car: a list with right, up, forward |
| `place`, `heading` | the position in the world in meters, and the direction in degrees |
| `health` | how much of the car is left: 1 is a new car, and 0 is a wreck |
| `smoke` | the smoke of the engine: 0 is none, 1 is light smoke, and 2 is heavy smoke. It changes at the same moment as the smoke of the game. Use it for warning lamps. |
| `abs_active` | `true` while you brake and a wheel turns too slowly |
| `tc_active` | `true` while you accelerate and a wheel turns too fast (traction control) |
| `esc_active` | `true` while the car slides to one side (stability control) |
| `signal_left_lamp`, `signal_right_lamp` | `true` while the lamps of the indicator are bright |
| `paddle_left`, `paddle_right` | how far the fingers of the driver pull the paddles behind the steering wheel, 0 to 1. See [How the driver changes the gear](ADD-ON-SETTINGS.md#how-the-driver-changes-the-gear). |
| `siren_lamps` | a list with `true` or `false` for each pattern of the siren: `true` while its lamps are bright |
| `seconds` | the time since you got into the car |

Blur decreases the force of the brakes and of the engine when a wheel slips, but it does not show this to the player. The plugin looks at the wheels, and calculates
these three values.

### Values that you can also write

| Value | Meaning |
| --- | --- |
| `signal_left`, `signal_right`, `hazard` | the indicators. Only one of them can be on. |
| `headlights` | the low beams |
| `high_beams` | the high beams. See [Headlights, low beams and high beams](LIGHTS-AND-SIREN.md#headlights-low-beams-and-high-beams). |
| `high_beam_flash` | `true`: the high beams are on. `false`: they are as before. The key **M** does this. |
| `fog_lights` | the fog lights: all parts `e_FogLight_…` |
| `taillights` | the tail lights. They go on and off together with the low beams, until a script changes this value. The brake lights also operate when they are off. |
| `underglow` | the light below the car |
| `underglow_strength` | its brightness, 0 to 10. `1` is usual. |
| `underglow_colour` | its color: `"Paint"` for the color of the car, `"00A8FF"` as on web pages, or a list with red, green and blue from 0 to 1 |
| `siren`, `horn` | the lamps of the siren, and the horn |
| `siren_sound` | the sound of the siren: `1` is the first sound, `2` the second sound, and `0` is no sound. It does not change the lamps. See [Siren](LIGHTS-AND-SIREN.md#siren). |

[Indicators, lights, horn and siren](LIGHTS-AND-SIREN.md) shows what these switches do.

## Rules

- If two scripts write the same value, all others get the last one.
- If you write a value of the first table, Lua shows an error, and the value stays.
- When you get into a different car, the table starts again. The group `values` of the new car then writes its values.
- The values are only on your PC. In a local network, the other players see your lamps and hear your horn, but they do not get your values.
- A maximum of 4096 names is possible.

All guides for an add-on: [Make your own add-on](../README.md#make-your-own-add-on).
