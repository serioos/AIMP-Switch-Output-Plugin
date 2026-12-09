#include "OptionsFrame.h"
#include "Plugin.h"

#include <commctrl.h>
#include <string>

namespace {

constexpr wchar_t kOptionsClassName[] = L"AimpAudioSwitcherOptionsFrameClass";

enum ControlId : int {
    ID_COMBO_HEADPHONES   = 1001,
    ID_CHK_HEADPHONES_VOL = 1002,
    ID_SLD_HEADPHONES_VOL = 1003,
    ID_LBL_HEADPHONES_VOL = 1004,

    ID_COMBO_SPEAKER      = 1011,
    ID_CHK_SPEAKER_VOL    = 1012,
    ID_SLD_SPEAKER_VOL    = 1013,
    ID_LBL_SPEAKER_VOL    = 1014,

    ID_CHK_WIN_VOL        = 1021,
    ID_CHK_AIMP_VOL       = 1022,

    ID_BTN_REFRESH        = 1031,
    ID_BTN_TEST_AIMP      = 1032,
    ID_BTN_TEST_SYSTEM    = 1033,
};

HFONT CreateUiFont() {
    NONCLIENTMETRICSW ncm{};
    ncm.cbSize = sizeof(ncm);
    if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0)) {
        return CreateFontIndirectW(&ncm.lfMessageFont);
    }
    return static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
}

void ApplyFont(HWND hwnd, HFONT font) {
    if (hwnd && font) {
        SendMessageW(hwnd, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    }
}

} // namespace

OptionsFrame::OptionsFrame(IAIMPCore* core, AudioSwitcherPlugin* plugin)
    : core_(core), plugin_(plugin) {}

OptionsFrame::~OptionsFrame() {
    DestroyFrame();
}

HRESULT WINAPI OptionsFrame::QueryInterface(REFIID riid, LPVOID* ppvObj) {
    if (!ppvObj) return E_POINTER;
    if (riid == IID_IAIMPOptionsDialogFrame) {
        *ppvObj = static_cast<IAIMPOptionsDialogFrame*>(this);
        AddRef();
        return S_OK;
    }
    return AimpUnknown<IAIMPOptionsDialogFrame>::QueryInterface(riid, ppvObj);
}

HRESULT WINAPI OptionsFrame::GetName(IAIMPString** S) {
    if (!S) return E_POINTER;
    *S = AimpStringHelper::Create(core_, L"Audio Switcher");
    return (*S) ? S_OK : E_OUTOFMEMORY;
}

