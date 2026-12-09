#include "Plugin.h"
#include "AudioEngine.h"
#include "OptionsFrame.h"

#include "apiMessages.h"
#include "apiOptions.h"

#include <commctrl.h>
#include <algorithm>

class HotkeyActionEvent : public AimpUnknown<IAIMPActionEvent> {
public:
    HotkeyActionEvent(AudioSwitcherPlugin* plugin, bool isSystemToggle)
        : plugin_(plugin), isSystemToggle_(isSystemToggle) {}

    void Detach() { plugin_ = nullptr; }

    HRESULT WINAPI QueryInterface(REFIID riid, LPVOID* ppvObj) override {
        if (!ppvObj) return E_POINTER;
        if (riid == IID_IAIMPActionEvent) {
            *ppvObj = static_cast<IAIMPActionEvent*>(this);
            AddRef();
            return S_OK;
        }
        return AimpUnknown<IAIMPActionEvent>::QueryInterface(riid, ppvObj);
    }

    void WINAPI OnExecute(IUnknown* /*Data*/) override {
        if (!plugin_) return;
        if (isSystemToggle_) {
            plugin_->ToggleSystemOutput();
        } else {
            plugin_->ToggleAimpOutput();
        }
    }

private:
    AudioSwitcherPlugin* plugin_;
    bool isSystemToggle_;
};

