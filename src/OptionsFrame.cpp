#include "OptionsFrame.h"
#include "Plugin.h"

#include <commctrl.h>
#include <uxtheme.h>
#include <algorithm>
#include <cwctype>
#include <string>

namespace {

constexpr wchar_t kOptionsClassName[]   = L"AimpAudioSwitcherOptionsFrameClass";
constexpr wchar_t kHotkeyBoxClassName[] = L"AimpAudioSwitcherHotkeyBoxClass";

enum ControlId : int {
    ID_COMBO_HEADPHONES            = 1001,
    ID_COMBO_SPEAKER               = 1002,

    ID_CHK_WIN_VOL                 = 1010,
    ID_LBL_CHK_WIN_VOL             = 1011,

    ID_CHK_HEADPHONES_VOL          = 1012,
    ID_LBL_CHK_HEADPHONES_VOL      = 1013,
    ID_SLD_HEADPHONES_VOL          = 1014,
    ID_LBL_HEADPHONES_VOL          = 1015,

    ID_CHK_SPEAKER_VOL             = 1021,
    ID_LBL_CHK_SPEAKER_VOL         = 1022,
    ID_SLD_SPEAKER_VOL             = 1023,
    ID_LBL_SPEAKER_VOL             = 1024,

    ID_CHK_AIMP_VOL                = 1031,
    ID_LBL_CHK_AIMP_VOL            = 1032,

    ID_LBL_AIMP_HEADPHONES_TEXT    = 1033,
    ID_SLD_AIMP_HEADPHONES_VOL     = 1034,
    ID_LBL_AIMP_HEADPHONES_VOL     = 1035,

    ID_LBL_AIMP_SPEAKER_TEXT       = 1036,
    ID_SLD_AIMP_SPEAKER_VOL        = 1037,
    ID_LBL_AIMP_SPEAKER_VOL        = 1038,

    ID_HK_AIMP                     = 1041,
    ID_BTN_CLEAR_HK_AIMP           = 1042,
    ID_HK_SYSTEM                   = 1043,
    ID_BTN_CLEAR_HK_SYSTEM         = 1044,
    ID_LBL_HK_STATUS               = 1045,

    ID_BTN_REFRESH                 = 1051,
    ID_BTN_TEST_AIMP               = 1052,
    ID_BTN_TEST_SYSTEM             = 1053,

    ID_LBL_TIP                     = 1061,
};

bool IsModifierVk(UINT vk) {
    switch (vk) {
        case VK_SHIFT:
        case VK_CONTROL:
        case VK_MENU:
        case VK_LSHIFT:
        case VK_RSHIFT:
        case VK_LCONTROL:
        case VK_RCONTROL:
        case VK_LMENU:
        case VK_RMENU:
        case VK_LWIN:
        case VK_RWIN:
            return true;
        default:
            return false;
    }
}

std::wstring FormatVirtualKeyName(BYTE vk, BYTE mods) {
    if (vk == 0) return L"";

    if (vk >= '0' && vk <= '9') return std::wstring(1, static_cast<wchar_t>(vk));
    if (vk >= 'A' && vk <= 'Z') return std::wstring(1, static_cast<wchar_t>(vk));
    if (vk >= VK_F1 && vk <= VK_F24) return L"F" + std::to_wstring(vk - VK_F1 + 1);
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) return L"Numpad " + std::to_wstring(vk - VK_NUMPAD0);

