# SwitchOutput 1.5.0 Safe — source package

This is a safety-focused source revision of the supplied AIMP SwitchOutput plugin.

## What it does

It registers two separate AIMP hotkey actions:

1. **Toggle AIMP output device** — switches AIMP between the two configured AIMP outputs.
2. **Toggle Windows default output device** — switches the Windows default playback endpoint between the two configured Windows devices.

The settings window has four device selectors and an optional notification checkbox.

## Safety change

This revision removes automatic volume manipulation. It does not call the Windows endpoint-volume API and does not set AIMP's per-app Windows mixer volume. Old saved volume percentages from earlier plugin versions are ignored. This prevents switching from changing either the device master volume or AIMP's mixer-session volume.

The existing device configuration keys are retained, so selected AIMP and Windows devices should carry over from the previous version.

## Build with GitHub Actions (recommended)

The repository includes `.github/workflows/build.yml`. The workflow calls the build script through `bash`, so it does not depend on the executable permission bit being preserved when the repository is uploaded from Windows or extracted from a ZIP. After pushing this folder to a GitHub repository:

1. Open the repository's **Actions** tab.
2. Select **Build SwitchOutput (Windows x64)**.
3. Select **Run workflow**, or push a commit / open a pull request to trigger it automatically.
4. Open the successful run and download the **SwitchOutput-windows-x64** artifact.

The workflow uses Node.js 24-compatible `actions/checkout@v7` and `actions/upload-artifact@v7`, and downloads AIMP SDK v5.40 from AIMP's official download center and verifies its SHA-256 before compiling. The SDK headers are used only in the build runner and are not included in the resulting artifact. The exact checksum is pinned in the workflow; update it deliberately if AIMP publishes a newer SDK archive.

The artifact contains:

```text
aimp_switchOutput/
  aimp_switchOutput.dll
  Langs/
  README.md
  PATCH_NOTES.md
```

Extract the ZIP and copy the `aimp_switchOutput` folder into AIMP's plugin directory. Back up the old plugin folder first, then restart AIMP. The source has not been runtime-tested inside AIMP, so keep the previous DLL available for rollback.

## Build locally

Requirements:

- AIMP SDK C++ headers, v5.40 (`Sources/Cpp`)
- MinGW-w64 x86-64 C++ compiler (`x86_64-w64-mingw32-g++`)

From the repository root:

```bash
bash source/build.sh /absolute/path/to/AIMP-SDK/Sources/Cpp [output.dll]
```

If the output path is omitted, the DLL is written to the plugin folder as `aimp_switchOutput.dll`.

## Compatibility note

Changing the Windows default playback endpoint still uses the undocumented `IPolicyConfig` interface because Windows does not expose a supported public API for that operation. If a future Windows update changes that interface, the Windows-default-switch action may fail. The separate-process helper and post-switch verification remain in place; this revision does not change volume as part of that operation.

## Important build note

The GitHub Actions workflow creates a Windows x64 DLL. This matches 64-bit AIMP; it is not a 32-bit build. The DLL should still be tested in the target AIMP version before replacing a working plugin installation.
