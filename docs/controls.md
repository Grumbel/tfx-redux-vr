# Controls and configuration

These follow the original September 1994 TFX 2.05 controls. Start the game with `--data-dir /path/to/TFX`; use `--help` for command-line options.

Press **Alt+Enter** to toggle fullscreen, or launch with `--fullscreen`. Returning to windowed play restores the previous window size and position. The shortcut also works in menus and while paused; it does not activate the selected menu item or resume flight.

Use the nose of the rotating aircraft cursor to click arming controls. Click the aircraft preview to rotate it with the mouse. Rotation captures the mouse until you click again, right-click or switch windows. Select a store and aim the cross at an available pylon. The cross turns white when a click will fit the store. You can click **OK** with a store still selected. Right-click or Escape ends placement. From idle preflight arming, Escape goes back to the previous screen. During in-flight rearming it asks before returning without applying changes.

Press **backtick** (the key to the left of **1**) to open the flight menu. With the default controls, **Escape** also opens it while you’re aboard. In **Simple**, **Realistic** or **Military-spec**, choose **Keyboard** or **Joystick**. **Arcade** uses the mouse and restores your preferred controller when you leave Arcade. The arrow keys steer and Alt+left/right operates the rudder.

With **Joystick** selected, **Automatic** prefers a flight stick or yoke, then an ordinary controller. To pick the stick on a split HOTAS such as the X56, open **Device…** and select it by name. Redux remembers the device when USB slots change and uses keyboard steering while it’s unplugged. The stick supplies pitch, roll and the first four buttons. Use the keyboard for throttle and rudder.

Controllers with a standard gamepad layout use these controls when **Joystick** is selected. `--list-joysticks` marks them `[gamepad]`. Flight sticks keep the original button mapping. Menus still need the mouse or keyboard.

| Gamepad | Action |
|---|---|
| Left stick | Pitch and roll |
| Right stick up / down | Increase / decrease thrust. At full thrust, let go and push again for each afterburner stage; each pull steps one stage down |
| Right stick left / right, or left / right trigger | Rudder |
| Right bumper + right stick | Look around, orbit external views or aim the designator |
| Right stick press | Centre the view |
| Start / Back | Pause / flight menu |

Hold a bumper to give the other buttons a second function:

| Button | Alone | Left bumper: systems | Right bumper: views |
|---|---|---|---|
| D-pad down | Landing gear | Arrestor hook | Chase view |
| D-pad up | Airbrake | Wheel brakes, on the ground | Virtual cockpit |
| D-pad left | ECM | Autopilot | Look left |
| D-pad right | Chaff and flares | Instrument landing system | Look right |
| A | Fire | Laser designator | Tactical view |
| B | Air-to-ground weapons | Clear the target | Look behind |
| X | Air-to-air weapons | Next left display page | Fired store view |
| Y | Cycle targets | Radar range | Target view |
| Left stick press | Cannon / navigation | Accelerated time | — |

A held button keeps its function if you release the bumper first. After looking around, the right stick returns to thrust and rudder once you let it centre.

Military-spec and Realistic accept manual rudder input below 205 m/s (about 398 knots true airspeed). At higher speeds the rudder returns to centre. Bank to turn at those speeds.

**Ctrl+F1 is DOSBox's key mapper**, not a TFX menu. Its separate screen and key assignments belong to the emulator; see the [DOSBox manual](https://www.dosbox.com/DOSBoxManual.html). The native ports do not include that emulator screen.

The saved `LANG` values are 1 English, 2 French, 3 German, 4 Italian and 5 Spanish. `--language=NAME` overrides the saved choice for this run.

Fresh installations start with **Military-spec flight and keyboard steering**. Redux reads the flight model from `TFX.CFG`. It also uses that file’s controller setting until you make a choice in the flight menu, which is saved in `REDUX.CFG`. For one launch, `--flight-model` selects `arcade`, `simple`, `realistic` or `military-spec`, and `--control` selects `keyboard`, `mouse` or `joystick` where the model supports it. `--list-joysticks` prints controller names and slot numbers. `--joystick=N` selects a slot (0–15) for that launch. A DOS configuration without `MODEL` starts in Arcade.

