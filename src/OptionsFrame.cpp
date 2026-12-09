#include "OptionsFrame.h"
#include "Plugin.h"

#include <commctrl.h>
#include <uxtheme.h>
#include <string>

namespace {

constexpr wchar_t kOptionsClassName[] = L"AimpAudioSwitcherOptionsFrameClass";

enum ControlId : int {
    ID_COMBO_HEADPHONES       = 1001,
    ID_COMBO_SPEAKER          = 1002,

    ID_CHK_HEADPHONES_VOL     = 1011,
    ID_LBL_CHK_HEADPHONES_VOL = 1012,
    ID_SLD_HEADPHONES_VOL     = 1013,
    ID_LBL_HEADPHONES_VOL     = 1014,

    ID_CHK_SPEAKER_VOL        = 1021,
    ID_LBL_CHK_SPEAKER_VOL    = 1022,
    ID_SLD_SPEAKER_VOL        = 1023,
    ID_LBL_SPEAKER_VOL        = 1024,

    ID_CHK_WIN_VOL            = 1031,
    ID_LBL_CHK_WIN_VOL        = 1032,
    ID_CHK_AIMP_VOL           = 1033,
    ID_LBL_CHK_AIMP_VOL       = 1034,

    ID_HK_AIMP                = 1041,
    ID_BTN_CLEAR_HK_AIMP      = 1042,
    ID_HK_SYSTEM              = 1043,
    ID_BTN_CLEAR_HK_SYSTEM    = 1044,
    ID_LBL_HK_STATUS          = 1045,

    ID_BTN_REFRESH            = 1051,
    ID_BTN_TEST_AIMP          = 1052,
    ID_BTN_TEST_SYSTEM        = 1053,

