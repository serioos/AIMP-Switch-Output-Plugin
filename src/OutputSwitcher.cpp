// Audio Output Switcher for AIMP 5.x (Windows x64)
// Two independently hotkey-able actions:
//   1) Toggle AIMP's own output endpoint.
//   2) Toggle Windows' default playback endpoint for all three roles.
// No volume, mute, mixer, or AIMP internal volume APIs are used.

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <mmdeviceapi.h>
#include <propsys.h>
#include <objbase.h>

#include <algorithm>
#include <atomic>
#include <string>
#include <utility>
#include <vector>

#include "apiActions.h"
#include "apiCore.h"
#include "apiMessages.h"

#include "apiObjects.h"
#include "apiOptions.h"
#include "apiPlayer.h"
#include "apiPlugin.h"

namespace {
HINSTANCE g_instance = nullptr;

constexpr wchar_t kPluginName[] = L"Audio Output Switcher";
constexpr wchar_t kPluginAuthor[] = L"OpenAI";
constexpr wchar_t kPluginDescription[] = L"Hotkey switcher for AIMP and Windows playback outputs";
constexpr wchar_t kActionAimpId[] = L"audiooutputs.switch.aimp";
constexpr wchar_t kActionWindowsId[] = L"audiooutputs.switch.windows";
constexpr wchar_t kGroupName[] = L"Player";
constexpr wchar_t kConfigAimpA[] = L"AudioOutputSwitcher\\AimpOutputA";
constexpr wchar_t kConfigAimpB[] = L"AudioOutputSwitcher\\AimpOutputB";
constexpr wchar_t kConfigWindowsA[] = L"AudioOutputSwitcher\\WindowsEndpointA";
constexpr wchar_t kConfigWindowsB[] = L"AudioOutputSwitcher\\WindowsEndpointB";
constexpr wchar_t kConfigNotify[] = L"AudioOutputSwitcher\\ShowNotifications";
constexpr wchar_t kWindowClass[] = L"AIMP.AudioOutputSwitcher.Settings";
const PROPERTYKEY kPkeyDeviceFriendlyName =
    {{0xa45c254e, 0xdf1c, 0x4efd, {0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0}}, 14};

// Simple COM pointer for SDK and Windows COM interfaces.
template<class T> class ComPtr {
public:
    ComPtr() = default;
    explicit ComPtr(T* value) : p_(value) {}
    ComPtr(const ComPtr& other) : p_(other.p_) { if (p_) p_->AddRef(); }
    ComPtr(ComPtr&& other) noexcept : p_(other.p_) { other.p_ = nullptr; }
    ComPtr& operator=(ComPtr other) noexcept { std::swap(p_, other.p_); return *this; }
    ~ComPtr() { reset(); }
    T* get() const { return p_; }
    T** put() { reset(); return &p_; }
    void** put_void() { reset(); return reinterpret_cast<void**>(&p_); }
    T* operator->() const { return p_; }
    explicit operator bool() const { return p_ != nullptr; }
    void reset() { if (p_) { p_->Release(); p_ = nullptr; } }
private:
    T* p_ = nullptr;
};

struct State {
    ComPtr<IAIMPCore> core;
    ComPtr<IAIMPPropertyList> player;
    ComPtr<IAIMPServiceConfig> config;
    ComPtr<IAIMPServiceMessageDispatcher> dispatcher;
    ComPtr<IAIMPAction> actionAimp;
    ComPtr<IAIMPAction> actionWindows;
    bool settingsOpen = false;
} g;

struct ComScope {
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ~ComScope() { if (SUCCEEDED(hr)) CoUninitialize(); }
    bool usable() const { return SUCCEEDED(hr) || hr == RPC_E_CHANGED_MODE; }
};

std::wstring ToWide(IAIMPString* value) {
    if (!value) return {};
    const int len = value->GetLength();
    const TChar* data = value->GetData();
    return data && len > 0 ? std::wstring(data, static_cast<size_t>(len)) : std::wstring();
}

ComPtr<IAIMPString> MakeAimpString(const std::wstring& value) {
    ComPtr<IAIMPString> result;
    if (!g.core || FAILED(g.core->CreateObject(IID_IAIMPString, result.put_void())) || !result)
        return {};
    result->SetData(const_cast<TChar*>(value.c_str()), static_cast<int>(value.size()));
    return result;
}

bool SameText(const std::wstring& a, const std::wstring& b) {
    return a.size() == b.size() &&
        CompareStringOrdinal(a.c_str(), static_cast<int>(a.size()),
                             b.c_str(), static_cast<int>(b.size()), TRUE) == CSTR_EQUAL;
}

bool IsNoSoundOutput(const std::wstring& name) {
    return SameText(name, L"(no sound)") || SameText(name, L"no sound");
}

std::wstring ConfigString(const wchar_t* name) {
    if (!g.config) return {};
    auto key = MakeAimpString(name);
    ComPtr<IAIMPString> value;
    if (key && SUCCEEDED(g.config->GetValueAsString(key.get(), value.put_void())) && value)
        return ToWide(value.get());
    return {};
}

void SetConfigString(const wchar_t* name, const std::wstring& text) {
    if (!g.config) return;
    auto key = MakeAimpString(name);
    auto value = MakeAimpString(text);
    if (key && value) g.config->SetValueAsString(key.get(), value.get());
}

bool ConfigBool(const wchar_t* name, bool defaultValue) {
    if (!g.config) return defaultValue;
    auto key = MakeAimpString(name);
    int value = 0;
    return key && SUCCEEDED(g.config->GetValueAsInt32(key.get(), &value)) ? value != 0 : defaultValue;
}

void SetConfigBool(const wchar_t* name, bool value) {
    if (!g.config) return;
    auto key = MakeAimpString(name);
    if (key) g.config->SetValueAsInt32(key.get(), value ? 1 : 0);
}

std::wstring CurrentAimpOutput() {
    ComPtr<IAIMPString> value;
    if (g.player && SUCCEEDED(g.player->GetValueAsObject(AIMP_PLAYER_PROPID_OUTPUT,
                                                         IID_IAIMPString, value.put_void())) && value)
        return ToWide(value.get());
    return {};
}

std::vector<std::wstring> AvailableAimpOutputs() {
    std::vector<std::wstring> outputs;
    ComPtr<IAIMPObjectList> list;
    if (!g.player || FAILED(g.player->GetValueAsObject(AIMP_PLAYER_PROPID_OUTPUT,
                                                       IID_IAIMPObjectList, list.put_void())) || !list)
        return outputs;
    const int count = list->GetCount();
    for (int i = 0; i < count; ++i) {
        ComPtr<IAIMPString> item;
        if (SUCCEEDED(list->GetObject(i, IID_IAIMPString, item.put_void())) && item) {
            std::wstring name = ToWide(item.get());
            if (!name.empty() && !IsNoSoundOutput(name) &&
                std::none_of(outputs.begin(), outputs.end(),
                    [&](const std::wstring& x) { return SameText(x, name); }))
                outputs.push_back(std::move(name));
        }
    }
    return outputs;
}

bool SetAimpOutput(const std::wstring& name) {
    if (name.empty() || IsNoSoundOutput(name)) return false;
    const auto outputs = AvailableAimpOutputs();
    const auto found = std::find_if(outputs.begin(), outputs.end(),
                                    [&](const std::wstring& x) { return SameText(x, name); });
    if (found == outputs.end()) return false; // never use a stale name or a silent fallback
    auto value = MakeAimpString(*found);
    if (!g.player || !value || FAILED(g.player->SetValueAsObject(AIMP_PLAYER_PROPID_OUTPUT, value.get())))
        return false;
    return SameText(CurrentAimpOutput(), *found); // verify AIMP actually accepted the change
}

void Notify(const std::wstring& message) {
    if (!ConfigBool(kConfigNotify, true)) return;
    if (g.dispatcher)
        g.dispatcher->Send(AIMP_MSG_CMD_SHOW_NOTIFICATION, 0, const_cast<TChar*>(message.c_str()));
}

struct WindowsDevice {
    std::wstring id;
    std::wstring name;
};

std::vector<WindowsDevice> AvailableWindowsOutputs() {
    std::vector<WindowsDevice> devices;
    ComPtr<IMMDeviceEnumerator> enumerator;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                __uuidof(IMMDeviceEnumerator), enumerator.put_void())) || !enumerator)
        return devices;
    ComPtr<IMMDeviceCollection> collection;
    if (FAILED(enumerator->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE,
                                               collection.put_void())) || !collection)
        return devices;
    UINT count = 0;
    if (FAILED(collection->GetCount(&count))) return devices;
    for (UINT i = 0; i < count; ++i) {
        ComPtr<IMMDevice> device;
        if (FAILED(collection->Item(i, device.put_void())) || !device) continue;
        LPWSTR rawId = nullptr;
        if (FAILED(device->GetId(&rawId)) || !rawId) continue;
        WindowsDevice item;
        item.id = rawId;
        CoTaskMemFree(rawId);
        ComPtr<IPropertyStore> properties;
        if (SUCCEEDED(device->OpenPropertyStore(STGM_READ, properties.put_void())) && properties) {
            PROPVARIANT value;
            PropVariantInit(&value);
            if (SUCCEEDED(properties->GetValue(kPkeyDeviceFriendlyName, &value)) &&
                value.vt == VT_LPWSTR && value.pwszVal)
                item.name = value.pwszVal;
            PropVariantClear(&value);
        }
        if (item.name.empty()) item.name = item.id;
        devices.push_back(std::move(item));
    }
    return devices;
}

