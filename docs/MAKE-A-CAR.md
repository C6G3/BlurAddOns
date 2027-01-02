# Make an add-on car

This guide shows you how to make a new car for Blur. You start with a copy of a car of the game. Then you change one item at a time, and look at the
result in the game each time.

- [Necessary software](#necessary-software)
- [Step 1: Make the add-on](#step-1-make-the-add-on)
- [Step 2: Look at it in the game](#step-2-look-at-it-in-the-game)
- [Step 3: Learn the files](#step-3-learn-the-files)
- [Step 4: Change the values](#step-4-change-the-values)
- [Step 5: Change the pictures](#step-5-change-the-pictures)
- [Step 6: Change the 3D model](#step-6-change-the-3d-model)
- [Exhausts](#exhausts)
- [Step 7: Change the sound](#step-7-change-the-sound)
- [Step 8: Add more functions](#step-8-add-more-functions)
- [Step 9: Give the car to other persons](#step-9-give-the-car-to-other-persons)
- [If something is incorrect](#if-something-is-incorrect)

## Necessary software

| Software | Function | Necessary for |
| --- | --- | --- |
| [BlurAddOns](../README.md) | Puts the car into the game. | all steps |
| [26Viewer](https://github.com/C6G3/26Viewer) | Makes the add-on, and changes its tables, pictures and sounds. | all steps |
| [Blender](https://www.blender.org) with the [add-on for Blur](https://github.com/C6G3/Blur-Model-Tools) | Changes the 3D model. | step 6 |
| A text editor, for example Notepad | Changes `.json` and `.lua` files. | step 8 |
| [BlurScriptHook](https://github.com/C6G3/BlurScriptHook) | Contains all plugins for step 8. | step 8 |

## Step 1: Make the add-on

1. Start 26Viewer.
2. Click **File → Open Folder**, and select the folder that contains `Blur.exe`.
3. Click **Tools → Addon Tools**.
4. Open the page **New Add-on**.
5. Write the name of your car into **Name**.
6. Select a car in **Base model**.
7. If you want, change the picture for the menu: its type, its paint and its reflections. For no reflections, select **None**.
8. Make sure that **A folder** is selected.
9. Click **Create**.

![The page New Add-on in 26Viewer](new%20add-on.png)

26Viewer then makes a folder with the name of your car in `[game folder]\addons`, for example `My Car`. It contains a full car, and the game can use it immediately.

**Which car do you select in step 6?** Select a car that is almost the same as your car. Its length, its weight and its engine sound are the most
important. Then you have less work in the subsequent steps.

## Step 2: Look at it in the game

1. Start Blur.
2. Go to the showroom.
3. Select the class of the car from step 1. Your car is in the list with its new name.
4. Start a race with your car. If your car is not in the list of an event, the event is for a different class. To see your car in all events, set `any_event` to `true` in
   [the settings of the plugin](../README.md#settings).

At this time, your car is a copy with a different name. Do this step again after each change.

## Step 3: Learn the files

The names of the files are the name of your car in small letters, with `_` for a space. These examples are for a car with the name "My Car":

| File or folder | Contents | How to change it |
| --- | --- | --- |
| `my_car.bin` | the class, the bars and the speed in the menu, the wheels, the hinges and the exhausts | [step 4](#step-4-change-the-values) |
| `my_car handling.bin` | how the car drives: mass, engine, gears, tires and suspension | step 4 |
| `my_car look.bin` | the color of the car and the properties of its glass | step 4 |
| `my_car flares.bin` | the flares: the star or the glow around a lamp that is on | step 4, and [How flares work](https://github.com/C6G3/Blur-Model-Tools/blob/main/docs/MATERIALS.md#how-flares-work) |
| `loc\my_car.loc` | the name of the car and the name of its manufacturer | step 4 |
| `ui\data\my_car.bpr` | the picture for the menus and the logo | [step 5](#step-5-change-the-pictures) |
| `models\vehicles\my_car.model` | the 3D model | [step 6](#step-6-change-the-3d-model) |
| `models\vehicles\wheels\my_car.model` | the 3D model of the rims | step 6 |
| `audio` | sounds | [step 7](#step-7-change-the-sound) |
| `animations`, `lua`, `BlurCef` | animations, scripts and web pages | [step 8](#step-8-add-more-functions) |
| `cookies` | your pictures for the light of the lamps on the road. Make this folder when it is necessary. | [Flares and cookies](LIGHTS-AND-SIREN.md#flares-and-cookies) |
| `BlurAddOns.json` | the permanent name of the add-on, the local network, all lamps, the horn, the siren, mirrors and the hands of the driver | [The settings of an add-on](ADD-ON-SETTINGS.md) |
| `BlurTriggers.json`, `BlurCef.json`, `BlurAdvancedCamera.json` | the settings for the other plugins | step 8 |

The add-on also contains the file `README.txt`. It describes each file and the most important values. The top of each `.json` file describes its names in one line each, and shows you the
guide with examples.

## Step 4: Change the values

A `.bin` file or a `.loc` file contains values. 26Viewer shows them as text, for example `mass = 1500`. To change a value:

1. In 26Viewer, click **Edit Mode**.
2. Double-click the file, for example `my_car handling.bin`.
3. Press **Ctrl+F**, and write the name of the value.
4. Replace the number after `=`. Do not change names and brackets.
5. Press **Ctrl+S**, and click **Save**.
6. Start the game again, and look at the result.

How the car drives has a guide of its own: [How your car drives](HANDLING.md). It tells you which values you can change, and in which sequence.

These are the other important values. The limits show the lowest and the highest value in the cars of the game:

| Value | File | Function | Limits |
| --- | --- | --- | --- |
| `class` | `my_car.bin` | the list in the showroom that contains the car. `A` is the fastest class. | `A`, `B`, `C` or `D` |
| `DriverOffset` | `my_car.bin` | moves the driver from the usual seat, in meters: right, up, forward | -0.4 to 0.55 |
| `colours` | `my_car look.bin` | the color of the car: red, green and blue. The first color is for surfaces that point to you, and the last color is for surfaces that you see from the side. | 0 to 1 |
| `minAlpha`, `maxAlpha` | `my_car look.bin` | how dark the glass is from the front, and from the side. `0` is fully clear. | 0.1 to 1 |
| `size`, `intensity` | `my_car flares.bin` | the dimensions and the brightness of a flare | `size`: 0.005 to 2. `intensity`: 0.25 to 5 |
| `AmaxChaseParam` | `my_car.bin` | the camera behind the car: [The normal camera of the game](https://github.com/C6G3/BlurAdvancedCamera/blob/main/docs/MODDING.md#the-normal-camera-of-the-game) | |
| `ADDON_MODEL_…`, `ADDON_MAKER_…` | `loc\my_car.loc` | the name of the car and the name of its manufacturer, in five languages | |

> [!CAUTION]
> Stay between these limits first. With values far from them, you possibly cannot drive the car.

**The color of the car:** the numbers in `colours` are light, and not the numbers of a color in a picture. To change a color from a picture, divide each of its three numbers by 255, and raise
the result to the power of 2.2. For example, the light blue `#1DB6FF` has the numbers 29, 182 and 255. In `colours`, this is 0.008, 0.48 and 1.

- A metallic paint of the game has three colors. The first is your color. The second is 0.4 to 0.5 of it, and the third is 0.75 to 0.8 of it.
- Look at the color in a race. In the evening light of many tracks, a color is darker and more blue.

The file `README.txt` in your add-on shows more values, for example for the engine, the wheels, the hinges and the exhausts.

## Step 5: Change the pictures

`ui\data\my_car.bpr` contains two pictures:

| Picture | Dimensions | Where the game shows it |
| --- | --- | --- |
| the car | 512 × 512 pixels | in the lists of cars |
| the logo | 256 × 128 pixels | near the name of the manufacturer |

1. Make a `.png` picture with these dimensions.
2. In 26Viewer, make sure that Edit Mode is on.
3. Double-click `my_car.bpr`.
4. Select the picture that you want to change.
5. Click **Replace…**, and select your `.png` file.
6. Click **Import**.

**Tools → Addon Tools → Showroom** can make the picture of the car from its 3D model. Do this after you change the 3D model.

## Step 6: Change the 3D model

The [add-on for Blender](https://github.com/C6G3/Blur-Model-Tools) opens the 3D model of your car, and saves it again. These guides
show you the steps:

| Guide | Subject |
| --- | --- |
| [Make your own car](https://github.com/C6G3/Blur-Model-Tools/blob/main/docs/GO-KART.md) | a new 3D model as a replacement for the car that you copied. The example is a go-kart, with pictures. |
| [Parts](https://github.com/C6G3/Blur-Model-Tools/blob/main/docs/PARTS.md) | the names of the parts and what each part does |
| [Materials](https://github.com/C6G3/Blur-Model-Tools/blob/main/docs/MATERIALS.md) | paint, glass, lamps, flares and displays |
| [How damage works](https://github.com/C6G3/Blur-Model-Tools/blob/main/docs/DAMAGE.md) | bumpers and doors that hang loose, panels that bend, glass that breaks |

## Exhausts

An exhaust has two parts, and they do not know each other:

| Part | Where it is | What it does |
| --- | --- | --- |
| the pipe | In the 3D model: a part with the name `e_Exhaust_Left`, `e_Exhaust_Right` or `e_Exhaust_Centre`. | You see it. It is only a shape. |
| the flame | In `my_car.bin`: an item in the list `exhaustEmitters`. | The game shows a flame at this position each time the exhaust makes a bang in the sound of the engine. |

Thus, if you make new pipes in the 3D model, change the list also. If you do not, the flames come out where the base model has its pipes. The game has no smoke for exhausts.

**Find the position.** In Blender, find the position of the opening of each pipe:
[Find a position](https://github.com/C6G3/Blur-Model-Tools/blob/main/docs/PARTS.md#find-a-position). Then move it approximately 0.02 meters into the pipe. The flame then starts in the pipe, and not in
front of it.

**Write the position into the list.** Open `my_car.bin` in 26Viewer, as in [step 4](#step-4-change-the-values), and find `exhaustEmitters`. This is a car with one pipe at the rear, left, and one pipe
at the right side:

```text
exhaustEmitters = [
    AmaxExhaustEmitter {
        exhaust = Left1
        position = Vec3 { vx = -0.41, vy = -0.06, vz = -2.11 }
        direction = Vec3 { vx = 0, vy = 0, vz = 0 }
    }
    AmaxExhaustEmitter {
        exhaust = Right1
        position = Vec3 { vx = 0.92, vy = -0.16, vz = -0.74 }
        direction = Vec3 { vx = -1, vy = 0, vz = 0 }
    }
]
```

| Item | Function |
| --- | --- |
| `exhaust` | The name of the pipe. Only `Left1`, `Left2`, `Right1` and `Right2` are possible. Use each name only one time. Thus a car has a maximum of four flames. |
| `position` | The opening of the pipe, in meters from the center of the car: right, up, forward. |
| `direction` | The direction **from the opening into the pipe**: right, up, forward. The flame goes in the opposite direction. The length is not important. |

| The pipe points | `direction` |
| --- | --- |
| to the rear | `0, 0, 0` |
| to the left side | `1, 0, 0` |
| to the right side | `-1, 0, 0` |
| to the left side and to the rear | `1, 0, 1` |
| up | `0, -1, 0` |

- **Fewer pipes:** delete the full item, from `AmaxExhaustEmitter {` to its `}`.
- **No pipe:** write `exhaustEmitters = []`.
- **More pipes:** copy an item, and give it a different name.
- **A wide opening, or two pipes side by side:** use two items, for example `Left1` and `Left2`, with approximately 0.1 meters between them.

## Step 7: Change the sound

| Sound | How to change it |
| --- | --- |
| the engine in the showroom | In 26Viewer, click **Tools → Addon Tools → Showroom**, and select a value in **Rev**. **Recording of the game** is the sound that the game has for this car. All other values make a new sound from the engine of the car. As an alternative, replace `audio\showroom.wav` with your own `.wav` file of the same name. |
| the engine in a race | It is the engine of the base model from [step 1](#step-1-make-the-add-on). Select a base model that has the correct engine sound. |
| doors, buttons and motors | Put `.wav` files into the folder `audio`. Step 8 shows how to play them. |

Use `.wav` files with 16 bits. If a file has more than 2 MB, other players in your local network cannot hear it.

## Step 8: Add more functions

Each function has its own plugin and its own guide:

| You want | Plugin | Guide |
| --- | --- | --- |
| indicators, high beams, light on the road, underglow, a horn, a siren | BlurAddOns | [Indicators, lights, horn and siren](LIGHTS-AND-SIREN.md) |
| a different position to open the doors, a button in the cabin, a roof that opens | BlurTriggers | [Triggers](https://github.com/C6G3/BlurTriggers/blob/main/docs/MODDING.md) |
| a script that runs while you drive the car | BlurScriptHook | [Scripts](https://github.com/C6G3/BlurScriptHook/blob/main/docs/MODDING.md) |
| a dashboard that shows the speed, a map or the song | BlurCef | [Web pages](https://github.com/C6G3/BlurCEF/blob/main/docs/MODDING.md) |
| the correct position of the eyes of the driver | BlurAdvancedCamera | [Cameras](https://github.com/C6G3/BlurAdvancedCamera/blob/main/docs/MODDING.md) |
| mirrors, lights in the cabin, paddles for the gears, a needle that turns | BlurAddOns | [The settings of an add-on](ADD-ON-SETTINGS.md) |
| a file of a different add-on | BlurAddOns | [Shared files](SHARED-FILES.md) |

None of these plugins is necessary to drive the car. A player who does not have a plugin only does not have its function.

## Step 9: Give the car to other persons

1. In 26Viewer, click **Tools → Addon Tools**.
2. On the page **Pack and Unpack**, click **Pack** next to your car. 26Viewer makes one `.pak` file from the folder.
3. Give the `.pak` file to the other persons. They put it into their folder `addons`.

To change the car again, click **Unpack**.

If other add-ons use files of your car, give it a permanent name first: [The name of your add-on](SHARED-FILES.md#the-name-of-your-add-on).

## If something is incorrect

| What you see | What you do |
| --- | --- |
| The car is not in the showroom. | Open `[game folder]\scripts\BlurAddOns.log`. It tells you the cause. |
| The car is in the showroom, but not in the list of an event. | The event is for a different class. Set `any_event` to `true` in [the settings of the plugin](../README.md#settings). |
| The game stops when it loads. | Put the character `_` at the start of the name of the folder. The car is then off. Do the last change again with a different value. |
| The car has a silhouette of a different car in the menu. | Do [step 5](#step-5-change-the-pictures). |
| A door does not open. | Make sure that the 3D model has a part with the name `e_door_left` or `e_door_right`. |
| The flames come out next to the exhaust. | Change the list `exhaustEmitters`: [Exhausts](#exhausts). |
| A lamp does not come on. | Make sure that the name of the lamp is correct: [The names of the lamps](LIGHTS-AND-SIREN.md#the-names-of-the-lamps). |
