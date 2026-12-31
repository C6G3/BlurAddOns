# Indicators, lights, horn and siren

The game itself has no indicators, no horn and no siren. BlurAddOns adds them to all cars. If your 3D model has the correct parts, you write no line for
them. With some lines in the file `BlurAddOns.ini` of your add-on, you can change them.

![The Chiron with indicators, and with a light below the car](lights.jpg)

- [The keys](#the-keys)
- [Indicators and hazard lights](#indicators-and-hazard-lights)
- [Headlights, high beams, fog lights and tail lights](#headlights-high-beams-fog-lights-and-tail-lights)
- [Two or more lamps at one position](#two-or-more-lamps-at-one-position)
- [Underglow](#underglow)
- [The sounds of the switches](#the-sounds-of-the-switches)
- [Horn](#horn)
- [Siren](#siren)
- [A part that turns](#a-part-that-turns)
- [Switch it with a script or a page](#switch-it-with-a-script-or-a-page)
- [In a local network](#in-a-local-network)
- [If something does not work](#if-something-does-not-work)

The plugin reads `BlurAddOns.ini` of your add-on again when you save it. Thus you can change all lines of this guide while you are in the car.
For a change in the 3D model, start the game again.

## The keys

| Key | Function |
| --- | --- |
| **,** | indicator, left |
| **.** | indicator, right |
| **/** | hazard lights |
| **N** | headlights: low beams, then high beams, then off |
| **Alt + N** | fog lights, if the car has them |
| **Shift + N** | underglow |
| **H** | horn. It operates while you hold the key. |
| **Shift + H** | siren |

A player can change the keys in `[game folder]\scripts\BlurAddOns.ini`, in the part `[Keys]`. `none` removes a key.

## Indicators and hazard lights

**In the 3D model:** the name of a lamp tells the plugin where it is. These are names of the game, but the game does not switch the lamps on.

| Name of the part | Position |
| --- | --- |
| `e_SignalLight_FrontLeft`, `e_SignalLight_FrontRight` | front |
| `e_SignalLight_BackLeft`, `e_SignalLight_BackRight` | rear |
| `e_SignalLight_Left`, `e_SignalLight_Right` | mirrors or sides |
| `e_HazardButton` | the button for the hazard lights in the cabin. Its light is weak, and it is bright each time the hazard lights are bright. |

If there are two or more lamps at one position, give them numbers: `e_SignalLight_FrontLeft_1`, `e_SignalLight_FrontLeft_2`.
See [Two or more lamps at one position](#two-or-more-lamps-at-one-position).

Use the material `veh_Light_c_h` or `veh_Neon_c_g_h`.
[How lights work](https://github.com/C6G3/Blender-Blur-Import-export/blob/main/BLUR_MATERIALS.md#how-lights-work) describes the two materials.

**If there is no such part at the rear**, the plugin uses a different lamp of the same side:

1. the brake light
2. the tail light, if there is no brake light

The brake light and the tail light continue their usual work. Thus all cars of the game have indicators at the rear.

**In `BlurAddOns.ini`:** these lines are only necessary when you want something different.

```ini
[Indicators]
Rear Left=BrakeLight Left
Rear Right=BrakeLight Right
PerMinute=90
Halo=0.25
Halo Front=0
```

| Line | Function | Permitted values | If the line is not there |
| --- | --- | --- | --- |
| `Front Left=`, `Front Right=`, `Rear Left=`, `Rear Right=`, `Left=`, `Right=` | The lamp that you want at this position. For two or more lamps, put a comma between them. | the name of a part, without `e_` | the parts in the table above |
| `PerMinute=` | How frequently the lamps are bright in one minute. | 10 to 600 | `90` |
| `Step=` | The time between two lamps with numbers, in seconds. With `0.05`, lamp 2 becomes bright 0.05 seconds after lamp 1. With `0`, all lamps become bright together. | 0 to 2 | `0` |
| `Dim=` | The brightness of a brake light or a tail light that operates as an indicator. `1` is the full brightness of the lamp. | 0 to 2 | `0.6` |
| `Colour=` | The color of the halo around each indicator. | `000000` to `FFFFFF` | an amber |
| `Halo=` | The dimension of the halo, in meters. `0`: there is no halo. | 0 to 5 | `0.25` |
| `Halo Front=`, `Halo Rear=`, `Halo Side=` | The same for only some of the indicators. `Side` is for the mirrors. | 0 to 5 | the value of `Halo=` |
| `Tick=`, `Tock=`, `Volume=` | The sounds of the indicators. | See [The sounds of the switches](#the-sounds-of-the-switches). | |

A web page can make the lamps bright one after the other: [A lamp that shows a page](https://github.com/C6G3/BlurCEF/blob/main/docs/MODDING.md#example-6-a-lamp-that-shows-a-page).

## Headlights, high beams, fog lights and tail lights

The game puts the lamps of a car into groups by their names:

| Group | Parts in the 3D model |
| --- | --- |
| low beams, **N** | `e_HeadLight_…` |
| high beams, **N** again | the parts that you write into the line `High Beam=` |
| fog lights, **Alt + N** | `e_FogLight_…` at the front bumper or at the rear bumper |
| tail lights | `e_RearLight_…`, `e_RearAndBrakeLight_…` |
| always on | `e_RunningLight_…` |

**N** goes through these steps: low beams, low beams and high beams together, off. If the car has no high beams, **N** sets the low beams to on and to off.

You can set the low beams, the high beams, the fog lights and the tail lights fully to off. The parts `e_RunningLight_…` stay on. Thus use them for
daytime lights.

The game has no name for high beams. Thus give the lamps the name `e_FogLight_…`, and write them into `BlurAddOns.ini`:

```ini
[Headlights]
High Beam=FogLight Left, FogLight Right
```

| Line | Function | If the line is not there |
| --- | --- | --- |
| `[Headlights]` | The part of the file for these lamps. | |
| `High Beam=` | The lamps of the high beams, with a comma between them. Write the name of the part without `e_`. The parts `e_FogLight_…` that are not in this line are fog lights. | The car has no high beams, and all parts `e_FogLight_…` are fog lights. |

The Chiron has four boxes in each headlight. The two outer boxes are the low beams, and the two inner boxes are the high beams.

The game has only one switch for the flares of the parts `e_FogLight_…`. If a car has high beams and fog lights, it shows all these flares when one of the
two groups is on. The lamps themselves are correct.

## Two or more lamps at one position

The game knows each name only one time. For more lamps, put a number after the name:

| Name of the part | Lamp |
| --- | --- |
| `e_SignalLight_FrontLeft` | the name of the game, without a number |
| `e_SignalLight_FrontLeft_1`, `e_SignalLight_FrontLeft_2`, `e_SignalLight_FrontLeft_3` | more indicators at the front, left |
| `e_HeadLight_Left_1`, `e_FogLight_FrontLeft_1`, `e_BrakeLight_Left_2`, `e_RearLight_Right_1` | more lamps of the other groups |
| `e_Siren_1`, `e_Siren_2` | the lamps of a siren. They always have a number. |

- The plugin looks for the name without a number, and also for the names with a number. You can use the two types together.
- The numbers 1 to 99 are possible. They do not have to be continuous.
- All lamps of a group go on and off together, and they have the same brightness.
- An indicator without a number is lamp 1. If you write `Step=`, the lamps become bright in the sequence of their numbers. They all go off together.
- Each indicator has its own halo. The other lamps with a number have no flare. For a flare, use
  [the light points of the game](https://github.com/C6G3/Blender-Blur-Import-export/blob/main/BLUR_MATERIALS.md#how-flares-work).
- In `BlurAddOns.ini`, write the number after a space: `High Beam=FogLight Left 1`. A name without a number means all lamps at this position.

**Example.** The Chiron has four small lamps below each headlight. Each lamp is a part, and lamp 1 is nearest to the center of the car. These lines are in
its `BlurAddOns.ini`:

```ini
[Indicators]
Step=0.055
Halo Front=0.12
Halo Side=0
```

| Line | What it does in this example |
| --- | --- |
| `Step=0.055` | The light moves from the center of the car to its side in approximately 0.2 seconds. |
| `Halo Front=0.12` | Each of the four lamps has a small halo. With a larger value, the four halos look like one. |
| `Halo Side=0` | The strips in the mirrors have no halo. |

## Underglow

Underglow is a light on the road below the car.

**In the 3D model:** put four empties at the positions where the light must be on the road. In the add-on for Blender, *Blur ▸ New Part* makes them.

| Name of the part | Position |
| --- | --- |
| `e_Underglow_Front` | below the front |
| `e_Underglow_Back` | below the rear |
| `e_Underglow_Left`, `e_Underglow_Right` | below the sides |

Their height is not important. The plugin puts the light on the road. If you hang a mesh on a part, the light has the length of the mesh.

Each light is a strip with circular ends, and its brightness decreases to its edges. The strips at the front and at the rear are as wide as the bumpers. The
strips at the sides are between the wheels. It is dark below the wheels, thus you see four different lights.

**If your car does not have these parts**, write only this line. The plugin then finds the positions from the dimensions of the car:

```ini
[Underglow]
```

With more lines, you change the light:

```ini
[Underglow]
Colour=00A8FF
Strength=1
Reach=0.9
Length=1
On=1
```

| Line | Function | Permitted values | If the line is not there |
| --- | --- | --- | --- |
| `Colour=` | `Paint`: the color of the car. If the player selects a different paint, the light changes also. Or a color, as on web pages. | `Paint`, or `000000` to `FFFFFF` | `Paint` |
| `Strength=` | The brightness. | 0 to 10 | `1` |
| `Reach=` | How far the light goes on the road, in meters. | 0.1 to 10 | `0.9` |
| `Length=` | The length of the four strips. `1` is usual, and `0.5` is half. If they are too long, they become one light. | 0 to 5 | `1` |
| `On=` | `1`: the light is on from the start. | 0 or 1 | `0` |

A script or a menu can change the brightness and the color while you drive. See [Switch it with a script or a page](#switch-it-with-a-script-or-a-page).

## The sounds of the switches

No line is necessary. You hear a lever when you set lights to on or off, and a click when the indicators become bright and when they become dark. Only the driver of the
car hears these sounds. When the camera is not in the car, they are quieter.

```ini
[Indicators]
Tick=my tick.wav
Tock=my tock.wav
Volume=0.7

[Switch]
Sound=none
Volume=0.8
```

| Line | Function | If the line is not there |
| --- | --- | --- |
| `Tick=` in `[Indicators]` | The sound when the indicators become bright. | `indicator on.wav` of the plugin |
| `Tock=` in `[Indicators]` | The sound when they become dark. | `indicator off.wav` of the plugin |
| `Volume=` in `[Indicators]` | 0 to 1, for the two sounds. `1` is as loud as the file. | `0.7` |
| `Sound=` in `[Switch]` | The sound of the lever. It operates for the indicators, the headlights, the fog lights, the tail lights and the underglow. | `lever.wav` of the plugin |
| `Volume=` in `[Switch]` | 0 to 1. | `0.8` |

Put your `.wav` files with 16 bits into the folder `audio` of your add-on. `none`: there is no sound. In the example, `Sound=none` removes the sound of the
lever.

## Horn

No line is necessary. For a different sound, put a `.wav` file with 16 bits into the folder `audio` of your add-on:

```ini
[Horn]
Sound=my horn.wav
Police=police horn.wav
Volume=0.7
```

| Line | Function | If the line is not there |
| --- | --- | --- |
| `Sound=` | The usual horn. The plugin repeats the file without a gap while the player holds the key. | `horn.wav` of the plugin |
| `Police=` | The horn while the siren is on. | `police horn.wav` of the plugin |
| `Volume=` | 0 to 1. `1` is as loud as the file. | `0.7` |

## Siren

**Shift + H** starts the sound and the lamps. While the siren is on, **H** is the horn of a police car.

![A test car with four siren lamps](siren.jpg)

**In the 3D model:** give each lamp of the siren its own part. The names are `e_Siren_1` to `e_Siren_12`. Use the material `veh_Neon_c_g_h`.
With your own patterns, larger numbers are also possible.

**You do not have to write a line.** The lamps with the numbers 1, 3, 5 … are red, and the lamps with the numbers 2, 4, 6 … are blue. They are bright one
after the other. If there is no such part, the headlights do this without a color.

With `[Siren …]`, you make your own patterns. Each pattern has a name. The name is your decision.

```ini
[Siren]
Sound=yelp.wav
Volume=0.5

[Siren Left]
Lamps=Siren 1, Siren 2, HeadLight Left
Pattern=11001100
PerSecond=8
Colour=FF0000
Halo=0.6

[Siren Right]
Lamps=Siren 3, Siren 4, HeadLight Right
Pattern=00110011
PerSecond=8
Colour=0040FF
Halo=0.6
```

The part `[Siren]` is for the sound:

| Line | Function | If the line is not there |
| --- | --- | --- |
| `Sound=` | The sound of the siren. The plugin contains `wail.wav`, `yelp.wav` and `two tones.wav`. A file in the folder `audio` of your add-on is also possible. `none`: there is no sound. | `wail.wav` |
| `Volume=` | 0 to 1. | `0.5` |

The parts `[Siren Left]` and `[Siren Right]` are patterns. You can make a maximum of 32 of them:

| Line | Function | If the line is not there |
| --- | --- | --- |
| `Lamps=` | The lamps, with a comma between them. Each lamp of the car is possible, not only the parts `e_Siren_…`. This line is necessary. | |
| `Pattern=` | The sequence. `1`: the lamps are bright. `0`: they are dark. After the last digit, the plugin starts again with the first digit. | `10` |
| `PerSecond=` | How many digits the plugin uses in one second. | `8` |
| `Brightness=` | The brightness of the lamps, 0 to 10. | `1` |
| `Colour=` | The color of the halo. | There is no halo. |
| `Halo=` | The dimension of the halo, in meters. | `0.6` |
| `While=` | The name of a [shared value](SHARED-VALUES.md). The pattern runs while this value is on. | `siren` |

With `While=`, a pattern can run without the siren. For example, `While=warning` starts it when a script writes `electrics.values.warning = true`.

## A part that turns

Use this for a beacon with a mirror that turns, or for a fan:

```ini
[Rotate Beacon]
Part=Siren 5
Speed=360
Axis=0 1 0
While=siren
```

| Line | Function | If the line is not there |
| --- | --- | --- |
| `[Rotate Beacon]` | The name is your decision. | |
| `Part=` | The part that turns. This line is necessary. | |
| `Speed=` | The degrees in one second. A negative number turns the part in the opposite direction. You can also write the name of a [shared value](SHARED-VALUES.md). A script can then change the speed. | `360` |
| `Axis=` | The direction of the axis: right, up, forward. `0 1 0` is vertical. | `0 1 0` |
| `Point=` | A point on the axis, in meters from the center of the car. | the center of the part |
| `While=` | The name of a shared value. The part turns while this value is on. | `siren` |

If a lamp of the siren turns, its halo also points in the direction of its front.

## Switch it with a script or a page

All switches are in [`electrics.values`](SHARED-VALUES.md). This script changes the color of the underglow with **F6**:

```lua
local COLORS = { "Paint", "00A8FF", "FF2090", "30FF60" }
local number = 1

on_key("F6", function()
    number = number % #COLORS + 1
    electrics.values.underglow_colour = COLORS[number]
    electrics.values.underglow = true
end)
```

| Item | Function |
| --- | --- |
| [`on_key("F6", function)`](https://c6g3.github.io/BlurScriptHook/#on_key) | Runs the function each time you press F6. |
| `number % #COLORS + 1` | Usual Lua: the subsequent number, and after the last one the number 1. `#COLORS` is the quantity of colors. |
| [`electrics.values.underglow_colour`](https://c6g3.github.io/BlurScriptHook/#electrics.values) | The color of the light. `"Paint"` is the color of the car. |
| `electrics.values.underglow = true` | Sets the light to on. |

## In a local network

The other players see your indicators, your lamps, your underglow and the lamps of your siren. They hear your horn and your siren. All PCs must have
version 0.17 of BlurAddOns.

If a player does not have your add-on, the PC of this player does not know your own patterns and sounds. This player then sees the usual red and blue
pattern, and hears the usual sounds.

To set this to off, write `Lamps=0` into the part `[LAN]` of `[game folder]\scripts\BlurAddOns.ini`.

## If something does not work

| What you see | Cause | What you do |
| --- | --- | --- |
| **N** does not go to the high beams. | The line `High Beam=` is not there. | Write it into the part `[Headlights]`. |
| **Alt + N** does nothing. | The car has no fog lights, or all of them are in the line `High Beam=`. | Remove the fog lights from this line. |
| No indicator operates at the front. | The 3D model has no `e_SignalLight_Front…`. | Add these parts, or write `Front Left=` and `Front Right=`. |
| A lamp of the siren stays dark. | Its material is not for lamps. | Use `veh_Neon_c_g_h`. |
| **Shift + N** does nothing. | The car has no points for the light. | Write `[Underglow]` into `BlurAddOns.ini` of the add-on. |
| **H** does nothing while the camera flies. | The free camera of BlurAdvancedCamera uses this key. | Close the free camera, or select a different key. |
| A line has no effect. | It has an error. | Open `[game folder]\scripts\BlurAddOns.log`. It shows the line and its cause. |

## Related guides

| Guide | Subject |
| --- | --- |
| [Shared values](SHARED-VALUES.md) | `electrics.values` for scripts, pages and plugins. |
| [The settings of an add-on](ADD-ON-SETTINGS.md) | All other parts of `BlurAddOns.ini`. |
| [Parts, pivots and collision](https://github.com/C6G3/Blender-Blur-Import-export/blob/main/docs/PARTS.md) | Make a new part in Blender, and give it a name. |
| [Make triggers](https://github.com/C6G3/BlurTriggers/blob/main/docs/MODDING.md) | A button in the cabin for a switch. |
