#pragma once

#include <windows.h>
#include <vector>

#include "apiOptions.h"
#include "AimpHelpers.h"
#include "AudioEngine.h"

class AudioSwitcherPlugin;

class OptionsFrame : public AimpUnknown<IAIMPOptionsDialogFrame> {
public:
    OptionsFrame(IAIMPCore* core, AudioSwitcherPlugin* plugin);
    ~OptionsFrame() override;

    HRESULT WINAPI QueryInterface(REFIID riid, LPVOID* ppvObj) override;

    // IAIMPOptionsDialogFrame
    HRESULT WINAPI GetName(IAIMPString** S) override;
    HWND WINAPI CreateFrame(HWND ParentWnd) override;
    void WINAPI DestroyFrame() override;
    void WINAPI Notification(int ID) override;

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    void PopulateDevices();
    void LoadFromConfig();
    void SaveToConfig();
    void NotifyModified();
    void UpdateVolumeLabels();

    IAIMPCore* core_ = nullptr;
    AudioSwitcherPlugin* plugin_ = nullptr;

    HWND hwnd_ = nullptr;
    HFONT font_ = nullptr;
    bool loading_ = false;

    HWND comboHeadphones_ = nullptr;
    HWND chkHeadphonesVol_ = nullptr;
    HWND sliderHeadphonesVol_ = nullptr;
    HWND lblHeadphonesVol_ = nullptr;

    HWND comboSpeaker_ = nullptr;
    HWND chkSpeakerVol_ = nullptr;
    HWND sliderSpeakerVol_ = nullptr;
    HWND lblSpeakerVol_ = nullptr;

    HWND chkWinVol_ = nullptr;
    HWND chkAimpVol_ = nullptr;

    HWND btnRefresh_ = nullptr;
    HWND btnTestAimp_ = nullptr;
    HWND btnTestSystem_ = nullptr;

    std::vector<AudioDeviceInfo> devices_;
};