HWND WINAPI OptionsFrame::CreateFrame(HWND ParentWnd) {
    INITCOMMONCONTROLSEX icc{};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_BAR_CLASSES | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icc);

    HINSTANCE hInst = GetPluginInstance();
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &OptionsFrame::WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = kOptionsClassName;
    RegisterClassExW(&wc);

    RECT parentRect{};
    GetClientRect(ParentWnd, &parentRect);
    int width = (parentRect.right - parentRect.left) > 0 ? (parentRect.right - parentRect.left) : 500;
    int height = (parentRect.bottom - parentRect.top) > 0 ? (parentRect.bottom - parentRect.top) : 380;

    hwnd_ = CreateWindowExW(
        0, kOptionsClassName, L"",
        WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
        0, 0, width, height,
        ParentWnd, nullptr, hInst, this);

    if (!hwnd_) return nullptr;

    font_ = CreateUiFont();

    const int padX = 14;
    const int contentW = (width > 340) ? (width - padX * 2) : 460;
    int y = 12;

    auto makeLabel = [&](const wchar_t* text, int x, int top, int w, int h, int id = 0) -> HWND {
        HWND ctrl = CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE,
            x, top, w, h, hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), hInst, nullptr);
        ApplyFont(ctrl, font_);
        return ctrl;
    };

    // --- Headphones (Device A) ---
    makeLabel(L"Headphones (Device A):", padX, y, contentW, 18);
    y += 20;

    comboHeadphones_ = CreateWindowExW(0, L"COMBOBOX", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
        padX, y, contentW, 220, hwnd_, reinterpret_cast<HMENU>(ID_COMBO_HEADPHONES), hInst, nullptr);
    ApplyFont(comboHeadphones_, font_);
    y += 30;

    chkHeadphonesVol_ = CreateWindowExW(0, L"BUTTON", L"Set safe volume on switch:",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
        padX, y + 3, 185, 20, hwnd_, reinterpret_cast<HMENU>(ID_CHK_HEADPHONES_VOL), hInst, nullptr);
    ApplyFont(chkHeadphonesVol_, font_);

    sliderHeadphonesVol_ = CreateWindowExW(0, TRACKBAR_CLASSW, L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | TBS_HORZ | TBS_AUTOTICKS,
        padX + 190, y, contentW - 245, 26, hwnd_, reinterpret_cast<HMENU>(ID_SLD_HEADPHONES_VOL), hInst, nullptr);
    SendMessageW(sliderHeadphonesVol_, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
    SendMessageW(sliderHeadphonesVol_, TBM_SETTICFREQ, 10, 0);

    lblHeadphonesVol_ = makeLabel(L"25%", padX + contentW - 48, y + 4, 48, 18, ID_LBL_HEADPHONES_VOL);
    y += 40;

    // --- Bluetooth Speaker (Device B) ---
    makeLabel(L"Bluetooth Speaker (Device B):", padX, y, contentW, 18);
    y += 20;

    comboSpeaker_ = CreateWindowExW(0, L"COMBOBOX", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
        padX, y, contentW, 220, hwnd_, reinterpret_cast<HMENU>(ID_COMBO_SPEAKER), hInst, nullptr);
    ApplyFont(comboSpeaker_, font_);
    y += 30;

    chkSpeakerVol_ = CreateWindowExW(0, L"BUTTON", L"Set safe volume on switch:",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
        padX, y + 3, 185, 20, hwnd_, reinterpret_cast<HMENU>(ID_CHK_SPEAKER_VOL), hInst, nullptr);
    ApplyFont(chkSpeakerVol_, font_);

    sliderSpeakerVol_ = CreateWindowExW(0, TRACKBAR_CLASSW, L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | TBS_HORZ | TBS_AUTOTICKS,
        padX + 190, y, contentW - 245, 26, hwnd_, reinterpret_cast<HMENU>(ID_SLD_SPEAKER_VOL), hInst, nullptr);
    SendMessageW(sliderSpeakerVol_, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
    SendMessageW(sliderSpeakerVol_, TBM_SETTICFREQ, 10, 0);

    lblSpeakerVol_ = makeLabel(L"50%", padX + contentW - 48, y + 4, 48, 18, ID_LBL_SPEAKER_VOL);
    y += 44;

    // --- Volume target options ---
    chkWinVol_ = CreateWindowExW(0, L"BUTTON",
        L"Apply safe volume to Windows device master volume before switching (recommended)",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
        padX, y, contentW, 22, hwnd_, reinterpret_cast<HMENU>(ID_CHK_WIN_VOL), hInst, nullptr);
    ApplyFont(chkWinVol_, font_);
    y += 24;

    chkAimpVol_ = CreateWindowExW(0, L"BUTTON",
        L"Also apply safe volume to AIMP internal player volume",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
        padX, y, contentW, 22, hwnd_, reinterpret_cast<HMENU>(ID_CHK_AIMP_VOL), hInst, nullptr);
    ApplyFont(chkAimpVol_, font_);
    y += 34;

    // --- Action buttons ---
    btnRefresh_ = CreateWindowExW(0, L"BUTTON", L"Refresh Devices",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
        padX, y, 125, 26, hwnd_, reinterpret_cast<HMENU>(ID_BTN_REFRESH), hInst, nullptr);
    ApplyFont(btnRefresh_, font_);

    btnTestAimp_ = CreateWindowExW(0, L"BUTTON", L"Test AIMP Switch",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
        padX + 135, y, 130, 26, hwnd_, reinterpret_cast<HMENU>(ID_BTN_TEST_AIMP), hInst, nullptr);
    ApplyFont(btnTestAimp_, font_);

    btnTestSystem_ = CreateWindowExW(0, L"BUTTON", L"Test System Switch",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
        padX + 275, y, 140, 26, hwnd_, reinterpret_cast<HMENU>(ID_BTN_TEST_SYSTEM), hInst, nullptr);
    ApplyFont(btnTestSystem_, font_);
    y += 38;

    // --- Usage note ---
    makeLabel(
        L"Hotkeys: Assign your two hotkeys in Preferences -> Hotkeys -> Audio Switcher.\r\n"
        L"Tip: Keep AIMP Playback -> Output set to \"WASAPI: Windows Default\" for AIMP-only switching.",
        padX, y, contentW, 44);

    PopulateDevices();
    LoadFromConfig();

    return hwnd_;
}

void WINAPI OptionsFrame::DestroyFrame() {
    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
    if (font_) {
        DeleteObject(font_);
        font_ = nullptr;
    }
}

void WINAPI OptionsFrame::Notification(int ID) {
    switch (ID) {
        case AIMP_SERVICE_OPTIONSDIALOG_NOTIFICATION_LOAD:
            PopulateDevices();
            LoadFromConfig();
            break;
        case AIMP_SERVICE_OPTIONSDIALOG_NOTIFICATION_SAVE:
            SaveToConfig();
            break;
        default:
            break;
    }
}

LRESULT CALLBACK OptionsFrame::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    OptionsFrame* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = static_cast<OptionsFrame*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<OptionsFrame*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }

    if (self) {
        return self->HandleMessage(hwnd, msg, wParam, lParam);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT OptionsFrame::HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_COMMAND: {
            const int ctrlId = LOWORD(wParam);
            const int code = HIWORD(wParam);

            if (ctrlId == ID_BTN_REFRESH && code == BN_CLICKED) {
                SaveToConfig();
                PopulateDevices();
                LoadFromConfig();
                return 0;
            }
            if (ctrlId == ID_BTN_TEST_AIMP && code == BN_CLICKED) {
                SaveToConfig();
                if (plugin_) plugin_->ToggleAimpOutput();
                return 0;
            }
            if (ctrlId == ID_BTN_TEST_SYSTEM && code == BN_CLICKED) {
                SaveToConfig();
                if (plugin_) plugin_->ToggleSystemOutput();
                return 0;
            }

            if (!loading_) {
                if ((ctrlId == ID_COMBO_HEADPHONES || ctrlId == ID_COMBO_SPEAKER) && code == CBN_SELCHANGE) {
                    NotifyModified();
                } else if ((ctrlId == ID_CHK_HEADPHONES_VOL || ctrlId == ID_CHK_SPEAKER_VOL ||
                            ctrlId == ID_CHK_WIN_VOL || ctrlId == ID_CHK_AIMP_VOL) && code == BN_CLICKED) {
                    UpdateVolumeLabels();
                    NotifyModified();
                }
            }
            return 0;
        }
        case WM_HSCROLL: {
            if (!loading_) {
                UpdateVolumeLabels();
                NotifyModified();
            }
            return 0;
        }
        case WM_CTLCOLORSTATIC: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            SetBkMode(hdc, TRANSPARENT);
            return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_WINDOW));
        }
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void OptionsFrame::PopulateDevices() {
    devices_ = AudioEngine::EnumerateOutputDevices();

    auto fillCombo = [&](HWND combo) {
        if (!combo) return;
        SendMessageW(combo, CB_RESETCONTENT, 0, 0);
        SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"(Not selected)"));
        for (const auto& dev : devices_) {
            SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(dev.friendlyName.c_str()));
        }
        SendMessageW(combo, CB_SETCURSEL, 0, 0);
    };

    fillCombo(comboHeadphones_);
    fillCombo(comboSpeaker_);
}

