#include "Plugin.h"
#include "AudioEngine.h"
#include "OptionsFrame.h"

#include "apiMessages.h"
#include "apiOptions.h"

#include <commctrl.h>
#include <algorithm>
#include <cmath>

namespace {

struct SrwExclusiveLock {
    SRWLOCK& lock;
    explicit SrwExclusiveLock(SRWLOCK& l) : lock(l) { AcquireSRWLockExclusive(&lock); }
    ~SrwExclusiveLock() { ReleaseSRWLockExclusive(&lock); }
    SrwExclusiveLock(const SrwExclusiveLock&) = delete;
    SrwExclusiveLock& operator=(const SrwExclusiveLock&) = delete;
};

HINSTANCE g_hInstance = nullptr;
AudioSwitcherPlugin* g_pluginInstance = nullptr;
HHOOK g_llKeyboardHook = nullptr;
bool g_llAimpHeld = false;
bool g_llSystemHeld = false;
bool g_llConsumedKeyDown = false;
constexpr ULONGLONG kToggleDebounceMs = 250;

constexpr wchar_t kHotkeyWndClass[] = L"AimpAudioSwitcherGlobalHotkeyWnd";
constexpr int kHotkeyIdAimp = 1;
constexpr int kHotkeyIdSystem = 2;

constexpr UINT kMsgSwitchComplete = WM_APP + 1;
constexpr UINT kMsgSetAimpVolume  = WM_APP + 2;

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
    const BYTE targetMods = HIBYTE(hotkey) & kHotkeyModifierMask;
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

struct AudioSwitcherPlugin::SwitchJob {
    AudioSwitcherPlugin* plugin = nullptr;
    HWND notifyHwnd = nullptr;
    PluginConfig cfg;
    bool isSystem = false;
    bool havePrevAimpVol = false;
    float prevAimpVol = 0.0f;
};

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

AudioSwitcherPlugin::~AudioSwitcherPlugin() {
    Finalize();
}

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
    finalized_.store(false, std::memory_order_release);
    lastAimpToggleTick_ = 0;
    lastSystemToggleTick_ = 0;

    core_ = Core;
    core_->AddRef();
    g_pluginInstance = this;

    config_.Load(core_);

    // Create message-only window and register system-wide Win32 global hotkeys
    CreateHotkeyWindow();
    ApplyGlobalHotkeys();

    // Register Settings page under Preferences -> Plugins -> Audio Switcher
    optionsFrame_ = new OptionsFrame(core_, this);
    HRESULT hr = core_->RegisterExtension(
        IID_IAIMPServiceOptionsDialog,
        static_cast<IAIMPOptionsDialogFrame*>(optionsFrame_));
    if (FAILED(hr)) {
        optionsFrame_->Detach();
        optionsFrame_->Release();
        optionsFrame_ = nullptr;
    }

    return S_OK;
}

HRESULT WINAPI AudioSwitcherPlugin::Finalize() {
    if (finalized_.exchange(true, std::memory_order_acq_rel)) {
        return S_OK;
    }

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
    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return;
    }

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
    g_llConsumedKeyDown = false;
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
    g_llConsumedKeyDown = false;
}

