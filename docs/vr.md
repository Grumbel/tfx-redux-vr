# VR

`--vr` shows the game in an OpenXR headset. It is experimental and needs Linux with X11 or XWayland, desktop OpenGL and a running OpenXR runtime such as SteamVR or Monado. Start the runtime and connect the headset first, then:

```bash
tfx --vr
```

Menus, briefings, the tactical map, the laser designator and mission results appear on a flat screen in front of you. In flight you sit in the virtual cockpit in stereo, with head tracking and the vector HUD focused at infinity. The window mirrors the left eye.

- Press **F12** to make your present position and heading the pilot’s. Resetting the seated position in the runtime does the same.
- The game reads the keyboard, mouse, joystick or gamepad only while its window has the focus. Motion controllers are not supported.
- `F1` selects the virtual cockpit, as the flat panel only suits a monitor. The other views work, but moving cameras such as `F5` and `F6` can be uncomfortable.
- Rain, the FLIR tint on the HUD glass, screenshots with `4` and flight recording are not available in stereo.
- A large `--draw-distance` can take longer than a headset frame to prepare.

## SteamVR reports an error although it is running

SteamVR’s runtime (`vrclient.so`) needs `libGL.so.1`, `libEGL.so.1`, `libuuid.so.1` and `libvulkan.so.1` from the system. NixOS has no global copies, so `tfx-run`, `tfx-run-gdb` and the Nix package add them to the library path; a binary started directly from the build directory will not find them. Without the first three, the loader fails with code -51. Without the Vulkan loader, it fails with code -2. Steam’s `logs/xrclient_tfx.txt` has the details.

## How it works

The original simulation draws about 27 frames per second, or 14 with the Realistic model. Each step records the scene once, with some margin around the field of view. Every headset frame draws that recording again from the newest head position, so looking around does not depend on the simulation. The world outside still moves in simulation steps.

One world unit is one metre, which gives the cockpit its real size. The headset renderer uses direct colour with 4× antialiasing. The original stipple patterns are fixed to the screen and would differ between the eyes, so stippled faces are blended instead.

CMake enables VR when it finds the OpenXR loader and X11; `-DTFX_ENABLE_VR=OFF` leaves it out. To try it without a headset, run Monado with `SIMULATED_ENABLE=1`.