void OptionsFrame::LoadFromConfig() {
    if (!plugin_) return;
    loading_ = true;

    const PluginConfig& cfg = plugin_->GetConfig();

    auto selectById = [&](HWND combo, const std::wstring& targetId) {
        if (!combo) return;
        int selIndex = 0;
        for (size_t i = 0; i < devices_.size(); ++i) {
            if (AudioEngine::DeviceIdMatches(devices_[i].id, targetId)) {
                selIndex = static_cast<int>(i) + 1;
                break;
            }
        }
        SendMessageW(combo, CB_SETCURSEL, static_cast<WPARAM>(selIndex), 0);
    };

    selectById(comboHeadphones_, cfg.headphonesDeviceId);
    selectById(comboSpeaker_, cfg.speakerDeviceId);

    SendMessageW(chkHeadphonesVol_, BM_SETCHECK, cfg.applyHeadphonesVolume ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(sliderHeadphonesVol_, TBM_SETPOS, TRUE, cfg.headphonesVolume);

    SendMessageW(chkSpeakerVol_, BM_SETCHECK, cfg.applySpeakerVolume ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(sliderSpeakerVol_, TBM_SETPOS, TRUE, cfg.speakerVolume);

    SendMessageW(chkWinVol_, BM_SETCHECK, cfg.applyToWindowsEndpoint ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chkAimpVol_, BM_SETCHECK, cfg.applyToAimpVolume ? BST_CHECKED : BST_UNCHECKED, 0);

    UpdateVolumeLabels();
    loading_ = false;
}

void OptionsFrame::SaveToConfig() {
    if (!plugin_) return;
    PluginConfig& cfg = plugin_->GetConfigMutable();

    auto readComboId = [&](HWND combo) -> std::wstring {
        if (!combo) return L"";
        LRESULT sel = SendMessageW(combo, CB_GETCURSEL, 0, 0);
        if (sel > 0 && static_cast<size_t>(sel - 1) < devices_.size()) {
            return devices_[static_cast<size_t>(sel - 1)].id;
        }
        return L"";
    };

    cfg.headphonesDeviceId     = readComboId(comboHeadphones_);
    cfg.speakerDeviceId        = readComboId(comboSpeaker_);
    cfg.applyHeadphonesVolume  = (SendMessageW(chkHeadphonesVol_, BM_GETCHECK, 0, 0) == BST_CHECKED);
    cfg.headphonesVolume       = static_cast<int>(SendMessageW(sliderHeadphonesVol_, TBM_GETPOS, 0, 0));
    cfg.applySpeakerVolume     = (SendMessageW(chkSpeakerVol_, BM_GETCHECK, 0, 0) == BST_CHECKED);
    cfg.speakerVolume          = static_cast<int>(SendMessageW(sliderSpeakerVol_, TBM_GETPOS, 0, 0));
    cfg.applyToWindowsEndpoint = (SendMessageW(chkWinVol_, BM_GETCHECK, 0, 0) == BST_CHECKED);
    cfg.applyToAimpVolume      = (SendMessageW(chkAimpVol_, BM_GETCHECK, 0, 0) == BST_CHECKED);

    cfg.Save(core_);
}

void OptionsFrame::NotifyModified() {
    if (!core_) return;
    ComPtr<IAIMPServiceOptionsDialog> dlg;
    if (SUCCEEDED(core_->QueryInterface(IID_IAIMPServiceOptionsDialog, dlg.PutVoid())) && dlg) {
        dlg->FrameModified(this);
    }
}

void OptionsFrame::UpdateVolumeLabels() {
    if (sliderHeadphonesVol_ && lblHeadphonesVol_) {
        int vol = static_cast<int>(SendMessageW(sliderHeadphonesVol_, TBM_GETPOS, 0, 0));
        std::wstring text = std::to_wstring(vol) + L"%";
        SetWindowTextW(lblHeadphonesVol_, text.c_str());
        bool enabled = (SendMessageW(chkHeadphonesVol_, BM_GETCHECK, 0, 0) == BST_CHECKED);
        EnableWindow(sliderHeadphonesVol_, enabled ? TRUE : FALSE);
    }
    if (sliderSpeakerVol_ && lblSpeakerVol_) {
        int vol = static_cast<int>(SendMessageW(sliderSpeakerVol_, TBM_GETPOS, 0, 0));
        std::wstring text = std::to_wstring(vol) + L"%";
        SetWindowTextW(lblSpeakerVol_, text.c_str());
        bool enabled = (SendMessageW(chkSpeakerVol_, BM_GETCHECK, 0, 0) == BST_CHECKED);
        EnableWindow(sliderSpeakerVol_, enabled ? TRUE : FALSE);
    }
}
