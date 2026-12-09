#pragma once

#include <windows.h>
#include <string>

#include "apiPlugin.h"
#include "apiCore.h"
#include "apiActions.h"
#include "AimpHelpers.h"
#include "Config.h"

class OptionsFrame;

HINSTANCE GetPluginInstance();

class AudioSwitcherPlugin : public AimpUnknown<IAIMPPlugin> {
public:
    AudioSwitcherPlugin();
    ~AudioSwitcherPlugin() override;

    // IAIMPPlugin
    PWCHAR WINAPI InfoGet(int Index) override;
    DWORD WINAPI InfoGetCategories() override;
    HRESULT WINAPI Initialize(IAIMPCore* Core) override;
    HRESULT WINAPI Finalize() override;
    void WINAPI SystemNotification(int NotifyID, IUnknown* Data) override;

    // Actions invoked by hotkeys or test buttons
    void ToggleAimpOutput();
    void ToggleSystemOutput();

    // Register / re-register system-wide Win32 global hotkeys (work even when AIMP is unfocused)
    void ApplyGlobalHotkeys(bool* outAimpOk = nullptr, bool* outSystemOk = nullptr);

    const PluginConfig& GetConfig() const { return config_; }
    PluginConfig& GetConfigMutable() { return config_; }

private:
    static LRESULT CALLBACK HotkeyWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    void CreateHotkeyWindow();
    void DestroyHotkeyWindow();
    void RegisterHotkeyAction(const std::wstring& id, const std::wstring& name, bool isSystemToggle);
    void ApplySafeVolume(
        const std::wstring& targetDeviceId,
        bool isHeadphones,
        bool* outAppliedWin = nullptr,
        int* outWinVol = nullptr,
        bool* outAppliedAimp = nullptr,
        int* outAimpVol = nullptr);
    void ShowNotification(const std::wstring& message);

    IAIMPCore* core_ = nullptr;
    PluginConfig config_;
    OptionsFrame* optionsFrame_ = nullptr;
    HWND hotkeyHwnd_ = nullptr;
};
