#pragma once

#include <windows.h>
#include <string>
#include <vector>

#include "apiPlugin.h"
#include "apiCore.h"
#include "apiActions.h"
#include "AimpHelpers.h"
#include "Config.h"

class OptionsFrame;
class HotkeyActionEvent;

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

    // Temporarily suspend/resume global hotkeys while the user is recording a new hotkey in Options
    void SetGlobalHotkeysSuspended(bool suspended);

    bool IsAimpHotkeyOk() const { return lastAimpHotkeyOk_; }
    bool IsSystemHotkeyOk() const { return lastSystemHotkeyOk_; }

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

    bool hotkeysSuspended_ = false;
    bool lastAimpHotkeyOk_ = true;
    bool lastSystemHotkeyOk_ = true;

    std::vector<ComPtr<IAIMPAction>> actions_;
    std::vector<ComPtr<HotkeyActionEvent>> actionEvents_;
};
