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

    const PluginConfig& GetConfig() const { return config_; }
    PluginConfig& GetConfigMutable() { return config_; }

private:
    void RegisterHotkeyAction(const std::wstring& id, const std::wstring& name, bool isSystemToggle);
    void ApplySafeVolume(const std::wstring& targetDeviceId, bool isHeadphones);
    void ShowNotification(const std::wstring& message);

    IAIMPCore* core_ = nullptr;
    PluginConfig config_;
    OptionsFrame* optionsFrame_ = nullptr;
};