Buttons on flight sticks and other controllers without a gamepad layout follow the original mapping: fire, select ground weapons, select air weapons and cycle targets on buttons 1–4. Stick sensitivity uses the original `JOYSCALE` setting.

Joystick sensitivity, world detail, recovery and realism settings are saved in the installation’s `TFX.CFG`. The dialogs include flight model, controls, joystick sensitivity, world detail, recovery and realism settings. The sound switch controls the original sampled effects and speech. The **Graphics** button opens Redux’s display options: automatic or fixed render resolution, window scale, horizontal FOV, draw distance and LOD scale. Click a value to type; the arrow buttons step through values and resolution presets. Tab selects the next field and keyboard arrows adjust it. Enter finishes an edit; Apply saves and returns to flight. Cancel discards changes, while Defaults restores the graphics defaults for the next Apply. A paused flight stays paused. Choices are saved in `REDUX.CFG` in the selected installation; command-line options override individual saved choices at startup.

New Redux configurations enable **Realistic G effects** and **wind**. The selected wind setting persists through mission starts and rearming. **G effects** are separate from the flight-model selection: choose **None**, **Reduced** or **Realistic** in the Realism page. Realistic effects accumulate strain above +9 G or below −4 G; Reduced uses +10/−5 G. Positive strain darkens the view, negative strain reddens it, and easing the load lets vision recover. The three original breathing samples follow the strain level when sound effects are enabled. Pausing stops strain changes and new breathing requests; a breath already playing can finish. The first value in `TFX.CFG`’s `REALISM` list stores this choice (0/1/2); loading an existing configuration preserves it.

`A` toggles autopilot. `7` selects waypoint following, `8` heading/altitude hold, `9` aircraft tracking and `0` speed hold. **Ctrl+N** selects the next waypoint and **Ctrl+Shift+N** the previous one. You can preselect a waypoint before engaging autopilot. Manual selection stops at each end of the route. As in DOS, stepping forward also cycles the ground-target preview and stepping backward toggles night vision. Arrow keys adjust applicable autopilot targets; `=`/`-` adjust target speed. `6` restores cruise speed, `5` toggles automatic stick pressure and Tab requests recovery. Alt+L requests automatic landing at the selected runway or carrier. Cockpit control displays show the live autopilot, flaps and F-22 thrust-vectoring state.

Press `B` to toggle the airbrake on the Eurofighter or the carrier version of the F-22. `AIRBRAKE` stays on the HUD while the brake is extended. The F-117 and land-based F-22 have no airbrake, so `B` is silent. On the Eurofighter and F-117, `Alt+B` deploys the brake chute and `Shift+B` cuts it away.

Hold `=` to increase thrust or `-` to decrease it. In Arcade and Simple, holding the left mouse button also increases thrust and holding the right decreases it, except during cockpit mouselook or laser designation. At full throttle, another click steps the afterburner up or down. `[` and `]` toggle the engines, `G` operates the gear within its original speed and flight-state limits, `H` toggles the arrestor hook and `W` toggles wheel brakes. Keypad `*` increases afterburner; Alt+keypad `*` or keypad `-` decreases it. Enter selects air-to-air weapons, Backspace/O selects air-to-ground weapons, and F/Ctrl selects the cannon/navigation mode. C cycles radar contacts or anti-radiation targets; Space fires the selected weapon. Alt+J jettisons air-to-ground stores and external fuel tanks. Insert releases chaff and Delete releases flares. On the Eurofighter and F-22, E toggles ECM and S toggles stealth; enabling one turns the other off. The F-117 retains stealth and ignores those two mode keys.

With the AGM-65D Maverick selected, aim the HUD cross at a spot on the ground and press Space or the joystick trigger once. A square marks a fixed spot on the game’s ground plane, as in early TFX. Press fire again to launch, or X to clear the mark.