std::wstring DefaultWindowsOutputId() {
    ComPtr<IMMDeviceEnumerator> enumerator;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                __uuidof(IMMDeviceEnumerator), enumerator.put_void())) || !enumerator)
        return {};
    ComPtr<IMMDevice> device;
    if (FAILED(enumerator->GetDefaultAudioEndpoint(eRender, eConsole, device.put_void())) || !device)
        return {};
    LPWSTR rawId = nullptr;
    if (FAILED(device->GetId(&rawId)) || !rawId) return {};
    std::wstring result = rawId;
    CoTaskMemFree(rawId);
    return result;
}

std::wstring QuoteCommandArgument(const std::wstring& value) {
    std::wstring result = L"\"";
    size_t slashes = 0;
    for (wchar_t ch : value) {
        if (ch == L'\\') { ++slashes; continue; }
        if (ch == L'\"') {
            result.append(slashes * 2 + 1, L'\\');
            result.push_back(L'\"');
            slashes = 0;
            continue;
        }
        result.append(slashes, L'\\');
        slashes = 0;
        result.push_back(ch);
    }
    result.append(slashes * 2, L'\\');
    result.push_back(L'\"');
    return result;
}

bool RunWindowsHelper(const std::wstring& endpointId) {
    wchar_t modulePath[MAX_PATH]{};
    const DWORD n = GetModuleFileNameW(g_instance, modulePath, MAX_PATH);
    if (!n || n >= MAX_PATH) return false;
    std::wstring helperPath(modulePath, n);
    const size_t slash = helperPath.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return false;
    helperPath.resize(slash + 1);
    helperPath += L"OutputSwitcherHelper.exe";
    if (GetFileAttributesW(helperPath.c_str()) == INVALID_FILE_ATTRIBUTES) return false;

    std::wstring command = QuoteCommandArgument(helperPath) + L" --set-default " + QuoteCommandArgument(endpointId);
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(helperPath.c_str(), &command[0], nullptr, nullptr, FALSE,
                        CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process))
        return false;
    const DWORD wait = WaitForSingleObject(process.hProcess, 5000);
    DWORD exitCode = 1;
    if (wait == WAIT_OBJECT_0) GetExitCodeProcess(process.hProcess, &exitCode);
    else if (wait == WAIT_TIMEOUT) TerminateProcess(process.hProcess, 99);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    if (wait != WAIT_OBJECT_0 || exitCode != 0) return false;
    return SameText(DefaultWindowsOutputId(), endpointId);
}

