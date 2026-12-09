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

bool IsAsyncKeyDown(int vk) {
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

bool IsWinKeyDown() {
    return IsAsyncKeyDown(VK_LWIN) || IsAsyncKeyDown(VK_RWIN);
}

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

bool IsAltVk(UINT vk) {
    return vk == VK_MENU || vk == VK_LMENU || vk == VK_RMENU;
}

bool IsIgnoredVk(UINT vk) {
    return vk == 0 || vk == VK_PACKET || vk == VK_PROCESSKEY || vk == 0xFF;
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
    if (mods & kHotkeyModWin)   result += L"Win + ";
    result += FormatVirtualKeyName(vk, mods);
    return result;
}

std::wstring FormatHeldModifiersPreview() {
    std::wstring result;
    if (IsAsyncKeyDown(VK_CONTROL)) result += L"Ctrl + ";
    if (IsAsyncKeyDown(VK_MENU))    result += L"Alt + ";
    if (IsAsyncKeyDown(VK_SHIFT))   result += L"Shift + ";
    if (IsWinKeyDown())             result += L"Win + ";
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

// Thread-local WH_KEYBOARD hook intercepts keystrokes inside GetMessage/PeekMessage
// BEFORE AIMP's Delphi VCL message loop can swallow or redirect them.
HHOOK g_keyboardHook = nullptr;
HWND g_activeHotkeyBox = nullptr;
bool g_swallowedAltDown = false;

void CaptureHotkey(HWND hwnd, HotkeyBoxState* state, UINT vk, LPARAM lParam) {
    if (!state || IsIgnoredVk(vk)) return;

    BYTE flags = 0;
    if (IsAsyncKeyDown(VK_SHIFT))                      flags |= HOTKEYF_SHIFT;
    if (IsAsyncKeyDown(VK_CONTROL))                    flags |= HOTKEYF_CONTROL;
    if (IsAsyncKeyDown(VK_MENU))                       flags |= HOTKEYF_ALT;
    if (IsWinKeyDown())                                flags |= kHotkeyModWin;
    if ((static_cast<DWORD>(lParam) & 0x01000000u) != 0) flags |= HOTKEYF_EXT;

    state->hotkey = MAKEWORD(static_cast<BYTE>(vk & 0xFF), flags);
    InvalidateRect(hwnd, nullptr, TRUE);

    HWND parent = GetParent(hwnd);
    if (parent) {
        SendMessageW(parent, WM_COMMAND,
            MAKEWPARAM(GetDlgCtrlID(hwnd), EN_CHANGE),
            reinterpret_cast<LPARAM>(hwnd));
    }
}

void UninstallKeyboardHook() {
    if (g_keyboardHook) {
        UnhookWindowsHookEx(g_keyboardHook);
        g_keyboardHook = nullptr;
    }
    g_activeHotkeyBox = nullptr;
    g_swallowedAltDown = false;
}

LRESULT CALLBACK HotkeyKeyboardHookProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HC_ACTION && g_activeHotkeyBox && IsWindow(g_activeHotkeyBox)) {
        auto* state = reinterpret_cast<HotkeyBoxState*>(
            GetWindowLongPtrW(g_activeHotkeyBox, GWLP_USERDATA));
        if (state && state->focused) {
            const UINT vk = static_cast<UINT>(wParam);
            const DWORD lp = static_cast<DWORD>(lParam);
            const bool isKeyUp = (lp & 0x80000000u) != 0;
            const bool isRepeat = (lp & 0x40000000u) != 0;

            // Allow bare Tab / Shift+Tab to move focus normally
            if (vk == VK_TAB && !IsAsyncKeyDown(VK_CONTROL) &&
                !IsAsyncKeyDown(VK_MENU) && !IsWinKeyDown()) {
                return CallNextHookEx(nullptr, nCode, wParam, lParam);
            }

            if (isKeyUp) {
                // Print Screen often arrives only on key-up on Windows
                if (vk == VK_SNAPSHOT) {
                    CaptureHotkey(g_activeHotkeyBox, state, VK_SNAPSHOT, lParam);
                    return 1;
                }
                InvalidateRect(g_activeHotkeyBox, nullptr, TRUE);
                // Swallow paired Alt key-up so AIMP's menu bar does not activate on unpaired WM_SYSKEYUP
                if (IsAltVk(vk) && g_swallowedAltDown) {
                    g_swallowedAltDown = false;
                    return 1;
                }
                // Let other modifier key-ups pass through so OS/app modifier state never gets stuck
                if (IsModifierVk(vk)) {
                    return CallNextHookEx(nullptr, nCode, wParam, lParam);
                }
                return 1;
            }

            // Bare Escape cancels focus without closing AIMP's Preferences dialog
            if (vk == VK_ESCAPE && !IsAsyncKeyDown(VK_CONTROL) &&
                !IsAsyncKeyDown(VK_MENU) && !IsAsyncKeyDown(VK_SHIFT) && !IsWinKeyDown()) {
                HWND parent = GetParent(g_activeHotkeyBox);
                if (parent) {
                    SetFocus(parent);
                }
                return 1;
            }

            // Pure modifier key: repaint live modifier preview ("Ctrl + Alt + ...")
            if (IsModifierVk(vk)) {
                if (IsAltVk(vk)) {
                    g_swallowedAltDown = true;
                }
                if (!isRepeat) {
                    InvalidateRect(g_activeHotkeyBox, nullptr, TRUE);
                }
                return 1;
            }

            // Non-modifier key: capture the hotkey and consume the message
            if (!IsIgnoredVk(vk)) {
                CaptureHotkey(g_activeHotkeyBox, state, vk, lParam);
            }
            return 1;
        }
    }
    return CallNextHookEx(nullptr, nCode, wParam, lParam);
}

