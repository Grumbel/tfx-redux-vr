# TFX Redux

**TFX: Tactical Fighter Experiment**, rebuilt for modern computers with high-resolution graphics, longer view distances and a fully working 3D cockpit. Fly the Eurofighter, F-22 Raptor and F-117 Nighthawk through the original campaigns, with TFX’s scenery and soundtrack.

[Screenshot gallery](https://lost-engines.github.io/tfx-redux/)

## Getting started

1. Download the [latest release](https://github.com/Lost-Engines/tfx-redux/releases/latest) for Linux, Windows or macOS and extract it. Mac downloads are available for Intel and Apple Silicon.
2. Run `scripts\fetch-assets.bat` on Windows, or `./scripts/fetch-assets.sh` on Linux/macOS, to get the game and sound files.
3. Launch `tfx.exe` on Windows or `./tfx` on Linux/macOS.

Redux prepares the game files on first launch, then opens pilot enrolment. You can also use your own TFX 2.05 installation. See the [installation guide](docs/installation.md) for data locations and alternative setups.

## Improvements

- **High-resolution, widescreen graphics.** Play at your window’s resolution, including 4K, while retaining TFX’s original artwork and visual style.
- **Much longer view distances.** See cities, mountains, fleets and aircraft far beyond the original horizon, with adjustable detail and an option to draw the entire theatre. Distant aircraft and missile trails stay visible at high resolutions. You can adjust the maximum size of distant aircraft dots in the Graphics menu.
- **Adjustable field of view.** Change your viewing angle, resolution and draw distance from the in-game Graphics menu.
- **A fully working virtual cockpit.** Live radar, maps, weapon displays, radio messages and warning lights replace the original static instruments.
- **Finer aircraft, camera and HUD movement.** Rotations and bearings use more precise angles, making slow turns and the pitch ladder smoother at high resolutions.
- **Mouse look inside the cockpit.** With keyboard or joystick flight controls, look freely around the canopy, down at the instruments or over your shoulder. Click either mouse button to look straight ahead.
- **A sharp, glowing HUD.** Smooth lines and lettering stay clear at high resolutions. In the virtual cockpit, the display sits on the HUD glass as you look around. An optional chevron on the compass shows the active waypoint.
- **Optional FLIR HUD.** Press **Alt+F** to toggle the infrared tint on the HUD glass in the fixed or virtual cockpit, day or night. Each flight starts with clear glass.
- **Free external cameras.** Orbit aircraft, missiles and targets with the mouse and move closer or farther away with the wheel. The laser designator also supports mouse aiming and wheel zoom.
- **Easier weapon loading.** Inspect and rotate a full-resolution aircraft. Point the aircraft cursor’s nose at menu buttons and click near a highlighted pylon to fit a store. Leaving the arming screen no longer launches you straight into a mission by accident.
- **Two ways to aim the Maverick.** Mark a spot through the HUD and press fire again to launch, or aim through the zoomable laser designator.
- Missile strikes on your aircraft produce a visible explosion at the point of impact.
- **Revised fuel consumption and tank capacity.** Each aircraft’s internal fuel load and engine consumption are based on published figures. The Eurofighter’s wing tanks carry 1,600 kg of fuel between them and weigh about 340 kg empty. [Fuel figures and sources](docs/fuel.md)
- **Airspeed-dependent thrust.** In Military Spec and Realistic, engine thrust varies with airspeed and altitude. The F-22 can sustain Mach 1.58 without afterburner, while the F-117 tops out around Mach 0.85 in level flight. **Flight menu → Realism → Airspeed Thrust** switches the engine response back to the original setting. [Flight comparisons](docs/thrust.md)
- **Pause and compose a shot.** Change views, look around and zoom while the action is frozen, without a pause label covering the image. Flight recordings preserve the view and resolution you were playing with.
- **More convenient controls.** Choose a flight stick by name in the flight menu, including on a split HOTAS. Redux remembers your keyboard or joystick preference. Escape opens the flight menu by default, or ejects on a double press if you choose **Esc Key → Eject (2x)**. Once you’ve ejected, Escape skips the descent. Switching to another application lets a long flight continue in the background.
- **Independent CD and synth music.** Keep the CD soundtrack for flight while choosing FM, LAPC-I, SCC-1A or SC-55 for the menus, briefings and cinematics. Switch CD music on or off from the flight menu.
- Adjust sound effects and music independently under **Flight menu → Volume**. Both levels are saved for your next flight.

## Fixes to original-game bugs

- Cutscenes and mission briefings correct spelling mistakes in the original English text.
- The airbrake switch is silent on aircraft without an airbrake.
- The F-22’s canopy frame no longer has a hairline gap when viewed from the side.
- After ejection, the empty aircraft crashes when it hits terrain or splashes down at sea. Ejecting from the F-117’s virtual cockpit shows the aircraft beneath the seat.
- Missiles follow a falling aircraft to the ground. If its pilot ejects and the aircraft disappears in mid-air, incoming missiles fly on and fall.
- External stores on the Eurofighter now produce the drag shown on the arming screen. Dropping the tanks sheds their weight and drag.
- In Realistic mode the F-22 stays on the catapult while the engines spool up. Aircraft lift off when the wings take their weight, so a normal keyboard takeoff keeps the landing gear intact.
- Fast mouse movement at low frame rates no longer causes wildly exaggerated pitch or roll inputs.
- The rudder turns the aircraft in the commanded direction in a crosswind and returns to centre when released.
- Wind stays enabled between sorties. You can finish a mission or rearm once you stop on the runway or carrier deck, even in a crosswind.
- Training Hop 4 accepts either one or both enemy F-16s. Shooting down the second fighter no longer makes you repeat the hop.
- Distant aircraft no longer appear in the wrong position in the missile-nose camera.
- Ground-target crosses stay visible to the same edge of the HUD as their designation boxes.

## Playing

Open the flight menu with **backtick** (or **Escape** by default) to choose your flight controls, adjust the view in **Graphics**, or change the **Realism** settings. **F1** selects the classic 2D cockpit; **F10** selects the virtual cockpit. **F2/F3/F4** look left, right and behind; **F5** gives an external view. Use **1**, **2** and **3** to cycle the cockpit displays, and **P** or **Pause** to pause.

Press **Alt+Enter** to switch between fullscreen and windowed play, or start with `--fullscreen`.

**Alt+V** starts or stops a flight recording. See [recordings](docs/recording.md) for playback options.

The [controls guide](docs/controls.md) covers weapons, autopilot, cameras, joystick setup and graphics options. The original game manual remains the best guide to the missions and flying the aircraft.

## Sound

Choose emulated Sound Blaster FM, Roland LAPC-I, SC-55 or SCC-1A for the synthesised music. Keep the CD soundtrack for flight, or use the synth throughout. Sound Blaster and Gravis effects are supported too, along with restored QSound spatial effects through our [QSound implementation](https://github.com/Lost-Engines/qsound-cpp).

The setup helper supplies the necessary sound files. You can also use your own CD image or local FLAC, Ogg Vorbis, MP3 or WAV soundtrack. See [sound options](docs/controls.md#sound).

## Building from source

Requires CMake 3.30+, a C++26 compiler and standard library, Boost.ProgramOptions 1.85+, and OpenGL development libraries. On Debian/Ubuntu, install `libglfw3-dev`, `libgl1-mesa-dev` and `libboost-program-options-dev`; CMake builds GLFW from upstream `master`. On Linux, `libopenxr-dev` and `libx11-dev` add the experimental [VR mode](docs/vr.md).

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./scripts/fetch-assets.sh
./build/tfx
```

### Nix

`nix build` compiles everything from scratch and runs all tests, so use it for packaging. For development, `nix develop` provides the dependencies and these incremental helpers:

| Command | Action |
|---|---|
| `tfx-build [TARGET...]` | Build the game, or the named CMake targets |
| `tfx-run [ARGS]` | Build, then run the game |
| `tfx-run-gdb [ARGS]` | Build, then run under gdb |
| `tfx-test [CTEST ARGS]` | Build everything, then run the tests |
| `tfx-configure [CMAKE ARGS]` | Configure again from scratch (otherwise automatic) |

They also work directly, e.g. `nix develop -c tfx-run --data-dir /path/to/TFX`. Builds are Debug in `build-nix-debug/`, cached with ccache; set `CMAKE_BUILD_TYPE=Release` for a separate Release tree, or `TFX_BUILD_DIR` for another location.

## Development

Redux builds on the [TFX C++ reconstruction](https://github.com/Lost-Engines/tfx-cpp) of the September 1994 release, version 2.05. For the research and developer tools, see:

- [Verification and tests](docs/verification.md)
- [Builds and releases](docs/build-release.md)
- [Implementation notes](docs/implementation.md)
- [Rendering performance](docs/rendering-performance.md)
- [Portable arithmetic](docs/portable-arithmetic.md)
- [TFX Traced](https://lost-engines.github.io/tfx-traced/)

[Attribution](NOTICE.md).
