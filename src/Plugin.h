#pragma once

#include <windows.h>
#include <atomic>
#include <optional>
#include <string>

#include "apiPlugin.h"
#include "apiCore.h"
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
    void ToggleAimpOutput(const PluginConfig& cfg);
    void ToggleSystemOutput();
    void ToggleSystemOutput(const PluginConfig& cfg);

    // Register / re-register system-wide Win32 global hotkeys (work even when AIMP is unfocused)
    void ApplyGlobalHotkeys(
        HotkeyRegStatus* outAimpStatus = nullptr,
        HotkeyRegStatus* outSystemStatus = nullptr);

    // Temporarily suspend/resume global hotkeys while the user is recording a new hotkey in Options
    void SetGlobalHotkeysSuspended(bool suspended);
    bool IsHotkeysSuspended() const { return hotkeysSuspended_; }

    HotkeyRegStatus GetAimpHotkeyStatus() const { return lastAimpHotkeyStatus_; }
    HotkeyRegStatus GetSystemHotkeyStatus() const { return lastSystemHotkeyStatus_; }

    const PluginConfig& GetConfig() const { return config_; }
    PluginConfig& GetConfigMutable() { return config_; }

private:
    struct SwitchJob;
    struct SwitchResult {
        bool success = false;
        bool isSystem = false;
        bool appliedWin = false;
        int winVol = 0;
        bool wantAimpVolAfterSwitch = false;
        bool loweredAimpVolBeforeSwitch = false;
        bool havePrevAimpVol = false;
        float prevAimpVol = 0.0f;
        int targetAimpVol = 0;
        std::wstring notificationText;
        std::wstring targetName;
    };

    static LRESULT CALLBACK HotkeyWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK LowLevelKeyboardProc(int nCode, WPARAM wParam, LPARAM lParam);
    static DWORD WINAPI SwitchWorkerProc(LPVOID param);

    void CreateHotkeyWindow();
    void DestroyHotkeyWindow();
    void InstallLowLevelHook();
    void UninstallLowLevelHook();
    void DispatchSwitch(const PluginConfig& cfg, bool isSystem);
    void RunSwitchOnWorker(const SwitchJob& job);
    void OnSwitchComplete();
    bool GetAimpVolume(float& outVol);
    bool SetAimpVolume(float volFloat);
    void ShowNotification(const std::wstring& message);

    IAIMPCore* core_ = nullptr;
    PluginConfig config_;
    OptionsFrame* optionsFrame_ = nullptr;
    HWND hotkeyHwnd_ = nullptr;

    std::atomic<bool> finalized_{ false };
    std::atomic<bool> switchInFlight_{ false };
    SRWLOCK resultLock_ = SRWLOCK_INIT;
    std::optional<SwitchResult> pendingResult_;

    ULONGLONG lastAimpToggleTick_ = 0;
    ULONGLONG lastSystemToggleTick_ = 0;

    bool hotkeysSuspended_ = false;
    HotkeyRegStatus lastAimpHotkeyStatus_ = HotkeyRegStatus::Unassigned;
    HotkeyRegStatus lastSystemHotkeyStatus_ = HotkeyRegStatus::Unassigned;
};