Apostrophe toggles aerial refuelling: the nearest allied tanker supplies the original contact cues, connection behaviour and fuel transfer. I/backslash toggles the original instrument landing system, with approach-beacon and runway/glide-slope guidance. Z opens the laser designator. Moving the mouse aims it and the wheel zooms; arrows and comma/period retain their original aiming and zoom controls. Press Z again to mark the target, then fire once to launch. With the Maverick, the designator can also track vehicles in TFX’s battlefield scenes. Mouse aiming and wheel zoom also work while paused. Mouse movement and buttons cannot steer or throttle the aircraft in this view; joystick flight controls remain available. The original T/L indicators show search and designation status. X unlocks and F1 returns to the flight view. Direct `--mission` launches use the mission's default stores; normal campaign launches use your chosen loadout. Weapons retain the original pylon order, with a moving lock-on reticle for guided air-to-air missiles. The original forward HUD shows flight readings, heading/pitch scales, NAV/AA/AG weapon sights, cannon trajectory and bomb-impact prediction, plus angle of attack and climb rate in the advanced flight models. Selected aircraft show their original telemetry and acquisition/lock cues; designated ground targets use the original outline, and mission ground targets show their projected cross and direction cue. `Page Up`/`Page Down` raise and lower the original cockpit. `1`/`2`/`3` cycle the original MFDs, `R` changes radar range, and `N` selects the ground-target preview. The displays show live stores, fuel/range, systems, moving maps and radar contacts; FLIR/DLIR and ground-target previews use the current software scene renderer. Radio calls scroll through their original cockpit display; `L` replays the last message. `T` toggles the original fivefold accelerated time; steering temporarily suspends it. Airspace warnings and penalties apply near the map boundary. `P` or `Pause` toggles pause. While paused, the mouse remains captured for virtual-cockpit head movement, external camera orbit and designator aiming; mouse-flight steering is inactive.

The flight menu’s **Esc Key** setting defaults to **Menu**. In this layout, press **Ctrl+Escape** twice to eject. Choose **Eject (2x)** to eject with two presses of **Escape**, as in DOS TFX. **Backtick** opens the menu in either layout, and you can also eject using its **Eject** button. Redux saves this choice as `ESCAPE_KEY=MENU` or `ESCAPE_KEY=EJECT` in `REDUX.CFG`.

Once clear of the aircraft, press **Escape** once in either layout to finish the mission and record the pilot’s result. You can also watch the descent until the mission ends after touchdown. **Shift+Q** opens the original quit/enrol confirmation.

`F1` restores the cockpit; Shift+F1 gives a full forward view. `F2`/`F3` turn your head, `F4` looks behind, `F5` follows the aircraft, `F6` places a fly-past camera, `F7` selects tactical view, `F8` follows the latest fired store (press twice for its nose view), `F9` observes a target and `F10` enters the virtual cockpit/target-tracking view.

With keyboard or joystick flight controls, move the mouse to look around in `F10` or the `F2`/`F3`/`F4` head views. Click either mouse button to look straight ahead, even from the rear view or while tracking a target. You can do this while paused.

In external views, move the mouse to orbit the aircraft, fired store or target. Scroll up to move closer or down to pull back, with the same field of view. Fractional trackpad scrolling works too. Click either mouse button to restore the camera angle and zoom in Military Spec or Realistic. While paused, you can orbit, zoom and reset the view in every flight model. During live Arcade and Simple flight the buttons control thrust, and you can reset the camera by selecting its view again. Opening a menu or switching away from the game releases the mouse.

Right Shift+arrows turns the view; Home/End changes distance and Page Up/Down rolls supported views while right Shift is held. Ctrl+arrows and Ctrl+Page Up/Page Down move the F5 chase camera. Selecting another view or pressing F5 again clears that displacement. Keypad navigation keys also work. Flights start in F10. The virtual cockpit uses the original canopy with the complete live F1 instruments, radio ticker and warning/readout panels, plus a vector HUD sized to fill its glass; F1 restores the flat panel. External views show the original altitude, speed and heading strip; D toggles it. Shift+D restores the mission’s default stores and countermeasures. Aircraft also show their carried weapons from the current loadout. Alt+F toggles the FLIR HUD in the fixed and virtual cockpits. In F10 and the F2/F3/F4 head views the tint follows the glass as you look around. It starts off each flight and also works in daylight or while paused. Shift+N toggles the original full-scene infrared night vision in night-enabled environments; the laser designator and fired-store nose view also select their original infrared palette. Altitude-based colours follow the original environment palettes; startup uses the saved `HUDCOL` intensity and Y/U adjust it.