void InstallKeyboardHook(HWND hwnd) {
    UninstallKeyboardHook();
    g_activeHotkeyBox = hwnd;
    g_keyboardHook = SetWindowsHookExW(
        WH_KEYBOARD,
        &HotkeyKeyboardHookProc,
        nullptr,
        GetCurrentThreadId());
    if (!g_keyboardHook) {
        g_activeHotkeyBox = nullptr;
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
            if (g_activeHotkeyBox == hwnd) {
                UninstallKeyboardHook();
            }
            if (state && state->focused && state->owner) {
                state->focused = false;
                state->owner->OnHotkeyBoxFocusChanged(false);
            }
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
        case WM_MOUSEACTIVATE: {
            return MA_ACTIVATE;
        }
        case WM_LBUTTONDOWN: {
            SetFocus(hwnd);
            return 0;
        }
        case WM_SETFOCUS: {
            if (state) {
                state->focused = true;
                InstallKeyboardHook(hwnd);
                if (state->owner) {
                    state->owner->OnHotkeyBoxFocusChanged(true);
                }
                InvalidateRect(hwnd, nullptr, TRUE);
            }
            return 0;
        }
        case WM_KILLFOCUS: {
            if (g_activeHotkeyBox == hwnd) {
                UninstallKeyboardHook();
            }
            if (state) {
                const bool wasFocused = state->focused;
                state->focused = false;
                if (wasFocused && state->owner) {
                    state->owner->OnHotkeyBoxFocusChanged(false);
                }
                InvalidateRect(hwnd, nullptr, TRUE);
            }
            return 0;
        }
        case WM_GETDLGCODE: {
            if (lParam) {
                const auto* m = reinterpret_cast<const MSG*>(lParam);
                if (m->message == WM_KEYDOWN && m->wParam == VK_TAB &&
                    !IsAsyncKeyDown(VK_CONTROL) && !IsAsyncKeyDown(VK_MENU) && !IsWinKeyDown()) {
                    return 0;
                }
            }
            return DLGC_WANTALLKEYS;
        }
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN: {
            if (!state) return 0;
            // Fallback when WH_KEYBOARD hook is unavailable or a synthetic WM_KEYDOWN is sent
            UINT vk = static_cast<UINT>(wParam);

            if (vk == VK_TAB && !IsAsyncKeyDown(VK_CONTROL) &&
                !IsAsyncKeyDown(VK_MENU) && !IsWinKeyDown()) {
                return DefWindowProcW(hwnd, msg, wParam, lParam);
            }

            if (vk == VK_ESCAPE && !IsAsyncKeyDown(VK_CONTROL) &&
                !IsAsyncKeyDown(VK_MENU) && !IsAsyncKeyDown(VK_SHIFT) && !IsWinKeyDown()) {
                SetFocus(GetParent(hwnd));
                return 0;
            }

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
            const bool isFocused = (state && state->focused);

            FillRect(hdc, &rc, bgBrush ? bgBrush : GetSysColorBrush(COLOR_WINDOW));

            HPEN cachedPen = owner
                ? (isFocused ? owner->GetFocusBorderPen() : owner->GetNormalBorderPen())
                : nullptr;
            HPEN tempPen = nullptr;
            if (!cachedPen) {
                COLORREF borderColor = isFocused ? RGB(0, 120, 215) : GetSysColor(COLOR_WINDOWFRAME);
                tempPen = CreatePen(PS_SOLID, isFocused ? 2 : 1, borderColor);
                cachedPen = tempPen;
            }

            HGDIOBJ oldPen = SelectObject(hdc, cachedPen);
            HGDIOBJ oldBrush = SelectObject(hdc, GetStockObject(NULL_BRUSH));
            Rectangle(hdc, rc.left, rc.top, rc.right, rc.bottom);
            SelectObject(hdc, oldBrush);
            SelectObject(hdc, oldPen);
            if (tempPen) DeleteObject(tempPen);

            std::wstring displayText;
            bool useMuted = false;

            if (isFocused) {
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
        auto fn = reinterpret_cast<FnGetDpiForWindow>(
            reinterpret_cast<void*>(GetProcAddress(user32, "GetDpiForWindow")));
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
    if (!chk || !IsWindowEnabled(chk)) return;
    LRESULT state = SendMessageW(chk, BM_GETCHECK, 0, 0);
    SendMessageW(chk, BM_SETCHECK, (state == BST_CHECKED) ? BST_UNCHECKED : BST_CHECKED, 0);
}

void DeferMove(HDWP& hdwp, HWND ctrl, int x, int y, int w, int h) {
    if (!ctrl) return;
    if (hdwp) {
        hdwp = DeferWindowPos(hdwp, ctrl, nullptr, x, y, w, h,
            SWP_NOZORDER | SWP_NOACTIVATE);
    } else {
        MoveWindow(ctrl, x, y, w, h, TRUE);
    }
}

} // namespace

OptionsFrame::OptionsFrame(IAIMPCore* core, AudioSwitcherPlugin* plugin)
    : core_(core), plugin_(plugin) {}

OptionsFrame::~OptionsFrame() {
    DestroyFrame();
}

void OptionsFrame::Detach() {
    plugin_ = nullptr;
    core_ = nullptr;
}

void OptionsFrame::UnregisterWindowClasses(HINSTANCE hInst) {
    if (!hInst) return;
    UnregisterClassW(kHotkeyBoxClassName, hInst);
    UnregisterClassW(kOptionsClassName, hInst);
}

HRESULT WINAPI OptionsFrame::QueryInterface(REFIID riid, LPVOID* ppvObj) {
    if (!ppvObj) return E_POINTER;
    if (riid == IID_IUnknown || riid == IID_IAIMPOptionsDialogFrame) {
        *ppvObj = static_cast<IAIMPOptionsDialogFrame*>(this);
        AddRef();
        return S_OK;
    }
    if (riid == IID_IAIMPOptionsDialogFrameKeyboardHelper) {
        *ppvObj = static_cast<IAIMPOptionsDialogFrameKeyboardHelper*>(this);
        AddRef();
        return S_OK;
    }
    if (riid == IID_IAIMPOptionsDialogFrameKeyboardHelper2) {
        *ppvObj = static_cast<IAIMPOptionsDialogFrameKeyboardHelper2*>(this);
        AddRef();
        return S_OK;
    }
    *ppvObj = nullptr;
    return E_NOINTERFACE;
}

ULONG WINAPI OptionsFrame::AddRef() {
    return static_cast<ULONG>(++refCount_);
}

ULONG WINAPI OptionsFrame::Release() {
    ULONG count = static_cast<ULONG>(--refCount_);
    if (count == 0) {
        delete this;
    }
    return count;
}

HRESULT WINAPI OptionsFrame::GetName(IAIMPString** S) {
    if (!S) return E_POINTER;
    *S = AimpStringHelper::Create(core_, L"Audio Switcher");
    return (*S) ? S_OK : E_OUTOFMEMORY;
}

BOOL WINAPI OptionsFrame::DialogChar(WCHAR /*CharCode*/, INT32 /*Unused*/) {
    // Prevent AIMP Preferences mnemonics from stealing keystrokes while recording a hotkey
    return IsHotkeyBoxFocused() ? TRUE : FALSE;
}

BOOL WINAPI OptionsFrame::DialogKey(WORD CharCode, INT32 /*Unused*/) {
    if (IsHotkeyBoxFocused()) {
        if (CharCode == VK_TAB && !IsAsyncKeyDown(VK_CONTROL) &&
            !IsAsyncKeyDown(VK_MENU) && !IsWinKeyDown()) {
            return FALSE;
        }
        return TRUE;
    }
    return FALSE;
}

BOOL WINAPI OptionsFrame::SelectFirstControl() {
    if (!hwnd_) return FALSE;
    HWND first = GetNextDlgTabItem(hwnd_, nullptr, FALSE);
    if (first) {
        SetFocus(first);
        return TRUE;
    }
    return FALSE;
}

BOOL WINAPI OptionsFrame::SelectNextControl(BOOL FindForward, BOOL /*CheckTabStop*/) {
    if (!hwnd_) return FALSE;
    HWND cur = GetFocus();
    // Normalize if focus is inside a child sub-control (e.g. combobox edit)
    while (cur && GetParent(cur) != hwnd_) {
        cur = GetParent(cur);
    }
    if (!cur) {
        return FindForward ? SelectFirstControl() : SelectLastControl();
    }

    HWND boundary = GetNextDlgTabItem(hwnd_, nullptr, FindForward ? TRUE : FALSE);
    if (cur == boundary) {
        // Return FALSE at the boundary so AIMP moves focus back to its Preferences dialog
        return FALSE;
    }

    HWND next = GetNextDlgTabItem(hwnd_, cur, FindForward ? FALSE : TRUE);
    if (next && next != cur) {
        SetFocus(next);
        return TRUE;
    }
    return FALSE;
}

BOOL WINAPI OptionsFrame::SelectLastControl() {
    if (!hwnd_) return FALSE;
    HWND last = GetNextDlgTabItem(hwnd_, nullptr, TRUE);
    if (last) {
        SetFocus(last);
        return TRUE;
    }
    return FALSE;
}

bool OptionsFrame::IsHotkeyBoxFocused() const {
    HWND focused = GetFocus();
    return focused && (focused == hkAimp_ || focused == hkSystem_);
}

void OptionsFrame::OnHotkeyBoxFocusChanged(bool focused) {
    if (plugin_) {
        plugin_->SetGlobalHotkeysSuspended(focused);
    }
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
    if (dividerPen_) DeleteObject(dividerPen_);
    if (focusBorderPen_) DeleteObject(focusBorderPen_);
    if (normalBorderPen_) DeleteObject(normalBorderPen_);

    bgBrush_ = CreateSolidBrush(bgColor_);
    inputBgBrush_ = CreateSolidBrush(inputBgColor_);
    dividerPen_ = CreatePen(PS_SOLID, 1, dividerColor_);
    focusBorderPen_ = CreatePen(PS_SOLID, 2, RGB(0, 120, 215));
    normalBorderPen_ = CreatePen(PS_SOLID, 1, dividerColor_);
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
    return CreateWindowExW(
        0, kHotkeyBoxClassName, L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP,
        0, 0, 10, 22,
        hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), hInst, this);
}

HWND WINAPI OptionsFrame::CreateFrame(HWND ParentWnd) {
    if (hwnd_) {
        DestroyFrame();
    }

    INITCOMMONCONTROLSEX icc{};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_BAR_CLASSES | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icc);

    dpi_ = QueryWindowDpi(ParentWnd);
    DetectTheme(ParentWnd);
    scrollY_ = 0;
    modified_ = false;

    HINSTANCE hInst = GetPluginInstance();
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &OptionsFrame::WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr; // Painted in WM_ERASEBKGND using exact AIMP bgBrush_
    wc.lpszClassName = kOptionsClassName;
    RegisterClassExW(&wc);

    WNDCLASSEXW hkwc{};
    hkwc.cbSize = sizeof(hkwc);
    hkwc.lpfnWndProc = &HotkeyBoxWndProc;
    hkwc.hInstance = hInst;
    hkwc.hCursor = LoadCursorW(nullptr, IDC_IBEAM);
    hkwc.lpszClassName = kHotkeyBoxClassName;
    RegisterClassExW(&hkwc);

    RECT parentRect{};
    GetClientRect(ParentWnd, &parentRect);
    int width = (parentRect.right - parentRect.left) > 0 ? (parentRect.right - parentRect.left) : Scale(500);
    int height = (parentRect.bottom - parentRect.top) > 0 ? (parentRect.bottom - parentRect.top) : Scale(450);

    hwnd_ = CreateWindowExW(
        WS_EX_CONTROLPARENT, kOptionsClassName, L"",
        WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN | WS_VSCROLL,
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
    if (font_) { DeleteObject(font_); font_ = nullptr; }
    if (boldFont_) { DeleteObject(boldFont_); boldFont_ = nullptr; }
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
        L"Also set AIMP internal player volume (applies on AIMP switch only)", chkAimpVol_, lblChkAimpVol_);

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
        L"Click a box and press any key combo (Esc to cancel). Works anywhere in Windows.",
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
    return hwnd_;
}

