#pragma once

#include <string>
#include <windows.h>
#include <commctrl.h>
#include "apiCore.h"

// Extra modifier flag bit stored in HIBYTE of hotkey WORD alongside HOTKEYF_* (bits 0..3)
constexpr BYTE kHotkeyModWin = 0x10;
constexpr BYTE kHotkeyModifierMask = HOTKEYF_SHIFT | HOTKEYF_CONTROL | HOTKEYF_ALT | kHotkeyModWin;

enum class HotkeyRegStatus {
    Unassigned,
    Ok,
    Duplicate,
    InUseByOtherApp,
    SystemError
};

inline bool HotkeysEquivalent(WORD a, WORD b) {
    const BYTE vkA = LOBYTE(a);
    const BYTE vkB = LOBYTE(b);
    if (vkA == 0 || vkB == 0) return false;

    const BYTE modsA = HIBYTE(a) & kHotkeyModifierMask;
    const BYTE modsB = HIBYTE(b) & kHotkeyModifierMask;
    if (modsA != modsB) return false;
    if (vkA == vkB) return true;

    if ((modsA & HOTKEYF_CONTROL) != 0 &&
        (vkA == VK_CANCEL || vkA == VK_PAUSE) &&
        (vkB == VK_CANCEL || vkB == VK_PAUSE)) {
        return true;
    }
    return false;
}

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
