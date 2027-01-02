# How your car drives

The file `my_car handling.bin` in your add-on contains how your car drives. At first, it has all values of the car from which you made the add-on. This page tells you which values to change, and in which
sequence.

[How to open the file and change a value](MAKE-A-CAR.md#step-4-change-the-values)

- [Select the class](#select-the-class)
- [Change the values in this sequence](#change-the-values-in-this-sequence)
- [Turns](#turns)
- [What limits the maximum speed](#what-limits-the-maximum-speed)
- [If the car does not drive as you want](#if-the-car-does-not-drive-as-you-want)

## Select the class

The game puts each car into one of four classes. `A` is the fastest. This table shows the cars of the game. Each cell has the lowest value, the usual value and the highest value:

| Class | Mass in kg | Torque in Nm | Power in kW | Maximum speed in mph |
| --- | --- | --- | --- | --- |
| `A` | 890, 1380, 1600 | 380, 980, 1550 | 329, 596, 779 | 188, 204, 246 |
| `B` | 890, 1460, 2200 | 355, 780, 900 | 249, 429, 504 | 170, 193, 202 |
| `C` | 660, 1650, 2500 | 370, 525, 1000 | 230, 322, 441 | 162, 173, 186 |
| `D` | 700, 1480, 1750 | 400, 500, 770 | 214, 275, 340 | 145, 165, 172 |

If your car is much stronger than its class, it wins each race. Select a different class, or make the engine weaker. The class is the value `class` in `my_car.bin`.

## Change the values in this sequence

Each step has an effect on the steps after it. Thus keep this sequence, and do a test in a race after each step.

### 1. The mass

`mass` is the mass of the car together with its driver, in kg.

### 2. The engine

| Value | Function | In the cars of the game |
| --- | --- | --- |
| `yScale` in `engineTorque_Rpm` | the maximum torque, in Nm | 355 to 1550, usually 635 |
| `limiterRPM` | the maximum speed of the engine, in revolutions each minute (rpm) | 4500 to 14000, usually 7000 |
| `x1` in `engineTorque_Rpm` | It must have the same number as `limiterRPM`. | |
| `dataPoints` | Ten shares of the maximum torque, from 0 rpm to the maximum speed of the engine. `1` is all of it. An engine with a turbocharger is at `1` early. | 0.5 to 1 |
| `engineInertia` | How slowly the engine changes its speed. A larger number is necessary for an engine with more than 1000 Nm. | 0.17 to 0.23 |

### 3. The gears

| Value | Function | In the cars of the game |
| --- | --- | --- |
| `topGear` | the number of gears | 3 to 7, usually 6 |
| `gearRatios` | One number for each gear. A smaller number makes the gear longer. | |
| `finalRatio` | It changes all gears together. A larger number gives more acceleration and less maximum speed. | 2.1 to 5, usually 3.5 |
| `gearDownRPMFraction` | When the car goes to a lower gear. With a number near 1, the car continuously changes between two gears. | 0.7 to 0.98, usually 0.88 |

This is the speed at which a gear ends, in mph:

`speed = limiterRPM × radius of the rear tire ÷ (number of the gear in gearRatios × finalRatio) × 0.234`

**Example:** 8500 rpm, a tire with a radius of 0.317 m, 0.97 for the last gear and a `finalRatio` of 3.15: 8500 × 0.317 ÷ (0.97 × 3.15) × 0.234 = 206 mph.

In the game, the gear ends 5 to 10 percent before this speed, because the engine turns faster than the wheels. Thus calculate the last gear for a speed that is 10 percent higher than your maximum speed.

**If you change the radius of the tires, change `finalRatio` also:** new `finalRatio` = old `finalRatio` × new radius ÷ old radius.

### 4. The air

`airFriction` is the resistance of the air: 0.36 to 0.82, usually 0.55. A larger number decreases the acceleration at high speed.

Do not use it to limit the maximum speed. If you do, the car needs a very long time to get to this speed. Use the last gear for the limit.

### 5. The driven wheels

| `driveType` | Driven wheels | Number of records in the game |
| --- | --- | --- |
| `RearWheel` | the rear wheels | 43 |
| `FourWheel` | all wheels | 15 |
| `FrontWheel` | the front wheels | 4 |

Do not change only this value. Copy the full group `transmission` from a car of the game with the correct driven wheels.

**If all wheels are driven and the front tires have a different radius than the rear tires**, set `differentialType` in `midDifferential` to `Viscous`. With `Torque`, the two axles turn with the same
speed, and one of them operates as a brake.

### 6. The grip

These values are in `frontTyres` and in `rearTyres`:

| Value | Function | In the cars of the game |
| --- | --- | --- |
| `transverseGripScale` | how much the tires hold the car in a turn | 0.98 to 1.2, usually 1.05 |
| `forwardsGripScale` | how much the tires hold when the car accelerates | 0.63 to 1.4, usually 1 |
| `backwardsGripScale` | how much the tires hold when the car brakes | |
| `forwardsGripScaleInGear` | A multiplier for each gear. The first number changes the start from a standstill. | |

### 7. The menu

The numbers in the menu do not change how the car drives. Change them in `my_car.bin` last, when you know the results:

| Value | Function |
| --- | --- |
| `UiMaxSpeed` | the maximum speed that the menu shows, in mph |
| `GameplayTopSpeed` | The player gets a reward when he gets to this speed. Thus use a speed that your car can reach. |
| `UiAcceleration`, `UiSpeed`, `UiGrip`, `UiStability`, `UiDifficulty` | the bars |
| `UiCarStyle` | The word for how the car drives: `VeryGrippy`, `Grippy`, `Balanced`, `Drifty`, `VeryDrifty` or `OffRoad`. |

## Turns

This is how much the tires of an axle can hold in a turn. The unit is g:

`g = transverseGripScale × (1 + constantDownforce + downforce × speed in mph ÷ 100)`

The cars of the game have 2.4 to 3.35 g at 100 mph.

- **The axle with the smaller number slides first.** If it is the front axle, the car goes straight on. If it is the rear axle, the rear of the car slides out.
- **The mass has no effect.** A heavy car holds in a turn as well as a light car with the same values.
- **The group `steering`** tells the game how quickly the front wheels turn, and how the car comes out of a slide. Copy the full group from a car that you like. Do not mix it from two cars.

These are the usual values of the cars with driven rear wheels. They show what makes a car drift:

| | `VeryGrippy` | `Grippy` | `Balanced` | `Drifty` | `VeryDrifty` |
| --- | --- | --- | --- | --- | --- |
| `forwardsGripScale` at the rear | 1.3 | 1.22 | 1.18 | 1.03 | 0.95 |
| `steerSpringDrift` | 1 | 1 | 1 | 1.07 | 1.27 |
| `handbrakeForce` | 1.2 | 1.25 | 1.13 | 1.3 | 1.3 |

## What limits the maximum speed

| Cause | How you see it | What you do |
| --- | --- | --- |
| The last gear ends. This is the limit for most cars of the game. | The engine is at its maximum speed. | Make the last number in `gearRatios` smaller. |
| The air | The engine is not at its maximum speed, and the car accelerates very slowly. | Make `airFriction` smaller, or `yScale` larger. |
| The gears | The car changes between two gears again and again. | Set `gearDownRPMFraction` to 0.88 or 0.85. |
| The tires | There is much smoke, and the car does not accelerate. | Make `forwardsGripScale` larger. |
| The game | 250 mph | It is not possible to go faster. |

## If the car does not drive as you want

Change one value, and do a test. Then change the next value. Stay between the lowest and the highest value in the tables.

| What occurs | Value | How much |
| --- | --- | --- |
| The rear slides out in a turn. | `transverseGripScale` at the rear: larger | 0.02 |
| The rear slides out when you accelerate. | `forwardsGripScale` at the rear: larger | 0.05 |
| The car goes straight on in a turn. | `transverseGripScale` at the front: larger | 0.02 |
| You cannot drift. | `forwardsGripScale` at the rear: smaller. `handbrakeForce`: larger | 0.05 and 0.1 |
| You cannot stop a slide. | `slideRecovery`: larger | 0.1 |
| The wheels spin at the start. | the first number in `forwardsGripScaleInGear` of the driven wheels: larger | 0.1 |
| The car moves too quickly to the side at high speed. | `steerSmoothTime`: larger. `downforce`: larger | 0.01 and 0.1 |
| The car turns too slowly. | `steerSmoothTime`: smaller | 0.01 |
| The body leans too much in a turn. | `rollStiffness` at the front and at the rear: larger | 0.1 |
| The car rolls onto its side. | `cofGOffsetY`: smaller | 0.01 |
| The car continues to move up and down after a bump. | `springDampingRelease` at the front and at the rear: larger | 0.2 |

We found these values in the data and in the program of the game. We did not do a test with each of them in a race. Thus keep a copy of your file before you change it.
