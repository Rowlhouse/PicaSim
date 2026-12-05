# Aeroplane.xml reference

Each aeroplane in PicaSim is defined by a folder containing `Aeroplane.xml`, a 3D model (an AC3D `.ac` file) and its textures. `Aeroplane.xml` describes the physics, the graphics and the sounds. This page lists the settings it can contain and what each one does.

The aeroplane is listed in PicaSim's menus by a separate, smaller settings file in `SystemSettings/Aeroplane` or `UserSettings/Aeroplane`, whose `mName` points to the aeroplane's folder. The [Customise](https://rowlhouse.co.uk/PicaSim/customisation.html) page on the PicaSim website explains how to copy an existing aeroplane and start changing it, which is the best way to begin.

The end of the page describes the aerofoil files and the aeroplane settings file too. This reference describes the version of PicaSim it's stored with, so the copy on the main branch may include settings that haven't been released yet.

## Contents

- [Conventions](#conventions)
- [File layout](#file-layout)
- [Misc](#misc)
- [Physics / Dynamics](#physics--dynamics)
- [Physics / Aerodynamics / Wing](#physics--aerodynamics--wing)
- [Physics / Aerodynamics / Fuselage](#physics--aerodynamics--fuselage)
- [Physics / Aerodynamics / PropellerEngine](#physics--aerodynamics--propellerengine)
- [Physics / Aerodynamics / JetEngine](#physics--aerodynamics--jetengine)
- [Physics / Wheels / Wheel](#physics--wheels--wheel)
- [Physics / Geometry / Shape](#physics--geometry--shape)
- [Physics / CrashShapes / CrashShape](#physics--crashshapes--crashshape)
- [Physics / Gyros / Gyro](#physics--gyros--gyro)
- [Physics / Accelerometers / Accelerometer](#physics--accelerometers--accelerometer)
- [Graphics / Model](#graphics--model)
- [Graphics / ControlSurface](#graphics--controlsurface)
- [Audio / AirFlow](#audio--airflow)
- [Aerofoil files / Aerofoil](#aerofoil-files--aerofoil)
- [Aerofoil files / Data](#aerofoil-files--data)
- [Aeroplane settings file / AeroplaneSettings](#aeroplane-settings-file--aeroplanesettings)

## Conventions

### Axes and units

- **x is forwards, y is to the left and z is up**, relative to the aeroplane. The origin can be anywhere, but is usually near the leading edge of the wing root. PicaSim works out the centre of mass from the parts.
- Lengths are in metres, masses in kilograms, speeds in metres per second, and angles in degrees.
- Positive rotation follows the right-hand rule about each axis. So a positive rotation about x lifts the left side, a positive rotation about y lowers the front, and a positive rotation about z turns the front to the left.

![The axes on a schematic aeroplane: x forwards, y to the left and z up, with curved arrows showing positive rotation about each one](images/axes.svg)

### Writing values

- Values go in attributes, like `mass="0.15"`.
- A vector is written as three attributes with X, Y and Z added to the name, like `positionX="0.1" positionY="0.3" positionZ="0.0"`. These are listed below as `positionX/Y/Z`. Colours are vectors too, with X, Y and Z holding red, green and blue from 0 to 1, and W holding the opacity where there is one.
- On/off settings use 1 or 0.
- Anything that's left out takes its default value. Attributes that PicaSim doesn't know about are ignored without any warning, so check the spelling if a change seems to do nothing.
- Comments (`<!-- ... -->`) can go anywhere.
- File names are relative to PicaSim's `data` folder, like `SystemData/Aerofoils/Symmetric/NACA0009`. Files for your own aeroplanes can start with `UserData/`, which PicaSim finds in your user folder.

### Orientation

A wing, fuselage or engine can be turned in two ways, which can be combined.

- `rotationX/Y/Z` is a rotation in angle-axis form. The direction of the vector is the axis, and its length is the angle in degrees. For a rotation about one axis this is just the angle about that axis, so `rotationX="5"` tilts by 5 degrees about x. For a wing, rotationX is the dihedral, rotationY is the incidence (negative raises the leading edge) and rotationZ is the sweep (positive sweeps a left wing back). The diagram in the [Wing](#physics--aerodynamics--wing) section shows these.
- `roll`, `pitch` and `yaw` are rotations in degrees about x, y and z, applied after `rotation`. They're often easier to read. For example `roll="90"` turns a horizontal surface into a vertical one.

### Copying and mirroring

A Wing or PropellerEngine can copy another one of the same kind by naming it with `copy`. It starts with all of that one's settings, and any settings it gives itself replace them. Only one level is copied, so the copied element can't itself rely on `copy`.

A Wing can also be mirrored to the other side with `mirror="1"`. That's how the right wing is usually made from the left one, using just `name`, `copy` and `mirror`.

### Scaling

The aeroplane settings (in PicaSim's Aeroplane settings screen) can scale an aeroplane's size and mass. These scale everything in this file, so the values here should be for the real model.

## File layout

The top-level sections, and the elements they contain, are listed below. Elements of the same kind (such as all the Wing elements) can come in any order.

```
<Physics>
  <Dynamics/>
  <Aerodynamics>
    <Wing/> ...
    <Fuselage/> ...
    <PropellerEngine/> ...
    <JetEngine/> ...
  </Aerodynamics>
  <Wheels>
    <Wheel/> ...
  </Wheels>
  <Geometry>
    <Shape/> ...
  </Geometry>
  <CrashShapes>
    <CrashShape/> ...
  </CrashShapes>
  <Gyros>
    <Gyro/> ...
  </Gyros>
  <Accelerometers>
    <Accelerometer/> ...
  </Accelerometers>
</Physics>
<Graphics>
  <Model/> ...
  <ControlSurface/> ...
</Graphics>
<Audio>
  <AirFlow/> ...
</Audio>
```

The aeroplane's mass, centre of mass and inertia come from the Wing, Fuselage and Shape elements, each of which is treated as a solid box with its own mass. The outline of all the colliding boxes forms the shape that hits the ground.

## Misc

A few of the older aeroplanes have a `Misc` section with launch settings. It isn't used any more. The launch settings are in the aeroplane's settings file, and can be changed in PicaSim.

## Physics / Dynamics

Settings for the aeroplane as a whole. Most of the aerodynamics comes from the individual parts, so these are small corrections and ground contact settings.

<details>
<summary>Settings (8)</summary>

| Attribute | Default | Units | Description |
|---|---|---|---|
| `wingSpan` | 0 | m | The overall wingspan. Used as the reference length for `CMRollFromY` and the flutter drag. |
| `wingChord` | 0 | m | The typical wing chord. Used for `CMRollFromY`. |
| `CMRollFromY` | 0 | | Extra rolling moment from sideslip, on top of what the wing parts produce. Positive values roll the aeroplane away from the sideslip, as extra dihedral would. The moment is `CMRollFromY` × wingSpan² × wingChord × the sideways dynamic pressure. |
| `flutterDragScale` | 0 | | Extra drag that grows quickly with speed, representing control surfaces fluttering. Its coefficient reaches `flutterDragScale` at `flutterDragSpeed` and goes with the square of the airspeed, so it's small at normal speeds and acts as a soft limit on top speed. 0 turns it off. |
| `flutterDragSpeed` | 0 | m/s | The speed at which the flutter drag coefficient equals `flutterDragScale`. |
| `friction` | 0.5 | | Friction between the airframe and the ground (not the wheels). |
| `frictionScaleX/Y/Z` | 1, 1, 1 | | Scales the friction in each direction. Most aeroplanes use 1, 2, 2 so that they slide forwards more easily than sideways. |
| `autoCalculateInertia` | | | Not used. The inertia is always worked out from the parts. |

</details>

## Physics / Aerodynamics / Wing

A Wing is a flat lifting surface, such as one section of a wing, a tailplane or a fin. A real wing is usually made from several Wing elements, such as inner and outer sections on each side, so that each can have its own position, angle and controls. Fuselages are often given a vertical and a horizontal Wing too, so that they produce sideways force and lift when the air hits them at an angle.

The position is at the middle of the chord and thickness, but at one end of the span. The span runs from there along the wing's y axis for `extentsY`. So a left wing starts at its root and has a positive `extentsY`. Its mirrored right wing gets a negative one.

![A wing seen from above, showing the position at the root's mid-chord, extentsX as the chord and extentsY as the span, and the mirrored right wing. Small views show dihedral, incidence and sweep from rotation](images/wing-geometry.svg)

Each section's lift, drag and pitching moment come from its aerofoil file and its angle to the local airflow. The airflow includes the wind, the aeroplane's rotation and the wash from engines and other wings.

<details>
<summary>Settings (42)</summary>

### Identity and copying

| Attribute | Default | Units | Description |
|---|---|---|---|
| `name` | | | The name of this part. Other elements refer to it by this name, for example to copy it or take its downwash. |
| `copy` | | | The name of another Wing to copy the settings from. See [Copying and mirroring](#copying-and-mirroring). |
| `mirror` | 0 | | 1 to mirror this wing to the other side. This flips its position, span, roll, yaw, rotation, shadow and the direction of its aileron and rudder control (`controlPerChannel0` and `controlPerChannel2`). |

### Position, size and mass

| Attribute | Default | Units | Description |
|---|---|---|---|
| `positionX/Y/Z` | 0, 0, 0 | m | The middle of the chord and thickness, at one end of the span. |
| `extentsX/Y/Z` | 1, 1, 1 | m | The chord (x), span (y) and thickness (z). The span is measured from the position along the wing's y axis, so it's negative for a surface that extends to the right. The thickness only affects the mass distribution and collisions. |
| `rotationX/Y/Z` | 0, 0, 0 | degrees | The orientation as an angle-axis rotation. See [Orientation](#orientation). |
| `roll`, `pitch`, `yaw` | 0 | degrees | Further rotations about x, y and z, applied after `rotation`. |
| `mass` | 1 | kg | The mass of this part, spread through its box. Use 0 for parts that only exist for their aerodynamics, such as a fuselage side area. |
| `collide` | 1 | | 1 if this part's box is included in the shape that hits the ground. |
| `numSections` | 1 | | How many separate sections the surface is split into along its span. More sections give better roll damping and let the tips stall separately from the roots, at a small cost in speed. |
| `numPieces` | 1 | | How many pieces the surface is split into along its chord. This is useful for long, thin surfaces such as a fuselage side, where the airflow differs from front to back. |

### Aerodynamics

| Attribute | Default | Units | Description |
|---|---|---|---|
| `aerofoil` | | | The aerofoil file, without its `.xml`. For example `SystemData/Aerofoils/SemiSymmetric/RG15`. If the file can't be found, a plain symmetric section is used and the log says so. |
| `wingAspectRatio` | 1 | | The aspect ratio (span² / area) of the whole wing or tailplane this section belongs to, not of the section on its own. It sets the lift slope and induced drag. |
| `wingSpanEfficiency` | 0.9 | | How close the lift distribution is to elliptical, which affects induced drag. Typically 0.85 to 0.95. |
| `groundEffectSpan` | 0 | m | The span of the whole lifting surface this section belongs to (the whole wing, or the whole tailplane), used for ground effect. Ground effect starts at about 3/4 of this height above the ground and gets stronger lower down. It also reduces the downwash this wing passes to the tail. 0 turns ground effect off, which is right for fins and small surfaces. |
| `groundEffect` | 0 | | The older ground effect setting, used when `groundEffectSpan` isn't given. The span is then estimated as this section's chord × `wingAspectRatio` × `groundEffect`. Use `groundEffectSpan` instead. |
| `shadowX/Y/Z` | 0, 0, 0 | | Reduces the airflow over this surface when the air flows in this direction, in the surface's own axes. For example, the tailplane can blank the fin in a spin. The airflow is reduced by the airflow direction dotted with this vector, up to 1. |
| `isMainWing` | 0 | | Not used. |

### Control

The control surface's deflection is worked out from the channels, scaled, shaped and added together. Then it's limited by the servo speed (`controlRate`) and range (`controlClamp`), and multiplied by `degreesPerControl`.

The channels are 0 ailerons, 1 elevator, 2 rudder, 3 throttle, 4 look left/right, 5 look up/down and 6 auxiliary. The aileron, elevator and rudder channels go from -1 to 1. In the attributes below, N is a channel number from 0 to 6.

| Attribute | Default | Units | Description |
|---|---|---|---|
| `controlPerChannelN` | 0 | | How much channel N moves this surface. For example a left aileron might have `controlPerChannel0="1"` and a flap `controlPerChannel6="1"`. Negative values move it the other way. |
| `controlPerAbsChannelN` | 0 | | Like `controlPerChannelN`, but the surface moves the same way whichever way the channel is moved. This is useful for crow braking or spoilers. |
| `controlExpPerChannelN` | 1 | | An exponent applied to channel N's contribution, keeping its sign. Values above 1 make the surface move less around the middle of the stick. |
| `controlDifferentialPerChannelN` | 0 | | Aileron differential for channel N. Positive movement is multiplied by 1 + this value and negative movement by 1 - this value. |
| `trimControl` | 0 | | A fixed amount added to the control, in the same units. |
| `controlRate` | 10 | per second | How fast the control can change, in control units per second, like a servo's speed. The default moves from 0 to 1 in a tenth of a second. |
| `controlClamp` | no limit | | The largest control, in either direction, after everything has been added up. |
| `degreesPerControl` | 0 | degrees | How far the surface moves for a control of 1. |
| `flapFraction` | 0 | | How much of the chord moves, from 0 to 1. A fraction of 1 turns the whole surface (like an all-moving tail). Smaller fractions mainly add camber. |
| `CLPerDegree` | 0 | per degree | Extra lift coefficient for each degree of deflection, on top of the effect of the change in angle and camber. Deflections beyond 60 degrees add no more. |
| `CDPerDegree` | 0 | | Extra drag from the deflection. The added drag coefficient is `CDPerDegree` × 45 × (1 - cos(deflection)), so it's small for small deflections and grows quickly for large ones. |
| `CMPerDegree` | 0 | per degree | Extra pitching moment coefficient for each degree of deflection. |
| `controlHalfSpeed` | 100 | m/s | The airspeed at which the control surface's effectiveness has halved, as it's blown back by the airflow. 0 turns this off. |
| `slopDegreesPerNewton` | 0 | degrees per newton | Slack or flex in the control linkage. The surface is pushed back by this many degrees for each newton of aerodynamic force on it. |
| `anglePerControl`, `CLPerControl`, `CDPerControl`, `CMPerControl` | | | Not used. These are older names that a few aeroplanes still have, alongside the settings above. |

### Wash from engines and other wings

| Attribute | Default | Units | Description |
|---|---|---|---|
| `washFromEngineName` | | | The name of a PropellerEngine or JetEngine whose slipstream reaches this surface. |
| `washFromEngineFraction` | 0 | | How much of that engine's slipstream reaches this surface, from 0 to 1. The slipstream spreads and weakens with distance behind the engine, and includes its swirl (see `washRotationFraction`). |
| `washFromWingName1` to `washFromWingName4` | | | The names of up to four wings whose downwash reaches this surface, such as the main wing sections in front of a tailplane. |
| `washFromWingFraction1` to `washFromWingFraction4` | 0 | | How much of each of those wings' downwash reaches this surface. Values around 0.3 to 0.6 are typical for a tailplane taking downwash from the two inner wing sections. |

### Drawn shape

When PicaSim's Aeroplane render option is set to show the components, each Wing is drawn as a coloured box. This helps when lining the parts up with the 3D model.

| Attribute | Default | Units | Description |
|---|---|---|---|
| `render` | 1 | | 0 to never draw this part's box. |
| `colourTopX/Y/Z` | 1, 0, 0 | | The colour of the top. |
| `colourSidesX/Y/Z` | 1, 1, 0 | | The colour of the sides. |
| `colourFrontX/Y/Z` | 0, 0, 1 | | The colour of the front. |
| `colourBottomX/Y/Z` | 0, 1, 1 | | The colour of the bottom. |

</details>

## Physics / Aerodynamics / Fuselage

A Fuselage is a box that adds mass and simple drag. Its drag acts at the centre of mass, so it doesn't turn the aeroplane. For the sideways force and turning effect of a real fuselage, add vertical and horizontal Wing elements as well (many of the supplied aeroplanes have ones called FuselageVert and FuselageHor).

Unlike a Wing, a Fuselage's position is the centre of its box.

<details>
<summary>Settings (10)</summary>

| Attribute | Default | Units | Description |
|---|---|---|---|
| `name` | | | The name of this part. |
| `positionX/Y/Z` | 0, 0, 0 | m | The centre of the box. |
| `extentsX/Y/Z` | 0, 0, 0 | m | The length (x), width (y) and height (z) of the box. |
| `rotationX/Y/Z` | 0, 0, 0 | degrees | The orientation as an angle-axis rotation. See [Orientation](#orientation). |
| `roll`, `pitch`, `yaw` | 0 | degrees | Further rotations about x, y and z, applied after `rotation`. |
| `mass` | 0 | kg | The mass of this part, spread through its box. |
| `collide` | 1 | | 1 if this box is included in the shape that hits the ground. |
| `CDX/Y/Z` | 0, 0, 0 | | Drag coefficients for air flowing along x, y and z. Each one multiplies the area of the box face facing that way (for example height × width for x). |
| `render` | 1 | | 0 to never draw this part's box when the components are shown. |
| `colourTopX/Y/Z`, `colourSidesX/Y/Z`, `colourFrontX/Y/Z`, `colourBottomX/Y/Z` | grey | | The colours of the box faces when the components are shown. |

</details>

## Physics / Aerodynamics / PropellerEngine

A motor and propeller, or one rotor of a multirotor. The propeller is simulated blade element by blade element, so its thrust changes naturally with airspeed, and it produces torque, slipstream, gyroscopic effects and a sideways force when the air crosses it at an angle.

The thrust acts along the engine's x axis, at its position. The motor drives the propeller towards the throttle setting × `maxRPM`, limited by `maxTorque`.

<details>
<summary>Settings (47)</summary>

### Identity and position

| Attribute | Default | Units | Description |
|---|---|---|---|
| `name` | | | The name of this engine. Wings use it in `washFromEngineName`, and crash shapes in `engineName`. |
| `copy` | | | The name of another PropellerEngine to copy the settings from. Engines can't be mirrored, so give the copy its own position. |
| `positionX/Y/Z` | 0, 0, 0 | m | The centre of the propeller. |
| `rotationX/Y/Z` | 0, 0, 0 | degrees | The orientation as an angle-axis rotation. See [Orientation](#orientation). For example `rotationY="2"` gives 2 degrees of down thrust, and `rotationZ="-2"` 2 degrees of right thrust. |
| `roll`, `pitch`, `yaw` | 0 | degrees | Further rotations about x, y and z, applied after `rotation`. A multirotor's rotors point up, which is `pitch="-90"`. |

### Throttle

| Attribute | Default | Units | Description |
|---|---|---|---|
| `controlPerChannelN` | 0 | | How much channel N opens the throttle, for N from 0 to 6. Normally `controlPerChannel3="1"`. Each channel's contribution is limited to -1 to 1, and the total throttle to 0 to 1. Multirotors also mix in the other channels, so that each rotor speeds up or slows down to pitch, roll and yaw. |
| `controlExp` | 1 | | An exponent applied to the throttle. Values below 1 give more power low down the stick. |
| `controlRate` | 20 | per second | How fast the throttle setting can change, in control units per second. |
| `gyroName0` to `gyroName3` | | | The names of up to four gyros (from Physics/Gyros) whose output is added to the throttle. Multirotors use these for stabilisation. |
| `controlPerGyro0` to `controlPerGyro3` | 0 | | How much of each gyro's output is added to the throttle. |
| `accelerometerName0` to `accelerometerName3` | | | The names of up to four accelerometers (from Physics/Accelerometers) whose output is added to the throttle. |
| `controlPerAccelerometer0` to `controlPerAccelerometer3` | 0 | | How much of each accelerometer's output is added to the throttle. |

### Motor

| Attribute | Default | Units | Description |
|---|---|---|---|
| `maxRPM` | 10000 | rpm | The propeller speed at full throttle. A negative value makes the propeller turn the other way, which reverses its torque and gyroscopic effects. Always give this, since the default is only a fallback. |
| `minRPM` | 0 | rpm | The propeller never turns slower than this, like an engine's idle. |
| `maxTorque` | 10 | N m | The most torque the motor can give to bring the propeller up to speed. |
| `frictionTorque` | 0 | N m | Friction in the motor, which slows the propeller when the throttle is closed. |
| `inertia` | 0.001 | kg m² | The rotational inertia of the propeller and motor. It sets how quickly the speed changes and the strength of gyroscopic effects. |
| `aeroTorqueScale` | 1 | | Scales the motor's reaction torque on the aeroplane (the torque roll). |

### Propeller

| Attribute | Default | Units | Description |
|---|---|---|---|
| `numBlades` | 2 | | The number of blades. |
| `radius` | 0.1905 | m | The propeller's radius (half its diameter). The default is a 15 inch propeller. |
| `pitch` | 0.18 | m | How far the propeller would move forwards in one turn, if it didn't slip. It also sets the twist of the blades, which shapes the shine on the drawn disc. |
| `bladeChord` | 0.015 | m | The width of each blade. |
| `numRings` | 4 | | How many rings the propeller disc is split into for the blade calculations. |
| `CL0` | 0.5 | | The blade section's lift coefficient at zero angle of attack. |
| `CLPerDegree` | 0.1 | per degree | How fast the blade's lift coefficient rises with angle of attack. |
| `CD0` | 0.05 | | The blade section's drag coefficient at zero lift. |
| `CDInducedMultiplier` | 2 | | Scales the blade's induced drag. |
| `stallAngle` | 10 | degrees | The angle of attack at which the blades start to stall. They're fully stalled 5 degrees later. |
| `propDiskAreaScale` | 0.4 | | Scales the sideways force when the air crosses the propeller disc at an angle. This force has a strong effect on stability, especially for pusher propellers and multirotors. |
| `washRotationFraction` | 0 | | How fast the slipstream swirls, as a fraction of the propeller's rotation speed. Surfaces in the slipstream (see `washFromEngineFraction`) feel the swirl as a sideways airflow, which can make the aeroplane yaw or roll. |
| `transitionalLiftAmount` | 0.15 | | For rotors in a hover. At low airspeeds some of the rotor's own downwash is fed back into it, which reduces its thrust. The effect fades away as the airspeed rises, giving the extra lift that helicopters and multirotors get when they start to move. |
| `transitionalLiftSpeed` | 5 | m/s | The airspeed at which `transitionalLiftAmount` has faded away completely. |
| `propPredictionTime` | 0 | s | Points the thrust where it will be after this time, given how the aeroplane is rotating. This adds the instability that some aeroplanes show when pushing (flying with negative g). 0 turns it off. |
| `propPredictionMaxAngSpeed` | 3 | radians per second | The fastest rotation used for `propPredictionTime`. |

### Variable pitch

A propeller can have variable pitch, for 3D flying or for multirotors with collective pitch. A channel then switches between normal throttle and variable pitch modes. In variable pitch mode the throttle stick sets the blade pitch, from fully negative at the bottom to fully positive at the top, and the motor speeds up as the pitch moves away from zero.

| Attribute | Default | Units | Description |
|---|---|---|---|
| `isVariable` | 0 | | 1 for a variable pitch propeller. The blades then have the same angle along their length, set from `pitch` at the tip, rather than the twist of a fixed propeller. |
| `channelForMode` | -1 | | The channel that switches the mode. Below -0.5 is normal throttle, and above that is variable pitch. -1 means always normal throttle. |
| `pitchAnglePerChannelN` | 0 | degrees | Tilts the thrust up or down by this angle for full movement of channel N (thrust vectoring). Only used in variable pitch mode. |
| `yawAnglePerChannelN` | 0 | degrees | Tilts the thrust left or right by this angle for full movement of channel N. Only used in variable pitch mode. |

### Drawn disc and sound

| Attribute | Default | Units | Description |
|---|---|---|---|
| `colourX/Y/Z/W` | 0, 0, 0, 0 | | The colour (X, Y, Z) and opacity (W) of the disc drawn for the spinning propeller. With no colour the disc isn't drawn. Opacities around 0.1 to 0.3 look right. |
| `tipColourX/Y/Z/W` | `colour` | | The colour and opacity of the disc where the blade tips pass, for blades with painted tips. For example a Spitfire's black blades have yellow tips. |
| `tipLength` | 0 | m | How far in from the edge of the disc the tip colour goes. |
| `audioFile` | | | The engine sound, as a raw 16 bit mono file. For example `SystemData/Audio/Motor22050Mono.raw`. |
| `audioSampleRate` | | Hz | The sample rate of the sound file, usually 22050 or 44100. |
| `audioRadius` | 0 | m | The distance within which the sound is at full volume. Further away it gets quieter with distance. |
| `audioMinVolume`, `audioMaxVolume` | 0, 0 | | The volume when the propeller is stopped and at `maxRPM`. It changes in proportion to the propeller speed in between. |
| `audioMinFreqScale`, `audioMaxFreqScale` | 1, 1 | | How much the sound is sped up or slowed down when the propeller is stopped and at `maxRPM`. |
| `audioStereo` | | | Not used. Engine sounds are always mono. |

</details>

## Physics / Aerodynamics / JetEngine

A simple jet or ducted fan. Its thrust acts along its x axis at its position, and it has a slipstream that wings can take with `washFromEngineName`.

The thrust is `maxForce` × throttle × (1 - v / `maxSpeed`) × (v - `minSpeed`) / (`maxSpeed` - `minSpeed`), where v is the forward airspeed. So it's greatest halfway between `minSpeed` and `maxSpeed` and falls to nothing at `maxSpeed`. With a negative `minSpeed` the engine gives thrust when standing still. For example the F18Jet uses -100 and 150 m/s, which gives 40% of `maxForce` at rest.

<details>
<summary>Settings (15)</summary>

| Attribute | Default | Units | Description |
|---|---|---|---|
| `name` | | | The name of this engine. Wings use it in `washFromEngineName`. |
| `positionX/Y/Z` | 0, 0, 0 | m | Where the thrust acts. |
| `rotationX/Y/Z` | 0, 0, 0 | degrees | The orientation as an angle-axis rotation. See [Orientation](#orientation). |
| `roll`, `pitch`, `yaw` | 0 | degrees | Further rotations about x, y and z, applied after `rotation`. |
| `controlPerChannelN` | 0 | | How much channel N opens the throttle, for N from 0 to 5. Normally `controlPerChannel3="1"`. The total is limited to 0 to 1. |
| `controlExp` | 1 | | An exponent applied to the throttle. |
| `controlRate` | 6.7 | per second | How fast the throttle setting can change, in control units per second. Jets spool up slowly, so values well below 1 are realistic. |
| `maxForce` | 0 | N | Sets the thrust (see above). |
| `minSpeed` | 1 | m/s | The airspeed at which the thrust falls to nothing at the slow end. Usually negative. |
| `maxSpeed` | 1 | m/s | The airspeed at which the thrust falls to nothing at the fast end. |
| `audioFile` | | | The engine sound, as a raw 16 bit mono file. |
| `audioSampleRate` | | Hz | The sample rate of the sound file. |
| `audioRadius` | 0 | m | The distance within which the sound is at full volume. |
| `audioMinVolume`, `audioMaxVolume` | 0, 0 | | The volume at zero and full throttle. |
| `audioMinFreqScale`, `audioMaxFreqScale` | 0, 0 | | How much the sound is sped up or slowed down at zero and full throttle. Give both whenever there's a sound, since 0 means silence. |

</details>

## Physics / Wheels / Wheel

A wheel on a spring and damper. Each wheel looks down along its suspension for the ground, so it can steer, brake and retract, but the wheel itself isn't a solid object. Add a Shape for the leg if the aeroplane should rest on it when the wheel is retracted.

<details>
<summary>Settings (22)</summary>

| Attribute | Default | Units | Description |
|---|---|---|---|
| `name` | | | The name of this wheel. A ControlSurface can use it to turn part of the 3D model. |
| `positionX/Y/Z` | 0, 0, 0 | m | Where the top of the suspension is attached. |
| `directionX/Y/Z` | 0, 0, 0 | | The direction the suspension extends in, usually straight down (0, 0, -1). Always give this. |
| `axleX/Y/Z` | 0, 0, 0 | | The direction of the axle, usually 0, 1, 0. Always give this. |
| `suspensionRestLength` | 0.4 | m | The length of the suspension with no load. |
| `wheelRadius` | 0.02 | m | The radius of the wheel. |
| `suspensionStiffness` | 100 | | The spring stiffness, in newtons per metre for each kilogram of the aeroplane's mass. |
| `suspensionDampingRatio` | 0.1 | | Damping as the suspension extends, as a fraction of critical damping. |
| `suspensionCompressionDampingRatio` | 0.1 | | Damping as the suspension compresses, as a fraction of critical damping. |
| `maxSuspensionTravelCm` | 10 | cm | How far the suspension can compress. |
| `maxSuspensionForce` | no limit | N | The largest force the suspension can give. |
| `suspensionCrashForce` | no limit | N | If the suspension force goes above this, the undercarriage counts as crashed. The aeroplane settings can scale this. |
| `wheelFriction` | 1 | | How much grip the tyre has. |
| `rollInfluence` | 0 | | Where the tyre's sideways force acts. 0 applies it level with the centre of mass, which stops the aeroplane tipping over in turns, and 1 applies it at the ground. |
| `brake` | 0.004 | N | The braking force with no brake applied, which acts as rolling resistance. |
| `brakePerChannelN` | 0 | | Extra braking from channel N, for N from 0 to 6. The brake force is `brake` × (1 + the sum of `brakePerChannelN` × channel N). For example `brakePerChannel3="-0.9"` releases most of the brake when the throttle is opened. |
| `anglePerChannelN` | 0 | degrees | How far channel N steers the wheel. For example a nose wheel might have `anglePerChannel2="30"`. |
| `retractionPerChannelN` | 0 | | How much channel N retracts the wheel, from 0 (down) to 1 (up). The wheel moves at 1 per second, and once fully up it no longer touches the ground. |
| `unretractedDrag` | 0 | m² | The drag area of the wheel and leg when down. It falls to nothing as the wheel retracts. |
| `dragOffsetMultiplier` | 1 | | Where the drag acts, as a fraction of the suspension's length from its top. |
| `angleForRetraction` | 0 | degrees | For animating the 3D model. A ControlSurface whose `source` is this wheel turns by this angle (times its `angleMultiplier`) as the wheel retracts. |
| `rotationMultiplier` | 0 | | For animating the 3D model. A ControlSurface whose `source` is this wheel also turns with the wheel's rolling, times this value. 1 makes a wheel spin. |

</details>

## Physics / Geometry / Shape

An extra solid box, for parts that aren't wings or fuselages. Shapes are used for things like the battery, nose weight, landing gear legs and skids, and the arms of a multirotor. They add mass, and unless `collide` is 0 they're part of the shape that hits the ground.

<details>
<summary>Settings (9)</summary>

| Attribute | Default | Units | Description |
|---|---|---|---|
| `type` | | | Always `box`. |
| `name` | | | A label for your own reference. |
| `positionX/Y/Z` | 0, 0, 0 | m | The centre of the box. |
| `extentsX/Y/Z` | 0, 0, 0 | m | The size of the box along x, y and z. |
| `rotationX/Y/Z` | 0, 0, 0 | degrees | The orientation as an angle-axis rotation. Shapes don't take `roll`, `pitch` and `yaw`. |
| `mass` | 0 | kg | The mass of the box. Adjusting a non-colliding Shape's mass and position is the easiest way to trim the centre of mass. |
| `collide` | 1 | | 1 if this box is included in the shape that hits the ground. |
| `render` | 1 | | 0 to never draw this box when the components are shown. |
| `colourTopX/Y/Z`, `colourSidesX/Y/Z`, `colourFrontX/Y/Z`, `colourBottomX/Y/Z` | grey | | The colours of the box faces when the components are shown. |

</details>

## Physics / CrashShapes / CrashShape

A box that detects a propeller strike. If a CrashShape touches the ground or anything else, the propellers are damaged and stop working. It doesn't push against anything or add mass.

<details>
<summary>Settings (8)</summary>

| Attribute | Default | Units | Description |
|---|---|---|---|
| `type` | | | Always `box`. |
| `name` | | | A label for your own reference. |
| `positionX/Y/Z` | 0, 0, 0 | m | The centre of the box, usually at the propeller. |
| `extentsX/Y/Z` | 0, 0, 0 | m | The size of the box along x, y and z, usually a thin box covering the propeller disc. |
| `rotationX/Y/Z` | 0, 0, 0 | degrees | The orientation as an angle-axis rotation. |
| `engineName` | | | A PropellerEngine. If given, a strike only counts while that propeller is turning at least as fast as `crashPropSpeed`. |
| `crashPropSpeed` | 0 | radians per second | See `engineName`. For example 20 radians per second is about 190 rpm. |
| `render` | 1 | | 0 to never draw this box (in red) when the components are shown. |

</details>

## Physics / Gyros / Gyro

A simulated gyro or flight controller sensor. Its output doesn't move anything on its own. PropellerEngine elements add it to their throttle with `gyroName0` to `gyroName3` and `controlPerGyro0` to `controlPerGyro3`, which is how the multirotors are stabilised.

A gyro of the normal (axis) type works in one of these modes:

- **Rotation rate**, which tries to rotate the aeroplane about the gyro's axis at the rate the sticks ask for. Its output is `gain` × (the rotation rate about the axis + the sum of `rotationRatePerChannelN` × channel N), in radians per second, so it's zero when the aeroplane rotates as asked. A negative `rotationRatePerChannelN` asks for a positive rotation.
- **Self-levelling**, which tilts the aeroplane by the angle the sticks ask for (`anglePerChannelN`), and holds it level with the sticks centred.
- **Stabilised speed**, which tilts the aeroplane to reach the speed the sticks ask for (`speedPerChannelN`), using `tiltPerSpeed` and `maxTilt`.

A gyro of the height type works in one of these modes:

- **Pass through**, where the output is (the sum of `passThroughPerChannelN` × channel N + 1) / 2. This passes the throttle stick through unchanged.
- **Height hold**, which holds a target height that the sticks move up and down at `heightRatePerChannelN`.

<details>
<summary>Settings (13)</summary>

| Attribute | Default | Units | Description |
|---|---|---|---|
| `name` | | | The name of this gyro, used by `gyroName0` to `gyroName3` in PropellerEngine elements. |
| `type` | axis | | `axis` for the rotation rate, self-levelling and stabilised speed modes, or `height` for the pass through and height hold modes. |
| `initialMode` | axis | | The mode at launch. `axis` (rotation rate), `stabilisedSpeed`, `passThrough` or `stabilisedHeight` (height hold). |
| `channelForMode` | -1 | | A channel that switches the mode. For the axis type, below -0.5 is self-levelling, -0.5 to 0.5 is rotation rate and above 0.5 is stabilised speed. For the height type, -0.5 to 0.5 is pass through and the rest is height hold. -1 keeps the initial mode. |
| `axisX/Y/Z` | 0, 0, 0 | | The axis the gyro measures rotation about, in the aeroplane's axes. For example 0, 0, 1 for yaw. |
| `gain` | 0 | | Scales the output in the rotation rate, self-levelling and stabilised speed modes. |
| `rotationRatePerChannelN` | 0 | radians per second | The rotation rate asked for by channel N, in rotation rate mode. |
| `anglePerChannelN` | 0 | degrees | The tilt asked for by channel N, in self-levelling mode. |
| `speedPerChannelN` | 0 | m/s | The speed asked for by channel N, in stabilised speed mode. |
| `tiltPerSpeed` | 0 | degrees per m/s | In stabilised speed mode, how far the aeroplane tilts for each m/s of difference between the actual and wanted speeds. |
| `maxTilt` | 0 | degrees | The largest tilt in stabilised speed mode. |
| `passThroughPerChannelN` | 0 | | How much of channel N is passed through, in pass through mode. |
| `heightRatePerChannelN` | 0 | m/s | How fast channel N moves the target height, in height hold mode. The target is kept within 4 metres of the actual height. |

</details>

## Physics / Accelerometers / Accelerometer

A simulated accelerometer. Like a gyro, its output only has an effect when a PropellerEngine adds it to its throttle, with `accelerometerName0` to `accelerometerName3` and `controlPerAccelerometer0` to `controlPerAccelerometer3`.

The output goes from `minOutput` to `maxOutput` as the acceleration along the axis goes from `minAccel` to `maxAccel`, and stays at those values beyond them. The acceleration includes gravity, as a real accelerometer's does, so one pointing up reads about 9.8 m/s² at rest.

<details>
<summary>Settings (6)</summary>

| Attribute | Default | Units | Description |
|---|---|---|---|
| `name` | | | The name of this accelerometer, used by PropellerEngine elements. |
| `axisX/Y/Z` | 0, 0, 0 | | The direction it measures along, in the aeroplane's axes. |
| `offsetX/Y/Z` | 0, 0, 0 | m | Where it is, relative to the centre of mass. |
| `minAccel`, `maxAccel` | 0, 0 | m/s² | The range of acceleration that it responds to. Always give both, and make them different. |
| `minOutput`, `maxOutput` | 0, 0 | | The output at `minAccel` and `maxAccel`. |
| `smoothTime` | 0 | s | Smooths the reading over roughly this time. |

</details>

## Graphics / Model

The 3D model. There can be several Model elements, one for each colour scheme. When there's more than one, PicaSim's Aeroplane settings show a Colour scheme choice that lists them by name.

<details>
<summary>Settings (6)</summary>

| Attribute | Default | Units | Description |
|---|---|---|---|
| `name` | | | The name shown in the Colour scheme choice. |
| `model3DS` | | | The model file, normally an AC3D `.ac` file. For example `UserData/Aeroplanes/MyPlane/MyPlane.ac`. Older `.3ds` files work too. |
| `modelScale` | 0 | | Converts the model's units to metres. Use 1 for a model made in metres, or 0.0254 for one made in inches. Always give this. |
| `offsetX/Y/Z` | 0, 0, 0 | m | Moves the model relative to the physics, after scaling. |
| `cullBackFace` | 0 | | 1 to skip drawing the back of each surface, which is faster. Use 0 if parts of the model are single surfaces that should be seen from both sides. |
| `unsetColourR/G/B` | 0, 0, 0 | | The colour, from 0 to 255, for parts of a `.3ds` model with no colour of their own. Not used for `.ac` models. |

</details>

## Graphics / ControlSurface

Moves a named part of the 3D model to follow a control surface, propeller or wheel. The part is turned about a hinge line between two points.

<details>
<summary>Settings (4)</summary>

| Attribute | Default | Units | Description |
|---|---|---|---|
| `name` | | | The name of the object in the 3D model to move. |
| `source` | | | The name of a Wing, PropellerEngine, JetEngine or Wheel that it follows. |
| `hingePoint1X/Y/Z`, `hingePoint2X/Y/Z` | 0, 0, 0 | | Two points on the hinge line, in the model's own units and coordinates (before `modelScale` and `offset`). The points must be different. For a propeller, this is the axis it spins about. |
| `angleMultiplier` | 0 | | For a Wing, the part turns by the surface's deflection × this value, so it's usually 1 or -1 depending on the direction of the hinge line. For a Wheel, it turns by the wheel's angle (see `angleForRetraction` and `rotationMultiplier`) × this value. A propeller turns at its own speed and isn't affected, but it fades out as it spins faster, so add a propeller disc colour to its engine. |

</details>

## Audio / AirFlow

The sound of the air rushing past. There can be several, such as a general rushing sound and a whistle at higher speeds.

Both the volume and pitch depend on how much faster than `mMinSpeedRelAir` the aeroplane is flying through the air. Call that s. The volume is (s × `mVolScalePerSpeed`) to the power `mVolPow`, up to `mMaxVolume`. The pitch scale is s × `mFreqScalePerSpeed`, kept between `mMinFreqScale` and `mMaxFreqScale`.

<details>
<summary>Settings (8)</summary>

| Attribute | Default | Units | Description |
|---|---|---|---|
| `file` | | | The sound, as a raw 16 bit mono file. For example `SystemData/Audio/Glider22050Mono.raw`. |
| `sampleRate` | | Hz | The sample rate of the sound file. |
| `mMinSpeedRelAir` | 0 | m/s | The airspeed at which the sound starts. |
| `mVolScalePerSpeed` | 0 | per m/s | How fast the volume rises with airspeed. |
| `mVolPow` | 0 | | The power the volume rises with. 2 makes it rise slowly at first and then faster. |
| `mMaxVolume` | 0 | | The loudest it gets. |
| `mFreqScalePerSpeed` | 0 | per m/s | How fast the pitch rises with airspeed. |
| `mMinFreqScale`, `mMaxFreqScale` | 0, 0 | | The lowest and highest pitch scales. |

</details>

## Aerofoil files / Aerofoil

Each Wing names an aerofoil file, which describes the section's lift, drag and pitching moment at every angle of attack. The supplied ones are in `SystemData/Aerofoils`, grouped into Symmetric, SemiSymmetric and Reflex. A file holds one `Aerofoil` element, and optionally a list of `Data` elements after it.

Without Data elements, the lift curve is made from a few numbers. The lift rises in a straight line from `negativeAttachedAngle` to `positiveAttachedAngle`. Beyond those angles the flow separates gradually over the stall ranges, after which the section behaves like a flat plate. The lift slope given here is for an infinitely long wing, and PicaSim reduces it for the wing's aspect ratio.

The graphs below show the supplied RG15 section. The solid lines are the section as its file gives it, and the dashed lines are the same section on a wing with an aspect ratio of 8. That has a gentler lift slope, stalls at a higher angle and has induced drag. The graphs are made by `docs/images/make_diagrams.py` with the same formulas as PicaSim.

![Lift and drag coefficients of the RG15 section against angle of attack from -25 to 25 degrees, labelled with the settings that shape them](images/aerofoil-close-up.svg)

![Lift and drag coefficients of the RG15 section at all angles of attack, from -180 to 180 degrees](images/aerofoil-full-range.svg)

<details>
<summary>Settings (19)</summary>

| Attribute | Default | Units | Description |
|---|---|---|---|
| `name` | | | A label for your own reference. |
| `CL0` | 0 | | The lift coefficient at zero angle of attack. Positive for a cambered section. |
| `CLPerDeg` | 0.1 | per degree | How fast the lift coefficient rises with angle of attack. |
| `positiveAttachedAngle` | 9 | degrees | The angle of attack at which the section starts to stall. |
| `positiveStallRange` | 10 | degrees | How many degrees beyond that the stall is complete. |
| `negativeAttachedAngle` | -9 | degrees | The negative angle of attack at which the section starts to stall. |
| `negativeStallRange` | -10 | degrees | How many degrees beyond that (more negative) the stall is complete. |
| `CDFlying` | 0.006 | | The section's drag coefficient in normal flight. |
| `dragBucketLowerAngle`, `dragBucketUpperAngle` | the attached angles | degrees | The range of angles with the lowest drag (the drag bucket). |
| `dragBucketFactor` | 0.2 | | How much extra drag there is outside the drag bucket, as a fraction of the stalled drag. |
| `CM0` | 0 | | The pitching moment coefficient at zero angle of attack. Negative for a normal cambered section, and around zero for a reflexed one. |
| `CMPerDeg` | 0 | per degree | How fast the pitching moment coefficient changes with angle of attack. |
| `liftPositionOffsetFractionForwards` | 0.5 | | Where the lift acts, measured forwards from the middle of the chord as a fraction of half the chord. 0.5 puts it at the quarter chord. |
| `liftPositionOffsetFractionReverse` | -0.5 | | The same, for when the air flows from behind. |
| `refRe` | 200000 | | The Reynolds number that `CDFlying` is for. |
| `CDPower` | -0.15 | | How the drag changes with Reynolds number. The drag is multiplied by (Reynolds number / `refRe`) to this power, so smaller and slower wings have more drag. |
| `minReFrac` | 0.1 | | The smallest Reynolds number used for that, as a fraction of `refRe`. |
| `useData` | 1 | | 0 to ignore any Data elements and use the numbers above. |
| `CDStalled` | | | Not used. The stalled drag is worked out from the wing's aspect ratio. |

</details>

## Aerofoil files / Data

Data elements give the lift curve point by point instead, and should cover the whole range of angles from -180 to 180 degrees. PicaSim interpolates between them.

<details>
<summary>Settings (4)</summary>

| Attribute | Default | Units | Description |
|---|---|---|---|
| `angle` | 0 | degrees | The angle of attack. |
| `CL` | 0 | | The lift coefficient at this angle. |
| `flying` | 0 | | How attached the flow is. 1 is fully attached, 0 is fully separated and -1 is attached but with the air flowing from behind. |
| `turbulentDrag` | 1 - abs(`flying`) | | How much of the stalled drag applies, from 0 to 1. |

</details>

## Aeroplane settings file / AeroplaneSettings

The file in `SystemSettings/Aeroplane` or `UserSettings/Aeroplane` that lists the aeroplane in PicaSim's menus. Most of its settings match the options in PicaSim's Aeroplane settings, and the easiest way to change those is in PicaSim. Turn on Advanced and save the aeroplane settings, and PicaSim writes the file for you. The settings below are the ones that need to be set by hand.

<details>
<summary>Settings (10)</summary>

| Attribute | Default | Units | Description |
|---|---|---|---|
| `mName` | | | The aeroplane's folder, which holds Aeroplane.xml. For example `UserData/Aeroplanes/MiddlePhase`. |
| `mTitle` | | | The name shown in the menus. |
| `mInfo` | | | The description shown in the menus. |
| `mThumbnail` | | | The picture shown in the menus, such as `UserSettings/Thumbnails/MiddlePhase.jpg`. |
| `mWWW` | | | A web address for the aeroplane, shown as a button in the Aeroplane settings. |
| `mType` | 1 | | Which tabs the aeroplane is listed in. Add 1 for Gliders, 2 for Powered and 4 for User. PicaSim adds the 4 itself when it saves the file. |
| `mAIType` | 0 | | How the aeroplane flies when it's an AI aeroplane or a tug. 0 glider, 1 powered, 2 helicopter or multirotor, 3 control line. |
| `mPreferredController` | | | The controller settings file to load with this aeroplane, when PicaSim's option to use the aeroplane's preferred controller is on. |
| `mShowButton_0`, `mShowButton_1` | 0 | | 1 to show the first or second on-screen button with this aeroplane. |
| `mColourScheme` | 0 | | Which Model in Aeroplane.xml to use, counting from 0. |

The other settings in the file cover the ballast, launch, tow hooks, aerotow, crash detection, size, mass and engine scaling, cameras, tethers, smoke (in SmokeSource elements) and how the aeroplane flies as an AI (in an AIAeroplaneSettings element).

</details>
