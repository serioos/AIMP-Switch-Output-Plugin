# Audio Output Switcher for AIMP (Windows x64)

A small AIMP 5.x plugin with **two separate actions**, each of which can be assigned its own hotkey:

1. **Switch AIMP output (A/B)** — changes only AIMP's output device through AIMP's own player API.
2. **Switch Windows output for all apps (A/B)** — changes the Windows default playback endpoint for the Console, Multimedia, and Communications roles.

The plugin does not change master volume, per-app volume, mute state, AIMP's internal volume, or the Windows volume mixer.

## Install

1. Build the project using GitHub Actions (see below), then download `AudioOutputSwitcher-windows-x64.zip` from the successful workflow run.
2. Extract the `AudioOutputSwitcher` folder.
3. Copy the **entire folder**, keeping `AudioOutputSwitcher.dll` and `OutputSwitcherHelper.exe` side-by-side, into your AIMP `Plugins` folder. You can use the same plugin folder where you installed your previous AIMP plugins.
4. Restart AIMP and enable **Audio Output Switcher** under **Settings → Plugins**.
5. Open the plugin's settings (wrench/gear button).
6. Pick two explicit AIMP outputs and two Windows output devices, then save.
7. Open **Settings → Player → Hotkeys**. Under the **Player** group, find the two actions below and assign separate keys:
   - `Switch AIMP output (A/B)`
   - `Switch Windows output for all apps (A/B)`

Use the **Global 1** or **Global 2** hotkey column if the shortcut should work while AIMP is minimized or another app is in front; use **Local** if it should work only while AIMP has focus.

To make the AIMP-only switch independent from the Windows default, choose explicit AIMP entries such as `WASAPI: Headphones` and `WASAPI: Bluetooth Speaker`. Do **not** choose `WASAPI: Windows Default` for both AIMP choices; that mode intentionally follows the Windows default. The plugin filters out AIMP's `(no sound)` output choice.

## Device setup

- Pair and connect the Bluetooth speaker before opening plugin settings. Windows output choices are enumerated from **active** playback endpoints; the Windows-wide action also rechecks that the next target is still active before changing the default.
- Select the headphone endpoint as A and the Bluetooth speaker endpoint as B in each section.
- The AIMP section and Windows section are independent. You can configure either one without configuring the other.
- If the next target is disconnected later, the plugin refuses to switch to it and reports an error instead of silently choosing another device.

## What each switch actually changes

### AIMP-only action

Uses `AIMP_PLAYER_PROPID_OUTPUT` to select one of the output names AIMP itself reports. It validates that the requested name is still in AIMP's current output list and reads the property back after setting it. It never calls the Windows default-device setter.

### Windows-wide action

Sets the Windows default render endpoint for all three Windows roles: Console, Multimedia, and Communications. This is the closest available switch for system-wide output routing.

**Important Windows limitations:** Windows does not expose a documented public API for applications to set the default playback endpoint. The helper uses the long-standing but undocumented `IPolicyConfig::SetDefaultEndpoint` COM interface. The helper runs in a separate process so an interface failure cannot crash AIMP. It tries the Windows 7+ PolicyConfig interface first, then two older/alternate interface registrations, and rolls back roles it already changed if a later step fails. Microsoft documents that Windows can maintain per-application device preferences; those overrides may take precedence over the system default. Applications that opened a specific device directly may also need to be restarted or told to reconnect their audio stream. Therefore this action changes the system defaults but cannot forcibly reroute every possible already-open or app-pinned audio stream.

## Build with GitHub Actions

1. Create a GitHub repository and upload the contents of this folder (including `.github/workflows/build.yml`).
2. Push the files to the repository's default branch.
3. Open **Actions → Build Audio Output Switcher (Windows x64)**.
4. Download the artifact named **AudioOutputSwitcher-windows-x64** from a successful run.

The workflow installs MinGW-w64, downloads AIMP SDK v5.40 from AIMP's official download center, verifies the SDK archive using its published SHA-256 checksum, builds the DLL and helper EXE, and packages both files together.

A local build on Linux with MinGW-w64 is also possible:

```bash
sudo apt-get install g++-mingw-w64-x86-64-posix binutils-mingw-w64-x86-64 file
bash source/build.sh /path/to/AIMP-SDK/Source/Cpp ./build
```

The script expects the directory that directly contains `apiCore.h`.

The native COM calls in `src/OutputSwitcher.cpp` use typed `T**` out-parameters
for AIMP configuration strings and Windows audio endpoint interfaces. Generic
`void**` output pointers are retained only for APIs whose declarations require
`void**` (for example `CoCreateInstance`, `QueryInterface`, and AIMP object
creation / object retrieval).

## Safety behavior

- No volume or mute APIs are called.
- AIMP output changes are validated against AIMP's active output list and verified after setting.
- Windows output changes require the next target endpoint to be active.
- The Windows helper verifies the new Console default after the switch and attempts to roll back any roles it changed if a later role update fails.
- The helper is isolated from the AIMP process.

## Compatibility and testing status

- Target: AIMP 5.x, Windows x64.
- SDK headers: AIMP SDK v5.40.
- Build: GitHub Actions cross-compilation with MinGW-w64.
- This source package has not yet been compiled or tested on the user's PC. The first successful CI build confirms compilation only; runtime verification must still be done in AIMP on the target machine.

## Project layout

```text
AudioOutputSwitcher/
├── .github/workflows/build.yml
├── source/build.sh
├── src/OutputSwitcher.cpp
├── src/OutputSwitcherHelper.cpp
└── README.md
```