    switch (vk) {
        case VK_BACK:               return L"Backspace";
        case VK_TAB:                return L"Tab";
        case VK_RETURN:             return L"Enter";
        case VK_PAUSE:              return L"Pause";
        case VK_CANCEL:             return L"Break";
        case VK_CAPITAL:            return L"Caps Lock";
        case VK_ESCAPE:             return L"Esc";
        case VK_SPACE:              return L"Space";
        case VK_PRIOR:              return L"Page Up";
        case VK_NEXT:               return L"Page Down";
        case VK_END:                return L"End";
        case VK_HOME:               return L"Home";
        case VK_LEFT:               return L"Left";
        case VK_UP:                 return L"Up";
        case VK_RIGHT:              return L"Right";
        case VK_DOWN:               return L"Down";
        case VK_SNAPSHOT:           return L"Print Screen";
        case VK_INSERT:             return L"Insert";
        case VK_DELETE:             return L"Delete";
        case VK_NUMLOCK:            return L"Num Lock";
        case VK_SCROLL:             return L"Scroll Lock";
        case VK_APPS:               return L"Menu";
        case VK_MULTIPLY:           return L"Numpad *";
        case VK_ADD:                return L"Numpad +";
        case VK_SEPARATOR:          return L"Numpad Sep";
        case VK_SUBTRACT:           return L"Numpad -";
        case VK_DECIMAL:            return L"Numpad .";
        case VK_DIVIDE:             return L"Numpad /";
        case VK_VOLUME_MUTE:        return L"Volume Mute";
        case VK_VOLUME_DOWN:        return L"Volume Down";
        case VK_VOLUME_UP:          return L"Volume Up";
        case VK_MEDIA_NEXT_TRACK:   return L"Media Next";
        case VK_MEDIA_PREV_TRACK:   return L"Media Prev";
        case VK_MEDIA_STOP:         return L"Media Stop";
        case VK_MEDIA_PLAY_PAUSE:   return L"Media Play/Pause";
        case VK_LAUNCH_MAIL:        return L"Launch Mail";
        case VK_LAUNCH_MEDIA_SELECT:return L"Launch Media";
        case VK_LAUNCH_APP1:        return L"Launch App 1";
        case VK_LAUNCH_APP2:        return L"Launch App 2";
        case VK_BROWSER_BACK:       return L"Browser Back";
        case VK_BROWSER_FORWARD:    return L"Browser Forward";
        case VK_BROWSER_REFRESH:    return L"Browser Refresh";
        case VK_BROWSER_STOP:       return L"Browser Stop";
        case VK_BROWSER_SEARCH:     return L"Browser Search";
        case VK_BROWSER_FAVORITES:  return L"Browser Favorites";
        case VK_BROWSER_HOME:       return L"Browser Home";
        default:                    break;
    }

    // Fallback 1: OS key name via scan code
    UINT scan = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    if (scan != 0) {
        LONG lParam = static_cast<LONG>(scan << 16);
        if (mods & HOTKEYF_EXT) {
            lParam |= (1 << 24);
        }
        wchar_t keyName[64]{};
        if (GetKeyNameTextW(lParam, keyName, 64) > 0 && keyName[0] != L'\0') {
            return std::wstring(keyName);
        }
    }

    // Fallback 2: Mapped printable character (handles OEM / localized keyboard keys)
    UINT ch = MapVirtualKeyW(vk, MAPVK_VK_TO_CHAR) & 0xFFFF;
    if (ch > 0x20 && std::iswprint(static_cast<wint_t>(ch))) {
        return std::wstring(1, static_cast<wchar_t>(ch));
    }

    // Fallback 3: Guaranteed readable hex key code
    static constexpr wchar_t kHex[] = L"0123456789ABCDEF";
    std::wstring hexStr = L"Key 0x";
    hexStr.push_back(kHex[(vk >> 4) & 0x0F]);
    hexStr.push_back(kHex[vk & 0x0F]);
    return hexStr;
}

std::wstring FormatHotkeyDisplay(WORD hotkey) {
    BYTE vk = LOBYTE(hotkey);
    BYTE mods = HIBYTE(hotkey);
    if (vk == 0) return L"None";

    std::wstring result;
    if (mods & HOTKEYF_CONTROL) result += L"Ctrl + ";
    if (mods & HOTKEYF_ALT)     result += L"Alt + ";
    if (mods & HOTKEYF_SHIFT)   result += L"Shift + ";
    result += FormatVirtualKeyName(vk, mods);
    return result;
}

std::wstring FormatHeldModifiersPreview() {
    std::wstring result;
    if (GetKeyState(VK_CONTROL) < 0) result += L"Ctrl + ";
    if (GetKeyState(VK_MENU) < 0)    result += L"Alt + ";
    if (GetKeyState(VK_SHIFT) < 0)   result += L"Shift + ";
    if (!result.empty()) {
        result += L"...";
    }
    return result;
}

struct HotkeyBoxState {
    OptionsFrame* owner = nullptr;
    WORD hotkey = 0;
    bool focused = false;
};

void CaptureHotkey(HWND hwnd, HotkeyBoxState* state, UINT vk, LPARAM lParam) {
    BYTE flags = 0;
    if (GetKeyState(VK_SHIFT) < 0)   flags |= HOTKEYF_SHIFT;
    if (GetKeyState(VK_CONTROL) < 0) flags |= HOTKEYF_CONTROL;
    if (GetKeyState(VK_MENU) < 0)    flags |= HOTKEYF_ALT;
    if ((lParam & (1 << 24)) != 0)   flags |= HOTKEYF_EXT;

    state->hotkey = MAKEWORD(static_cast<BYTE>(vk & 0xFF), flags);
    InvalidateRect(hwnd, nullptr, TRUE);

    HWND parent = GetParent(hwnd);
    if (parent) {
        SendMessageW(parent, WM_COMMAND,
            MAKEWPARAM(GetDlgCtrlID(hwnd), EN_CHANGE),
            reinterpret_cast<LPARAM>(hwnd));
    }
}

