#include "Plugin.h"
#include "AudioEngine.h"
#include "OptionsFrame.h"

#include "apiMessages.h"
#include "apiOptions.h"

#include <commctrl.h>
#include <algorithm>

namespace {

HINSTANCE g_hInstance = nullptr;
AudioSwitcherPlugin* g_pluginInstance = nullptr;
HHOOK g_llKeyboardHook = nullptr;
bool g_llAimpHeld = false;
bool g_llSystemHeld = false;
ULONGLONG g_lastAimpToggleTick = 0;
ULONGLONG g_lastSystemToggleTick = 0;
constexpr ULONGLONG kToggleDebounceMs = 250;

constexpr wchar_t kHotkeyWndClass[] = L"AimpAudioSwitcherGlobalHotkeyWnd";
constexpr int kHotkeyIdAimp = 1;
constexpr int kHotkeyIdSystem = 2;
constexpr BYTE kModifierMask = HOTKEYF_SHIFT | HOTKEYF_CONTROL | HOTKEYF_ALT | kHotkeyModWin;

UINT ConvertHotkeyModifiers(BYTE hotkeyFlags) {
    UINT mods = MOD_NOREPEAT;
    if (hotkeyFlags & HOTKEYF_SHIFT)   mods |= MOD_SHIFT;
    if (hotkeyFlags & HOTKEYF_CONTROL) mods |= MOD_CONTROL;
    if (hotkeyFlags & HOTKEYF_ALT)     mods |= MOD_ALT;
    if (hotkeyFlags & kHotkeyModWin)   mods |= MOD_WIN;
    return mods;
}

bool NeedsLowLevelHook(WORD hotkey) {
    const BYTE vk = LOBYTE(hotkey);
    const BYTE mods = HIBYTE(hotkey);
    if (vk == 0) return false;
    // Windows RegisterHotKey accepts Ctrl+Break (VK_CANCEL) / Ctrl+Pause without error
    // but never delivers WM_HOTKEY when the user presses it. Handle via WH_KEYBOARD_LL.
    if (vk == VK_CANCEL) return true;
    if (vk == VK_PAUSE && (mods & HOTKEYF_CONTROL) != 0) return true;
    return false;
}

bool HotkeysEquivalent(WORD a, WORD b) {
    const BYTE vkA = LOBYTE(a);
    const BYTE vkB = LOBYTE(b);
    if (vkA == 0 || vkB == 0) return false;

    const BYTE modsA = HIBYTE(a) & kModifierMask;
    const BYTE modsB = HIBYTE(b) & kModifierMask;
    if (modsA != modsB) return false;
    if (vkA == vkB) return true;

    if ((modsA & HOTKEYF_CONTROL) != 0 &&
        (vkA == VK_CANCEL || vkA == VK_PAUSE) &&
        (vkB == VK_CANCEL || vkB == VK_PAUSE)) {
        return true;
    }
    return false;
}

BYTE QueryCurrentModifierMask() {
    BYTE mods = 0;
    if ((GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0)   mods |= HOTKEYF_SHIFT;
    if ((GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0) mods |= HOTKEYF_CONTROL;
    if ((GetAsyncKeyState(VK_MENU) & 0x8000) != 0)    mods |= HOTKEYF_ALT;
    if ((GetAsyncKeyState(VK_LWIN) & 0x8000) != 0 ||
        (GetAsyncKeyState(VK_RWIN) & 0x8000) != 0)    mods |= kHotkeyModWin;
    return mods;
}

bool MatchesLowLevelHotkey(WORD hotkey, DWORD vkCode, BYTE curMods) {
    if (!NeedsLowLevelHook(hotkey)) return false;
    const BYTE targetVk = LOBYTE(hotkey);
    const BYTE targetMods = HIBYTE(hotkey) & kModifierMask;
    if (targetMods != curMods) return false;

    if (vkCode == targetVk) return true;
    // Treat VK_CANCEL and VK_PAUSE interchangeably when Ctrl is held
    if ((targetMods & HOTKEYF_CONTROL) != 0 &&
        (targetVk == VK_CANCEL || targetVk == VK_PAUSE) &&
        (vkCode == VK_CANCEL || vkCode == VK_PAUSE)) {
        return true;
    }
    return false;
}

std::wstring FormatVolumeSuffix(bool appliedWin, int winVol, bool appliedAimp, int aimpVol) {
    if (appliedWin && appliedAimp) {
        return L" (Win " + std::to_wstring(winVol) + L"%, AIMP " + std::to_wstring(aimpVol) + L"%)";
    }
    if (appliedWin) {
        return L" (Win " + std::to_wstring(winVol) + L"%)";
    }
    if (appliedAimp) {
        return L" (AIMP " + std::to_wstring(aimpVol) + L"%)";
    }
    return L"";
}

} // namespace

HINSTANCE GetPluginInstance() {
    return g_hInstance;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID /*lpReserved*/) {
    if (ul_reason_for_call == DLL_PROCESS_ATTACH) {
        g_hInstance = hModule;
        DisableThreadLibraryCalls(hModule);
    }
    return TRUE;
}

AudioSwitcherPlugin::AudioSwitcherPlugin() = default;
AudioSwitcherPlugin::~AudioSwitcherPlugin() = default;

PWCHAR WINAPI AudioSwitcherPlugin::InfoGet(int Index) {
    switch (Index) {
        case AIMP_PLUGIN_INFO_NAME:
            return const_cast<PWCHAR>(L"Audio Switcher");
        case AIMP_PLUGIN_INFO_AUTHOR:
            return const_cast<PWCHAR>(L"Custom AIMP Plugin");
        case AIMP_PLUGIN_INFO_SHORT_DESCRIPTION:
            return const_cast<PWCHAR>(L"Toggle AIMP-only or System-wide audio output with per-device safe volume");
        case AIMP_PLUGIN_INFO_FULL_DESCRIPTION:
            return const_cast<PWCHAR>(
                L"Switches AIMP-only or System-wide (excluding AIMP) audio output between Headphones and Bluetooth Speaker "
                L"using global hotkeys that work even when AIMP is unfocused, with automatic Windows and AIMP safe volume.");
        default:
            return nullptr;
    }
}

DWORD WINAPI AudioSwitcherPlugin::InfoGetCategories() {
    return AIMP_PLUGIN_CATEGORY_ADDONS;
}

HRESULT WINAPI AudioSwitcherPlugin::Initialize(IAIMPCore* Core) {
    if (!Core) return E_POINTER;
    core_ = Core;
    core_->AddRef();
    g_pluginInstance = this;

    config_.Load(core_);

    // Create message-only window and register system-wide Win32 global hotkeys
    CreateHotkeyWindow();
    ApplyGlobalHotkeys();

    // Register Settings page under Preferences -> Plugins -> Audio Switcher
    optionsFrame_ = new OptionsFrame(core_, this);
    core_->RegisterExtension(
        IID_IAIMPServiceOptionsDialog,
        static_cast<IAIMPOptionsDialogFrame*>(optionsFrame_));

    return S_OK;
}

HRESULT WINAPI AudioSwitcherPlugin::Finalize() {
    UninstallLowLevelHook();
    DestroyHotkeyWindow();
    if (g_pluginInstance == this) {
        g_pluginInstance = nullptr;
    }

    if (optionsFrame_) {
        if (core_) {
            core_->UnregisterExtension(static_cast<IAIMPOptionsDialogFrame*>(optionsFrame_));
        }
        optionsFrame_->Detach();
        optionsFrame_->DestroyFrame();
        optionsFrame_->Release();
        optionsFrame_ = nullptr;
    }

    OptionsFrame::UnregisterWindowClasses(g_hInstance);
    if (g_hInstance) {
        UnregisterClassW(kHotkeyWndClass, g_hInstance);
    }

    if (core_) {
        core_->Release();
        core_ = nullptr;
    }
    return S_OK;
}

void WINAPI AudioSwitcherPlugin::SystemNotification(int /*NotifyID*/, IUnknown* /*Data*/) {}

void AudioSwitcherPlugin::CreateHotkeyWindow() {
    if (hotkeyHwnd_) return;

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &AudioSwitcherPlugin::HotkeyWndProc;
    wc.hInstance = g_hInstance;
    wc.lpszClassName = kHotkeyWndClass;
    RegisterClassExW(&wc);

    hotkeyHwnd_ = CreateWindowExW(
        0, kHotkeyWndClass, L"", 0,
        0, 0, 0, 0,
        HWND_MESSAGE, nullptr, g_hInstance, this);
}

void AudioSwitcherPlugin::DestroyHotkeyWindow() {
    if (hotkeyHwnd_) {
        UnregisterHotKey(hotkeyHwnd_, kHotkeyIdAimp);
        UnregisterHotKey(hotkeyHwnd_, kHotkeyIdSystem);
        DestroyWindow(hotkeyHwnd_);
        hotkeyHwnd_ = nullptr;
    }
}

void AudioSwitcherPlugin::InstallLowLevelHook() {
    if (g_llKeyboardHook) return;
    g_llAimpHeld = false;
    g_llSystemHeld = false;
    g_llKeyboardHook = SetWindowsHookExW(
        WH_KEYBOARD_LL,
        &AudioSwitcherPlugin::LowLevelKeyboardProc,
        g_hInstance,
        0);
}

void AudioSwitcherPlugin::UninstallLowLevelHook() {
    if (g_llKeyboardHook) {
        UnhookWindowsHookEx(g_llKeyboardHook);
        g_llKeyboardHook = nullptr;
    }
    g_llAimpHeld = false;
    g_llSystemHeld = false;
}

LRESULT CALLBACK AudioSwitcherPlugin::LowLevelKeyboardProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HC_ACTION && g_pluginInstance && !g_pluginInstance->hotkeysSuspended_ && g_pluginInstance->hotkeyHwnd_) {
        const auto* kb = reinterpret_cast<const KBDLLHOOKSTRUCT*>(lParam);
        const bool isDown = (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN);
        const bool isUp = (wParam == WM_KEYUP || wParam == WM_SYSKEYUP);

        if (isUp) {
            if (kb->vkCode == VK_CANCEL || kb->vkCode == VK_PAUSE) {
                g_llAimpHeld = false;
                g_llSystemHeld = false;
            }
        } else if (isDown) {
            const BYTE curMods = QueryCurrentModifierMask();
            const PluginConfig& cfg = g_pluginInstance->config_;

            if (MatchesLowLevelHotkey(cfg.aimpGlobalHotkey, kb->vkCode, curMods)) {
                if (!g_llAimpHeld) {
                    g_llAimpHeld = true;
                    PostMessageW(g_pluginInstance->hotkeyHwnd_, WM_HOTKEY, kHotkeyIdAimp, 0);
                }
                return 1;
            }
            if (MatchesLowLevelHotkey(cfg.systemGlobalHotkey, kb->vkCode, curMods)) {
                if (!g_llSystemHeld) {
                    g_llSystemHeld = true;
                    PostMessageW(g_pluginInstance->hotkeyHwnd_, WM_HOTKEY, kHotkeyIdSystem, 0);
                }
                return 1;
            }
        }
    }
    return CallNextHookEx(g_llKeyboardHook, nCode, wParam, lParam);
}