int OptionsFrame::ComputeContentHeight() const {
    return Scale(8)
        + Scale(20) + Scale(26) + Scale(30)
        + Scale(20) + Scale(20) + Scale(24) + Scale(27) + Scale(20) + Scale(24) + Scale(28)
        + Scale(20) + Scale(26) + Scale(25) + Scale(28)
        + Scale(30) + Scale(38)
        + Scale(8);
}

void OptionsFrame::UpdateScrollBar(int clientHeight) {
    if (!hwnd_) return;
    const int maxScroll = std::max(0, contentHeight_ - clientHeight);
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
    if (!hwnd_ || inLayout_) return;
    inLayout_ = true;

    contentHeight_ = ComputeContentHeight();
    UpdateScrollBar(clientHeight);

    // Re-read client rect after ShowScrollBar in case scrollbar visibility changed clientWidth
    RECT rc{};
    if (GetClientRect(hwnd_, &rc)) {
        clientWidth = rc.right - rc.left;
        clientHeight = rc.bottom - rc.top;
    }

    const int padX = Scale(14);
    const int contentW = std::max(Scale(280), clientWidth - padX * 2);
    const int labelColW = Scale(168);
    const int clearBtnW = Scale(58);
    const int gap = Scale(8);

    int y = Scale(8) - scrollY_;

    HDWP hdwp = BeginDeferWindowPos(36);

    // Section 1: Output Devices
    secDevicesY_ = y;
    y += Scale(20);

    DeferMove(hdwp, lblHeadphones_, padX, y + Scale(3), labelColW, Scale(18));
    DeferMove(hdwp, comboHeadphones_, padX + labelColW + gap, y, contentW - labelColW - gap, Scale(220));
    y += Scale(26);

    DeferMove(hdwp, lblSpeaker_, padX, y + Scale(3), labelColW, Scale(18));
    DeferMove(hdwp, comboSpeaker_, padX + labelColW + gap, y, contentW - labelColW - gap, Scale(220));
    y += Scale(30);

    // Section 2: Safe Volume Protection
    secVolumeY_ = y;
    y += Scale(20);

    const int chkW = Scale(16);
    const int indentX = padX + Scale(14);
    const int volPctW = Scale(36);
    const int volSliderX = padX + labelColW + gap;
    const int volSliderW = std::max(Scale(60), contentW - labelColW - gap - volPctW - gap);

    DeferMove(hdwp, chkWinVol_, padX, y + Scale(1), chkW, chkW);
    DeferMove(hdwp, lblChkWinVol_, padX + chkW + Scale(6), y + Scale(1), contentW - chkW - Scale(6), Scale(18));
    y += Scale(20);

    DeferMove(hdwp, chkHeadphonesVol_, indentX, y + Scale(3), chkW, chkW);
    DeferMove(hdwp, lblChkHeadphonesVol_, indentX + chkW + Scale(6), y + Scale(3),
        (padX + labelColW) - (indentX + chkW + Scale(6)), Scale(18));
    DeferMove(hdwp, sliderHeadphonesVol_, volSliderX, y, volSliderW, Scale(22));
    DeferMove(hdwp, lblHeadphonesVol_, padX + contentW - volPctW, y + Scale(3), volPctW, Scale(18));
    y += Scale(24);

    DeferMove(hdwp, chkSpeakerVol_, indentX, y + Scale(3), chkW, chkW);
    DeferMove(hdwp, lblChkSpeakerVol_, indentX + chkW + Scale(6), y + Scale(3),
        (padX + labelColW) - (indentX + chkW + Scale(6)), Scale(18));
    DeferMove(hdwp, sliderSpeakerVol_, volSliderX, y, volSliderW, Scale(22));
    DeferMove(hdwp, lblSpeakerVol_, padX + contentW - volPctW, y + Scale(3), volPctW, Scale(18));
    y += Scale(27);

    DeferMove(hdwp, chkAimpVol_, padX, y + Scale(1), chkW, chkW);
    DeferMove(hdwp, lblChkAimpVol_, padX + chkW + Scale(6), y + Scale(1), contentW - chkW - Scale(6), Scale(18));
    y += Scale(20);

    DeferMove(hdwp, lblAimpHeadphonesVolText_, indentX + chkW + Scale(6), y + Scale(3),
        (padX + labelColW) - (indentX + chkW + Scale(6)), Scale(18));
    DeferMove(hdwp, sliderAimpHeadphonesVol_, volSliderX, y, volSliderW, Scale(22));
    DeferMove(hdwp, lblAimpHeadphonesVol_, padX + contentW - volPctW, y + Scale(3), volPctW, Scale(18));
    y += Scale(24);

    DeferMove(hdwp, lblAimpSpeakerVolText_, indentX + chkW + Scale(6), y + Scale(3),
        (padX + labelColW) - (indentX + chkW + Scale(6)), Scale(18));
    DeferMove(hdwp, sliderAimpSpeakerVol_, volSliderX, y, volSliderW, Scale(22));
    DeferMove(hdwp, lblAimpSpeakerVol_, padX + contentW - volPctW, y + Scale(3), volPctW, Scale(18));
    y += Scale(28);

    // Section 3: Global Hotkeys
    secHotkeysY_ = y;
    y += Scale(20);

    const int hkX = padX + labelColW + gap;
    const int hkW = std::max(Scale(60), contentW - labelColW - gap - clearBtnW - gap);

    DeferMove(hdwp, lblHkAimp_, padX, y + Scale(3), labelColW, Scale(18));
    DeferMove(hdwp, hkAimp_, hkX, y, hkW, Scale(22));
    DeferMove(hdwp, btnClearHkAimp_, padX + contentW - clearBtnW, y, clearBtnW, Scale(22));
    y += Scale(26);

    DeferMove(hdwp, lblHkSystem_, padX, y + Scale(3), labelColW, Scale(18));
    DeferMove(hdwp, hkSystem_, hkX, y, hkW, Scale(22));
    DeferMove(hdwp, btnClearHkSystem_, padX + contentW - clearBtnW, y, clearBtnW, Scale(22));
    y += Scale(25);

    DeferMove(hdwp, lblHkStatus_, padX, y, contentW, Scale(26));
    y += Scale(28);

    // Action buttons
    const int btnH = Scale(25);
    const int btnW1 = Scale(115);
    const int btnW2 = Scale(122);
    const int btnW3 = Scale(132);

    DeferMove(hdwp, btnRefresh_, padX, y, btnW1, btnH);
    DeferMove(hdwp, btnTestAimp_, padX + btnW1 + gap, y, btnW2, btnH);
    DeferMove(hdwp, btnTestSystem_, padX + btnW1 + gap + btnW2 + gap, y, btnW3, btnH);
    y += Scale(30);

    DeferMove(hdwp, lblTip_, padX, y, contentW, Scale(34));

    if (hdwp) {
        EndDeferWindowPos(hdwp);
    }

    inLayout_ = false;
    InvalidateRect(hwnd_, nullptr, TRUE);
}

