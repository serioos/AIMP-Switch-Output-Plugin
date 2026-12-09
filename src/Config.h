#pragma once

#include <string>
#include <windows.h>
#include "apiCore.h"

struct PluginConfig {
    std::wstring headphonesDeviceId;
    std::wstring speakerDeviceId;

    int headphonesVolume = 25;         // 0..100%
    int speakerVolume = 50;            // 0..100%

    bool applyHeadphonesVolume = true;
    bool applySpeakerVolume = true;

    bool applyToWindowsEndpoint = true;
    bool applyToAimpVolume = false;

    // Global hotkeys encoded as HOTKEY_CLASSW WORD: LOBYTE = VK, HIBYTE = HOTKEYF_*
    WORD aimpGlobalHotkey = 0;
    WORD systemGlobalHotkey = 0;

    void Load(IAIMPCore* core);
    void Save(IAIMPCore* core) const;
};