    ID_LBL_TIP                = 1061,
};

bool IsWindowsDarkModeEnabled() {
    DWORD value = 1;
    DWORD size = sizeof(value);
    if (RegGetValueW(
            HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
            L"AppsUseLightTheme",
            RRF_RT_REG_DWORD,
            nullptr,
            &value,
            &size) == ERROR_SUCCESS) {
        return value == 0;
    }
    return false;
}

bool SampleParentBackgroundColor(HWND parentWnd, COLORREF& outColor) {
    if (!parentWnd || !IsWindow(parentWnd)) return false;

    HDC screenDC = GetDC(parentWnd);
    if (!screenDC) return false;

    HDC memDC = CreateCompatibleDC(screenDC);
    HBITMAP bmp = CreateCompatibleBitmap(screenDC, 8, 8);
    if (!memDC || !bmp) {
        if (bmp) DeleteObject(bmp);
        if (memDC) DeleteDC(memDC);
        ReleaseDC(parentWnd, screenDC);
        return false;
    }

    HGDIOBJ oldBmp = SelectObject(memDC, bmp);
    constexpr COLORREF kSentinel = RGB(255, 0, 255);
    HBRUSH sentinelBrush = CreateSolidBrush(kSentinel);
    RECT rc{ 0, 0, 8, 8 };
    FillRect(memDC, &rc, sentinelBrush);
    DeleteObject(sentinelBrush);

    SendMessageW(parentWnd, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(memDC), PRF_ERASEBKGND | PRF_CLIENT);
    COLORREF sampled = GetPixel(memDC, 4, 4);

    SelectObject(memDC, oldBmp);
    DeleteObject(bmp);
    DeleteDC(memDC);
    ReleaseDC(parentWnd, screenDC);

    if (sampled != CLR_INVALID && sampled != kSentinel) {
        outColor = sampled;
        return true;
    }
    return false;
}

UINT QueryWindowDpi(HWND hwnd) {
    using FnGetDpiForWindow = UINT(WINAPI*)(HWND);
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (user32) {
        auto fn = reinterpret_cast<FnGetDpiForWindow>(GetProcAddress(user32, "GetDpiForWindow"));
        if (fn && hwnd) {
            UINT d = fn(hwnd);
            if (d >= 96) return d;
        }
    }
    HDC hdc = GetDC(hwnd);
    UINT d = hdc ? static_cast<UINT>(GetDeviceCaps(hdc, LOGPIXELSY)) : 96;
    if (hdc) ReleaseDC(hwnd, hdc);
    return d >= 96 ? d : 96;
}

void ApplyFont(HWND hwnd, HFONT font) {
    if (hwnd && font) {
        SendMessageW(hwnd, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    }
}

void ToggleCheckbox(HWND chk) {
    if (!chk) return;
    LRESULT state = SendMessageW(chk, BM_GETCHECK, 0, 0);
    SendMessageW(chk, BM_SETCHECK, (state == BST_CHECKED) ? BST_UNCHECKED : BST_CHECKED, 0);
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

int OptionsFrame::Scale(int px) const {
    return MulDiv(px, static_cast<int>(dpi_), 96);
}

void OptionsFrame::DetectTheme(HWND parentWnd) {
    COLORREF sampled = RGB(243, 243, 243);
    if (SampleParentBackgroundColor(parentWnd, sampled)) {
        bgColor_ = sampled;
    } else {
        bool winDark = IsWindowsDarkModeEnabled();
        bgColor_ = winDark ? RGB(38, 38, 38) : RGB(243, 243, 243);
    }

    int r = GetRValue(bgColor_);
    int g = GetGValue(bgColor_);
    int b = GetBValue(bgColor_);
    int lum = (299 * r + 587 * g + 114 * b) / 1000;
    isDark_ = (lum < 128);

    if (isDark_) {
        textColor_ = RGB(236, 236, 236);
        mutedTextColor_ = RGB(162, 162, 162);
        dividerColor_ = RGB(74, 74, 74);
        inputBgColor_ = RGB(
            static_cast<BYTE>((r + 16 < 255) ? r + 16 : 255),
            static_cast<BYTE>((g + 16 < 255) ? g + 16 : 255),
            static_cast<BYTE>((b + 16 < 255) ? b + 16 : 255));
    } else {
        textColor_ = RGB(28, 28, 28);
        mutedTextColor_ = RGB(105, 105, 105);
        dividerColor_ = RGB(214, 214, 214);
        inputBgColor_ = RGB(255, 255, 255);
    }

    if (bgBrush_) DeleteObject(bgBrush_);
    if (inputBgBrush_) DeleteObject(inputBgBrush_);
    bgBrush_ = CreateSolidBrush(bgColor_);
    inputBgBrush_ = CreateSolidBrush(inputBgColor_);
}

void OptionsFrame::ApplyThemeToControl(HWND ctrl, bool isCombo) {
    if (!ctrl) return;
    if (isDark_) {
        SetWindowTheme(ctrl, isCombo ? L"DarkMode_CFD" : L"DarkMode_Explorer", nullptr);
    } else {
        SetWindowTheme(ctrl, L"Explorer", nullptr);
    }
}

HWND WINAPI OptionsFrame::CreateFrame(HWND ParentWnd) {
    INITCOMMONCONTROLSEX icc{};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_BAR_CLASSES | ICC_HOTKEY_CLASS | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icc);

    dpi_ = QueryWindowDpi(ParentWnd);
    DetectTheme(ParentWnd);

    HINSTANCE hInst = GetPluginInstance();
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &OptionsFrame::WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr; // Painted in WM_ERASEBKGND using exact AIMP bgBrush_
    wc.lpszClassName = kOptionsClassName;
    RegisterClassExW(&wc);

    RECT parentRect{};
    GetClientRect(ParentWnd, &parentRect);
    int width = (parentRect.right - parentRect.left) > 0 ? (parentRect.right - parentRect.left) : Scale(500);
    int height = (parentRect.bottom - parentRect.top) > 0 ? (parentRect.bottom - parentRect.top) : Scale(430);

    hwnd_ = CreateWindowExW(
        0, kOptionsClassName, L"",
        WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
        0, 0, width, height,
        ParentWnd, nullptr, hInst, this);

    if (!hwnd_) return nullptr;

    LOGFONTW lf{};
    lf.lfHeight = -MulDiv(9, static_cast<int>(dpi_), 72);
    lf.lfWeight = FW_NORMAL;
    lf.lfCharSet = DEFAULT_CHARSET;
    lf.lfQuality = CLEARTYPE_QUALITY;
    wcscpy_s(lf.lfFaceName, L"Segoe UI");
    font_ = CreateFontIndirectW(&lf);

    lf.lfWeight = FW_SEMIBOLD;
    boldFont_ = CreateFontIndirectW(&lf);

    auto makeLabel = [&](const wchar_t* text, int id = 0, DWORD extraStyle = 0) -> HWND {
        HWND ctrl = CreateWindowExW(0, L"STATIC", text,
            WS_CHILD | WS_VISIBLE | SS_LEFT | extraStyle,
            0, 0, 10, 10, hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), hInst, nullptr);
        ApplyFont(ctrl, font_);
        return ctrl;
    };

    auto makeCheckbox = [&](int chkId, int lblId, const wchar_t* text, HWND& outChk, HWND& outLbl) {
        outChk = CreateWindowExW(0, L"BUTTON", L"",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
            0, 0, 16, 16, hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(chkId)), hInst, nullptr);
        ApplyThemeToControl(outChk, false);
        outLbl = makeLabel(text, lblId, SS_NOTIFY);
    };