`M` opens the original tactical map, pausing flight and showing the route, targets, aircraft and surface contacts. Press any key to return. Shift+M replays the mission’s completion message. The map and cockpit moving maps show the selected landing runway while ILS is enabled.

`4` saves a numbered `GRAB_00.LBM` screenshot in the game directory, preserving the active palette. Existing captures are kept. Slash switches afterburner off; keypad plus/minus also changes thrust, and keypad 9/3 raises/lowers the cockpit.

The original cheat is available: hold **right Shift** and type **PLOP** to toggle it. Its original damage protection and collision behaviour are retained. With the cheat enabled, Ctrl+D opens in-flight arming; missions that require default stores refit those immediately.

The 3D render size follows the window by default; `--resolution=WIDTHxHEIGHT` fixes it explicitly. Set the main camera’s horizontal field of view with `--fov=DEGREES`, and visibility with `--draw-distance=CELLS` (`0` or `infinite` for the whole map). Cockpit artwork and text use nearest-neighbour scaling with square pixels; MFD scenes render at their displayed pixel size. The floating window fits the available desktop; `--scale=2` starts a 640×400 window, or doubles an explicit render size. Mouse, keyboard and joystick input are released on focus loss, while simulation and playback continue. Press P or Pause, or open the menu to pause.

Alt+V starts or stops a lossless video recording of the displayed view, without changing those rendering settings. `--replay FILE` opens a saved recording directly; add `--skip-intro` to omit its WNN prelude. See [recording details](recording.md).


While paused, Enter, Space, letters and arrows resume flight. F1–F10 still select cameras without resuming, including their Shift variants. The pause label is hidden so screenshots remain clear. Virtual-cockpit mouse look, external mouse orbit and wheel zoom, and designator mouse aiming/wheel zoom remain active while paused, with mouse capture and no flight control input. The resume key is consumed until release, so Space does not also fire. Modifier keys, Escape, backtick, M (map), the screenshot key and Shift+Q retain their existing behaviour.

Military-spec and Realistic mouse steering uses a bounded virtual stick. Large movements and slow frames cannot push it beyond the normal range; movement back from a stop takes effect immediately. Arcade keeps its relative-motion controls.

## Graphics settings

By default, 3D rendering uses the **window’s actual pixel dimensions**, including after resizing. The other defaults are the original **64.01° horizontal FOV**, a **16-cell draw radius** and **LOD scale 0.1**. For example:

```sh
./tfx --resolution=1920x1080 --fov=90 --draw-distance=64
./tfx --resolution=1280x800 --draw-distance=infinite
```

