#pragma once

#include <string>
#include <windows.h>
#include "apiCore.h"

// Extra modifier flag bit stored in HIBYTE of hotkey WORD alongside HOTKEYF_* (bits 0..3)
constexpr BYTE kHotkeyModWin = 0x10;

struct PluginConfig {
    std::wstring headphonesDeviceId;
    std::wstring speakerDeviceId;

    // Windows endpoint master volume (0..100%)
    int headphonesVolume = 25;
    int speakerVolume = 50;

    // AIMP internal player volume (0..100%)
    int aimpHeadphonesVolume = 25;
    int aimpSpeakerVolume = 50;

    bool applyHeadphonesVolume = true;
    bool applySpeakerVolume = true;

    bool applyToWindowsEndpoint = true;
    bool applyToAimpVolume = false;

    // Global hotkeys encoded as HOTKEY_CLASSW WORD: LOBYTE = VK, HIBYTE = HOTKEYF_* | kHotkeyModWin
    WORD aimpGlobalHotkey = 0;
    WORD systemGlobalHotkey = 0;

    void Load(IAIMPCore* core);
    void Save(IAIMPCore* core) const;
};