LRESULT CALLBACK AudioSwitcherPlugin::LowLevelKeyboardProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HC_ACTION && g_pluginInstance && !g_pluginInstance->hotkeysSuspended_ && g_pluginInstance->hotkeyHwnd_) {
        const auto* kb = reinterpret_cast<const KBDLLHOOKSTRUCT*>(lParam);
        const bool isDown = (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN);
        const bool isUp = (wParam == WM_KEYUP || wParam == WM_SYSKEYUP);

        if (isUp) {
            if (kb->vkCode == VK_CANCEL || kb->vkCode == VK_PAUSE) {
                const bool swallowUp = g_llConsumedKeyDown;
                g_llAimpHeld = false;
                g_llSystemHeld = false;
                g_llConsumedKeyDown = false;
                if (swallowUp) {
                    return 1;
                }
            }
        } else if (isDown) {
            const BYTE curMods = QueryCurrentModifierMask();
            const PluginConfig& cfg = g_pluginInstance->config_;

            if (MatchesLowLevelHotkey(cfg.aimpGlobalHotkey, kb->vkCode, curMods)) {
                if (!g_llAimpHeld) {
                    g_llAimpHeld = true;
                    g_llConsumedKeyDown = true;
                    PostMessageW(g_pluginInstance->hotkeyHwnd_, WM_HOTKEY, kHotkeyIdAimp, 0);
                }
                return 1;
            }
            if (MatchesLowLevelHotkey(cfg.systemGlobalHotkey, kb->vkCode, curMods)) {
                if (!g_llSystemHeld) {
                    g_llSystemHeld = true;
                    g_llConsumedKeyDown = true;
                    PostMessageW(g_pluginInstance->hotkeyHwnd_, WM_HOTKEY, kHotkeyIdSystem, 0);
                }
                return 1;
            }
        }
    }
    return CallNextHookEx(nullptr, nCode, wParam, lParam);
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

    if (self && !self->finalized_.load(std::memory_order_acquire)) {
        if (msg == WM_HOTKEY) {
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
        } else if (msg == kMsgSetAimpVolume) {
            const int volPercent = std::clamp(static_cast<int>(wParam), 0, 100);
            return self->SetAimpVolume(static_cast<float>(volPercent) / 100.0f) ? 1 : 0;
        } else if (msg == kMsgSwitchComplete) {
            self->OnSwitchComplete();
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

void AudioSwitcherPlugin::ApplyGlobalHotkeys(
    HotkeyRegStatus* outAimpStatus,
    HotkeyRegStatus* outSystemStatus) {
    HotkeyRegStatus aimpStatus = HotkeyRegStatus::Unassigned;
    HotkeyRegStatus systemStatus = HotkeyRegStatus::Unassigned;

    hotkeysSuspended_ = false;
    UninstallLowLevelHook();

    if (!hotkeyHwnd_) {
        CreateHotkeyWindow();
    }

    const BYTE aimpVk = LOBYTE(config_.aimpGlobalHotkey);
    const BYTE sysVk = LOBYTE(config_.systemGlobalHotkey);

    if (!hotkeyHwnd_) {
        if (aimpVk != 0) aimpStatus = HotkeyRegStatus::SystemError;
        if (sysVk != 0) systemStatus = HotkeyRegStatus::SystemError;
    } else {
        UnregisterHotKey(hotkeyHwnd_, kHotkeyIdAimp);
        UnregisterHotKey(hotkeyHwnd_, kHotkeyIdSystem);

        bool needLlHook = false;

        if (aimpVk != 0) {
            if (NeedsLowLevelHook(config_.aimpGlobalHotkey)) {
                needLlHook = true;
                aimpStatus = HotkeyRegStatus::Ok;
            } else {
                UINT mods = ConvertHotkeyModifiers(HIBYTE(config_.aimpGlobalHotkey));
                aimpStatus = (RegisterHotKey(hotkeyHwnd_, kHotkeyIdAimp, mods, aimpVk) != FALSE)
                    ? HotkeyRegStatus::Ok
                    : HotkeyRegStatus::InUseByOtherApp;
            }
        }

        if (sysVk != 0) {
            if (HotkeysEquivalent(config_.systemGlobalHotkey, config_.aimpGlobalHotkey)) {
                systemStatus = HotkeyRegStatus::Duplicate;
            } else if (NeedsLowLevelHook(config_.systemGlobalHotkey)) {
                needLlHook = true;
                systemStatus = HotkeyRegStatus::Ok;
            } else {
                UINT mods = ConvertHotkeyModifiers(HIBYTE(config_.systemGlobalHotkey));
                systemStatus = (RegisterHotKey(hotkeyHwnd_, kHotkeyIdSystem, mods, sysVk) != FALSE)
                    ? HotkeyRegStatus::Ok
                    : HotkeyRegStatus::InUseByOtherApp;
            }
        }

        if (needLlHook) {
            InstallLowLevelHook();
            if (!g_llKeyboardHook) {
                if (NeedsLowLevelHook(config_.aimpGlobalHotkey) && aimpStatus == HotkeyRegStatus::Ok) {
                    aimpStatus = HotkeyRegStatus::SystemError;
                }
                if (NeedsLowLevelHook(config_.systemGlobalHotkey) && systemStatus == HotkeyRegStatus::Ok) {
                    systemStatus = HotkeyRegStatus::SystemError;
                }
            }
        }
    }

    lastAimpHotkeyStatus_ = aimpStatus;
    lastSystemHotkeyStatus_ = systemStatus;

    if (outAimpStatus) *outAimpStatus = aimpStatus;
    if (outSystemStatus) *outSystemStatus = systemStatus;
}

bool AudioSwitcherPlugin::GetAimpVolume(float& outVol) {
    if (!core_) return false;
    ComPtr<IAIMPServiceMessageDispatcher> dispatcher;
    if (SUCCEEDED(core_->QueryInterface(IID_IAIMPServiceMessageDispatcher, dispatcher.PutVoid())) && dispatcher) {
        float vol = 0.0f;
        if (SUCCEEDED(dispatcher->Send(AIMP_MSG_PROPERTY_VOLUME, AIMP_MSG_PROPVALUE_GET, &vol))) {
            outVol = vol;
            return true;
        }
    }
    return false;
}

bool AudioSwitcherPlugin::SetAimpVolume(float volFloat) {
    if (!core_) return false;
    volFloat = std::clamp(volFloat, 0.0f, 1.0f);
    ComPtr<IAIMPServiceMessageDispatcher> dispatcher;
    if (SUCCEEDED(core_->QueryInterface(IID_IAIMPServiceMessageDispatcher, dispatcher.PutVoid())) && dispatcher) {
        return SUCCEEDED(dispatcher->Send(AIMP_MSG_PROPERTY_VOLUME, AIMP_MSG_PROPVALUE_SET, &volFloat));
    }
    return false;
}

void AudioSwitcherPlugin::ToggleAimpOutput() {
    ToggleAimpOutput(config_);
}

void AudioSwitcherPlugin::ToggleAimpOutput(const PluginConfig& cfg) {
    const ULONGLONG now = GetTickCount64();
    if (lastAimpToggleTick_ != 0 && (now - lastAimpToggleTick_) < kToggleDebounceMs) {
        return;
    }
    lastAimpToggleTick_ = now;
    DispatchSwitch(cfg, false);
}

void AudioSwitcherPlugin::ToggleSystemOutput() {
    ToggleSystemOutput(config_);
}

void AudioSwitcherPlugin::ToggleSystemOutput(const PluginConfig& cfg) {
    const ULONGLONG now = GetTickCount64();
    if (lastSystemToggleTick_ != 0 && (now - lastSystemToggleTick_) < kToggleDebounceMs) {
        return;
    }
    lastSystemToggleTick_ = now;
    DispatchSwitch(cfg, true);
}

void AudioSwitcherPlugin::DispatchSwitch(const PluginConfig& cfg, bool isSystem) {
    if (finalized_.load(std::memory_order_acquire)) return;

    if (cfg.headphonesDeviceId.empty() || cfg.speakerDeviceId.empty()) {
        ShowNotification(L"Audio Switcher: Configure both devices in Preferences -> Plugins -> Audio Switcher.");
        return;
    }
    if (AudioEngine::DeviceIdMatches(cfg.headphonesDeviceId, cfg.speakerDeviceId)) {
        ShowNotification(L"Audio Switcher: Select two different devices in Preferences -> Plugins -> Audio Switcher.");
        return;
    }

    if (switchInFlight_.exchange(true, std::memory_order_acq_rel)) {
        return;
    }

    float prevAimpVol = 0.0f;
    bool havePrevAimpVol = (!isSystem && cfg.applyToAimpVolume) ? GetAimpVolume(prevAimpVol) : false;

    auto* job = new SwitchJob();
    job->plugin = this;
    job->notifyHwnd = hotkeyHwnd_;
    job->cfg = cfg;
    job->isSystem = isSystem;
    job->havePrevAimpVol = havePrevAimpVol;
    job->prevAimpVol = prevAimpVol;

    if (hotkeyHwnd_) {
        AddRef();
        if (!QueueUserWorkItem(&AudioSwitcherPlugin::SwitchWorkerProc, job, WT_EXECUTEDEFAULT)) {
            Release();
            // Fallback to synchronous execution if thread pool queueing fails
            RunSwitchOnWorker(*job);
            delete job;
            OnSwitchComplete();
        }
    } else {
        // Fallback when message window is unavailable
        RunSwitchOnWorker(*job);
        delete job;
        OnSwitchComplete();
    }
}

DWORD WINAPI AudioSwitcherPlugin::SwitchWorkerProc(LPVOID param) {
    auto* job = static_cast<SwitchJob*>(param);
    AudioSwitcherPlugin* plugin = job->plugin;
    HWND notifyHwnd = job->notifyHwnd;

    plugin->RunSwitchOnWorker(*job);
    delete job;

    if (!plugin->finalized_.load(std::memory_order_acquire) && notifyHwnd && IsWindow(notifyHwnd)) {
        if (!PostMessageW(notifyHwnd, kMsgSwitchComplete, 0, 0)) {
            plugin->switchInFlight_.store(false, std::memory_order_release);
        }
    } else {
        plugin->switchInFlight_.store(false, std::memory_order_release);
    }

    plugin->Release();
    return 0;
}

void AudioSwitcherPlugin::RunSwitchOnWorker(const SwitchJob& job) {
    SwitchResult res;
    res.isSystem = job.isSystem;
    res.havePrevAimpVol = job.havePrevAimpVol;
    res.prevAimpVol = job.prevAimpVol;

    const PluginConfig& cfg = job.cfg;
    const DWORD pid = GetCurrentProcessId();

    if (!job.isSystem) {
        // --- AIMP-Only Output Switch ---
        std::wstring current = AudioEngine::GetProcessOutputDeviceId(pid);
        if (current.empty() || !AudioEngine::IsDeviceActive(current)) {
            current = AudioEngine::GetSystemDefaultDeviceId();
        }

        const bool currentlyHeadphones = AudioEngine::DeviceIdMatches(current, cfg.headphonesDeviceId);
        const bool targetIsHeadphones = !currentlyHeadphones;
        const std::wstring& targetId = targetIsHeadphones ? cfg.headphonesDeviceId : cfg.speakerDeviceId;

        if (!AudioEngine::IsDeviceActive(targetId)) {
            std::wstring name = AudioEngine::GetDeviceFriendlyName(targetId);
            if (name.empty()) name = targetIsHeadphones ? L"Headphones" : L"Bluetooth Speaker";
            res.notificationText = L"Audio Switcher: " + name + L" is not connected.";
        } else {
            // 1. Set target Windows device master volume BEFORE routing audio to it
            const bool winDeviceEnabled = targetIsHeadphones ? cfg.applyHeadphonesVolume : cfg.applySpeakerVolume;
            if (cfg.applyToWindowsEndpoint && winDeviceEnabled) {
                res.winVol = std::clamp(
                    targetIsHeadphones ? cfg.headphonesVolume : cfg.speakerVolume, 0, 100);
                res.appliedWin = AudioEngine::SetDeviceVolumePercent(targetId, res.winVol);
            }

            // 2. Ear-safe AIMP internal volume ordering:
            //    - Lower BEFORE switching so the new device never blasts on arrival.
            //    - Raise AFTER switching so the old device never spikes before rerouting.
            if (cfg.applyToAimpVolume) {
                res.targetAimpVol = std::clamp(
                    targetIsHeadphones ? cfg.aimpHeadphonesVolume : cfg.aimpSpeakerVolume, 0, 100);
                const float targetFloat = static_cast<float>(res.targetAimpVol) / 100.0f;
                const bool shouldLowerBefore = !job.havePrevAimpVol || (targetFloat < job.prevAimpVol - 0.001f);

                if (shouldLowerBefore) {
                    if (job.notifyHwnd && IsWindow(job.notifyHwnd)) {
                        res.loweredAimpVolBeforeSwitch =
                            (SendMessageW(job.notifyHwnd, kMsgSetAimpVolume,
                                static_cast<WPARAM>(res.targetAimpVol), 0) != 0);
                    } else {
                        res.wantAimpVolAfterSwitch = true;
                    }
                } else {
                    res.wantAimpVolAfterSwitch = true;
                }
            }

            if (AudioEngine::SetProcessOutputDevice(pid, targetId)) {
                res.success = true;
                res.targetName = AudioEngine::GetDeviceFriendlyName(targetId);
                if (res.targetName.empty()) res.targetName = targetIsHeadphones ? L"Headphones" : L"Bluetooth Speaker";
            } else {
                res.success = false;
                res.notificationText = L"Audio Switcher: Failed to switch AIMP output (is the device connected?).";
            }
        }
    } else {
        // --- System Output Switch (Excluding AIMP) ---
        const std::wstring current = AudioEngine::GetSystemDefaultDeviceId();
        const bool currentlyHeadphones = AudioEngine::DeviceIdMatches(current, cfg.headphonesDeviceId);
        const bool targetIsHeadphones = !currentlyHeadphones;
        const std::wstring& targetId = targetIsHeadphones ? cfg.headphonesDeviceId : cfg.speakerDeviceId;

        if (!AudioEngine::IsDeviceActive(targetId)) {
            std::wstring name = AudioEngine::GetDeviceFriendlyName(targetId);
            if (name.empty()) name = targetIsHeadphones ? L"Headphones" : L"Bluetooth Speaker";
            res.notificationText = L"Audio Switcher: " + name + L" is not connected.";
        } else {
            // Apply safe volume BEFORE switching system default endpoint (Windows endpoint only)
            const bool winDeviceEnabled = targetIsHeadphones ? cfg.applyHeadphonesVolume : cfg.applySpeakerVolume;
            if (cfg.applyToWindowsEndpoint && winDeviceEnabled) {
                res.winVol = std::clamp(
                    targetIsHeadphones ? cfg.headphonesVolume : cfg.speakerVolume, 0, 100);
                res.appliedWin = AudioEngine::SetDeviceVolumePercent(targetId, res.winVol);
            }

            // Keep AIMP on its current playing output device:
            // If AIMP has no active per-app override (it was following the old Windows default),
            // pin AIMP to the old system default device BEFORE switching the system default.
            const std::wstring aimpCurrent = AudioEngine::GetProcessOutputDeviceId(pid);
            const bool aimpFollowingDefault = aimpCurrent.empty() || !AudioEngine::IsDeviceActive(aimpCurrent);
            bool newlyPinnedAimp = false;
            if (aimpFollowingDefault && !current.empty()) {
                newlyPinnedAimp = AudioEngine::SetProcessOutputDevice(pid, current);
            }

            if (AudioEngine::SetSystemDefaultDevice(targetId)) {
                res.success = true;
                res.targetName = AudioEngine::GetDeviceFriendlyName(targetId);
                if (res.targetName.empty()) res.targetName = targetIsHeadphones ? L"Headphones" : L"Bluetooth Speaker";
            } else {
                if (newlyPinnedAimp) {
                    AudioEngine::SetProcessOutputDevice(pid, aimpCurrent.empty() ? L"" : aimpCurrent);
                }
                res.success = false;
                res.notificationText = L"Audio Switcher: Failed to switch System output (is the device connected?).";
            }
        }
    }

    {
        SrwExclusiveLock lock(resultLock_);
        pendingResult_ = std::move(res);
    }
}

void AudioSwitcherPlugin::OnSwitchComplete() {
    std::optional<SwitchResult> res;
    {
        SrwExclusiveLock lock(resultLock_);
        res = std::move(pendingResult_);
        pendingResult_.reset();
    }
    switchInFlight_.store(false, std::memory_order_release);

    if (!res || finalized_.load(std::memory_order_acquire)) {
        return;
    }

    if (res->success) {
        bool appliedAimp = res->loweredAimpVolBeforeSwitch;
        if (!res->isSystem && res->wantAimpVolAfterSwitch) {
            if (SetAimpVolume(static_cast<float>(res->targetAimpVol) / 100.0f)) {
                appliedAimp = true;
            }
        }

        const std::wstring prefix = res->isSystem ? L"System Output -> " : L"AIMP Output -> ";
        const std::wstring msg = prefix + res->targetName +
            FormatVolumeSuffix(res->appliedWin, res->winVol, appliedAimp, res->targetAimpVol);
        ShowNotification(msg);
    } else {
        // Roll back AIMP internal volume if we lowered it before a failed switch
        if (!res->isSystem && res->loweredAimpVolBeforeSwitch && res->havePrevAimpVol) {
            SetAimpVolume(res->prevAimpVol);
        }
        if (!res->notificationText.empty()) {
            ShowNotification(res->notificationText);
        }
    }
}

void AudioSwitcherPlugin::ShowNotification(const std::wstring& message) {
    if (!core_) return;
    ComPtr<IAIMPServiceMessageDispatcher> dispatcher;
    if (SUCCEEDED(core_->QueryInterface(IID_IAIMPServiceMessageDispatcher, dispatcher.PutVoid())) && dispatcher) {
        dispatcher->Send(AIMP_MSG_CMD_SHOW_NOTIFICATION, 0, const_cast<PWCHAR>(message.c_str()));
    }
}

extern "C" HRESULT WINAPI AIMPPluginGetHeader(IAIMPPlugin** Header) {
    if (!Header) return E_POINTER;
    *Header = new AudioSwitcherPlugin();
    return S_OK;
}