- `--fullscreen` starts on the monitor at its current desktop resolution. Alt+Enter switches back to the previous window. Automatic rendering follows the fullscreen framebuffer; `--resolution` keeps a fixed render size.
- The finished image is displayed through OpenGL 3.3, or OpenGL ES 3.0 where that is unavailable. `--opengl-es` selects ES directly. Both show the same pixels; the 3D scene is still drawn by the CPU.
- `--resolution WIDTHxHEIGHT` fixes the 3D render resolution, including aircraft and weapons in the arming screen. Without it, both follow the window’s framebuffer size. Widescreen and other aspect ratios use square pixels.
- `--fov DEGREES` sets the horizontal field of view, from 10° to 170°. The main camera uses this angle. The missile-nose camera retains its wider view; the HUD pitch ladder and target markers follow the selected projection.
- `--draw-distance CELLS` controls the terrain radius; `0` or `infinite` removes the far plane and includes the whole finite map. The original radius is 8 cells. Whole-map rendering can be expensive in the software renderer.
- `--lod-scale FACTOR` controls visual detail cutoffs. The default, `0.1`, postpones detail reductions to ten times their original distance. `0` keeps the most detailed models and disables drawing-distance tests in scenery scripts; `1` restores the original thresholds. Missile smoke retains its authored distance-dependent particle sizes at every setting. Gameplay and collision ranges are unaffected.
- **Waypoint chevron** marks the active waypoint beneath the HUD compass. Turn towards the chevron to bring it to the centre. If the bearing is off the ribbon, the chevron points towards it from the left or right edge. Click the setting in **Graphics** to switch it on or off, then choose **Apply**. It defaults to on. Use `--waypoint-chevron=on` or `--waypoint-chevron=off` at launch.
- `--max-aircraft-dot-size PIXELS` sets the maximum diameter of distant aircraft dots and their ground shadows. The default is 5 render pixels. Use a positive whole number such as 3 for smaller dots. A smaller cap also keeps the aircraft silhouette visible farther away.

Open **Flight menu → Graphics** during flight to change render resolution, window scale, FOV, draw distance, LOD scale, **Max aircraft dot** and **Waypoint chevron**. Click a value to type it, or use the arrows for adjustments and common sizes. `AUTO` renders at the window’s actual pixel size; `INFINITE` (or `0`) selects the whole map. **Apply** saves the choices and returns to flight immediately, keeping the game paused if it was already paused. **Cancel** discards the edits; **Defaults**, then **Apply**, restores the graphics defaults.

Graphics choices are saved separately in `REDUX.CFG` beside the selected installation’s `TFX.CFG`. They carry over to later missions and launches. Command-line graphics options override the corresponding saved choices at startup. Removing or renaming `REDUX.CFG` also resets graphics defaults. Changing render resolution leaves the window size alone; changing **Window scale** resizes it in windowed mode (`FIT` fits the desktop). Fullscreen keeps the monitor’s current desktop resolution.

## Sound

Open **Volume** in the flight menu to balance effects and speech against the music. Drag either slider, or use Up and Down to select a slider and Left and Right to adjust it. Zero silences that channel while playback continues. The music level also controls CD tracks.

`--music` chooses the synthesiser for the opening, menus, briefings, news reports and endings. Choose `soundblaster-fm`, `roland-lapc`, `roland-scc1a` or `roland-sc55`. Roland ROMs are found automatically beside the game files or in the default installation directory; `--rom-dir` overrides that lookup. SCC-1A and SC-55 are compatible alternatives to the original SCC-1, whose exact ROM set is unavailable.

CD flight music is independent. Use `--cd-music` to enable it or `--no-cd-music` to hear the selected synth during flight too. For example:

```sh
./build/tfx --music roland-scc1a --cd-music
```

The **CD MUSIC** switch in the flight menu changes the same preference. Turning CD music off restores the mission's synth theme; turning it on starts the appropriate CD track. The main Music switch still mutes both. The synth and CD choices are stored in `REDUX.CFG` as `MUSIC_ENGINE` and `CD_MUSIC`, alongside graphics preferences. The Graphics menu's Defaults button leaves audio choices alone.

Existing installations inherit their original `TFX.CFG` selection until overridden. The fetch helper's standard setup uses FM for presentations and CD for flight. `--music soundblaster-cd` (alias `cd`) remains a shortcut for that combination. `--music none` disables the synth; add `--no-cd-music` to silence both music sources. Sound effects remain separate.

For Gravis sampled effects and speech, set `SOUNDFX=4` in the installation's `TFX.CFG` and retain its original `GUS.COM`. This emulates a one-MiB card, with the complete sound bank resident. Music selection remains separate.

For the original LAPC-I effects arrangement, set `SOUNDFX=2` and `MUSIC=2`, with the Roland ROMs in either of those automatic locations. It uses the original synthesised effects bank during flight, replacing the usual flight music and recorded speech. Leave `SOUNDFX=1` for Sound Blaster effects and speech alongside Roland music.

