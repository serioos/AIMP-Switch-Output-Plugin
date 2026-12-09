# Patch notes — 1.5.0 Safe

## Root-cause candidate in 1.4.0

The original source implemented `VolumeBefore()` / `VolumeAfter()` around output switching. In the AIMP-output path, `ResolveAimpOutputToEndpoint()` returned an empty device ID when the AIMP output name could not be matched. An empty ID was interpreted by `OpenEndpointVolume()` as the current Windows default playback endpoint. A configured lower `System vol. %` value was then applied before `SetOutput()` had been verified. If switching failed, there was no rollback. A configured value of 0 therefore could leave the current Windows default endpoint at 0% even though the output switch failed.

The Windows-default-output path also applied the target endpoint's configured master volume before the default-device switch completed. A failed switch could leave that endpoint at the configured level.

## Change in 1.5.0 Safe

- Removed Windows endpoint-volume mutation.
- Removed AIMP per-app Windows mixer-session volume mutation and its background watcher.
- Removed volume fields from the settings UI.
- Retained device selection settings and hotkey actions.
- Renamed selector labels to distinguish AIMP output devices from Windows default output devices.
- Corrected the build script so it compiles the `switchoutput.cpp` file beside the script rather than referencing a non-existent `src/` subfolder.

## Limitations

This is a source-only patch. The archive intentionally contains no compiled DLL. The AIMP SDK and MinGW-w64 x64 compiler were not available in the build environment, so the DLL could not be compiled or tested here. Do not replace the installed DLL with this source until it is built successfully.
