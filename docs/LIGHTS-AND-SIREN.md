# Indicators, lights, horn and siren

The game itself has no indicators, no horn and no siren. BlurAddOns adds them to all cars. If your 3D model has the correct parts, you write no line for
them. With the file `BlurAddOns.json` of your add-on, you can change them.

![A car with indicators, and with a light below it](lights.jpg)

- [The names of the lamps](#the-names-of-the-lamps)
- [Flares and cookies](#flares-and-cookies)
- [Headlights, low beams and high beams](#headlights-low-beams-and-high-beams)
- [Fog lights, tail lights and other lamps](#fog-lights-tail-lights-and-other-lamps)
- [Indicators and hazard lights](#indicators-and-hazard-lights)
- [Two or more lamps at one position](#two-or-more-lamps-at-one-position)
- [Underglow](#underglow)
- [Horn](#horn)
- [Siren](#siren)
- [A part that turns](#a-part-that-turns)
- [The sound of the lever](#the-sound-of-the-lever)
- [Switch it with a script or a page](#switch-it-with-a-script-or-a-page)
- [In a local network](#in-a-local-network)
- [If something does not work](#if-something-does-not-work)

All examples of this guide are parts of the file `BlurAddOns.json` in the folder of your add-on. [How to write the file](ADD-ON-SETTINGS.md#how-to-write-the-file) shows its rules.
Put all groups of this guide that start with `"lights"` into one group `"lights"`.

The plugin reads the file again when you save it. Thus you can change all values of this guide while you are in the car. For a change in the 3D model, start the
game again.

The keys for all these functions are in the [README](../README.md#keys). A player can change them.

## The names of the lamps

The name of a part in the 3D model tells the plugin what the lamp is. You write no line for it.

**Lamps of the game.** They also operate without the plugin:

| Name of the part | Lamp | When it is on |
| --- | --- | --- |
| `e_HeadLight_…` | headlight | with the low beams and with the high beams |
| `e_FogLight_…` | fog light | **Alt + N** |
| `e_RearLight_…`, `e_RearAndBrakeLight_…` | tail light | with the headlights |
| `e_BrakeLight_…`, `e_RearAndBrakeLight_…` | brake light | when you brake |
| `e_ReverseLight_…` | reversing light | when you drive to the rear |
| `e_RunningLight_…` | daytime light | at the front: always. At the rear: with the headlights |

**Lamps that only BlurAddOns knows.** Without the plugin, they stay dark:

| Name of the part | Lamp | When it is on |
| --- | --- | --- |
| `e_LowBeam_…` | low beam | with the low beams only |
| `e_HighBeam_…` | high beam | with the high beams only |
| `e_SignalLight_…` | indicator | with the indicator of its side, and with the hazard lights |
| `e_HazardButton` | button in the cabin | It is weak, and it becomes bright together with the hazard lights. |
| `e_CabinLight_…` | lamp in the cabin | when a script sets it to on: [Lamps in the cabin](ADD-ON-SETTINGS.md#lamps-in-the-cabin) |
| `e_Siren_1` to `e_Siren_12` | lamp of a siren | with the siren |
| all names above with a number, for example `e_HeadLight_Left_2` | more lamps at one position | together with the lamp without a number |

After the name comes the position: `Left`, `Right`, `FrontLeft`, `FrontRight`, `BackLeft`, `BackRight`, `Centre`, `Front` or `Back`. The indicators at `Left` and `Right` are those in the mirrors or
at the sides.

**The material is the same for all lamps**, also for those that only BlurAddOns knows: `veh_Light_c_h`. It has four UV maps: the lamp that is off, the lamp that is on, and the same two for the broken lamp.
[How lights work](https://github.com/C6G3/Blur-Model-Tools/blob/main/docs/MATERIALS.md#how-lights-work) shows them. For a lamp that shows a web page, use `veh_Neon_c_g_h`.

## Flares and cookies

A lamp that is on can do two things:

| Name | What you see |
| --- | --- |
| **flare** | A star or a soft glow around the lamp, when you look at the lamp. It does not put light on other items. |
| **cookie** | The light of the lamp on the road and on the walls. You see it when you do not look at the lamp. |

All groups of lamps can have a `flare` and a `cookie`. This example changes them for the brake lights and the reversing lights:

```json
"lights": {
    "brake_lights": {
        "flare": { "picture": "glow", "size": 0.3, "intensity": 1, "colour": "auto" },
        "cookie": { "picture": "round", "size": 1, "intensity": 1, "reach": 3, "colour": "auto" }
    },
    "reversing_lights": { "flare": false, "cookie": true }
}
```

`true` gives the lamp the usual flare or cookie. `false` gives it none. Or write a group with these names:

| Name in `flare` | Function | Permitted values | If it is not there |
| --- | --- | --- | --- |
| `picture` | The shape of the flare. See below. | | It is different for each group of lamps. |
| `size` | The distance from the center of a `"glow"` to its edge, in meters. The other flares have their dimensions in `… flares.bin`. | 0 to 10 | It is different for each group of lamps. |
| `intensity` | The brightness. `1` is usual, and `2` is two times as bright. | 0 to 20 | `1` |
| `colour` | `"auto"`: the color of the lamp. Or a color, as on web pages. | `"auto"`, or `"000000"` to `"FFFFFF"` | A `"glow"` has the color of the lamp. The other flares have the color of their texture. |

| Name in `cookie` | Function | Permitted values | If it is not there |
| --- | --- | --- | --- |
| `size` | The dimensions of the light on the road. `1` agrees with the dimensions of the lamp: a large lamp makes a large light. | 0.05 to 20 | `1` |
| `intensity` | The brightness. `1` is as bright as the lamp. | 0 to 20 | `1` |
| `reach` | How far the light goes, in meters. | 0.2 to 200 | `3` |
| `colour` | The same as for the flare. | `"auto"`, or `"000000"` to `"FFFFFF"` | `"auto"` |
| `picture` | The shape of the light. See below. | | `"round"` |

**The color and the brightness of the lamp.** With `"auto"`, the plugin looks at the texture of the lamp in each frame. Thus a red lamp makes a red light. A
[web page](https://github.com/C6G3/BlurCEF/blob/main/docs/MODDING.md#example-6-a-lamp-that-shows-a-page) can also show the lamp. If the page changes the lamp from red to blue, the
flare and the cookie change with it. If the page makes the lamp weaker, they become weaker also. `intensity` is then a multiplier: with `2`, they are two times as bright as the lamp.

**The shape of a flare:**

| `picture` | Shape |
| --- | --- |
| `"headLight"` | the flare of the headlights: a star with rays. In many cars, it also has a horizontal line of light. |
| `"fogLight"`, `"rearLight"`, `"brakeLight"`, `"centreBrakeLight"`, `"reverseLight"` | the flares of the other lamps |
| `"glow"` | a soft circle of light. You also see it from a large distance. |

The first two lines are flares of the game. Each car has its own flares in the file `… flares.bin`. 26Viewer shows this file, and you can change the dimensions and the brightness of
each flare there. The game shows these flares only when the lamp is nearer than approximately 30 meters.

- **You write no line for the usual flares.** The game gives them to the lamps that it knows. BlurAddOns gives the same flares to all other lamps of these types: `e_LowBeam_…`,
  `e_HighBeam_…`, and lamps with a number, for example `e_BrakeLight_Left_2`.
- **A `flare` in `BlurAddOns.json` replaces the usual flare** of all lamps in this group.
- **Each flare can have each color.** With `"picture": "headLight", "colour": "auto"`, a lamp of the siren has a red star while it is red, and a blue star while it is blue. Use a flare with
  a white texture for this, for example `"headLight"`. Textures of tail lights are red, thus they become dark with a different color.

**The shape of a cookie:**

| `picture` | Shape |
| --- | --- |
| `"round"` | a circle that becomes weaker to its edge |
| `"strip"` | a line with soft ends. The light becomes weaker on all sides of the line. |
| `"game"` | the light of the headlights, with its two centers |
| `"my light.png"` | Your own picture, from the folder `cookies` of your add-on. White is light, and black is no light. `.png`, `.dds`, `.jpg`, `.tga` and `.bmp` are possible. |

The plugin makes the cookies with the lights of the game. They go through cars, and they do not put light on a car. They have almost no effect on the speed of the game.

**The usual values of each group:**

| Group in `lights` | Lamps | Usual flare | Usual cookie |
| --- | --- | --- | --- |
| `headlights` | `e_HeadLight_…` | `"headLight"` | the light of the game: `reach` 20, `picture` `"game"` |
| `low_beam` | `e_LowBeam_…` | `"headLight"` | none |
| `high_beam` | `e_HighBeam_…` | `"headLight"` | `reach` 50, `picture` `"game"` |
| `fog_lights` | `e_FogLight_…` | `"fogLight"` | none |
| `tail_lights` | `e_RearLight_…` | `"rearLight"` | none |
| `brake_lights` | `e_BrakeLight_…` | `"brakeLight"`, and `"centreBrakeLight"` in the middle of the car | none |
| `reversing_lights` | `e_ReverseLight_…` | `"reverseLight"` | none |
| `running_lights` | `e_RunningLight_…` | none | none |
| `indicators` | `e_SignalLight_…` | `"glow"`, `size` 0.25 | `size` 1 |
| `siren` | the lamps in its patterns | the flare that the lamp has without the siren. The parts `e_Siren_…`: `"glow"`, `size` 0.35 | `size` 1 |

## Headlights, low beams and high beams

**N** goes through these steps: low beams, high beams, off. **M** sets the high beams to on while you hold the key. This is also possible when the headlights are off. When you release
the key, the lights are as before.

| Your 3D model has | Low beams | High beams |
| --- | --- | --- |
| only `e_HeadLight_…` | these lamps | the same lamps, with a longer light on the road |
| `e_HeadLight_…` and `e_HighBeam_…` | `e_HeadLight_…` | all lamps |
| `e_LowBeam_…` and `e_HighBeam_…` | `e_LowBeam_…` | `e_HighBeam_…` |

**Example.** The high beams put a strong light on the road:

```json
"lights": {
    "high_beam": { "flare": { "picture": "headLight" }, "cookie": { "intensity": 1, "reach": 50 } }
}
```

| Item | What it does in this example |
| --- | --- |
| `"picture": "headLight"` | The high beams have the same flare as the low beams. It comes from the file `… flares.bin` of the car. This is the usual flare, thus you can also remove `flare`. |
| `"intensity": 1` | The light on the road is as bright as the lamps. |
| `"reach": 50` | The light on the road goes 50 meters to the front. |

- **Only the driver sets the lights of his car to on and off.** The game does not change them. At the start of a race, the headlights are on if the track is dark. The high beams
  are off.
- **After a crash, the lamps of your car do not flicker.** The cars of the computer keep this effect of the game.

## Fog lights, tail lights and other lamps

- **The tail lights go off together with the headlights.** The parts `e_RunningLight_…` at the rear also go off, for example the lamps in the bumper. The brake lights
  continue their usual work. If a script changes `electrics.values.taillights`, the tail lights obey the script.
- **The parts `e_RunningLight_…` at the front stay on.** Thus use them for daytime lights.

**Example.** The brake lights and the reversing lights put light on the road:

```json
"lights": {
    "brake_lights": { "cookie": true },
    "reversing_lights": { "cookie": { "intensity": 1.5, "reach": 4 } }
}
```

| Item | What it does in this example |
| --- | --- |
| `"brake_lights": { "cookie": true }` | The usual cookie. Its color is the color of the lamp, thus the road becomes red when you brake. |
| `"intensity": 1.5` | The light on the road is 1.5 times as bright as the lamp. |
| `"reach": 4` | The light goes 4 meters to the rear. |

## Indicators and hazard lights

**In the 3D model:** the parts have the name `e_SignalLight_…` with their position: [The names of the lamps](#the-names-of-the-lamps).

**If there is no such part at the rear**, the plugin uses a different lamp of the same side:

1. the brake light
2. the tail light, if there is no brake light

The brake light and the tail light continue their usual work. Thus all cars of the game have indicators at the rear.

**In `BlurAddOns.json`:** these names are only necessary when you want something different.

```json
"lights": {
    "indicators": {
        "per_minute": 90,
        "step": 0.05,
        "dim": 0.6,
        "sounds": { "on": "my tick.wav", "off": "my tock.wav", "volume": 0.25 },
        "flare": { "size": 0.25 },
        "cookie": true,
        "rear": { "left": ["BrakeLight Left"], "right": ["BrakeLight Right"] },
        "mirrors": { "flare": false }
    }
}
```

| Name | Function | Permitted values | If it is not there |
| --- | --- | --- | --- |
| `per_minute` | How frequently the lamps are bright in one minute. | 10 to 600 | `90` |
| `step` | The time between two lamps with numbers, in seconds. With `0.05`, lamp 2 becomes bright 0.05 seconds after lamp 1. With `0`, all lamps become bright together. | 0 to 2 | `0` |
| `dim` | The brightness of a brake light or a tail light that operates as an indicator. `1` is the full brightness of the lamp. | 0 to 2 | `0.6` |
| `sounds` / `on`, `off` | The sounds when the indicators become bright, and when they become dark. Put your `.wav` files with 16 bits into the folder `audio` of your add-on. `"none"`: there is no sound. Only the driver hears these sounds. | | the sounds of the plugin |
| `sounds` / `volume` | The volume of the two sounds. `1` is as loud as the file. | 0 to 1 | `0.25` |
| `flare`, `cookie` | See [Flares and cookies](#flares-and-cookies). They are for all indicators. | | a glow with `size` 0.25, and the usual cookie |
| `front`, `rear`, `mirrors` | Groups for the indicators at one position. | | |

The groups `front`, `rear` and `mirrors` can contain:

| Name | Function |
| --- | --- |
| `left`, `right` | The lamps that you want at this position, as a list. Write the names of the parts without `e_`. If these names are not there, the plugin uses the parts in the table above. |
| `flare`, `cookie` | The flare and the cookie of this position. They replace those of the group `indicators`. |

In the example, the brake lights are the indicators at the rear, and the indicators in the mirrors have no flare.

A web page can make the lamps bright one after the other: [A lamp that shows a page](https://github.com/C6G3/BlurCEF/blob/main/docs/MODDING.md#example-6-a-lamp-that-shows-a-page).

## Two or more lamps at one position

The game knows each name only one time. For more lamps, put a number after the name: `e_SignalLight_FrontLeft_2`, `e_HeadLight_Left_2`, `e_BrakeLight_Left_2`. The lamps of a siren always have a
number.

- The plugin looks for the name without a number, and also for the names with a number. You can use the two types together.
- The numbers 1 to 99 are possible. They do not have to be continuous.
- All lamps of a group go on and off together, and they have the same brightness.
- An indicator without a number is lamp 1. With `step`, the lamps become bright in the sequence of their numbers. They all go off together.
- Each lamp has its own flare.
- In `BlurAddOns.json`, write the number after a space: `"BrakeLight Left 2"`.

**Example.** A car has four small indicators at each side of its front. Each one is a part with a number, and lamp 1 is nearest to the center of the car:

```json
"lights": {
    "indicators": {
        "step": 0.055,
        "front": { "flare": { "size": 0.14 }, "cookie": { "intensity": 1.5 } },
        "mirrors": { "flare": false, "cookie": { "intensity": 2.5 } }
    }
}
```

| Item | What it does in this example |
| --- | --- |
| `"step": 0.055` | The light moves from the center of the car to its side in approximately 0.2 seconds. |
| `"flare": { "size": 0.14 }` | Each of the four lamps has a small flare. With a larger value, the four flares look like one. |
| `"intensity": 1.5` | The lamps are small. Thus their light on the road needs more intensity. |
| `"flare": false` | The strips in the mirrors have no flare, but they put light on the road. |

## Underglow

Underglow is a light on the road below the car.

**In the 3D model:** put four empties at the positions where the light must be on the road. In the add-on for Blender, *Blur ▸ New Part* makes them.

| Name of the part | Position |
| --- | --- |
| `e_Underglow_Front` | below the front |
| `e_Underglow_Back` | below the rear |
| `e_Underglow_Left`, `e_Underglow_Right` | below the sides |

Their height is not important. The plugin puts the light on the road. If you hang a mesh on a part, the light has the length of the mesh.

Each light is a line with soft ends, and the light becomes weaker on all sides of the line. The lines at the front and at the rear are as wide as the bumpers. The
lines at the sides are between the wheels. It is dark below the wheels, thus you see four different lights.

- **The shadow of the car becomes weaker while the underglow is on.** The game puts this soft shadow on top of all light below the car. Without this change, you see only a
  small part of the light.
- **A black surface shows almost no light**, for example black paint on the road. A black surface does not reflect light.

**If your car does not have these parts**, write only this line. The plugin then finds the positions from the dimensions of the car:

```json
"lights": { "underglow": true }
```

With a group, you change the light:

```json
"lights": {
    "underglow": { "colour": "00A8FF", "intensity": 1, "length": 1, "reach": 0.9, "picture": "strip", "on": true }
}
```

| Name | Function | Permitted values | If it is not there |
| --- | --- | --- | --- |
| `colour` | `"paint"`: the color of the car. If the player selects a different paint, the light changes also. Or a color, as on web pages. | `"paint"`, or `"000000"` to `"FFFFFF"` | `"paint"` |
| `intensity` | The brightness. | 0 to 20 | `1` |
| `length` | The length of the four lines. `1` is usual, and `0.5` is half. If they are too long, they become one light. | 0 to 5 | `1` |
| `reach` | How far the light goes on the road, in meters. | 0.1 to 10 | `0.9` |
| `picture` | The shape of the light. See [Flares and cookies](#flares-and-cookies). | | `"strip"` |
| `on` | `true`: the light is on from the start. | `true`, `false` | `false` |

A script or a menu can change the brightness and the color while you drive. See [Switch it with a script or a page](#switch-it-with-a-script-or-a-page).

## Horn

No line is necessary. For a different sound, put a `.wav` file with 16 bits into the folder `audio` of your add-on:

```json
"horn": { "sound": "my horn.wav", "with_siren": "police horn.wav", "volume": 0.7 }
```

| Name | Function | If it is not there |
| --- | --- | --- |
| `sound` | The usual horn. The plugin repeats the file without a gap while the player holds the key. | `"horn.wav"` of the plugin |
| `with_siren` | A different horn while the lamps or the sound of the siren are on, for example `"police horn.wav"` of the plugin. | the horn from `sound` |
| `volume` | 0 to 1. `1` is as loud as the file. | `0.7` |

`horn` is not in the group `lights`. It is a group of its own.

## Siren

The lamps and the sound of the siren are separate. You can use one of them, or the two together. You can use the horn at the same time.

- **Shift + H** sets the lamps to on and off. It does not change the sound.
- **Alt + H** goes through the sounds: slow, fast, very fast, no sound. It does not change the lamps.

![A test car with four siren lamps](siren.jpg)

**In the 3D model:** give each lamp of the siren its own part. The names are `e_Siren_1` to `e_Siren_12`. Use the material `veh_Neon_c_g_h`.
With your own patterns, larger numbers are also possible.

**You do not have to write a line.** The tail lights, the brake lights, the indicators and the parts `e_Siren_…` then flash in their usual color. The parts `e_RunningLight_…` at the rear
also flash. Each pair of lamps has its own pattern, and its left lamp is bright while its right lamp is dark.

- The headlights and the reversing lights do not flash.
- Each lamp keeps the flare that it has without the siren. A lamp that has no flare gets none. But all lamps of the siren put their light on the road.
- An indicator is more important than the siren. Its lamps blink as usual.
- If you write your own patterns, only the lamps in your patterns flash.

**Your own patterns.** Each pattern has a name. The name is your decision.

```json
"lights": {
    "siren": {
        "sounds": ["game siren 1", "my siren.wav"],
        "volume": 0.5,
        "patterns": {
            "Roof left": { "lamps": ["Siren 1", "Siren 2"], "pattern": "11001100", "per_second": 8, "flare": { "colour": "FF0000" } },
            "Roof right": { "lamps": ["Siren 3", "Siren 4"], "pattern": "00110011", "per_second": 8, "flare": { "colour": "0040FF" } },
            "Tail lights": { "lamps": ["RearLight Left", "RearLight Right"], "pattern": "1010000000", "per_second": 12 }
        }
    }
}
```

| Name in `siren` | Function | If it is not there |
| --- | --- | --- |
| `sounds` | The sounds of the siren, as a list. A maximum of 4 is possible. **Alt + H** goes from one to the subsequent one, and then to no sound. `"none"`: there is no sound. | the three sounds of the game |
| `volume` | 0 to 1, for all sounds of the siren. | `1` for the sounds of the game, and `0.5` for all others |
| `flare`, `cookie` | See [Flares and cookies](#flares-and-cookies). They are for all patterns. | Each lamp keeps its usual flare. The parts `e_Siren_…` have a glow with `size` 0.35. All lamps have the usual cookie. |
| `patterns` | Your patterns. A maximum of 32 is possible. | The plugin makes them. |

You can use these sounds:

| Sound | Source |
| --- | --- |
| `"game siren 1"`, `"game siren 2"`, `"game siren 3"` | The game: slow, fast and very fast. They are in the file `env_siren.baf` of the archive `cache\root_streaming.pak`. |
| `"wail.wav"`, `"yelp.wav"`, `"two tones.wav"` | The plugin: slow, fast, and a siren with two tones. |
| `"my siren.wav"` | A `.wav` file with 16 bits in the folder `audio` of your add-on. |

| Name in a pattern | Function | If it is not there |
| --- | --- | --- |
| `lamps` | The lamps, as a list. Each lamp of the car is possible, not only the parts `e_Siren_…`. This name is necessary. | |
| `pattern` | The sequence. `1`: the lamps are bright. `0`: they are dark. After the last digit, the plugin starts again with the first digit. | `"10"` |
| `per_second` | How many digits the plugin uses in one second. | `8` |
| `brightness` | The brightness of the lamps, 0 to 10. | `1` |
| `flare`, `cookie` | The flare and the cookie of these lamps. They replace those of the group `siren`. | those of the group `siren` |
| `while` | The name of a [shared value](SHARED-VALUES.md). The pattern runs while this value is on. | `"siren"` |

With `while`, a pattern can run without the siren. For example, `"while": "warning"` starts it when a script writes `electrics.values.warning = true`.

**One lamp that goes from red to blue and back.** A texture has one color. But a web page on the lamp can change its color at each moment, and the flare and the cookie follow the page.
See [A lamp that shows a page](https://github.com/C6G3/BlurCEF/blob/main/docs/MODDING.md#example-6-a-lamp-that-shows-a-page).

`electrics.values.siren` tells the page that the lamps of the siren are on. `electrics.values.siren_lamps` is a list with one value for each of your patterns. The value is `true` while the lamps
of this pattern are bright:

```js
const values = window.electrics?.values;
const isFirstBright = values?.siren && values.siren_lamps[0]; // siren: are its lamps on? siren_lamps[0]: is the first pattern bright?
document.body.style.background = isFirstBright ? "red" : "blue"; // the page goes from red to blue together with the lamps
```

## A part that turns

Use this for a beacon with a mirror that turns, or for a fan:

```json
"turning_parts": {
    "Beacon": { "part": "Siren 5", "speed": 360, "axis": [0, 1, 0], "while": "siren" }
}
```

| Name | Function | If it is not there |
| --- | --- | --- |
| `"Beacon"` | The name is your decision. | |
| `part` | The part that turns. This name is necessary. | |
| `speed` | The degrees in one second. A negative number turns the part in the opposite direction. You can also write the name of a [shared value](SHARED-VALUES.md), for example `"beacon_speed"`. A script can then change the speed. | `360` |
| `axis` | The direction of the axis: right, up, forward. `[0, 1, 0]` is vertical. | `[0, 1, 0]` |
| `point` | A point on the axis, in meters from the center of the car. | the center of the part |
| `while` | The name of a shared value. The part turns while this value is on. | `"siren"` |

If a lamp of the siren turns, its flare and its cookie also point in the direction of its front. `turning_parts` is not in the group `lights`. It is a group of its own.

## The sound of the lever

No line is necessary. You hear a lever when you set lights to on or off. Only the driver of the car hears it. When the camera is not in the car, it is quieter.

```json
"lights": {
    "lever": { "sound": "my lever.wav", "volume": 0.8 }
}
```

| Name | Function | If it is not there |
| --- | --- | --- |
| `sound` | The sound of the lever. It operates for the indicators, the headlights, the fog lights, the tail lights and the underglow. `"none"`: there is no sound. | `"lever.wav"` of the plugin |
| `volume` | 0 to 1. `1` is as loud as the file. | `0.8` |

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

`electrics.values.underglow_strength` changes the brightness of the light: `1` is usual, and `2` is two times as bright.

A script can also start the siren. This function starts the lamps together with the second sound, and stops the two:

```lua
function toggle_police()
    local is_on = not electrics.values.siren
    electrics.values.siren = is_on
    electrics.values.siren_sound = is_on and 2 or 0
end
```

| Item | Function |
| --- | --- |
| `not electrics.values.siren` | `true` if the lamps of the siren are off now, and `false` if they are on. |
| `electrics.values.siren = is_on` | Sets the lamps to on or off. |
| `electrics.values.siren_sound` | The sound: `1` is the first sound, `2` the second sound, and `0` is no sound. |
| `is_on and 2 or 0` | Usual Lua: `2` if `is_on` is `true`, and `0` if it is not. |

## In a local network

The other players see your lamps, your indicators, your underglow and the lamps of your siren, with their flares and cookies. They hear your horn and your siren. All PCs must have the same
version of BlurAddOns.

Your own pictures for cookies and your web pages [stay on your PC](../README.md#in-a-local-network). If a player does not have your add-on, he sees the light `"round"`, and the texture of the 3D
model as a replacement.

## If something does not work

| What you see | Cause | What you do |
| --- | --- | --- |
| With **N**, the high beams look the same as the low beams. | The 3D model has only `e_HeadLight_…`. | Give the lamps of the high beams the name `e_HighBeam_…`. |
| **Alt + N** does nothing. | The car has no `e_FogLight_…`. | Add these parts to the 3D model. |
| No indicator operates at the front. | The 3D model has no `e_SignalLight_Front…`. | Add these parts, or write `left` and `right` into the group `front`. |
| A lamp of the siren stays dark. | Its material is not for lamps. | Use `veh_Neon_c_g_h`. |
| A lamp has no flare. | The file `… flares.bin` of the car has no flare for this type of lamp. | Write `"flare": { "picture": "glow" }` into the group of the lamp. |
| You see a flare, but no light on the road. | The group of this lamp has no cookie, or the sun is brighter. | Write `"cookie": true`, or make `intensity` larger. |
| **Shift + N** does nothing. | The car has no points for the light. | Write `"underglow": true` into the group `lights`. |
| **H** does nothing while the camera flies. | The free camera of BlurAdvancedCamera uses this key. | Close the free camera, or select a different key. |
| A value has no effect. | It has an error, or its name is in an incorrect group. | Open `[game folder]\scripts\BlurAddOns.log`. It shows the line and its cause. |

All guides for an add-on: [Make your own add-on](../README.md#make-your-own-add-on).