LRESULT CALLBACK HotkeyBoxWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* state = reinterpret_cast<HotkeyBoxState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));

    switch (msg) {
        case WM_NCCREATE: {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
            state = new HotkeyBoxState();
            state->owner = static_cast<OptionsFrame*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
            return TRUE;
        }
        case WM_NCDESTROY: {
            delete state;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            return 0;
        }
        case HKM_SETHOTKEY: {
            if (state) {
                state->hotkey = static_cast<WORD>(wParam & 0xFFFF);
                InvalidateRect(hwnd, nullptr, TRUE);
            }
            return 0;
        }
        case HKM_GETHOTKEY: {
            return state ? static_cast<LRESULT>(state->hotkey) : 0;
        }
        case WM_LBUTTONDOWN: {
            SetFocus(hwnd);
            return 0;
        }
        case WM_SETFOCUS: {
            if (state) {
                state->focused = true;
                InvalidateRect(hwnd, nullptr, TRUE);
            }
            return 0;
        }
        case WM_KILLFOCUS: {
            if (state) {
                state->focused = false;
                InvalidateRect(hwnd, nullptr, TRUE);
            }
            return 0;
        }
        case WM_GETDLGCODE: {
            if (lParam) {
                const auto* m = reinterpret_cast<const MSG*>(lParam);
                if (m->message == WM_KEYDOWN && m->wParam == VK_TAB &&
                    (GetKeyState(VK_CONTROL) >= 0) && (GetKeyState(VK_MENU) >= 0)) {
                    return 0;
                }
            }
            return DLGC_WANTALLKEYS;
        }
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN: {
            if (!state) return 0;
            UINT vk = static_cast<UINT>(wParam);

            // Allow bare Tab to move focus normally
            if (vk == VK_TAB && GetKeyState(VK_CONTROL) >= 0 && GetKeyState(VK_MENU) >= 0) {
                return DefWindowProcW(hwnd, msg, wParam, lParam);
            }

            // Bare Escape cancels focus without binding Esc accidentally
            if (vk == VK_ESCAPE && GetKeyState(VK_CONTROL) >= 0 &&
                GetKeyState(VK_MENU) >= 0 && GetKeyState(VK_SHIFT) >= 0) {
                SetFocus(GetParent(hwnd));
                return 0;
            }

            // Pure modifier key: repaint live modifier preview
            if (IsModifierVk(vk)) {
                InvalidateRect(hwnd, nullptr, TRUE);
                return 0;
            }

            CaptureHotkey(hwnd, state, vk, lParam);
            return 0;
        }
        case WM_KEYUP:
        case WM_SYSKEYUP: {
            if (!state) return 0;
            // Print Screen often arrives only as WM_KEYUP on Windows
            if (wParam == VK_SNAPSHOT) {
                CaptureHotkey(hwnd, state, VK_SNAPSHOT, lParam);
                return 0;
            }
            if (state->focused) {
                InvalidateRect(hwnd, nullptr, TRUE);
            }
            return 0;
        }
        case WM_CHAR:
        case WM_SYSCHAR: {
            return 0;
        }
        case WM_ERASEBKGND: {
            return 1;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd, &ps);

            RECT rc{};
            GetClientRect(hwnd, &rc);

            OptionsFrame* owner = state ? state->owner : nullptr;
            HBRUSH bgBrush = owner ? owner->GetInputBgBrush() : GetSysColorBrush(COLOR_WINDOW);
            COLORREF textColor = owner ? owner->GetTextColor() : GetSysColor(COLOR_WINDOWTEXT);
            COLORREF mutedColor = owner ? owner->GetMutedTextColor() : GetSysColor(COLOR_GRAYTEXT);
            COLORREF borderColor = (state && state->focused)
                ? RGB(0, 120, 215)
                : (owner ? owner->GetDividerColor() : GetSysColor(COLOR_WINDOWFRAME));

            FillRect(hdc, &rc, bgBrush ? bgBrush : GetSysColorBrush(COLOR_WINDOW));

            HPEN borderPen = CreatePen(PS_SOLID, 1, borderColor);
            HGDIOBJ oldPen = SelectObject(hdc, borderPen);
            HGDIOBJ oldBrush = SelectObject(hdc, GetStockObject(NULL_BRUSH));
            Rectangle(hdc, rc.left, rc.top, rc.right, rc.bottom);
            SelectObject(hdc, oldBrush);
            SelectObject(hdc, oldPen);
            DeleteObject(borderPen);

            std::wstring displayText;
            bool useMuted = false;

            if (state && state->focused) {
                std::wstring preview = FormatHeldModifiersPreview();
                if (!preview.empty()) {
                    displayText = preview;
                } else if (state->hotkey != 0) {
                    displayText = FormatHotkeyDisplay(state->hotkey);
                } else {
                    displayText = L"Press a key...";
                    useMuted = true;
                }
            } else if (state && state->hotkey != 0) {
                displayText = FormatHotkeyDisplay(state->hotkey);
            } else {
                displayText = L"None";
                useMuted = true;
            }

            int padX = owner ? owner->Scale(6) : 6;
            RECT textRc = rc;
            textRc.left += padX;
            textRc.right -= padX;

            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, useMuted ? mutedColor : textColor);
            HFONT font = owner ? owner->GetUiFont() : nullptr;
            HGDIOBJ oldFont = font ? SelectObject(hdc, font) : nullptr;

            DrawTextW(hdc, displayText.c_str(), static_cast<int>(displayText.size()),
                &textRc, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX | DT_END_ELLIPSIS);

            if (oldFont) SelectObject(hdc, oldFont);
            EndPaint(hwnd, &ps);
            return 0;
        }
        default:
            break;
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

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