void OptionsFrame::ClearChildHandles() {
    lblHeadphones_ = nullptr;
    comboHeadphones_ = nullptr;
    lblSpeaker_ = nullptr;
    comboSpeaker_ = nullptr;

    chkWinVol_ = nullptr;
    lblChkWinVol_ = nullptr;
    chkHeadphonesVol_ = nullptr;
    lblChkHeadphonesVol_ = nullptr;
    sliderHeadphonesVol_ = nullptr;
    lblHeadphonesVol_ = nullptr;
    chkSpeakerVol_ = nullptr;
    lblChkSpeakerVol_ = nullptr;
    sliderSpeakerVol_ = nullptr;
    lblSpeakerVol_ = nullptr;

    chkAimpVol_ = nullptr;
    lblChkAimpVol_ = nullptr;
    lblAimpHeadphonesVolText_ = nullptr;
    sliderAimpHeadphonesVol_ = nullptr;
    lblAimpHeadphonesVol_ = nullptr;
    lblAimpSpeakerVolText_ = nullptr;
    sliderAimpSpeakerVol_ = nullptr;
    lblAimpSpeakerVol_ = nullptr;

    lblHkAimp_ = nullptr;
    hkAimp_ = nullptr;
    btnClearHkAimp_ = nullptr;
    lblHkSystem_ = nullptr;
    hkSystem_ = nullptr;
    btnClearHkSystem_ = nullptr;
    lblHkStatus_ = nullptr;

    btnRefresh_ = nullptr;
    btnTestAimp_ = nullptr;
    btnTestSystem_ = nullptr;
    lblTip_ = nullptr;
}