namespace {

HINSTANCE g_hInstance = nullptr;
constexpr wchar_t kHotkeyWndClass[] = L"AimpAudioSwitcherGlobalHotkeyWnd";
constexpr int kHotkeyIdAimp = 1;
constexpr int kHotkeyIdSystem = 2;

UINT ConvertHotkeyModifiers(BYTE hotkeyFlags) {
    UINT mods = MOD_NOREPEAT;
    if (hotkeyFlags & HOTKEYF_SHIFT)   mods |= MOD_SHIFT;
    if (hotkeyFlags & HOTKEYF_CONTROL) mods |= MOD_CONTROL;
    if (hotkeyFlags & HOTKEYF_ALT)     mods |= MOD_ALT;
    if (hotkeyFlags & kHotkeyModWin)   mods |= MOD_WIN;
    return mods;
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

    config_.Load(core_);

    // Create message-only window and register system-wide Win32 global hotkeys
    CreateHotkeyWindow();
    ApplyGlobalHotkeys();

    // Register Settings page under Preferences -> Plugins -> Audio Switcher
    optionsFrame_ = new OptionsFrame(core_, this);
    core_->RegisterExtension(IID_IAIMPServiceOptionsDialog, static_cast<IAIMPOptionsDialogFrame*>(optionsFrame_));

    // Also register actions under Preferences -> Hotkeys -> Audio Switcher (Local & Global columns)
    RegisterHotkeyAction(
        L"aimp.audioswitcher.toggle_aimp",
        L"Toggle AIMP Output (Headphones / BT Speaker)",
        false);
    RegisterHotkeyAction(
        L"aimp.audioswitcher.toggle_system",
        L"Toggle System Output Excluding AIMP (Headphones / BT Speaker)",
        true);

    return S_OK;
}

HRESULT WINAPI AudioSwitcherPlugin::Finalize() {
    DestroyHotkeyWindow();

    for (auto& evt : actionEvents_) {
        if (evt) evt->Detach();
    }
    if (core_) {
        for (auto& action : actions_) {
            if (action) core_->UnregisterExtension(action.Get());
        }
    }
    actions_.clear();
    actionEvents_.clear();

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

    if (!hotkeyHwnd_) {
        CreateHotkeyWindow();
    }
    if (hotkeyHwnd_) {
        UnregisterHotKey(hotkeyHwnd_, kHotkeyIdAimp);
        UnregisterHotKey(hotkeyHwnd_, kHotkeyIdSystem);

        const BYTE aimpVk = LOBYTE(config_.aimpGlobalHotkey);
        const BYTE sysVk = LOBYTE(config_.systemGlobalHotkey);

        if (aimpVk != 0) {
            UINT mods = ConvertHotkeyModifiers(HIBYTE(config_.aimpGlobalHotkey));
            aimpOk = (RegisterHotKey(hotkeyHwnd_, kHotkeyIdAimp, mods, aimpVk) != FALSE);
        }

        if (sysVk != 0) {
            if (config_.systemGlobalHotkey == config_.aimpGlobalHotkey) {
                systemOk = false;
            } else {
                UINT mods = ConvertHotkeyModifiers(HIBYTE(config_.systemGlobalHotkey));
                systemOk = (RegisterHotKey(hotkeyHwnd_, kHotkeyIdSystem, mods, sysVk) != FALSE);
            }
        }
    }

    lastAimpHotkeyOk_ = aimpOk;
    lastSystemHotkeyOk_ = systemOk;

    if (outAimpOk) *outAimpOk = aimpOk;
    if (outSystemOk) *outSystemOk = systemOk;
}

void AudioSwitcherPlugin::RegisterHotkeyAction(
    const std::wstring& id, const std::wstring& name, bool isSystemToggle) {
    if (!core_) return;

    ComPtr<IAIMPAction> action;
    if (FAILED(core_->CreateObject(IID_IAIMPAction, action.PutVoid())) || !action) {
        return;
    }

    ComPtr<IAIMPString> idStr(AimpStringHelper::Create(core_, id));
    ComPtr<IAIMPString> nameStr(AimpStringHelper::Create(core_, name));
    ComPtr<IAIMPString> groupStr(AimpStringHelper::Create(core_, L"Audio Switcher"));

    if (idStr) action->SetValueAsObject(AIMP_ACTION_PROPID_ID, idStr.Get());
    if (nameStr) action->SetValueAsObject(AIMP_ACTION_PROPID_NAME, nameStr.Get());
    if (groupStr) action->SetValueAsObject(AIMP_ACTION_PROPID_GROUPNAME, groupStr.Get());
    action->SetValueAsInt32(AIMP_ACTION_PROPID_ENABLED, 1);

    ComPtr<HotkeyActionEvent> evt(new HotkeyActionEvent(this, isSystemToggle));
    action->SetValueAsObject(AIMP_ACTION_PROPID_EVENT, evt.Get());

    if (SUCCEEDED(core_->RegisterExtension(IID_IAIMPServiceActionManager, action.Get()))) {
        actions_.push_back(std::move(action));
        actionEvents_.push_back(std::move(evt));
    }
}

void AudioSwitcherPlugin::ApplySafeVolume(
    const std::wstring& targetDeviceId,
    bool isHeadphones,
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
    if (config_.applyToAimpVolume && core_) {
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
    if (config_.headphonesDeviceId.empty() || config_.speakerDeviceId.empty()) {
        ShowNotification(L"Audio Switcher: Configure both devices in Preferences -> Plugins -> Audio Switcher.");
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

    // Apply safe volume BEFORE routing audio to the target device
    bool appliedWin = false;
    int winVol = 0;
    bool appliedAimp = false;
    int aimpVol = 0;
    ApplySafeVolume(targetId, targetIsHeadphones, &appliedWin, &winVol, &appliedAimp, &aimpVol);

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
    if (config_.headphonesDeviceId.empty() || config_.speakerDeviceId.empty()) {
        ShowNotification(L"Audio Switcher: Configure both devices in Preferences -> Plugins -> Audio Switcher.");
        return;
    }

    const std::wstring current = AudioEngine::GetSystemDefaultDeviceId();
    const bool currentlyHeadphones = AudioEngine::DeviceIdMatches(current, config_.headphonesDeviceId);
    const bool targetIsHeadphones = !currentlyHeadphones;
    const std::wstring& targetId = targetIsHeadphones ? config_.headphonesDeviceId : config_.speakerDeviceId;

    // Apply safe volume BEFORE switching system default endpoint (applies both Windows & AIMP internal volumes)
    bool appliedWin = false;
    int winVol = 0;
    bool appliedAimp = false;
    int aimpVol = 0;
    ApplySafeVolume(targetId, targetIsHeadphones, &appliedWin, &winVol, &appliedAimp, &aimpVol);

    // Keep AIMP on its current playing output device:
    // - If AIMP already has a per-app device set, leave it untouched.
    // - If AIMP has no per-app override (it was following the old Windows default),
    //   pin AIMP to the old system default device BEFORE switching the system default.
    const DWORD pid = GetCurrentProcessId();
    const std::wstring aimpCurrent = AudioEngine::GetProcessOutputDeviceId(pid);
    if (aimpCurrent.empty() && !current.empty()) {
        AudioEngine::SetProcessOutputDevice(pid, current);
    }

    if (AudioEngine::SetSystemDefaultDevice(targetId)) {
        std::wstring name = AudioEngine::GetDeviceFriendlyName(targetId);
        if (name.empty()) name = targetIsHeadphones ? L"Headphones" : L"Bluetooth Speaker";

        std::wstring msg = L"System Output -> " + name + FormatVolumeSuffix(appliedWin, winVol, appliedAimp, aimpVol);
        ShowNotification(msg);
    } else {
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
