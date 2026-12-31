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
- [Step 7: Change the sound](#step-7-change-the-sound)
- [Step 8: Add more functions](#step-8-add-more-functions)
- [Step 9: Give the car to other persons](#step-9-give-the-car-to-other-persons)
- [If something is incorrect](#if-something-is-incorrect)

## Necessary software

| Software | Function | Necessary for |
| --- | --- | --- |
| [BlurAddOns](../README.md) | Puts the car into the game. | all steps |
| [26Viewer](https://github.com/C6G3/26Viewer) | Makes the add-on, and changes its tables, pictures and sounds. | all steps |
| [Blender](https://www.blender.org) with the [add-on for Blur](https://github.com/C6G3/Blender-Blur-Import-export) | Changes the 3D model. | step 6 |
| A text editor, for example Notepad | Changes `.ini` and `.lua` files. | step 8 |
| [BlurScriptHook](https://github.com/C6G3/BlurScriptHook) | Contains all plugins for step 8. | step 8 |

## Step 1: Make the add-on

1. Start 26Viewer.
2. Click **File → Open Folder**, and select the folder that contains `Blur.exe`.
3. Click **Tools → Addon Tools**.
4. Open the page **New Add-on**.
5. Write the name of your car into **Name**.
6. Select a car in **Base model**.
7. Make sure that **A folder** is selected.
8. Click **Create**.

![The page New Add-on in 26Viewer](new%20add-on.png)

26Viewer then makes a folder with the name of your car in `[game folder]\addons`, for example `My Car`. It contains a full car, and the game can use it immediately.

**Which car do you select in step 6?** Select a car that is almost the same as your car. Its length, its weight and its engine sound are the most
important. Then you have less work in the subsequent steps.

## Step 2: Look at it in the game

1. Start Blur.
2. Go to the showroom.
3. Select the class of the car from step 1. Your car is in the list with its new name.
4. Start a race with your car.

At this time, your car is a copy with a different name. Do this step again after each change.

## Step 3: Learn the files

The names of the files are the name of your car in small letters, with `_` for a space. These examples are for a car with the name "My Car":

| File or folder | Contents | How to change it |
| --- | --- | --- |
| `my_car.bin` | the class, the bars and the speed in the menu, the wheels, the hinges and the exhausts | [step 4](#step-4-change-the-values) |
| `my_car handling.bin` | how the car drives: mass, engine, gears, tires and suspension | step 4 |
| `my_car look.bin` | the color of the car and the properties of its glass | step 4 |
| `my_car flares.bin` | the glow around its lamps | step 4, and [How flares work](https://github.com/C6G3/Blender-Blur-Import-export/blob/main/BLUR_MATERIALS.md#how-flares-work) |
| `loc\my_car.loc` | the name of the car and the name of its manufacturer | step 4 |
| `ui\data\my_car.bpr` | the picture for the menus and the logo | [step 5](#step-5-change-the-pictures) |
| `models\vehicles\my_car.model` | the 3D model | [step 6](#step-6-change-the-3d-model) |
| `models\vehicles\wheels\my_car.model` | the 3D model of the rims | step 6 |
| `audio` | sounds | [step 7](#step-7-change-the-sound) |
| `animations`, `lua`, `BlurCef` | animations, scripts and web pages | [step 8](#step-8-add-more-functions) |
| `BlurAddOns.ini` | the name in the tree, the local network, mirrors and lights | [The settings of an add-on](ADD-ON-SETTINGS.md) |
| `BlurTriggers.ini`, `BlurCef.ini`, `BlurAdvancedCamera.ini` | the settings for the other plugins | step 8 |

The add-on also contains the file `README.txt`. It describes each file and the most important values.

## Step 4: Change the values

A `.bin` file or a `.loc` file contains values. 26Viewer shows them as text, for example `mass = 1500`. To change a value:

1. In 26Viewer, click **Edit Mode**.
2. Double-click the file, for example `my_car handling.bin`.
3. Press **Ctrl+F**, and write the name of the value.
4. Replace the number after `=`. Do not change names and brackets.
5. Press **Ctrl+S**, and click **Save**.
6. Start the game again, and look at the result.

These values are a good start. The limits show the lowest and the highest value in the cars of the game:

| Value | File | Function | Limits |
| --- | --- | --- | --- |
| `mass` | `handling.bin` | the mass of the car, in kg | 660 to 2500 |
| `limiterRPM` | `handling.bin` | the maximum speed of the engine, in revolutions each minute | 4500 to 14000 |
| `topGear` | `handling.bin` | the number of gears | 3 to 7 |
| `finalRatio` | `handling.bin` | a larger number gives more acceleration and less maximum speed | 2.1 to 5 |
| `transverseGripScale` | `handling.bin` | how much the tires hold the car in a turn | 0.97 to 1.2 |
| `springStiffness` | `handling.bin` | how hard the springs are | 0.72 to 1.8 |
| `UiMaxSpeed` | `my_car.bin` | the maximum speed that the menu shows, in mph. It does not change how the car drives. | 145 to 246 |
| `UiSpeed`, `UiAcceleration`, `UiStability`, `UiDifficulty` | `my_car.bin` | the bars in the menu. They do not change how the car drives. | 1 to 10 |
| `UiGrip`, `UiStrength` | `my_car.bin` | the other bars in the menu | 1 to 5 |

> [!CAUTION]
> Stay between these limits first. With values far from them, you possibly cannot drive the car.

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

**Tools → Addon Tools → Showroom** can make the picture of the car from its 3D model.

## Step 6: Change the 3D model

The [add-on for Blender](https://github.com/C6G3/Blender-Blur-Import-export) opens the 3D model of your car, and saves it again. A guide for this step will come
later. These pages tell you more:

| Page | Subject |
| --- | --- |
| [Parts](https://github.com/C6G3/Blender-Blur-Import-export/blob/main/docs/PARTS.md) | the names of the parts and what each part does |
| [Materials](https://github.com/C6G3/Blender-Blur-Import-export/blob/main/BLUR_MATERIALS.md) | paint, glass, lamps, flares and displays |

## Step 7: Change the sound

| Sound | How to change it |
| --- | --- |
| the engine in the showroom | Replace `audio\showroom.wav` with your own `.wav` file. Use the same name. |
| the engine in a race | It is the engine of the base model from [step 1](#step-1-make-the-add-on). Select a base model that has the correct engine sound. |
| doors, buttons and motors | Put `.wav` files into the folder `audio`. Step 8 shows how to play them. |

Use `.wav` files with 16 bits. If a file has more than 2 MB, other players in your local network cannot hear it.

## Step 8: Add more functions

Each function has its own plugin and its own guide:

| You want | Plugin | Guide |
| --- | --- | --- |
| a different position to open the doors, a button in the cabin, a roof that opens | BlurTriggers | [Triggers](https://github.com/C6G3/BlurTriggers/blob/main/docs/MODDING.md) |
| a script that runs while you drive the car | BlurScriptHook | [Scripts](https://github.com/C6G3/BlurScriptHook/blob/main/docs/MODDING.md) |
| a dashboard that shows the speed, a map or the song | BlurCef | [Web pages](https://github.com/C6G3/BlurCEF/blob/main/docs/MODDING.md) |
| the correct position of the eyes of the driver | BlurAdvancedCamera | [Cameras](https://github.com/C6G3/BlurAdvancedCamera/blob/main/docs/MODDING.md) |
| mirrors, lights in the cabin, a needle that turns | BlurAddOns | [The settings of an add-on](ADD-ON-SETTINGS.md) |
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
| The game stops when it loads. | Put the character `_` at the start of the name of the folder. The car is then off. Do the last change again with a different value. |
| The car has a silhouette of a different car in the menu. | Do [step 5](#step-5-change-the-pictures). |
| A door does not open. | Make sure that the 3D model has a part with the name `e_door_left` or `e_door_right`. |
| A lamp does not come on. | Make sure that the name of the lamp is correct: [How lights work](https://github.com/C6G3/Blender-Blur-Import-export/blob/main/BLUR_MATERIALS.md#how-lights-work). |