HWND OptionsFrame::CreateHotkeyBox(int id, HINSTANCE hInst) {
    WNDCLASSEXW hkwc{};
    hkwc.cbSize = sizeof(hkwc);
    hkwc.lpfnWndProc = &HotkeyBoxWndProc;
    hkwc.hInstance = hInst;
    hkwc.hCursor = LoadCursorW(nullptr, IDC_IBEAM);
    hkwc.lpszClassName = kHotkeyBoxClassName;
    RegisterClassExW(&hkwc);

    return CreateWindowExW(
        0, kHotkeyBoxClassName, L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP,
        0, 0, 10, 22,
        hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), hInst, this);
}

HWND WINAPI OptionsFrame::CreateFrame(HWND ParentWnd) {
    INITCOMMONCONTROLSEX icc{};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_BAR_CLASSES | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icc);

    dpi_ = QueryWindowDpi(ParentWnd);
    DetectTheme(ParentWnd);
    scrollY_ = 0;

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
    int height = (parentRect.bottom - parentRect.top) > 0 ? (parentRect.bottom - parentRect.top) : Scale(450);

    hwnd_ = CreateWindowExW(
        0, kOptionsClassName, L"",
        WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_VSCROLL,
        0, 0, width, height,
        ParentWnd, nullptr, hInst, this);

    if (!hwnd_) return nullptr;
    ApplyThemeToControl(hwnd_, false);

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

    auto makeSlider = [&](int sldId) -> HWND {
        HWND sld = CreateWindowExW(0, TRACKBAR_CLASSW, L"",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | TBS_HORZ | TBS_AUTOTICKS,
            0, 0, 10, 22, hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(sldId)), hInst, nullptr);
        SendMessageW(sld, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
        SendMessageW(sld, TBM_SETTICFREQ, 10, 0);
        ApplyThemeToControl(sld, false);
        return sld;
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
    makeCheckbox(ID_CHK_WIN_VOL, ID_LBL_CHK_WIN_VOL,
        L"Set Windows device master volume before switching (recommended)", chkWinVol_, lblChkWinVol_);

    makeCheckbox(ID_CHK_HEADPHONES_VOL, ID_LBL_CHK_HEADPHONES_VOL,
        L"Headphones (Windows):", chkHeadphonesVol_, lblChkHeadphonesVol_);
    sliderHeadphonesVol_ = makeSlider(ID_SLD_HEADPHONES_VOL);
    lblHeadphonesVol_ = makeLabel(L"25%", ID_LBL_HEADPHONES_VOL, SS_RIGHT);

    makeCheckbox(ID_CHK_SPEAKER_VOL, ID_LBL_CHK_SPEAKER_VOL,
        L"BT Speaker (Windows):", chkSpeakerVol_, lblChkSpeakerVol_);
    sliderSpeakerVol_ = makeSlider(ID_SLD_SPEAKER_VOL);
    lblSpeakerVol_ = makeLabel(L"50%", ID_LBL_SPEAKER_VOL, SS_RIGHT);

    makeCheckbox(ID_CHK_AIMP_VOL, ID_LBL_CHK_AIMP_VOL,
        L"Also set AIMP internal player volume (applies to both hotkeys)", chkAimpVol_, lblChkAimpVol_);

    lblAimpHeadphonesVolText_ = makeLabel(L"Headphones (AIMP):", ID_LBL_AIMP_HEADPHONES_TEXT);
    sliderAimpHeadphonesVol_ = makeSlider(ID_SLD_AIMP_HEADPHONES_VOL);
    lblAimpHeadphonesVol_ = makeLabel(L"25%", ID_LBL_AIMP_HEADPHONES_VOL, SS_RIGHT);

    lblAimpSpeakerVolText_ = makeLabel(L"BT Speaker (AIMP):", ID_LBL_AIMP_SPEAKER_TEXT);
    sliderAimpSpeakerVol_ = makeSlider(ID_SLD_AIMP_SPEAKER_VOL);
    lblAimpSpeakerVol_ = makeLabel(L"50%", ID_LBL_AIMP_SPEAKER_VOL, SS_RIGHT);

    // --- Section 3: Global Hotkeys (Works Anywhere) ---
    lblHkAimp_ = makeLabel(L"Toggle AIMP only:");
    hkAimp_ = CreateHotkeyBox(ID_HK_AIMP, hInst);

    btnClearHkAimp_ = CreateWindowExW(0, L"BUTTON", L"Clear",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
        0, 0, 56, 22, hwnd_, reinterpret_cast<HMENU>(ID_BTN_CLEAR_HK_AIMP), hInst, nullptr);
    ApplyFont(btnClearHkAimp_, font_);
    ApplyThemeToControl(btnClearHkAimp_, false);

    lblHkSystem_ = makeLabel(L"Toggle System (not AIMP):");
    hkSystem_ = CreateHotkeyBox(ID_HK_SYSTEM, hInst);

    btnClearHkSystem_ = CreateWindowExW(0, L"BUTTON", L"Clear",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
        0, 0, 56, 22, hwnd_, reinterpret_cast<HMENU>(ID_BTN_CLEAR_HK_SYSTEM), hInst, nullptr);
    ApplyFont(btnClearHkSystem_, font_);
    ApplyThemeToControl(btnClearHkSystem_, false);

    lblHkStatus_ = makeLabel(
        L"Click a box and press any key combo. Works anywhere in Windows, even when AIMP is unfocused.",
        ID_LBL_HK_STATUS);

    // --- Action buttons ---
    btnRefresh_ = CreateWindowExW(0, L"BUTTON", L"Refresh Devices",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
        0, 0, 118, 25, hwnd_, reinterpret_cast<HMENU>(ID_BTN_REFRESH), hInst, nullptr);
    ApplyFont(btnRefresh_, font_);
    ApplyThemeToControl(btnRefresh_, false);

    btnTestAimp_ = CreateWindowExW(0, L"BUTTON", L"Test AIMP Switch",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
        0, 0, 126, 25, hwnd_, reinterpret_cast<HMENU>(ID_BTN_TEST_AIMP), hInst, nullptr);
    ApplyFont(btnTestAimp_, font_);
    ApplyThemeToControl(btnTestAimp_, false);

    btnTestSystem_ = CreateWindowExW(0, L"BUTTON", L"Test System Switch",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
        0, 0, 134, 25, hwnd_, reinterpret_cast<HMENU>(ID_BTN_TEST_SYSTEM), hInst, nullptr);
    ApplyFont(btnTestSystem_, font_);
    ApplyThemeToControl(btnTestSystem_, false);

    lblTip_ = makeLabel(
        L"Tip: Keep AIMP Playback -> Output on \"WASAPI: Windows Default\" for AIMP-only switching.",
        ID_LBL_TIP);

    LayoutControls(width, height);
    PopulateDevices();
    LoadFromConfig();

    return hwnd_;
}