    // --- Section 1: Output Devices ---
    lblHeadphones_ = makeLabel(L"Headphones (Device A):");
    comboHeadphones_ = CreateWindowExW(0, L"COMBOBOX", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
        0, 0, 10, 220, hwnd_, reinterpret_cast<HMENU>(ID_COMBO_HEADPHONES), hInst, nullptr);
    ApplyFont(comboHeadphones_, font_);
    ApplyThemeToControl(comboHeadphones_, true);

    lblSpeaker_ = makeLabel(L"Bluetooth Speaker (Device B):");
    comboSpeaker_ = CreateWindowExW(0, L"COMBOBOX", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
        0, 0, 10, 220, hwnd_, reinterpret_cast<HMENU>(ID_COMBO_SPEAKER), hInst, nullptr);
    ApplyFont(comboSpeaker_, font_);
    ApplyThemeToControl(comboSpeaker_, true);

    // --- Section 2: Safe Volume Protection ---
    makeCheckbox(ID_CHK_HEADPHONES_VOL, ID_LBL_CHK_HEADPHONES_VOL,
        L"Headphones safe volume:", chkHeadphonesVol_, lblChkHeadphonesVol_);
    sliderHeadphonesVol_ = CreateWindowExW(0, TRACKBAR_CLASSW, L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | TBS_HORZ | TBS_AUTOTICKS,
        0, 0, 10, 24, hwnd_, reinterpret_cast<HMENU>(ID_SLD_HEADPHONES_VOL), hInst, nullptr);
    SendMessageW(sliderHeadphonesVol_, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
    SendMessageW(sliderHeadphonesVol_, TBM_SETTICFREQ, 10, 0);
    ApplyThemeToControl(sliderHeadphonesVol_, false);
    lblHeadphonesVol_ = makeLabel(L"25%", ID_LBL_HEADPHONES_VOL, SS_RIGHT);

    makeCheckbox(ID_CHK_SPEAKER_VOL, ID_LBL_CHK_SPEAKER_VOL,
        L"BT Speaker safe volume:", chkSpeakerVol_, lblChkSpeakerVol_);
    sliderSpeakerVol_ = CreateWindowExW(0, TRACKBAR_CLASSW, L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | TBS_HORZ | TBS_AUTOTICKS,
        0, 0, 10, 24, hwnd_, reinterpret_cast<HMENU>(ID_SLD_SPEAKER_VOL), hInst, nullptr);
    SendMessageW(sliderSpeakerVol_, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
    SendMessageW(sliderSpeakerVol_, TBM_SETTICFREQ, 10, 0);
    ApplyThemeToControl(sliderSpeakerVol_, false);
    lblSpeakerVol_ = makeLabel(L"50%", ID_LBL_SPEAKER_VOL, SS_RIGHT);

    makeCheckbox(ID_CHK_WIN_VOL, ID_LBL_CHK_WIN_VOL,
        L"Set Windows device master volume before switching (recommended)", chkWinVol_, lblChkWinVol_);
    makeCheckbox(ID_CHK_AIMP_VOL, ID_LBL_CHK_AIMP_VOL,
        L"Also set AIMP internal player volume", chkAimpVol_, lblChkAimpVol_);

    // --- Section 3: Global Hotkeys (Works Anywhere) ---
    lblHkAimp_ = makeLabel(L"Toggle AIMP only:");
    hkAimp_ = CreateWindowExW(WS_EX_CLIENTEDGE, HOTKEY_CLASSW, L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP,
        0, 0, 10, 22, hwnd_, reinterpret_cast<HMENU>(ID_HK_AIMP), hInst, nullptr);
    ApplyFont(hkAimp_, font_);
    ApplyThemeToControl(hkAimp_, false);

    btnClearHkAimp_ = CreateWindowExW(0, L"BUTTON", L"Clear",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
        0, 0, 56, 22, hwnd_, reinterpret_cast<HMENU>(ID_BTN_CLEAR_HK_AIMP), hInst, nullptr);
    ApplyFont(btnClearHkAimp_, font_);
    ApplyThemeToControl(btnClearHkAimp_, false);

    lblHkSystem_ = makeLabel(L"Toggle ALL system:");
    hkSystem_ = CreateWindowExW(WS_EX_CLIENTEDGE, HOTKEY_CLASSW, L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP,
        0, 0, 10, 22, hwnd_, reinterpret_cast<HMENU>(ID_HK_SYSTEM), hInst, nullptr);
    ApplyFont(hkSystem_, font_);
    ApplyThemeToControl(hkSystem_, false);

    btnClearHkSystem_ = CreateWindowExW(0, L"BUTTON", L"Clear",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
        0, 0, 56, 22, hwnd_, reinterpret_cast<HMENU>(ID_BTN_CLEAR_HK_SYSTEM), hInst, nullptr);
    ApplyFont(btnClearHkSystem_, font_);
    ApplyThemeToControl(btnClearHkSystem_, false);

    lblHkStatus_ = makeLabel(
        L"Click a box above and press a key combo (e.g. Ctrl+Alt+1). Works even when AIMP is unfocused.",
        ID_LBL_HK_STATUS);

    // --- Action buttons ---
    btnRefresh_ = CreateWindowExW(0, L"BUTTON", L"Refresh Devices",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
        0, 0, 118, 26, hwnd_, reinterpret_cast<HMENU>(ID_BTN_REFRESH), hInst, nullptr);
    ApplyFont(btnRefresh_, font_);
    ApplyThemeToControl(btnRefresh_, false);

    btnTestAimp_ = CreateWindowExW(0, L"BUTTON", L"Test AIMP Switch",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
        0, 0, 126, 26, hwnd_, reinterpret_cast<HMENU>(ID_BTN_TEST_AIMP), hInst, nullptr);
    ApplyFont(btnTestAimp_, font_);
    ApplyThemeToControl(btnTestAimp_, false);

    btnTestSystem_ = CreateWindowExW(0, L"BUTTON", L"Test System Switch",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
        0, 0, 134, 26, hwnd_, reinterpret_cast<HMENU>(ID_BTN_TEST_SYSTEM), hInst, nullptr);
    ApplyFont(btnTestSystem_, font_);
    ApplyThemeToControl(btnTestSystem_, false);

    lblTip_ = makeLabel(
        L"Tip: Keep AIMP Playback -> Output on \"WASAPI: Windows Default\" for AIMP-only switching.",
        ID_LBL_TIP);

    LayoutControls(width);
    PopulateDevices();
    LoadFromConfig();

    return hwnd_;
}

void OptionsFrame::LayoutControls(int clientWidth) {
    if (!hwnd_) return;

    const int padX = Scale(14);
    const int contentW = (clientWidth > Scale(320)) ? (clientWidth - padX * 2) : Scale(440);
    const int labelColW = Scale(165);
    const int clearBtnW = Scale(58);
    const int gap = Scale(8);
    int y = Scale(10);

    // Section 1: Output Devices
    secDevicesY_ = y;
    y += Scale(24);

    MoveWindow(lblHeadphones_, padX, y + Scale(3), labelColW, Scale(18), TRUE);
    MoveWindow(comboHeadphones_, padX + labelColW + gap, y, contentW - labelColW - gap, Scale(220), TRUE);
    y += Scale(28);

    MoveWindow(lblSpeaker_, padX, y + Scale(3), labelColW, Scale(18), TRUE);
    MoveWindow(comboSpeaker_, padX + labelColW + gap, y, contentW - labelColW - gap, Scale(220), TRUE);
    y += Scale(34);

    // Section 2: Safe Volume Protection
    secVolumeY_ = y;
    y += Scale(24);

    const int chkW = Scale(16);
    const int volPctW = Scale(38);
    const int volSliderX = padX + labelColW + gap;
    const int volSliderW = contentW - labelColW - gap - volPctW - gap;

    MoveWindow(chkHeadphonesVol_, padX, y + Scale(4), chkW, chkW, TRUE);
    MoveWindow(lblChkHeadphonesVol_, padX + chkW + Scale(6), y + Scale(4), labelColW - chkW - Scale(6), Scale(18), TRUE);
    MoveWindow(sliderHeadphonesVol_, volSliderX, y, volSliderW, Scale(24), TRUE);
    MoveWindow(lblHeadphonesVol_, padX + contentW - volPctW, y + Scale(4), volPctW, Scale(18), TRUE);
    y += Scale(28);

    MoveWindow(chkSpeakerVol_, padX, y + Scale(4), chkW, chkW, TRUE);
    MoveWindow(lblChkSpeakerVol_, padX + chkW + Scale(6), y + Scale(4), labelColW - chkW - Scale(6), Scale(18), TRUE);
    MoveWindow(sliderSpeakerVol_, volSliderX, y, volSliderW, Scale(24), TRUE);
    MoveWindow(lblSpeakerVol_, padX + contentW - volPctW, y + Scale(4), volPctW, Scale(18), TRUE);
    y += Scale(30);

    MoveWindow(chkWinVol_, padX, y + Scale(1), chkW, chkW, TRUE);
    MoveWindow(lblChkWinVol_, padX + chkW + Scale(6), y + Scale(1), contentW - chkW - Scale(6), Scale(18), TRUE);
    y += Scale(22);

    MoveWindow(chkAimpVol_, padX, y + Scale(1), chkW, chkW, TRUE);
    MoveWindow(lblChkAimpVol_, padX + chkW + Scale(6), y + Scale(1), contentW - chkW - Scale(6), Scale(18), TRUE);
    y += Scale(28);

    // Section 3: Global Hotkeys
    secHotkeysY_ = y;
    y += Scale(24);

    const int hkX = padX + labelColW + gap;
    const int hkW = contentW - labelColW - gap - clearBtnW - gap;

    MoveWindow(lblHkAimp_, padX, y + Scale(3), labelColW, Scale(18), TRUE);
    MoveWindow(hkAimp_, hkX, y, hkW, Scale(23), TRUE);
    MoveWindow(btnClearHkAimp_, padX + contentW - clearBtnW, y, clearBtnW, Scale(23), TRUE);
    y += Scale(28);

    MoveWindow(lblHkSystem_, padX, y + Scale(3), labelColW, Scale(18), TRUE);
    MoveWindow(hkSystem_, hkX, y, hkW, Scale(23), TRUE);
    MoveWindow(btnClearHkSystem_, padX + contentW - clearBtnW, y, clearBtnW, Scale(23), TRUE);
    y += Scale(26);

    MoveWindow(lblHkStatus_, padX, y, contentW, Scale(30), TRUE);
    y += Scale(34);

    // Action buttons
    const int btnH = Scale(26);
    const int btnW1 = Scale(115);
    const int btnW2 = Scale(122);
    const int btnW3 = Scale(132);

    MoveWindow(btnRefresh_, padX, y, btnW1, btnH, TRUE);
    MoveWindow(btnTestAimp_, padX + btnW1 + gap, y, btnW2, btnH, TRUE);
    MoveWindow(btnTestSystem_, padX + btnW1 + gap + btnW2 + gap, y, btnW3, btnH, TRUE);
    y += Scale(34);

    MoveWindow(lblTip_, padX, y, contentW, Scale(22), TRUE);

    InvalidateRect(hwnd_, nullptr, TRUE);
}

void WINAPI OptionsFrame::DestroyFrame() {
    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
    if (font_) { DeleteObject(font_); font_ = nullptr; }
    if (boldFont_) { DeleteObject(boldFont_); boldFont_ = nullptr; }
    if (bgBrush_) { DeleteObject(bgBrush_); bgBrush_ = nullptr; }
    if (inputBgBrush_) { DeleteObject(inputBgBrush_); inputBgBrush_ = nullptr; }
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
        case WM_SIZE: {
            LayoutControls(LOWORD(lParam));
            return 0;
        }
        case WM_ERASEBKGND: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            RECT rc{};
            GetClientRect(hwnd, &rc);
            FillRect(hdc, &rc, bgBrush_ ? bgBrush_ : GetSysColorBrush(COLOR_WINDOW));
            return 1;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd, &ps);

            RECT clientRc{};
            GetClientRect(hwnd, &clientRc);
            const int padX = Scale(14);
            const int rightX = clientRc.right - padX;

            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, textColor_);
            HGDIOBJ oldFont = SelectObject(hdc, boldFont_ ? boldFont_ : font_);
            HPEN pen = CreatePen(PS_SOLID, 1, dividerColor_);
            HGDIOBJ oldPen = SelectObject(hdc, pen);