### QSound spatial effects

For Sound Blaster effects (`SOUNDFX=1` or `3`), `--qsound=auto` enables the built-in QSound model; this is the default. `--qsound=off` selects the ordinary dual-mono DAC path. `--qsound=on` explicitly requires a supported Sound Blaster selection.

The recovered numerical coefficients are compiled into the application. QSound needs no firmware download, file lookup or `--rom-dir` setting. The fetch scripts still supply the ROMs needed by the separate Roland synth emulators.

This reconstruction uses the original 8 kHz coefficient bank at each sample's DAC rate, and the recovered timer-driven pan controller. Position 33 and larger position bytes clamp to the rightmost recovered position, 32; the controller retains its unsigned wrapping. Clamping and fixed-point arithmetic are explicit compatibility choices, with [verification limits](verification.md). The effect processes recorded speech and sampled Sound Blaster effects only; Gravis, MIDI synthesis and CD music bypass it. It is intended for stereo speakers and also emits cancellation audio on the opposite channel from a virtual source.

### CD soundtrack sources

The fetch scripts supply `cd/tfx.cue` and its individual BIN tracks in the default
game directory. The game streams their audio directly and prepares the reference
runtime files without an external extractor. Existing configuration and pilots
are retained. CD audio accompanies flight; presentations use the selected synth.

`--cd-cue FILE` selects a different CUE/BIN image. `--cd-audio-dir DIRECTORY`
selects local numbered FLAC, WAV, Ogg Vorbis or MP3 tracks. Either source option
enables CD flight music without changing the synth; `--no-cd-music` overrides that.
Choose one source,
rather than supplying both. Rips retain physical CD numbering: the first audio
track is `track02`, with an appropriate extension. `track-02`, `track_02` and
case variations also work. If several formats exist for a track, FLAC takes
precedence, followed by WAV, Ogg and MP3.

## Starting a mission or cinematic

Fly mission 501 over Somalia at night with the campaign's firing permissions and finite stores.

```sh
./tfx --mission 501 --career-rules --environment somal_n
```

Direct missions are standalone sorties. By default they use Arcade firing permissions and replenish spent weapons. `--career-rules` changes those rules independently of the flight model. `--environment` selects a lighting and weather preset for the theatre. Here, `somal_n` replaces the mission's usual twilight with a clear night.

Play the CD opening on its own with this command.

```sh
./tfx --presentation cdintro
```

You can also play a named entry with `--presentation NAME[:FUNCTION]`. Other sequences include `cdcolint`, `cdsomint`, `cdfwsint`, `cdyugint` and `cdyugmid`. They use the original captions, fades and music. `--language` selects the briefing language. Space finishes a caption or advances a scene, Escape skips the sequence, and Shift+Q exits.

## Developer commands

RelWithDebInfo retains the developer scene inspector and headless captures:

```sh
./build/tfx --data-dir /path/to/TFX --menu mastopts
./build/tfx --data-dir /path/to/TFX --inspect
./build/tfx --data-dir /path/to/TFX --cell=136,114
./build/tfx --data-dir /path/to/TFX --flight-frames=100 --screenshot=/tmp/tfx.ppm
```

In the inspector, WASD moves, R/F rises/descends, arrows or right-drag look around and Shift moves faster. Release builds omit the developer options. No CI or automatic release process is configured.

```sh
ctest --test-dir build --output-on-failure
python3 tools/check_reference.py --build build --research ../tfx-reverse
```

The optional reference check compares every decoded archive entry byte for byte with the independently checked research extractor. Original game data remains external to the repository. The current executable-table reader requires the reference 2.05 `TFX.DAT` as well as `DID.DAT`.

The research tools and captures currently live in the sibling `tfx-reverse` directory. Native comparison commands, verified behaviour and current rendering limitations are in [implementation.md](implementation.md). The [verification matrix](verification.md) summarizes current coverage; the [closeout scope](implementation-plan.md) records intentional omissions and how to investigate future discrepancies.