void ToggleAimpOutput() {
    const std::wstring a = ConfigString(kConfigAimpA);
    const std::wstring b = ConfigString(kConfigAimpB);
    if (a.empty() || b.empty() || SameText(a, b)) {
        Notify(L"Output Switcher: choose two different AIMP outputs in the plugin settings.");
        return;
    }
    const std::wstring current = CurrentAimpOutput();
    const std::wstring target = SameText(current, a) ? b : a;
    if (!SetAimpOutput(target)) {
        Notify(L"Output Switcher: AIMP could not activate the selected output. Check that it is connected and available.");
        return;
    }
    Notify(std::wstring(L"AIMP output: ") + target);
}

void ToggleWindowsOutput() {
    const std::wstring a = ConfigString(kConfigWindowsA);
    const std::wstring b = ConfigString(kConfigWindowsB);
    if (a.empty() || b.empty() || SameText(a, b)) {
        Notify(L"Output Switcher: choose two different Windows outputs in the plugin settings.");
        return;
    }
    const std::wstring current = DefaultWindowsOutputId();
    const std::wstring target = current == a ? b : a;
    const auto devices = AvailableWindowsOutputs();
    const bool targetIsActive = std::any_of(devices.begin(), devices.end(),
        [&](const WindowsDevice& device) { return device.id == target; });
    if (!targetIsActive) {
        Notify(L"Output Switcher: the next Windows output is disconnected or disabled.");
        return;
    }
    if (!RunWindowsHelper(target)) {
        Notify(L"Output Switcher: Windows did not accept the output change. No volume settings were changed.");
        return;
    }
    auto found = std::find_if(devices.begin(), devices.end(), [&](const WindowsDevice& d) { return d.id == target; });
    Notify(std::wstring(L"Windows default output: ") + (found == devices.end() ? target : found->name));
}