LRESULT CALLBACK AudioSwitcherPlugin::HotkeyWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    AudioSwitcherPlugin* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = static_cast<AudioSwitcherPlugin*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<AudioSwitcherPlugin*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }

    if (msg == WM_HOTKEY && self) {
        if (self->hotkeysSuspended_) {
            return 0;
        }
        if (wParam == kHotkeyIdAimp) {
            self->ToggleAimpOutput();
            return 0;
        }
        if (wParam == kHotkeyIdSystem) {
            self->ToggleSystemOutput();
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void AudioSwitcherPlugin::SetGlobalHotkeysSuspended(bool suspended) {
    if (hotkeysSuspended_ == suspended) return;
    hotkeysSuspended_ = suspended;

    if (suspended) {
        UninstallLowLevelHook();
        if (hotkeyHwnd_) {
            UnregisterHotKey(hotkeyHwnd_, kHotkeyIdAimp);
            UnregisterHotKey(hotkeyHwnd_, kHotkeyIdSystem);
        }
    } else {
        ApplyGlobalHotkeys();
    }
}

void AudioSwitcherPlugin::ApplyGlobalHotkeys(bool* outAimpOk, bool* outSystemOk) {
    bool aimpOk = true;
    bool systemOk = true;

    hotkeysSuspended_ = false;
    UninstallLowLevelHook();

    if (!hotkeyHwnd_) {
        CreateHotkeyWindow();
    }

    const BYTE aimpVk = LOBYTE(config_.aimpGlobalHotkey);
    const BYTE sysVk = LOBYTE(config_.systemGlobalHotkey);

    if (!hotkeyHwnd_) {
        if (aimpVk != 0) aimpOk = false;
        if (sysVk != 0) systemOk = false;
    } else {
        UnregisterHotKey(hotkeyHwnd_, kHotkeyIdAimp);
        UnregisterHotKey(hotkeyHwnd_, kHotkeyIdSystem);

        bool needLlHook = false;

        if (aimpVk != 0) {
            if (NeedsLowLevelHook(config_.aimpGlobalHotkey)) {
                needLlHook = true;
            } else {
                UINT mods = ConvertHotkeyModifiers(HIBYTE(config_.aimpGlobalHotkey));
                aimpOk = (RegisterHotKey(hotkeyHwnd_, kHotkeyIdAimp, mods, aimpVk) != FALSE);
            }
        }

        if (sysVk != 0) {
            if (HotkeysEquivalent(config_.systemGlobalHotkey, config_.aimpGlobalHotkey)) {
                systemOk = false;
            } else if (NeedsLowLevelHook(config_.systemGlobalHotkey)) {
                needLlHook = true;
            } else {
                UINT mods = ConvertHotkeyModifiers(HIBYTE(config_.systemGlobalHotkey));
                systemOk = (RegisterHotKey(hotkeyHwnd_, kHotkeyIdSystem, mods, sysVk) != FALSE);
            }
        }

        if (needLlHook) {
            InstallLowLevelHook();
            if (!g_llKeyboardHook) {
                if (NeedsLowLevelHook(config_.aimpGlobalHotkey)) aimpOk = false;
                if (NeedsLowLevelHook(config_.systemGlobalHotkey)) systemOk = false;
            }
        }
    }

    lastAimpHotkeyOk_ = aimpOk;
    lastSystemHotkeyOk_ = systemOk;

    if (outAimpOk) *outAimpOk = aimpOk;
    if (outSystemOk) *outSystemOk = systemOk;
}

void AudioSwitcherPlugin::ApplySafeVolume(
    const std::wstring& targetDeviceId,
    bool isHeadphones,
    bool includeAimpVolume,
    bool* outAppliedWin,
    int* outWinVol,
    bool* outAppliedAimp,
    int* outAimpVol) {
    bool appliedWin = false;
    int winVol = 0;
    bool appliedAimp = false;
    int aimpVol = 0;

    // 1. Set Windows device endpoint master volume BEFORE switching output
    const bool winDeviceEnabled = isHeadphones ? config_.applyHeadphonesVolume : config_.applySpeakerVolume;
    if (config_.applyToWindowsEndpoint && winDeviceEnabled) {
        winVol = std::clamp(
            isHeadphones ? config_.headphonesVolume : config_.speakerVolume, 0, 100);
        if (AudioEngine::SetDeviceVolumePercent(targetDeviceId, winVol)) {
            appliedWin = true;
        }
    }

    // 2. Set AIMP internal player volume (0.0f .. 1.0f) using AIMP's dedicated per-device sliders
    if (includeAimpVolume && config_.applyToAimpVolume && core_) {
        aimpVol = std::clamp(
            isHeadphones ? config_.aimpHeadphonesVolume : config_.aimpSpeakerVolume, 0, 100);
        ComPtr<IAIMPServiceMessageDispatcher> dispatcher;
        if (SUCCEEDED(core_->QueryInterface(IID_IAIMPServiceMessageDispatcher, dispatcher.PutVoid())) && dispatcher) {
            float volFloat = static_cast<float>(aimpVol) / 100.0f;
            if (SUCCEEDED(dispatcher->Send(AIMP_MSG_PROPERTY_VOLUME, AIMP_MSG_PROPVALUE_SET, &volFloat))) {
                appliedAimp = true;
            }
        }
    }

    if (outAppliedWin) *outAppliedWin = appliedWin;
    if (outWinVol) *outWinVol = winVol;
    if (outAppliedAimp) *outAppliedAimp = appliedAimp;
    if (outAimpVol) *outAimpVol = aimpVol;
}

void AudioSwitcherPlugin::ToggleAimpOutput() {
    const ULONGLONG now = GetTickCount64();
    if (g_lastAimpToggleTick != 0 && (now - g_lastAimpToggleTick) < kToggleDebounceMs) {
        return;
    }
    g_lastAimpToggleTick = now;

    if (config_.headphonesDeviceId.empty() || config_.speakerDeviceId.empty()) {
        ShowNotification(L"Audio Switcher: Configure both devices in Preferences -> Plugins -> Audio Switcher.");
        return;
    }
    if (AudioEngine::DeviceIdMatches(config_.headphonesDeviceId, config_.speakerDeviceId)) {
        ShowNotification(L"Audio Switcher: Select two different devices in Preferences -> Plugins -> Audio Switcher.");
        return;
    }

    const DWORD pid = GetCurrentProcessId();
    std::wstring current = AudioEngine::GetProcessOutputDeviceId(pid);
    if (current.empty()) {
        current = AudioEngine::GetSystemDefaultDeviceId();
    }

    const bool currentlyHeadphones = AudioEngine::DeviceIdMatches(current, config_.headphonesDeviceId);
    const bool targetIsHeadphones = !currentlyHeadphones;
    const std::wstring& targetId = targetIsHeadphones ? config_.headphonesDeviceId : config_.speakerDeviceId;

    if (!AudioEngine::IsDeviceActive(targetId)) {
        std::wstring name = AudioEngine::GetDeviceFriendlyName(targetId);
        if (name.empty()) name = targetIsHeadphones ? L"Headphones" : L"Bluetooth Speaker";
        ShowNotification(L"Audio Switcher: " + name + L" is not connected.");
        return;
    }

    // Apply safe volume BEFORE routing audio to the target device
    bool appliedWin = false;
    int winVol = 0;
    bool appliedAimp = false;
    int aimpVol = 0;
    ApplySafeVolume(targetId, targetIsHeadphones, true, &appliedWin, &winVol, &appliedAimp, &aimpVol);

    if (AudioEngine::SetProcessOutputDevice(pid, targetId)) {
        std::wstring name = AudioEngine::GetDeviceFriendlyName(targetId);
        if (name.empty()) name = targetIsHeadphones ? L"Headphones" : L"Bluetooth Speaker";

        std::wstring msg = L"AIMP Output -> " + name + FormatVolumeSuffix(appliedWin, winVol, appliedAimp, aimpVol);
        ShowNotification(msg);
    } else {
        ShowNotification(L"Audio Switcher: Failed to switch AIMP output (is the device connected?).");
    }
}

void AudioSwitcherPlugin::ToggleSystemOutput() {
    const ULONGLONG now = GetTickCount64();
    if (g_lastSystemToggleTick != 0 && (now - g_lastSystemToggleTick) < kToggleDebounceMs) {
        return;
    }
    g_lastSystemToggleTick = now;

    if (config_.headphonesDeviceId.empty() || config_.speakerDeviceId.empty()) {
        ShowNotification(L"Audio Switcher: Configure both devices in Preferences -> Plugins -> Audio Switcher.");
        return;
    }
    if (AudioEngine::DeviceIdMatches(config_.headphonesDeviceId, config_.speakerDeviceId)) {
        ShowNotification(L"Audio Switcher: Select two different devices in Preferences -> Plugins -> Audio Switcher.");
        return;
    }

    const std::wstring current = AudioEngine::GetSystemDefaultDeviceId();
    const bool currentlyHeadphones = AudioEngine::DeviceIdMatches(current, config_.headphonesDeviceId);
    const bool targetIsHeadphones = !currentlyHeadphones;
    const std::wstring& targetId = targetIsHeadphones ? config_.headphonesDeviceId : config_.speakerDeviceId;

    if (!AudioEngine::IsDeviceActive(targetId)) {
        std::wstring name = AudioEngine::GetDeviceFriendlyName(targetId);
        if (name.empty()) name = targetIsHeadphones ? L"Headphones" : L"Bluetooth Speaker";
        ShowNotification(L"Audio Switcher: " + name + L" is not connected.");
        return;
    }

    // Apply safe volume BEFORE switching system default endpoint (Windows endpoint only; leave AIMP volume untouched)
    bool appliedWin = false;
    int winVol = 0;
    bool appliedAimp = false;
    int aimpVol = 0;
    ApplySafeVolume(targetId, targetIsHeadphones, false, &appliedWin, &winVol, &appliedAimp, &aimpVol);

    // Keep AIMP on its current playing output device:
    // - If AIMP already has a per-app device set, leave it untouched.
    // - If AIMP has no per-app override (it was following the old Windows default),
    //   pin AIMP to the old system default device BEFORE switching the system default.
    const DWORD pid = GetCurrentProcessId();
    const std::wstring aimpCurrent = AudioEngine::GetProcessOutputDeviceId(pid);
    bool newlyPinnedAimp = false;
    if (aimpCurrent.empty() && !current.empty()) {
        newlyPinnedAimp = AudioEngine::SetProcessOutputDevice(pid, current);
    }

    if (AudioEngine::SetSystemDefaultDevice(targetId)) {
        std::wstring name = AudioEngine::GetDeviceFriendlyName(targetId);
        if (name.empty()) name = targetIsHeadphones ? L"Headphones" : L"Bluetooth Speaker";

        std::wstring msg = L"System Output -> " + name + FormatVolumeSuffix(appliedWin, winVol, appliedAimp, aimpVol);
        ShowNotification(msg);
    } else {
        if (newlyPinnedAimp) {
            AudioEngine::SetProcessOutputDevice(pid, L"");
        }
        ShowNotification(L"Audio Switcher: Failed to switch System output (is the device connected?).");
    }
}

void AudioSwitcherPlugin::ShowNotification(const std::wstring& message) {
    if (!core_) return;
    ComPtr<IAIMPServiceMessageDispatcher> dispatcher;
    if (SUCCEEDED(core_->QueryInterface(IID_IAIMPServiceMessageDispatcher, dispatcher.PutVoid())) && dispatcher) {
        dispatcher->Send(AIMP_MSG_CMD_SHOW_NOTIFICATION, 0, const_cast<PWCHAR>(message.c_str()));
    }
}

extern "C" HRESULT __declspec(dllexport) WINAPI AIMPPluginGetHeader(IAIMPPlugin** Header) {
    if (!Header) return E_POINTER;
    *Header = new AudioSwitcherPlugin();
    return S_OK;
}