void OptionsFrame::UpdateScrollBar(int clientHeight) {
    if (!hwnd_) return;
    int maxScroll = std::max(0, contentHeight_ - clientHeight);
    scrollY_ = std::clamp(scrollY_, 0, maxScroll);

    SCROLLINFO si{};
    si.cbSize = sizeof(si);
    si.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
    si.nMin = 0;
    si.nMax = std::max(0, contentHeight_ - 1);
    si.nPage = static_cast<UINT>(std::max(1, clientHeight));
    si.nPos = scrollY_;
    SetScrollInfo(hwnd_, SB_VERT, &si, TRUE);
    ShowScrollBar(hwnd_, SB_VERT, maxScroll > 0 ? TRUE : FALSE);
}

void OptionsFrame::LayoutControls(int clientWidth, int clientHeight) {
    if (!hwnd_) return;

    const int padX = Scale(14);
    const int contentW = (clientWidth > Scale(320)) ? (clientWidth - padX * 2) : Scale(440);
    const int labelColW = Scale(168);
    const int clearBtnW = Scale(58);
    const int gap = Scale(8);

    // First compute layout in un-scrolled coordinates, then apply -scrollY_
    int y = Scale(8) - scrollY_;
    const int yOrigin = y;

    // Section 1: Output Devices
    secDevicesY_ = y;
    y += Scale(20);

    MoveWindow(lblHeadphones_, padX, y + Scale(3), labelColW, Scale(18), TRUE);
    MoveWindow(comboHeadphones_, padX + labelColW + gap, y, contentW - labelColW - gap, Scale(220), TRUE);
    y += Scale(26);

    MoveWindow(lblSpeaker_, padX, y + Scale(3), labelColW, Scale(18), TRUE);
    MoveWindow(comboSpeaker_, padX + labelColW + gap, y, contentW - labelColW - gap, Scale(220), TRUE);
    y += Scale(30);

    // Section 2: Safe Volume Protection
    secVolumeY_ = y;
    y += Scale(20);

    const int chkW = Scale(16);
    const int indentX = padX + Scale(14);
    const int volPctW = Scale(36);
    const int volSliderX = padX + labelColW + gap;
    const int volSliderW = contentW - labelColW - gap - volPctW - gap;

    MoveWindow(chkWinVol_, padX, y + Scale(1), chkW, chkW, TRUE);
    MoveWindow(lblChkWinVol_, padX + chkW + Scale(6), y + Scale(1), contentW - chkW - Scale(6), Scale(18), TRUE);
    y += Scale(20);

    MoveWindow(chkHeadphonesVol_, indentX, y + Scale(3), chkW, chkW, TRUE);
    MoveWindow(lblChkHeadphonesVol_, indentX + chkW + Scale(6), y + Scale(3),
        (padX + labelColW) - (indentX + chkW + Scale(6)), Scale(18), TRUE);
    MoveWindow(sliderHeadphonesVol_, volSliderX, y, volSliderW, Scale(22), TRUE);
    MoveWindow(lblHeadphonesVol_, padX + contentW - volPctW, y + Scale(3), volPctW, Scale(18), TRUE);
    y += Scale(24);

    MoveWindow(chkSpeakerVol_, indentX, y + Scale(3), chkW, chkW, TRUE);
    MoveWindow(lblChkSpeakerVol_, indentX + chkW + Scale(6), y + Scale(3),
        (padX + labelColW) - (indentX + chkW + Scale(6)), Scale(18), TRUE);
    MoveWindow(sliderSpeakerVol_, volSliderX, y, volSliderW, Scale(22), TRUE);
    MoveWindow(lblSpeakerVol_, padX + contentW - volPctW, y + Scale(3), volPctW, Scale(18), TRUE);
    y += Scale(27);

    MoveWindow(chkAimpVol_, padX, y + Scale(1), chkW, chkW, TRUE);
    MoveWindow(lblChkAimpVol_, padX + chkW + Scale(6), y + Scale(1), contentW - chkW - Scale(6), Scale(18), TRUE);
    y += Scale(20);

    MoveWindow(lblAimpHeadphonesVolText_, indentX + chkW + Scale(6), y + Scale(3),
        (padX + labelColW) - (indentX + chkW + Scale(6)), Scale(18), TRUE);
    MoveWindow(sliderAimpHeadphonesVol_, volSliderX, y, volSliderW, Scale(22), TRUE);
    MoveWindow(lblAimpHeadphonesVol_, padX + contentW - volPctW, y + Scale(3), volPctW, Scale(18), TRUE);
    y += Scale(24);

    MoveWindow(lblAimpSpeakerVolText_, indentX + chkW + Scale(6), y + Scale(3),
        (padX + labelColW) - (indentX + chkW + Scale(6)), Scale(18), TRUE);
    MoveWindow(sliderAimpSpeakerVol_, volSliderX, y, volSliderW, Scale(22), TRUE);
    MoveWindow(lblAimpSpeakerVol_, padX + contentW - volPctW, y + Scale(3), volPctW, Scale(18), TRUE);
    y += Scale(28);

    // Section 3: Global Hotkeys
    secHotkeysY_ = y;
    y += Scale(20);

    const int hkX = padX + labelColW + gap;
    const int hkW = contentW - labelColW - gap - clearBtnW - gap;

    MoveWindow(lblHkAimp_, padX, y + Scale(3), labelColW, Scale(18), TRUE);
    MoveWindow(hkAimp_, hkX, y, hkW, Scale(22), TRUE);
    MoveWindow(btnClearHkAimp_, padX + contentW - clearBtnW, y, clearBtnW, Scale(22), TRUE);
    y += Scale(26);

    MoveWindow(lblHkSystem_, padX, y + Scale(3), labelColW, Scale(18), TRUE);
    MoveWindow(hkSystem_, hkX, y, hkW, Scale(22), TRUE);
    MoveWindow(btnClearHkSystem_, padX + contentW - clearBtnW, y, clearBtnW, Scale(22), TRUE);
    y += Scale(25);

    MoveWindow(lblHkStatus_, padX, y, contentW, Scale(26), TRUE);
    y += Scale(28);

    // Action buttons
    const int btnH = Scale(25);
    const int btnW1 = Scale(115);
    const int btnW2 = Scale(122);
    const int btnW3 = Scale(132);

    MoveWindow(btnRefresh_, padX, y, btnW1, btnH, TRUE);
    MoveWindow(btnTestAimp_, padX + btnW1 + gap, y, btnW2, btnH, TRUE);
    MoveWindow(btnTestSystem_, padX + btnW1 + gap + btnW2 + gap, y, btnW3, btnH, TRUE);
    y += Scale(30);

    MoveWindow(lblTip_, padX, y, contentW, Scale(28), TRUE);
    y += Scale(32);

    contentHeight_ = (y - yOrigin) + Scale(8);
    UpdateScrollBar(clientHeight);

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
            LayoutControls(LOWORD(lParam), HIWORD(lParam));
            return 0;
        }
        case WM_VSCROLL: {
            RECT rc{};
            GetClientRect(hwnd, &rc);
            int clientH = rc.bottom - rc.top;
            int maxScroll = std::max(0, contentHeight_ - clientH);
            int newPos = scrollY_;

            switch (LOWORD(wParam)) {
                case SB_LINEUP:        newPos -= Scale(24); break;
                case SB_LINEDOWN:      newPos += Scale(24); break;
                case SB_PAGEUP:        newPos -= clientH; break;
                case SB_PAGEDOWN:      newPos += clientH; break;
                case SB_THUMBTRACK:
                case SB_THUMBPOSITION: {
                    SCROLLINFO si{};
                    si.cbSize = sizeof(si);
                    si.fMask = SIF_TRACKPOS;
                    GetScrollInfo(hwnd, SB_VERT, &si);
                    newPos = si.nTrackPos;
                    break;
                }
                default: break;
            }

            newPos = std::clamp(newPos, 0, maxScroll);
            if (newPos != scrollY_) {
                scrollY_ = newPos;
                LayoutControls(rc.right - rc.left, clientH);
            }
            return 0;
        }
        case WM_MOUSEWHEEL: {
            RECT rc{};
            GetClientRect(hwnd, &rc);
            int clientH = rc.bottom - rc.top;
            int maxScroll = std::max(0, contentHeight_ - clientH);
            if (maxScroll > 0) {
                int delta = GET_WHEEL_DELTA_WPARAM(wParam);
                int newPos = std::clamp(scrollY_ - (delta / WHEEL_DELTA) * Scale(36), 0, maxScroll);
                if (newPos != scrollY_) {
                    scrollY_ = newPos;
                    LayoutControls(rc.right - rc.left, clientH);
                }
            }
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
                    UpdateVolumeLabels();
                    NotifyModified();
                    return 0;
                }
                if (ctrlId == ID_LBL_CHK_AIMP_VOL) {
                    ToggleCheckbox(chkAimpVol_);
                    UpdateVolumeLabels();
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

    SendMessageW(chkWinVol_, BM_SETCHECK, cfg.applyToWindowsEndpoint ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chkHeadphonesVol_, BM_SETCHECK, cfg.applyHeadphonesVolume ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(sliderHeadphonesVol_, TBM_SETPOS, TRUE, cfg.headphonesVolume);

    SendMessageW(chkSpeakerVol_, BM_SETCHECK, cfg.applySpeakerVolume ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(sliderSpeakerVol_, TBM_SETPOS, TRUE, cfg.speakerVolume);

    SendMessageW(chkAimpVol_, BM_SETCHECK, cfg.applyToAimpVolume ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(sliderAimpHeadphonesVol_, TBM_SETPOS, TRUE, cfg.aimpHeadphonesVolume);
    SendMessageW(sliderAimpSpeakerVol_, TBM_SETPOS, TRUE, cfg.aimpSpeakerVolume);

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
    cfg.applyToWindowsEndpoint = (SendMessageW(chkWinVol_, BM_GETCHECK, 0, 0) == BST_CHECKED);
    cfg.applyHeadphonesVolume  = (SendMessageW(chkHeadphonesVol_, BM_GETCHECK, 0, 0) == BST_CHECKED);
    cfg.headphonesVolume       = static_cast<int>(SendMessageW(sliderHeadphonesVol_, TBM_GETPOS, 0, 0));
    cfg.applySpeakerVolume     = (SendMessageW(chkSpeakerVol_, BM_GETCHECK, 0, 0) == BST_CHECKED);
    cfg.speakerVolume          = static_cast<int>(SendMessageW(sliderSpeakerVol_, TBM_GETPOS, 0, 0));
    cfg.applyToAimpVolume      = (SendMessageW(chkAimpVol_, BM_GETCHECK, 0, 0) == BST_CHECKED);
    cfg.aimpHeadphonesVolume   = static_cast<int>(SendMessageW(sliderAimpHeadphonesVol_, TBM_GETPOS, 0, 0));
    cfg.aimpSpeakerVolume      = static_cast<int>(SendMessageW(sliderAimpSpeakerVol_, TBM_GETPOS, 0, 0));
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
    const bool winMasterEnabled = (SendMessageW(chkWinVol_, BM_GETCHECK, 0, 0) == BST_CHECKED);
    const bool aimpEnabled = (SendMessageW(chkAimpVol_, BM_GETCHECK, 0, 0) == BST_CHECKED);

    if (chkHeadphonesVol_) {
        EnableWindow(chkHeadphonesVol_, winMasterEnabled ? TRUE : FALSE);
    }
    if (chkSpeakerVol_) {
        EnableWindow(chkSpeakerVol_, winMasterEnabled ? TRUE : FALSE);
    }

    if (sliderHeadphonesVol_ && lblHeadphonesVol_) {
        int vol = static_cast<int>(SendMessageW(sliderHeadphonesVol_, TBM_GETPOS, 0, 0));
        std::wstring text = std::to_wstring(vol) + L"%";
        SetWindowTextW(lblHeadphonesVol_, text.c_str());
        bool enabled = winMasterEnabled && (SendMessageW(chkHeadphonesVol_, BM_GETCHECK, 0, 0) == BST_CHECKED);
        EnableWindow(sliderHeadphonesVol_, enabled ? TRUE : FALSE);
    }
    if (sliderSpeakerVol_ && lblSpeakerVol_) {
        int vol = static_cast<int>(SendMessageW(sliderSpeakerVol_, TBM_GETPOS, 0, 0));
        std::wstring text = std::to_wstring(vol) + L"%";
        SetWindowTextW(lblSpeakerVol_, text.c_str());
        bool enabled = winMasterEnabled && (SendMessageW(chkSpeakerVol_, BM_GETCHECK, 0, 0) == BST_CHECKED);
        EnableWindow(sliderSpeakerVol_, enabled ? TRUE : FALSE);
    }

    if (sliderAimpHeadphonesVol_ && lblAimpHeadphonesVol_) {
        int vol = static_cast<int>(SendMessageW(sliderAimpHeadphonesVol_, TBM_GETPOS, 0, 0));
        std::wstring text = std::to_wstring(vol) + L"%";
        SetWindowTextW(lblAimpHeadphonesVol_, text.c_str());
        EnableWindow(sliderAimpHeadphonesVol_, aimpEnabled ? TRUE : FALSE);
    }
    if (sliderAimpSpeakerVol_ && lblAimpSpeakerVol_) {
        int vol = static_cast<int>(SendMessageW(sliderAimpSpeakerVol_, TBM_GETPOS, 0, 0));
        std::wstring text = std::to_wstring(vol) + L"%";
        SetWindowTextW(lblAimpSpeakerVol_, text.c_str());
        EnableWindow(sliderAimpSpeakerVol_, aimpEnabled ? TRUE : FALSE);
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