            auto drawSection = [&](const wchar_t* title, int yTop) {
                SIZE sz{};
                GetTextExtentPoint32W(hdc, title, static_cast<int>(wcslen(title)), &sz);
                TextOutW(hdc, padX, yTop, title, static_cast<int>(wcslen(title)));

                int lineY = yTop + sz.cy / 2 + 1;
                int lineStartX = padX + sz.cx + Scale(10);
                if (lineStartX < rightX) {
                    MoveToEx(hdc, lineStartX, lineY, nullptr);
                    LineTo(hdc, rightX, lineY);
                }
            };

            drawSection(L"Output Devices", secDevicesY_);
            drawSection(L"Safe Volume Protection", secVolumeY_);
            drawSection(L"Global Hotkeys (Works Anywhere)", secHotkeysY_);

            SelectObject(hdc, oldPen);
            DeleteObject(pen);
            SelectObject(hdc, oldFont);

            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_COMMAND: {
            const int ctrlId = LOWORD(wParam);
            const int code = HIWORD(wParam);

            // Clickable checkbox labels
            if (code == STN_CLICKED) {
                if (ctrlId == ID_LBL_CHK_HEADPHONES_VOL) {
                    ToggleCheckbox(chkHeadphonesVol_);
                    UpdateVolumeLabels();
                    NotifyModified();
                    return 0;
                }
                if (ctrlId == ID_LBL_CHK_SPEAKER_VOL) {
                    ToggleCheckbox(chkSpeakerVol_);
                    UpdateVolumeLabels();
                    NotifyModified();
                    return 0;
                }
                if (ctrlId == ID_LBL_CHK_WIN_VOL) {
                    ToggleCheckbox(chkWinVol_);
                    NotifyModified();
                    return 0;
                }
                if (ctrlId == ID_LBL_CHK_AIMP_VOL) {
                    ToggleCheckbox(chkAimpVol_);
                    NotifyModified();
                    return 0;
                }
            }

            if (ctrlId == ID_BTN_CLEAR_HK_AIMP && code == BN_CLICKED) {
                SendMessageW(hkAimp_, HKM_SETHOTKEY, 0, 0);
                NotifyModified();
                return 0;
            }
            if (ctrlId == ID_BTN_CLEAR_HK_SYSTEM && code == BN_CLICKED) {
                SendMessageW(hkSystem_, HKM_SETHOTKEY, 0, 0);
                NotifyModified();
                return 0;
            }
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
                } else if ((ctrlId == ID_HK_AIMP || ctrlId == ID_HK_SYSTEM) && code == EN_CHANGE) {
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
            HWND ctrl = reinterpret_cast<HWND>(lParam);
            int id = GetDlgCtrlID(ctrl);
            SetBkMode(hdc, TRANSPARENT);
            SetBkColor(hdc, bgColor_);
            if (id == ID_LBL_HK_STATUS || id == ID_LBL_TIP) {
                SetTextColor(hdc, mutedTextColor_);
            } else {
                SetTextColor(hdc, textColor_);
            }
            return reinterpret_cast<LRESULT>(bgBrush_ ? bgBrush_ : GetSysColorBrush(COLOR_WINDOW));
        }
        case WM_CTLCOLORBTN: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            SetBkMode(hdc, TRANSPARENT);
            SetBkColor(hdc, bgColor_);
            SetTextColor(hdc, textColor_);
            return reinterpret_cast<LRESULT>(bgBrush_ ? bgBrush_ : GetSysColorBrush(COLOR_WINDOW));
        }
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            SetBkColor(hdc, inputBgColor_);
            SetTextColor(hdc, textColor_);
            return reinterpret_cast<LRESULT>(inputBgBrush_ ? inputBgBrush_ : GetSysColorBrush(COLOR_WINDOW));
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

    SendMessageW(hkAimp_, HKM_SETHOTKEY, cfg.aimpGlobalHotkey, 0);
    SendMessageW(hkSystem_, HKM_SETHOTKEY, cfg.systemGlobalHotkey, 0);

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
    cfg.aimpGlobalHotkey       = static_cast<WORD>(SendMessageW(hkAimp_, HKM_GETHOTKEY, 0, 0) & 0xFFFF);
    cfg.systemGlobalHotkey     = static_cast<WORD>(SendMessageW(hkSystem_, HKM_GETHOTKEY, 0, 0) & 0xFFFF);

    cfg.Save(core_);

    bool aimpOk = true;
    bool systemOk = true;
    plugin_->ApplyGlobalHotkeys(&aimpOk, &systemOk);
    UpdateHotkeyStatus(aimpOk, systemOk);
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

void OptionsFrame::UpdateHotkeyStatus(bool aimpOk, bool systemOk) {
    if (!lblHkStatus_) return;
    if (!aimpOk && !systemOk) {
        SetWindowTextW(lblHkStatus_, L"Warning: Both hotkeys are already in use by another app. Try different combos.");
    } else if (!aimpOk) {
        SetWindowTextW(lblHkStatus_, L"Warning: AIMP-only hotkey is already in use by another app. Try another combo.");
    } else if (!systemOk) {
        SetWindowTextW(lblHkStatus_, L"Warning: System-wide hotkey is already in use by another app. Try another combo.");
    } else {
        SetWindowTextW(lblHkStatus_, L"Global hotkeys active — work anywhere in Windows, even when AIMP is unfocused.");
    }
}