struct Choice { std::wstring label; std::wstring value; };
struct DialogData {
    HWND window = nullptr;
    HWND combo[4]{};
    HWND notify = nullptr;
    HFONT font = nullptr;
    std::vector<Choice> aimpChoices;
    std::vector<Choice> windowsChoices;
    bool done = false;
    bool accepted = false;
};

enum : int { ID_AIMP_A = 101, ID_AIMP_B = 102, ID_WIN_A = 103, ID_WIN_B = 104,
             ID_NOTIFY = 105, ID_OK = 106, ID_CANCEL = 107 };

void AddChoice(HWND combo, const Choice& item) {
    const LRESULT index = SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item.label.c_str()));
    if (index >= 0) SendMessageW(combo, CB_SETITEMDATA, static_cast<WPARAM>(index), static_cast<LPARAM>(index));
}

void FillCombo(HWND combo, const std::vector<Choice>& choices, const std::wstring& selected) {
    int selection = CB_ERR;
    for (size_t i = 0; i < choices.size(); ++i) {
        AddChoice(combo, choices[i]);
        if (choices[i].value == selected) selection = static_cast<int>(i);
    }
    SendMessageW(combo, CB_SETCURSEL, selection, 0);
}

std::wstring ComboValue(HWND combo, const std::vector<Choice>& choices) {
    const LRESULT index = SendMessageW(combo, CB_GETCURSEL, 0, 0);
    return index >= 0 && static_cast<size_t>(index) < choices.size() ? choices[static_cast<size_t>(index)].value : L"";
}