void WINAPI OptionsFrame::DestroyFrame() {
    if (g_activeHotkeyBox && (g_activeHotkeyBox == hkAimp_ || g_activeHotkeyBox == hkSystem_)) {
        UninstallKeyboardHook();
    }
    if (plugin_) {
        plugin_->SetGlobalHotkeysSuspended(false);
    }
    if (hwnd_) {
        if (IsWindow(hwnd_)) {
            DestroyWindow(hwnd_);
        }
        hwnd_ = nullptr;
    }
    ClearChildHandles();
    if (font_) { DeleteObject(font_); font_ = nullptr; }
    if (boldFont_) { DeleteObject(boldFont_); boldFont_ = nullptr; }
    if (bgBrush_) { DeleteObject(bgBrush_); bgBrush_ = nullptr; }
    if (inputBgBrush_) { DeleteObject(inputBgBrush_); inputBgBrush_ = nullptr; }
    if (dividerPen_) { DeleteObject(dividerPen_); dividerPen_ = nullptr; }
    if (focusBorderPen_) { DeleteObject(focusBorderPen_); focusBorderPen_ = nullptr; }
    if (normalBorderPen_) { DeleteObject(normalBorderPen_); normalBorderPen_ = nullptr; }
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
        case AIMP_SERVICE_OPTIONSDIALOG_NOTIFICATION_RESET:
            ResetToDefaults();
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
        case WM_NCDESTROY: {
            hwnd_ = nullptr;
            ClearChildHandles();
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            return 0;
        }
        case WM_MOUSEWHEEL: {
            RECT rc{};
            GetClientRect(hwnd, &rc);
            int clientH = rc.bottom - rc.top;
            int maxScroll = std::max(0, contentHeight_ - clientH);
            if (maxScroll > 0) {
                int delta = GET_WHEEL_DELTA_WPARAM(wParam);
                int step = MulDiv(delta, Scale(36), WHEEL_DELTA);
                if (step == 0 && delta != 0) step = (delta > 0) ? 1 : -1;
                int newPos = std::clamp(scrollY_ - step, 0, maxScroll);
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
            HPEN pen = dividerPen_;
            HPEN tempPen = nullptr;
            if (!pen) {
                tempPen = CreatePen(PS_SOLID, 1, dividerColor_);
                pen = tempPen;
            }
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
            if (tempPen) DeleteObject(tempPen);
            SelectObject(hdc, oldFont);

            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_COMMAND: {
            const int ctrlId = LOWORD(wParam);
            const int code = HIWORD(wParam);

            // Clickable checkbox labels
            if (code == STN_CLICKED) {
                if (ctrlId == ID_LBL_CHK_HEADPHONES_VOL && IsWindowEnabled(chkHeadphonesVol_)) {
                    ToggleCheckbox(chkHeadphonesVol_);
                    UpdateVolumeLabels();
                    NotifyModified();
                    return 0;
                }
                if (ctrlId == ID_LBL_CHK_SPEAKER_VOL && IsWindowEnabled(chkSpeakerVol_)) {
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
                UpdateHotkeyStatusPreview();
                NotifyModified();
                return 0;
            }
            if (ctrlId == ID_BTN_CLEAR_HK_SYSTEM && code == BN_CLICKED) {
                SendMessageW(hkSystem_, HKM_SETHOTKEY, 0, 0);
                UpdateHotkeyStatusPreview();
                NotifyModified();
                return 0;
            }
            if (ctrlId == ID_BTN_REFRESH && code == BN_CLICKED) {
                // Preserve current in-memory selections without prematurely saving to disk
                std::wstring selHeadphones = ReadComboDeviceId(comboHeadphones_);
                std::wstring selSpeaker = ReadComboDeviceId(comboSpeaker_);
                loading_ = true;
                PopulateDevices(selHeadphones, selSpeaker, true);
                SelectComboDeviceId(comboHeadphones_, selHeadphones);
                SelectComboDeviceId(comboSpeaker_, selSpeaker);
                loading_ = false;
                return 0;
            }
            if (ctrlId == ID_BTN_TEST_AIMP && code == BN_CLICKED) {
                if (plugin_) {
                    PluginConfig previewCfg = BuildConfigFromControls();
                    plugin_->ToggleAimpOutput(previewCfg);
                }
                return 0;
            }
            if (ctrlId == ID_BTN_TEST_SYSTEM && code == BN_CLICKED) {
                if (plugin_) {
                    PluginConfig previewCfg = BuildConfigFromControls();
                    plugin_->ToggleSystemOutput(previewCfg);
                }
                return 0;
            }

            if (!loading_) {
                if ((ctrlId == ID_COMBO_HEADPHONES || ctrlId == ID_COMBO_SPEAKER) && code == CBN_SELCHANGE) {
                    NotifyModified();
                } else if ((ctrlId == ID_HK_AIMP || ctrlId == ID_HK_SYSTEM) && code == EN_CHANGE) {
                    UpdateHotkeyStatusPreview();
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
            if (!loading_ && LOWORD(wParam) != TB_ENDTRACK) {
                HWND slider = reinterpret_cast<HWND>(lParam);
                if (UpdateSingleSliderLabel(slider)) {
                    NotifyModified();
                }
            }
            return 0;
        }
        case WM_CTLCOLORSTATIC: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            HWND ctrl = reinterpret_cast<HWND>(lParam);
            int id = GetDlgCtrlID(ctrl);
            SetBkMode(hdc, TRANSPARENT);
            SetBkColor(hdc, bgColor_);
            if (id == ID_LBL_HK_STATUS || id == ID_LBL_TIP || !IsWindowEnabled(ctrl)) {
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

std::wstring OptionsFrame::ReadComboDeviceId(HWND combo) const {
    if (!combo) return L"";
    LRESULT sel = SendMessageW(combo, CB_GETCURSEL, 0, 0);
    if (sel > 0 && static_cast<size_t>(sel - 1) < devices_.size()) {
        return devices_[static_cast<size_t>(sel - 1)].id;
    }
    return L"";
}

void OptionsFrame::SelectComboDeviceId(HWND combo, const std::wstring& targetId) {
    if (!combo) return;
    int selIndex = 0;
    for (size_t i = 0; i < devices_.size(); ++i) {
        if (AudioEngine::DeviceIdMatches(devices_[i].id, targetId)) {
            selIndex = static_cast<int>(i) + 1;
            break;
        }
    }
    SendMessageW(combo, CB_SETCURSEL, static_cast<WPARAM>(selIndex), 0);
}

PluginConfig OptionsFrame::BuildConfigFromControls() const {
    PluginConfig cfg;
    if (!hwnd_) return cfg;

    cfg.headphonesDeviceId     = ReadComboDeviceId(comboHeadphones_);
    cfg.speakerDeviceId        = ReadComboDeviceId(comboSpeaker_);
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
    return cfg;
}

void OptionsFrame::PopulateDevices(
    const std::wstring& preserveHeadphonesId,
    const std::wstring& preserveSpeakerId,
    bool useExplicitPreserve) {
    devices_ = AudioEngine::EnumerateOutputDevices();

    // Preserve configured/selected devices that are temporarily disconnected (e.g. BT speaker off)
    auto ensurePreserved = [&](const std::wstring& savedId) {
        if (savedId.empty()) return;
        for (const auto& dev : devices_) {
            if (AudioEngine::DeviceIdMatches(dev.id, savedId)) return;
        }
        AudioDeviceInfo offline;
        offline.id = savedId;
        std::wstring name = AudioEngine::GetDeviceFriendlyName(savedId);
        offline.friendlyName = (name.empty() ? L"Saved Device" : name) + L" (Disconnected)";
        devices_.push_back(std::move(offline));
    };

    if (useExplicitPreserve) {
        ensurePreserved(preserveHeadphonesId);
        ensurePreserved(preserveSpeakerId);
    } else if (plugin_) {
        const PluginConfig& cfg = plugin_->GetConfig();
        ensurePreserved(cfg.headphonesDeviceId);
        ensurePreserved(cfg.speakerDeviceId);
    }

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
    if (!plugin_ || !hwnd_) return;
    loading_ = true;
    modified_ = false;

    const PluginConfig& cfg = plugin_->GetConfig();

    SelectComboDeviceId(comboHeadphones_, cfg.headphonesDeviceId);
    SelectComboDeviceId(comboSpeaker_, cfg.speakerDeviceId);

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
    UpdateHotkeyStatus(
        plugin_->GetAimpHotkeyStatus(),
        plugin_->GetSystemHotkeyStatus(),
        cfg.aimpGlobalHotkey,
        cfg.systemGlobalHotkey);
    loading_ = false;
}

void OptionsFrame::ResetToDefaults() {
    if (!hwnd_) return;
    loading_ = true;

    PluginConfig defaults;
    SelectComboDeviceId(comboHeadphones_, defaults.headphonesDeviceId);
    SelectComboDeviceId(comboSpeaker_, defaults.speakerDeviceId);

    SendMessageW(chkWinVol_, BM_SETCHECK, defaults.applyToWindowsEndpoint ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chkHeadphonesVol_, BM_SETCHECK, defaults.applyHeadphonesVolume ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(sliderHeadphonesVol_, TBM_SETPOS, TRUE, defaults.headphonesVolume);

    SendMessageW(chkSpeakerVol_, BM_SETCHECK, defaults.applySpeakerVolume ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(sliderSpeakerVol_, TBM_SETPOS, TRUE, defaults.speakerVolume);

    SendMessageW(chkAimpVol_, BM_SETCHECK, defaults.applyToAimpVolume ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(sliderAimpHeadphonesVol_, TBM_SETPOS, TRUE, defaults.aimpHeadphonesVolume);
    SendMessageW(sliderAimpSpeakerVol_, TBM_SETPOS, TRUE, defaults.aimpSpeakerVolume);

    SendMessageW(hkAimp_, HKM_SETHOTKEY, defaults.aimpGlobalHotkey, 0);
    SendMessageW(hkSystem_, HKM_SETHOTKEY, defaults.systemGlobalHotkey, 0);

    UpdateVolumeLabels();
    UpdateHotkeyStatus(HotkeyRegStatus::Unassigned, HotkeyRegStatus::Unassigned, 0, 0);
    loading_ = false;
    NotifyModified();
}

void OptionsFrame::SaveToConfig() {
    if (!plugin_ || !hwnd_) return;

    // Exit hotkey recording cleanly before re-registering global hotkeys
    if (IsHotkeyBoxFocused()) {
        SetFocus(hwnd_);
    }

    PluginConfig& cfg = plugin_->GetConfigMutable();
    cfg = BuildConfigFromControls();
    cfg.Save(core_);
    modified_ = false;

    HotkeyRegStatus aimpStatus = HotkeyRegStatus::Unassigned;
    HotkeyRegStatus systemStatus = HotkeyRegStatus::Unassigned;
    plugin_->ApplyGlobalHotkeys(&aimpStatus, &systemStatus);
    UpdateHotkeyStatus(aimpStatus, systemStatus, cfg.aimpGlobalHotkey, cfg.systemGlobalHotkey);
}

void OptionsFrame::NotifyModified() {
    if (modified_ || !core_) return;
    modified_ = true;
    ComPtr<IAIMPServiceOptionsDialog> dlg;
    if (SUCCEEDED(core_->QueryInterface(IID_IAIMPServiceOptionsDialog, dlg.PutVoid())) && dlg) {
        dlg->FrameModified(this);
    }
}

bool OptionsFrame::UpdateSingleSliderLabel(HWND slider) {
    HWND lbl = nullptr;
    if (slider == sliderHeadphonesVol_)          lbl = lblHeadphonesVol_;
    else if (slider == sliderSpeakerVol_)        lbl = lblSpeakerVol_;
    else if (slider == sliderAimpHeadphonesVol_) lbl = lblAimpHeadphonesVol_;
    else if (slider == sliderAimpSpeakerVol_)    lbl = lblAimpSpeakerVol_;
    else return false;

    if (!lbl) return false;
    int vol = static_cast<int>(SendMessageW(slider, TBM_GETPOS, 0, 0));
    std::wstring newText = std::to_wstring(vol) + L"%";

    wchar_t curBuf[16]{};
    GetWindowTextW(lbl, curBuf, 16);
    if (newText == curBuf) {
        return false;
    }
    SetWindowTextW(lbl, newText.c_str());
    return true;
}

void OptionsFrame::UpdateVolumeLabels() {
    if (!hwnd_) return;
    const bool winMasterEnabled = (SendMessageW(chkWinVol_, BM_GETCHECK, 0, 0) == BST_CHECKED);
    const bool aimpEnabled = (SendMessageW(chkAimpVol_, BM_GETCHECK, 0, 0) == BST_CHECKED);

    auto setEnabled = [](HWND ctrl, bool enabled) {
        if (ctrl) {
            BOOL want = enabled ? TRUE : FALSE;
            if (IsWindowEnabled(ctrl) != want) {
                EnableWindow(ctrl, want);
                InvalidateRect(ctrl, nullptr, TRUE);
            }
        }
    };

    setEnabled(chkHeadphonesVol_, winMasterEnabled);
    setEnabled(lblChkHeadphonesVol_, winMasterEnabled);
    setEnabled(chkSpeakerVol_, winMasterEnabled);
    setEnabled(lblChkSpeakerVol_, winMasterEnabled);

    if (sliderHeadphonesVol_ && lblHeadphonesVol_) {
        int vol = static_cast<int>(SendMessageW(sliderHeadphonesVol_, TBM_GETPOS, 0, 0));
        std::wstring text = std::to_wstring(vol) + L"%";
        SetWindowTextW(lblHeadphonesVol_, text.c_str());
        bool enabled = winMasterEnabled && (SendMessageW(chkHeadphonesVol_, BM_GETCHECK, 0, 0) == BST_CHECKED);
        setEnabled(sliderHeadphonesVol_, enabled);
        setEnabled(lblHeadphonesVol_, enabled);
    }
    if (sliderSpeakerVol_ && lblSpeakerVol_) {
        int vol = static_cast<int>(SendMessageW(sliderSpeakerVol_, TBM_GETPOS, 0, 0));
        std::wstring text = std::to_wstring(vol) + L"%";
        SetWindowTextW(lblSpeakerVol_, text.c_str());
        bool enabled = winMasterEnabled && (SendMessageW(chkSpeakerVol_, BM_GETCHECK, 0, 0) == BST_CHECKED);
        setEnabled(sliderSpeakerVol_, enabled);
        setEnabled(lblSpeakerVol_, enabled);
    }

    setEnabled(lblAimpHeadphonesVolText_, aimpEnabled);
    if (sliderAimpHeadphonesVol_ && lblAimpHeadphonesVol_) {
        int vol = static_cast<int>(SendMessageW(sliderAimpHeadphonesVol_, TBM_GETPOS, 0, 0));
        std::wstring text = std::to_wstring(vol) + L"%";
        SetWindowTextW(lblAimpHeadphonesVol_, text.c_str());
        setEnabled(sliderAimpHeadphonesVol_, aimpEnabled);
        setEnabled(lblAimpHeadphonesVol_, aimpEnabled);
    }

    setEnabled(lblAimpSpeakerVolText_, aimpEnabled);
    if (sliderAimpSpeakerVol_ && lblAimpSpeakerVol_) {
        int vol = static_cast<int>(SendMessageW(sliderAimpSpeakerVol_, TBM_GETPOS, 0, 0));
        std::wstring text = std::to_wstring(vol) + L"%";
        SetWindowTextW(lblAimpSpeakerVol_, text.c_str());
        setEnabled(sliderAimpSpeakerVol_, aimpEnabled);
        setEnabled(lblAimpSpeakerVol_, aimpEnabled);
    }
}

void OptionsFrame::UpdateHotkeyStatusPreview() {
    if (!lblHkStatus_) return;
    const WORD aimpHk = static_cast<WORD>(SendMessageW(hkAimp_, HKM_GETHOTKEY, 0, 0) & 0xFFFF);
    const WORD sysHk = static_cast<WORD>(SendMessageW(hkSystem_, HKM_GETHOTKEY, 0, 0) & 0xFFFF);

    if (LOBYTE(aimpHk) == 0 && LOBYTE(sysHk) == 0) {
        SetWindowTextW(lblHkStatus_,
            L"Click a box and press any key combo (Esc to cancel). Click Apply to save.");
    } else if (HotkeysEquivalent(aimpHk, sysHk)) {
        SetWindowTextW(lblHkStatus_,
            L"Warning: Both actions use the same hotkey. Choose two different key combos.");
    } else {
        SetWindowTextW(lblHkStatus_,
            L"Hotkey updated — click Apply to register and activate.");
    }
}

void OptionsFrame::UpdateHotkeyStatus(
    HotkeyRegStatus aimpStatus,
    HotkeyRegStatus systemStatus,
    WORD aimpHotkey,
    WORD systemHotkey) {
    if (!lblHkStatus_) return;

    const bool hasAimp = (LOBYTE(aimpHotkey) != 0);
    const bool hasSystem = (LOBYTE(systemHotkey) != 0);

    if (!hasAimp && !hasSystem) {
        SetWindowTextW(lblHkStatus_,
            L"Click a box and press any key combo (Esc to cancel). Works anywhere in Windows.");
    } else if (aimpStatus == HotkeyRegStatus::Duplicate || systemStatus == HotkeyRegStatus::Duplicate ||
               HotkeysEquivalent(aimpHotkey, systemHotkey)) {
        SetWindowTextW(lblHkStatus_,
            L"Warning: Both actions use the same hotkey. Choose two different key combos.");
    } else if (aimpStatus == HotkeyRegStatus::SystemError || systemStatus == HotkeyRegStatus::SystemError) {
        SetWindowTextW(lblHkStatus_,
            L"Warning: Could not install Windows hotkey hook/window. Try a different key combo.");
    } else if (aimpStatus == HotkeyRegStatus::InUseByOtherApp && systemStatus == HotkeyRegStatus::InUseByOtherApp) {
        SetWindowTextW(lblHkStatus_,
            L"Warning: Both hotkeys are reserved or in use by another app. Try different combos.");
    } else if (aimpStatus == HotkeyRegStatus::InUseByOtherApp) {
        SetWindowTextW(lblHkStatus_,
            L"Warning: AIMP-only hotkey is reserved or in use by another app. Try another combo.");
    } else if (systemStatus == HotkeyRegStatus::InUseByOtherApp) {
        SetWindowTextW(lblHkStatus_,
            L"Warning: System-wide hotkey is reserved or in use by another app. Try another combo.");
    } else if (hasAimp && hasSystem) {
        SetWindowTextW(lblHkStatus_,
            L"Global hotkeys active — work anywhere in Windows, even when AIMP is unfocused.");
    } else {
        SetWindowTextW(lblHkStatus_,
            L"Global hotkey active — works anywhere in Windows, even when AIMP is unfocused.");
    }
}
