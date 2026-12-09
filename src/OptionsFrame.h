#pragma once

#include <windows.h>
#include <atomic>
#include <string>
#include <vector>

#include "apiOptions.h"
#include "AimpHelpers.h"
#include "AudioEngine.h"
#include "Config.h"

class AudioSwitcherPlugin;

class OptionsFrame :
    public IAIMPOptionsDialogFrame,
    public IAIMPOptionsDialogFrameKeyboardHelper,
    public IAIMPOptionsDialogFrameKeyboardHelper2 {
public:
    OptionsFrame(IAIMPCore* core, AudioSwitcherPlugin* plugin);
    virtual ~OptionsFrame();

    void Detach();
    static void UnregisterWindowClasses(HINSTANCE hInst);

    // IUnknown
    HRESULT WINAPI QueryInterface(REFIID riid, LPVOID* ppvObj) override;
    ULONG WINAPI AddRef() override;
    ULONG WINAPI Release() override;

    // IAIMPOptionsDialogFrame
    HRESULT WINAPI GetName(IAIMPString** S) override;
    HWND WINAPI CreateFrame(HWND ParentWnd) override;
    void WINAPI DestroyFrame() override;
    void WINAPI Notification(int ID) override;

    // IAIMPOptionsDialogFrameKeyboardHelper
    BOOL WINAPI DialogChar(WCHAR CharCode, INT32 Unused) override;
    BOOL WINAPI DialogKey(WORD CharCode, INT32 Unused) override;
    BOOL WINAPI SelectFirstControl() override;
    BOOL WINAPI SelectNextControl(BOOL FindForward, BOOL CheckTabStop) override;

    // IAIMPOptionsDialogFrameKeyboardHelper2
    BOOL WINAPI SelectLastControl() override;

    // Theme/font/focus accessors for custom child hotkey boxes
    HFONT GetUiFont() const { return font_; }
    HBRUSH GetInputBgBrush() const { return inputBgBrush_; }
    HPEN GetFocusBorderPen() const { return focusBorderPen_; }
    HPEN GetNormalBorderPen() const { return normalBorderPen_; }
    COLORREF GetInputBgColor() const { return inputBgColor_; }
    COLORREF GetTextColor() const { return textColor_; }
    COLORREF GetMutedTextColor() const { return mutedTextColor_; }
    COLORREF GetDividerColor() const { return dividerColor_; }
    int Scale(int px) const;
    void OnHotkeyBoxFocusChanged(bool focused);

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    void DetectTheme(HWND parentWnd);
    void ApplyThemeToControl(HWND ctrl, bool isCombo = false);
    HWND CreateHotkeyBox(int id, HINSTANCE hInst);
    bool IsHotkeyBoxFocused() const;
    std::wstring ReadComboDeviceId(HWND combo) const;
    void SelectComboDeviceId(HWND combo, const std::wstring& targetId);
    PluginConfig BuildConfigFromControls() const;

    void PopulateDevices(
        const std::wstring& preserveHeadphonesId = L"",
        const std::wstring& preserveSpeakerId = L"",
        bool useExplicitPreserve = false);
    void LoadFromConfig();
    void ResetToDefaults();
    void SaveToConfig();
    void NotifyModified();
    void UpdateVolumeLabels();
    bool UpdateSingleSliderLabel(HWND slider);
    void UpdateHotkeyStatus(
        HotkeyRegStatus aimpStatus,
        HotkeyRegStatus systemStatus,
        WORD aimpHotkey,
        WORD systemHotkey);
    void UpdateHotkeyStatusPreview();
    int ComputeContentHeight() const;
    void LayoutControls(int clientWidth, int clientHeight);
    void UpdateScrollBar(int clientHeight);
    void ClearChildHandles();

    std::atomic<LONG> refCount_{ 1 };

    IAIMPCore* core_ = nullptr;
    AudioSwitcherPlugin* plugin_ = nullptr;

    HWND hwnd_ = nullptr;
    HFONT font_ = nullptr;
    HFONT boldFont_ = nullptr;
    HBRUSH bgBrush_ = nullptr;
    HBRUSH inputBgBrush_ = nullptr;
    HPEN dividerPen_ = nullptr;
    HPEN focusBorderPen_ = nullptr;
    HPEN normalBorderPen_ = nullptr;

    UINT dpi_ = 96;
    bool isDark_ = false;
    COLORREF bgColor_ = RGB(243, 243, 243);
    COLORREF inputBgColor_ = RGB(255, 255, 255);
    COLORREF textColor_ = RGB(28, 28, 28);
    COLORREF mutedTextColor_ = RGB(105, 105, 105);
    COLORREF dividerColor_ = RGB(215, 215, 215);

    bool loading_ = false;
    bool inLayout_ = false;
    bool modified_ = false;

    // Vertical scroll state (activates automatically if dialog height < content height)
    int scrollY_ = 0;
    int contentHeight_ = 0;

    // Section Y coordinates for painting crisp AIMP-style divider lines
    int secDevicesY_ = 0;
    int secVolumeY_ = 0;
    int secHotkeysY_ = 0;

    // Output devices
    HWND lblHeadphones_ = nullptr;
    HWND comboHeadphones_ = nullptr;
    HWND lblSpeaker_ = nullptr;
    HWND comboSpeaker_ = nullptr;

    // Safe volume — Windows endpoint master volume
    HWND chkWinVol_ = nullptr;
    HWND lblChkWinVol_ = nullptr;

    HWND chkHeadphonesVol_ = nullptr;
    HWND lblChkHeadphonesVol_ = nullptr;
    HWND sliderHeadphonesVol_ = nullptr;
    HWND lblHeadphonesVol_ = nullptr;

    HWND chkSpeakerVol_ = nullptr;
    HWND lblChkSpeakerVol_ = nullptr;
    HWND sliderSpeakerVol_ = nullptr;
    HWND lblSpeakerVol_ = nullptr;

    // Safe volume — AIMP internal player volume
    HWND chkAimpVol_ = nullptr;
    HWND lblChkAimpVol_ = nullptr;

    HWND lblAimpHeadphonesVolText_ = nullptr;
    HWND sliderAimpHeadphonesVol_ = nullptr;
    HWND lblAimpHeadphonesVol_ = nullptr;

    HWND lblAimpSpeakerVolText_ = nullptr;
    HWND sliderAimpSpeakerVol_ = nullptr;
    HWND lblAimpSpeakerVol_ = nullptr;

    // Global hotkeys (work even when AIMP is unfocused)
    HWND lblHkAimp_ = nullptr;
    HWND hkAimp_ = nullptr;
    HWND btnClearHkAimp_ = nullptr;

    HWND lblHkSystem_ = nullptr;
    HWND hkSystem_ = nullptr;
    HWND btnClearHkSystem_ = nullptr;

    HWND lblHkStatus_ = nullptr;

    // Action buttons
    HWND btnRefresh_ = nullptr;
    HWND btnTestAimp_ = nullptr;
    HWND btnTestSystem_ = nullptr;

    HWND lblTip_ = nullptr;

    std::vector<AudioDeviceInfo> devices_;
};