LRESULT CALLBACK SettingsProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    DialogData* data = reinterpret_cast<DialogData*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        auto create = reinterpret_cast<CREATESTRUCTW*>(lParam);
        data = static_cast<DialogData*>(create->lpCreateParams);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(data));
        data->window = window;
    }
    switch (message) {
    case WM_COMMAND:
        if (data) {
            switch (LOWORD(wParam)) {
            case ID_OK: data->accepted = true; data->done = true; return 0;
            case ID_CANCEL: data->done = true; return 0;
            }
        }
        break;
    case WM_CLOSE:
        if (data) data->done = true;
        return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

bool RegisterSettingsClass() {
    WNDCLASSEXW existing{};
    if (GetClassInfoExW(g_instance, kWindowClass, &existing)) return true;
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = SettingsProc;
    wc.hInstance = g_instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    wc.lpszClassName = kWindowClass;
    return RegisterClassExW(&wc) != 0;
}

void ShowSettings(HWND parent) {
    if (g.settingsOpen || !RegisterSettingsClass()) return;
    g.settingsOpen = true;
    DialogData data;
    for (const auto& output : AvailableAimpOutputs()) data.aimpChoices.push_back({output, output});
    if (data.aimpChoices.empty()) data.aimpChoices.push_back({L"(AIMP did not report any output devices)", L""});

    ComScope com;
    if (com.usable()) {
        for (const auto& device : AvailableWindowsOutputs()) {
            std::wstring suffix = device.id.size() > 12 ? device.id.substr(device.id.size() - 12) : device.id;
            data.windowsChoices.push_back({device.name + L"  [" + suffix + L"]", device.id});
        }
    }
    if (data.windowsChoices.empty()) data.windowsChoices.push_back({L"(No active Windows output devices found)", L""});

    auto keepMissing = [](std::vector<Choice>& list, const std::wstring& saved, const wchar_t* label) {
        if (saved.empty()) return;
        if (std::none_of(list.begin(), list.end(), [&](const Choice& c) { return c.value == saved; }))
            list.push_back({std::wstring(label) + saved, saved});
    };
    keepMissing(data.aimpChoices, ConfigString(kConfigAimpA), L"(Unavailable) ");
    keepMissing(data.aimpChoices, ConfigString(kConfigAimpB), L"(Unavailable) ");
    keepMissing(data.windowsChoices, ConfigString(kConfigWindowsA), L"(Disconnected) ");
    keepMissing(data.windowsChoices, ConfigString(kConfigWindowsB), L"(Disconnected) ");

    const int width = 610, height = 390, margin = 18;
    RECT outer{0, 0, width, height};
    AdjustWindowRectEx(&outer, WS_CAPTION | WS_SYSMENU, FALSE, WS_EX_DLGMODALFRAME | WS_EX_CONTROLPARENT);
    data.window = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_CONTROLPARENT, kWindowClass,
        L"Audio Output Switcher — Settings", WS_POPUP | WS_CAPTION | WS_SYSMENU,
        CW_USEDEFAULT, CW_USEDEFAULT, outer.right - outer.left, outer.bottom - outer.top,
        parent, nullptr, g_instance, &data);
    if (!data.window) { g.settingsOpen = false; return; }

    data.font = reinterpret_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
    auto make = [&](const wchar_t* cls, const std::wstring& text, DWORD style,
                    int x, int y, int w, int h, int id) -> HWND {
        HWND control = CreateWindowExW(0, cls, text.c_str(), WS_CHILD | WS_VISIBLE | style,
            x, y, w, h, data.window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g_instance, nullptr);
        if (control) SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(data.font), TRUE);
        return control;
    };
    const int contentWidth = width - margin * 2;
    make(L"STATIC", L"AIMP only — these choices change where AIMP plays, not other apps.",
         SS_LEFT, margin, 16, contentWidth, 22, -1);
    make(L"STATIC", L"AIMP output A (headphones):", SS_LEFT, margin, 45, 215, 20, -1);
    make(L"STATIC", L"AIMP output B (Bluetooth speaker):", SS_LEFT, margin + 285, 45, 285, 20, -1);
    data.combo[0] = make(L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST,
                         margin, 68, 270, 240, ID_AIMP_A);
    data.combo[1] = make(L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST,
                         margin + 285, 68, 270, 240, ID_AIMP_B);

    make(L"STATIC", L"Windows default output — affects the system default for all three roles.",
         SS_LEFT, margin, 126, contentWidth, 22, -1);
    make(L"STATIC", L"Windows output A (headphones):", SS_LEFT, margin, 155, 270, 20, -1);
    make(L"STATIC", L"Windows output B (Bluetooth speaker):", SS_LEFT, margin + 285, 155, 285, 20, -1);
    data.combo[2] = make(L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST,
                         margin, 178, 270, 240, ID_WIN_A);
    data.combo[3] = make(L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST,
                         margin + 285, 178, 270, 240, ID_WIN_B);
    make(L"STATIC", L"Tip: choose explicit AIMP devices (not ‘Windows Default’) for independent AIMP switching.",
         SS_LEFT, margin, 228, contentWidth, 30, -1);
    make(L"STATIC", L"Assign each action in Settings → Player → Hotkeys. Use Global 1/2 to work while AIMP is in the background.",
         SS_LEFT, margin, 260, contentWidth, 36, -1);
    data.notify = make(L"BUTTON", L"Show a notification after switching", WS_TABSTOP | BS_AUTOCHECKBOX,
                       margin, 305, contentWidth, 22, ID_NOTIFY);
    SendMessageW(data.notify, BM_SETCHECK, ConfigBool(kConfigNotify, true) ? BST_CHECKED : BST_UNCHECKED, 0);
    make(L"BUTTON", L"OK", WS_TABSTOP | BS_DEFPUSHBUTTON, width - margin - 190, 335, 82, 28, ID_OK);
    make(L"BUTTON", L"Cancel", WS_TABSTOP, width - margin - 98, 335, 80, 28, ID_CANCEL);

    FillCombo(data.combo[0], data.aimpChoices, ConfigString(kConfigAimpA));
    FillCombo(data.combo[1], data.aimpChoices, ConfigString(kConfigAimpB));
    FillCombo(data.combo[2], data.windowsChoices, ConfigString(kConfigWindowsA));
    FillCombo(data.combo[3], data.windowsChoices, ConfigString(kConfigWindowsB));
    for (HWND combo : data.combo) SendMessageW(combo, CB_SETDROPPEDWIDTH, 480, 0);

    RECT parentRect{};
    RECT windowRect{};
    GetWindowRect(data.window, &windowRect);
    if (!parent || !GetWindowRect(parent, &parentRect)) SystemParametersInfoW(SPI_GETWORKAREA, 0, &parentRect, 0);
    SetWindowPos(data.window, nullptr,
        parentRect.left + ((parentRect.right - parentRect.left) - (windowRect.right - windowRect.left)) / 2,
        parentRect.top + ((parentRect.bottom - parentRect.top) - (windowRect.bottom - windowRect.top)) / 2,
        0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);

    if (parent) EnableWindow(parent, FALSE);
    ShowWindow(data.window, SW_SHOW);
    SetFocus(data.combo[0]);
    MSG message{};
    while (!data.done) {
        const BOOL result = GetMessageW(&message, nullptr, 0, 0);
        if (result <= 0) break;
        if (!IsDialogMessageW(data.window, &message)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    if (data.accepted) {
        SetConfigString(kConfigAimpA, ComboValue(data.combo[0], data.aimpChoices));
        SetConfigString(kConfigAimpB, ComboValue(data.combo[1], data.aimpChoices));
        SetConfigString(kConfigWindowsA, ComboValue(data.combo[2], data.windowsChoices));
        SetConfigString(kConfigWindowsB, ComboValue(data.combo[3], data.windowsChoices));
        SetConfigBool(kConfigNotify, SendMessageW(data.notify, BM_GETCHECK, 0, 0) == BST_CHECKED);
        if (g.config) g.config->FlushCache();
    }
    if (parent) EnableWindow(parent, TRUE);
    DestroyWindow(data.window);
    if (parent) SetForegroundWindow(parent);
    g.settingsOpen = false;
}

class ActionEvent final : public IAIMPActionEvent {
public:
    explicit ActionEvent(bool windows) : windows_(windows) {}
    HRESULT WINAPI QueryInterface(REFIID iid, void** out) override {
        if (!out) return E_POINTER;
        if (IsEqualIID(iid, IID_IUnknown) || IsEqualIID(iid, IID_IAIMPActionEvent)) {
            *out = static_cast<IAIMPActionEvent*>(this); AddRef(); return S_OK;
        }
        *out = nullptr;
        return E_NOINTERFACE;
    }
    ULONG WINAPI AddRef() override { return ++refs_; }
    ULONG WINAPI Release() override {
        const ULONG value = --refs_;
        if (value == 0) delete this;
        return value;
    }
    void WINAPI OnExecute(IUnknown*) override {
        if (!windows_) {
            ToggleAimpOutput();
            return;
        }
        ComScope com;
        if (!com.usable()) {
            Notify(L"Output Switcher: Windows audio COM could not be initialized.");
            return;
        }
        ToggleWindowsOutput();
    }
private:
    bool windows_;
    std::atomic<ULONG> refs_{1};
};

class Plugin final : public IAIMPPlugin, public IAIMPExternalSettingsDialog {
public:
    HRESULT WINAPI QueryInterface(REFIID iid, void** out) override {
        if (!out) return E_POINTER;
        if (IsEqualIID(iid, IID_IUnknown))
            *out = static_cast<IAIMPPlugin*>(this);
        else if (IsEqualIID(iid, IID_IAIMPExternalSettingsDialog))
            *out = static_cast<IAIMPExternalSettingsDialog*>(this);
        else { *out = nullptr; return E_NOINTERFACE; }
        AddRef();
        return S_OK;
    }
    ULONG WINAPI AddRef() override { return ++refs_; }
    ULONG WINAPI Release() override { return --refs_; }

    TChar* WINAPI InfoGet(int index) override {
        switch (index) {
        case AIMP_PLUGIN_INFO_NAME: return const_cast<TChar*>(kPluginName);
        case AIMP_PLUGIN_INFO_AUTHOR: return const_cast<TChar*>(kPluginAuthor);
        case AIMP_PLUGIN_INFO_SHORT_DESCRIPTION: return const_cast<TChar*>(kPluginDescription);
        default: return nullptr;
        }
    }
    LongWord WINAPI InfoGetCategories() override { return AIMP_PLUGIN_CATEGORY_ADDONS; }

    HRESULT WINAPI Initialize(IAIMPCore* core) override {
        if (!core) return E_INVALIDARG;
        g.core = ComPtr<IAIMPCore>(core);
        core->AddRef();
        ComPtr<IUnknown> playerService;
        if (FAILED(core->QueryInterface(IID_IAIMPServicePlayer, playerService.put_void())) || !playerService ||
            FAILED(playerService->QueryInterface(IID_IAIMPPropertyList, g.player.put_void())) || !g.player ||
            FAILED(core->QueryInterface(IID_IAIMPServiceConfig, g.config.put_void())) || !g.config) {
            Cleanup();
            return E_NOINTERFACE;
        }
        core->QueryInterface(IID_IAIMPServiceMessageDispatcher, g.dispatcher.put_void());
        HRESULT hr = RegisterAction(kActionAimpId, L"Switch AIMP output (A/B)", g.actionAimp, false);
        if (SUCCEEDED(hr))
            hr = RegisterAction(kActionWindowsId, L"Switch Windows output for all apps (A/B)", g.actionWindows, true);
        if (FAILED(hr)) { Cleanup(); return hr; }
        return S_OK;
    }

    HRESULT WINAPI Finalize() override { Cleanup(); return S_OK; }
    void WINAPI SystemNotification(int, IUnknown*) override {}
    void WINAPI Show(HWND parent) override { ShowSettings(parent); }

private:
    HRESULT RegisterAction(const wchar_t* id, const wchar_t* name,
                           ComPtr<IAIMPAction>& destination, bool windows) {
        ComPtr<IAIMPAction> action;
        if (FAILED(g.core->CreateObject(IID_IAIMPAction, action.put_void())) || !action) return E_FAIL;
        auto actionId = MakeAimpString(id);
        auto actionName = MakeAimpString(name);
        auto groupName = MakeAimpString(kGroupName);
        if (!actionId || !actionName || !groupName) return E_FAIL;
        ComPtr<ActionEvent> event(new ActionEvent(windows));
        HRESULT hr = action->SetValueAsObject(AIMP_ACTION_PROPID_ID, actionId.get());
        if (SUCCEEDED(hr)) hr = action->SetValueAsObject(AIMP_ACTION_PROPID_NAME, actionName.get());
        if (SUCCEEDED(hr)) hr = action->SetValueAsObject(AIMP_ACTION_PROPID_GROUPNAME, groupName.get());
        if (SUCCEEDED(hr)) hr = action->SetValueAsObject(AIMP_ACTION_PROPID_EVENT, event.get());
        if (SUCCEEDED(hr)) hr = g.core->RegisterExtension(IID_IAIMPServiceActionManager, action.get());
        if (SUCCEEDED(hr)) destination = action;
        return hr;
    }

    static void Cleanup() {
        if (g.core && g.actionAimp) g.core->UnregisterExtension(g.actionAimp.get());
        if (g.core && g.actionWindows) g.core->UnregisterExtension(g.actionWindows.get());
        g.actionAimp.reset();
        g.actionWindows.reset();
        g.dispatcher.reset();
        g.config.reset();
        g.player.reset();
        g.core.reset();
    }

    std::atomic<ULONG> refs_{1};
};

Plugin g_plugin;
} // namespace

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_instance = instance;
        DisableThreadLibraryCalls(instance);
    }
    return TRUE;
}

extern "C" __declspec(dllexport) HRESULT WINAPI AIMPPluginGetHeader(IAIMPPlugin** header) {
    if (!header) return E_POINTER;
    *header = &g_plugin;
    g_plugin.AddRef();
    return S_OK;
}
