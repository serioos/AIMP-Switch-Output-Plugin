#pragma once

#include <string>
#include <vector>
#include <windows.h>

struct AudioDeviceInfo {
    std::wstring id;            // MMDevice endpoint ID: {0.0.0.00000000}.{GUID}
    std::wstring friendlyName;  // e.g. "Headphones (Realtek Audio)"
};

class AudioEngine {
public:
    // Enumerate all currently active playback (render) audio devices on Windows
    static std::vector<AudioDeviceInfo> EnumerateOutputDevices();

    // Check whether a specific playback endpoint is currently active/connected
    static bool IsDeviceActive(const std::wstring& deviceId);

    // Get the true global Windows system default playback endpoint ID
    // (unaffected by any per-app override on the calling process)
    static std::wstring GetSystemDefaultDeviceId();

    // Set the Windows system default playback device (all roles: Console, Multimedia, Communications)
    static bool SetSystemDefaultDevice(const std::wstring& deviceId);

    // Get the current persisted per-app playback endpoint ID for this process (empty if using system default)
    static std::wstring GetProcessOutputDeviceId(DWORD processId);

    // Set the persisted per-app playback endpoint for a specific process (Windows 10 1803+ / Windows 11).
    // Pass an empty string to clear the per-app override and follow Windows Default.
    static bool SetProcessOutputDevice(DWORD processId, const std::wstring& deviceId);

    // Set a specific audio endpoint's Windows master volume (0 to 100 inclusive)
    static bool SetDeviceVolumePercent(const std::wstring& deviceId, int volumePercent);

    // Look up a friendly name for a device ID (returns empty if not found)
    static std::wstring GetDeviceFriendlyName(const std::wstring& deviceId);

    // Case-insensitive helper to check whether a WinRT device-interface path or bare endpoint ID matches targetId
    static bool DeviceIdMatches(const std::wstring& candidate, const std::wstring& targetId);
};
