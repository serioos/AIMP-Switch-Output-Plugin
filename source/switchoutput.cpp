// SwitchOutput for AIMP 5.x  -  rewritten from scratch (C++17, Win32, no external deps)
//
// Registers a hotkey-able action that switches AIMP's sound output between two
// user-selected devices. Settings are stored under the same config keys as the
// original plugin (SwitchOutput\Device1 / SwitchOutput\Device2), so existing
// user settings carry over.

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <mmreg.h>
#include <mmdeviceapi.h>
#include <audiopolicy.h>
#include <objbase.h>

#include <algorithm>
#include <atomic>
#include <memory>
#include <cstdlib>
#include <cwchar>
#include <string>
#include <vector>

#include "apiActions.h"
#include "apiCore.h"
#include "apiMUI.h"
#include "apiMessages.h"
#include "apiObjects.h"
#include "apiOptions.h"
#include "apiPlayer.h"
#include "apiPlugin.h"

namespace {

HINSTANCE g_inst = nullptr;   // this DLL, set in DllMain

// ---------------------------------------------------------------------------
// Constants
// ---------------------------------------------------------------------------

const wchar_t kPluginName[]  = L"SwitchOutput v1.5.0 Safe";
const wchar_t kPluginAuthor[] = L"Artem Izmaylov (rewrite)";
const wchar_t kPluginDesc[]  = L"Safely switches AIMP and Windows playback outputs without changing volume";

const wchar_t kActionId[]       = L"aimp.switchoutput.action.toggle";
const wchar_t kActionIdSys[]    = L"aimp.switchoutput.action.toggle.system";
const wchar_t kCfgSysDevice1[]  = L"SwitchOutput\\SystemDevice1";   // endpoint IDs
const wchar_t kCfgSysDevice2[]  = L"SwitchOutput\\SystemDevice2";
const wchar_t kCfgSysVariant[]  = L"SwitchOutput\\SystemVariant";   // last working method (0..2)
const wchar_t kCfgDevice1[]     = L"SwitchOutput\\Device1";
const wchar_t kCfgDevice2[]     = L"SwitchOutput\\Device2";
const wchar_t kCfgNotify[]      = L"SwitchOutput\\ShowNotification";
const wchar_t kHotkeysFrameId[] = L"OptionsFrameHotkeys";
const wchar_t kHotkeysSearch[]  = L"OptionsFrameHotkeys\\Search";

// ---------------------------------------------------------------------------
// Tiny COM smart pointer
// ---------------------------------------------------------------------------

template <class T>
class Ptr {
public:
    Ptr() = default;
    explicit Ptr(T* raw) : p_(raw) {}              // takes ownership (no AddRef)
    Ptr(const Ptr& o) : p_(o.p_) { if (p_) p_->AddRef(); }
    Ptr(Ptr&& o) noexcept : p_(o.p_) { o.p_ = nullptr; }
    Ptr& operator=(Ptr o) noexcept { std::swap(p_, o.p_); return *this; }
    ~Ptr() { reset(); }

    T* get() const { return p_; }
    T* operator->() const { return p_; }
    explicit operator bool() const { return p_ != nullptr; }

    void reset() { if (p_) { p_->Release(); p_ = nullptr; } }
    // For out-parameters: releases the current value and returns the slot.
    void** put_void() { reset(); return reinterpret_cast<void**>(&p_); }
    T** put() { reset(); return &p_; }

private:
    T* p_ = nullptr;
};

// ---------------------------------------------------------------------------
// Plugin-wide state (main thread only, as everything in AIMP's UI API is)
// ---------------------------------------------------------------------------

struct State {
    Ptr<IAIMPCore>                  core;
    Ptr<IAIMPPropertyList>          player;      // IAIMPServicePlayer's property list
    Ptr<IAIMPServiceConfig>         config;
    Ptr<IAIMPServiceMUI>            mui;
    Ptr<IAIMPServiceMessageDispatcher> dispatcher;
    Ptr<IAIMPAction>                action;
    Ptr<IAIMPAction>                actionSys;
    bool                            dialogOpen = false;
} g;

// ---------------------------------------------------------------------------
// AIMP string helpers
// ---------------------------------------------------------------------------

std::wstring ToWide(IAIMPString* s) {
    if (!s) return {};
    const int len = s->GetLength();
    const TChar* data = s->GetData();
    return (data && len > 0) ? std::wstring(data, static_cast<size_t>(len)) : std::wstring();
}

Ptr<IAIMPString> MakeString(const std::wstring& w) {
    Ptr<IAIMPString> s;
    if (g.core && SUCCEEDED(g.core->CreateObject(IID_IAIMPString, s.put_void()))) {
        s->SetData(const_cast<TChar*>(w.c_str()), static_cast<int>(w.size()));
    } else {
        s.reset();
    }
    return s;
}

bool EqualsNoCase(const std::wstring& a, const std::wstring& b) {
    return a.size() == b.size() &&
           CompareStringOrdinal(a.c_str(), static_cast<int>(a.size()),
                                b.c_str(), static_cast<int>(b.size()), TRUE) == CSTR_EQUAL;
}

// ---------------------------------------------------------------------------
// Localization (keys live in the "Common" section of Langs\*.lng)
// ---------------------------------------------------------------------------

struct Default { const wchar_t* key; const wchar_t* text; };
const Default kDefaults[] = {
    { L"aimp.switchoutput.action.toggle",     L"Toggle AIMP output device" },
    { L"aimp.switchoutput.action.toggle.g",   L"Player" },
    { L"aimp.switchoutput.action.system",     L"Toggle Windows default output device" },
    { L"aimp.switchoutput.dlg.sys1",          L"Windows default output 1:" },
    { L"aimp.switchoutput.dlg.sys2",          L"Windows default output 2:" },
    { L"aimp.switchoutput.dlg.none",          L"(none)" },
    { L"aimp.switchoutput.dlg.disconnected",  L"(not connected)" },
    { L"aimp.switchoutput.msg.system",        L"Windows output: %s" },
    { L"aimp.switchoutput.msg.sysnotconfigured", L"SwitchOutput: no Windows devices configured" },
    { L"aimp.switchoutput.dlg.settings",      L"SwitchOutput Plugin - Settings" },
    { L"aimp.switchoutput.dlg.device1",       L"AIMP output 1:" },
    { L"aimp.switchoutput.dlg.device2",       L"AIMP output 2:" },
    { L"aimp.switchoutput.dlg.notify",        L"Show a notification after switching" },
    { L"aimp.switchoutput.dlg.hotkeyhint",    L"[!] Click here to set up a hotkey in Settings\\Player\\Hotkeys" },
    { L"aimp.switchoutput.dlg.ok",            L"OK" },
    { L"aimp.switchoutput.dlg.cancel",        L"Cancel" },
    { L"aimp.switchoutput.msg.switched",      L"Output: %s" },
    { L"aimp.switchoutput.msg.notconfigured", L"SwitchOutput: no devices configured" },
    { L"aimp.switch.err.failed",              L"Cannot switch to %s" },
    { L"aimp.switch.err.unavailable",         L"%s is unavailable" },
};

std::wstring Tr(const wchar_t* key) {
    if (g.mui) {
        Ptr<IAIMPString> k = MakeString(std::wstring(L"Common\\") + key);
        Ptr<IAIMPString> v;
        if (k && SUCCEEDED(g.mui->GetValue(k.get(), v.put())) && v) {
            std::wstring w = ToWide(v.get());
            if (!w.empty()) return w;
        }
    }
    for (const auto& d : kDefaults)
        if (wcscmp(d.key, key) == 0) return d.text;
    return key;
}

std::wstring TrFmt(const wchar_t* key, const std::wstring& arg) {
    std::wstring s = Tr(key);
    const size_t pos = s.find(L"%s");
    if (pos != std::wstring::npos) s.replace(pos, 2, arg);
    return s;
}

// ---------------------------------------------------------------------------
// Settings
// ---------------------------------------------------------------------------

std::wstring CfgGetString(const wchar_t* key) {
    if (!g.config) return {};
    Ptr<IAIMPString> k = MakeString(key), v;
    if (k && SUCCEEDED(g.config->GetValueAsString(k.get(), v.put())) && v) return ToWide(v.get());
    return {};
}

void CfgSetString(const wchar_t* key, const std::wstring& value) {
    if (!g.config) return;
    Ptr<IAIMPString> k = MakeString(key), v = MakeString(value);
    if (k && v) g.config->SetValueAsString(k.get(), v.get());
}

bool CfgGetBool(const wchar_t* key, bool def) {
    if (!g.config) return def;
    Ptr<IAIMPString> k = MakeString(key);
    int v = 0;
    if (k && SUCCEEDED(g.config->GetValueAsInt32(k.get(), &v))) return v != 0;
    return def;
}

void CfgSetBool(const wchar_t* key, bool value) {
    if (!g.config) return;
    Ptr<IAIMPString> k = MakeString(key);
    if (k) g.config->SetValueAsInt32(k.get(), value ? 1 : 0);
}

// ---------------------------------------------------------------------------
// Sound output access (AIMP_PLAYER_PROPID_OUTPUT)
// ---------------------------------------------------------------------------

std::wstring GetCurrentOutput() {
    Ptr<IAIMPString> s;
    if (g.player && SUCCEEDED(g.player->GetValueAsObject(AIMP_PLAYER_PROPID_OUTPUT,
                                                         IID_IAIMPString, s.put_void())) && s)
        return ToWide(s.get());
    return {};
}

std::vector<std::wstring> GetAvailableOutputs() {
    std::vector<std::wstring> result;
    Ptr<IAIMPObjectList> list;
    if (!g.player || FAILED(g.player->GetValueAsObject(AIMP_PLAYER_PROPID_OUTPUT,
                                                       IID_IAIMPObjectList, list.put_void())) || !list)
        return result;
    const int count = list->GetCount();
    result.reserve(count > 0 ? static_cast<size_t>(count) : 0);
    for (int i = 0; i < count; ++i) {
        Ptr<IAIMPString> s;
        if (SUCCEEDED(list->GetObject(i, IID_IAIMPString, s.put_void())) && s) {
            std::wstring w = ToWide(s.get());
            if (!w.empty()) result.push_back(std::move(w));
        }
    }
    return result;
}

bool SetOutput(const std::wstring& name) {
    Ptr<IAIMPString> s = MakeString(name);
    if (!g.player || !s) return false;
    if (FAILED(g.player->SetValueAsObject(AIMP_PLAYER_PROPID_OUTPUT, s.get()))) return false;
    // Verify: AIMP silently keeps the old device if the new one cannot be opened.
    return EqualsNoCase(GetCurrentOutput(), name);
}

// ---------------------------------------------------------------------------
// User feedback (non-blocking, uses AIMP's own notification line)
// ---------------------------------------------------------------------------

void Notify(const std::wstring& text) {
    if (g.dispatcher)
        g.dispatcher->Send(AIMP_MSG_CMD_SHOW_NOTIFICATION, 0, const_cast<TChar*>(text.c_str()));
}

// ---------------------------------------------------------------------------
// Tiny step log for the Windows-device switch: %TEMP%\aimp_switchOutput.log
// (truncated at the start of each system switch; both AIMP and the helper
// process append to it, so the last line shows how far things got)
// ---------------------------------------------------------------------------

std::wstring LogPath() {
    wchar_t tmp[MAX_PATH + 2] = {};
    const DWORD n = GetTempPathW(MAX_PATH, tmp);
    return std::wstring(tmp, n) + L"aimp_switchOutput.log";
}

void LogReset() { DeleteFileW(LogPath().c_str()); }

void Log(const std::wstring& text) {
    HANDLE f = CreateFileW(LogPath().c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return;
    const std::wstring line = L"[pid " + std::to_wstring(GetCurrentProcessId()) + L"] " + text + L"\r\n";
    const int len = WideCharToMultiByte(CP_UTF8, 0, line.c_str(), static_cast<int>(line.size()),
                                        nullptr, 0, nullptr, nullptr);
    std::string utf8(static_cast<size_t>(len), '\0');
    WideCharToMultiByte(CP_UTF8, 0, line.c_str(), static_cast<int>(line.size()), &utf8[0], len, nullptr, nullptr);
    DWORD written = 0;
    WriteFile(f, utf8.data(), static_cast<DWORD>(utf8.size()), &written, nullptr);
    CloseHandle(f);
}

// ---------------------------------------------------------------------------
// Windows default playback device
//
// Windows has no documented API for changing the default endpoint. This uses
// the long-standing undocumented IPolicyConfig interface (Windows 10 / 11
// layout), the same one used by SoundVolumeView, AudioDeviceCmdlets, etc.
// Everything is isolated here and fails soft if the interface is unavailable.
// ---------------------------------------------------------------------------

static const CLSID kClsidPolicyConfig =
    {0x870af99c, 0x171d, 0x4f9e, {0xaf, 0x0d, 0xe6, 0x3d, 0xf4, 0x0c, 0x2b, 0xc9}};
static const IID kIidPolicyConfig =
    {0xf8679f50, 0x850a, 0x41cf, {0x9c, 0x72, 0x43, 0x0f, 0x29, 0x02, 0x90, 0xc8}};

}  // namespace  -- NOTE: COM interface declarations must NOT live in an anonymous namespace.
// With internal linkage GCC sees no implementers, "devirtualizes" every call through
// the interface to __cxa_pure_virtual and the call crashes at runtime.
struct IPolicyConfig : public IUnknown {
    virtual HRESULT WINAPI GetMixFormat(PCWSTR, WAVEFORMATEX**) = 0;
    virtual HRESULT WINAPI GetDeviceFormat(PCWSTR, INT, WAVEFORMATEX**) = 0;
    virtual HRESULT WINAPI ResetDeviceFormat(PCWSTR) = 0;
    virtual HRESULT WINAPI SetDeviceFormat(PCWSTR, WAVEFORMATEX*, WAVEFORMATEX*) = 0;
    virtual HRESULT WINAPI GetProcessingPeriod(PCWSTR, INT, PINT64, PINT64) = 0;
    virtual HRESULT WINAPI SetProcessingPeriod(PCWSTR, PINT64) = 0;
    virtual HRESULT WINAPI GetShareMode(PCWSTR, void*) = 0;
    virtual HRESULT WINAPI SetShareMode(PCWSTR, void*) = 0;
    virtual HRESULT WINAPI GetPropertyValue(PCWSTR, const PROPERTYKEY&, PROPVARIANT*) = 0;
    virtual HRESULT WINAPI SetPropertyValue(PCWSTR, const PROPERTYKEY&, PROPVARIANT*) = 0;
    virtual HRESULT WINAPI SetDefaultEndpoint(PCWSTR, ERole) = 0;
    virtual HRESULT WINAPI SetEndpointVisibility(PCWSTR, INT) = 0;
};
namespace {


// Older "Vista" layout (no ResetDeviceFormat), different IID/CLSID pair.
static const CLSID kClsidPolicyConfigVista =
    {0x294935ce, 0xf637, 0x4e7c, {0xa4, 0x1b, 0xab, 0x25, 0x54, 0x60, 0xb8, 0x62}};
static const IID kIidPolicyConfigVista =
    {0x568b9108, 0x44bf, 0x40b4, {0x90, 0x06, 0x86, 0xaf, 0xe5, 0xb5, 0xa6, 0x20}};

}  // namespace  -- NOTE: COM interface declarations must NOT live in an anonymous namespace.
// With internal linkage GCC sees no implementers, "devirtualizes" every call through
// the interface to __cxa_pure_virtual and the call crashes at runtime.
struct IPolicyConfigVista : public IUnknown {
    virtual HRESULT WINAPI GetMixFormat(PCWSTR, WAVEFORMATEX**) = 0;
    virtual HRESULT WINAPI GetDeviceFormat(PCWSTR, INT, WAVEFORMATEX**) = 0;
    virtual HRESULT WINAPI SetDeviceFormat(PCWSTR, WAVEFORMATEX*, WAVEFORMATEX*) = 0;
    virtual HRESULT WINAPI GetProcessingPeriod(PCWSTR, INT, PINT64, PINT64) = 0;
    virtual HRESULT WINAPI SetProcessingPeriod(PCWSTR, PINT64) = 0;
    virtual HRESULT WINAPI GetShareMode(PCWSTR, void*) = 0;
    virtual HRESULT WINAPI SetShareMode(PCWSTR, void*) = 0;
    virtual HRESULT WINAPI GetPropertyValue(PCWSTR, const PROPERTYKEY&, PROPVARIANT*) = 0;
    virtual HRESULT WINAPI SetPropertyValue(PCWSTR, const PROPERTYKEY&, PROPVARIANT*) = 0;
    virtual HRESULT WINAPI SetDefaultEndpoint(PCWSTR, ERole) = 0;
    virtual HRESULT WINAPI SetEndpointVisibility(PCWSTR, INT) = 0;
};
namespace {


// Each variant is a (class, interface, layout) triple. The helper process tries
// them one at a time; the parent remembers the first one that really works.
struct Variant { const CLSID* clsid; const IID* iid; bool vista; const wchar_t* name; };
const Variant kVariants[] = {
    { &kClsidPolicyConfig,      &kIidPolicyConfig,      false, L"client-clsid/win7-iid" },
    { &kClsidPolicyConfigVista, &kIidPolicyConfigVista, true,  L"vista-clsid/vista-iid" },
    { &kClsidPolicyConfig,      &kIidPolicyConfigVista, true,  L"client-clsid/vista-iid" },
};
const int kVariantCount = static_cast<int>(sizeof(kVariants) / sizeof(kVariants[0]));

// PKEY_Device_DeviceDesc {a45c254e-df1c-4efd-8020-67d146a850e0}, 2
static const PROPERTYKEY kPkeyDeviceDesc =
    {{0xa45c254e, 0xdf1c, 0x4efd, {0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0}}, 2};

// PKEY_Device_FriendlyName {a45c254e-df1c-4efd-8020-67d146a850e0}, 14
static const PROPERTYKEY kPkeyFriendlyName =
    {{0xa45c254e, 0xdf1c, 0x4efd, {0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0}}, 14};

struct SysDevice { std::wstring id, name, desc; };   // desc = short name, e.g. "Speakers"

// RAII for COM on the calling thread. AIMP's UI thread is normally already
// initialized; RPC_E_CHANGED_MODE just means "use it as it is".
struct ComScope {
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ~ComScope() { if (SUCCEEDED(hr)) CoUninitialize(); }
    bool usable() const { return SUCCEEDED(hr) || hr == RPC_E_CHANGED_MODE; }
};

std::vector<SysDevice> EnumSystemDevices() {
    std::vector<SysDevice> out;
    Ptr<IMMDeviceEnumerator> en;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                __uuidof(IMMDeviceEnumerator), en.put_void())) || !en)
        return out;
    Ptr<IMMDeviceCollection> col;
    if (FAILED(en->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, col.put())) || !col) return out;
    UINT n = 0;
    col->GetCount(&n);
    for (UINT i = 0; i < n; ++i) {
        Ptr<IMMDevice> dev;
        if (FAILED(col->Item(i, dev.put())) || !dev) continue;
        LPWSTR id = nullptr;
        if (FAILED(dev->GetId(&id)) || !id) continue;
        SysDevice d{ id, id, L"" };
        CoTaskMemFree(id);
        Ptr<IPropertyStore> props;
        if (SUCCEEDED(dev->OpenPropertyStore(STGM_READ, props.put())) && props) {
            PROPVARIANT pv; PropVariantInit(&pv);
            if (SUCCEEDED(props->GetValue(kPkeyFriendlyName, &pv)) && pv.vt == VT_LPWSTR && pv.pwszVal)
                d.name = pv.pwszVal;
            PropVariantClear(&pv);
            PROPVARIANT pd; PropVariantInit(&pd);
            if (SUCCEEDED(props->GetValue(kPkeyDeviceDesc, &pd)) && pd.vt == VT_LPWSTR && pd.pwszVal)
                d.desc = pd.pwszVal;
            PropVariantClear(&pd);
        }
        out.push_back(std::move(d));
    }
    return out;
}

std::wstring GetDefaultSystemId() {
    Ptr<IMMDeviceEnumerator> en;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                __uuidof(IMMDeviceEnumerator), en.put_void())) || !en)
        return {};
    Ptr<IMMDevice> dev;
    if (FAILED(en->GetDefaultAudioEndpoint(eRender, eConsole, dev.put())) || !dev) return {};
    LPWSTR id = nullptr;
    std::wstring r;
    if (SUCCEEDED(dev->GetId(&id)) && id) { r = id; CoTaskMemFree(id); }
    return r;
}

// Read-only diagnostics: where do the first vtable slots of the object point?
void LogVtable(IUnknown* obj) {
    void** vtbl = *reinterpret_cast<void***>(obj);
    for (int i = 0; i < 16; ++i) {
        MEMORY_BASIC_INFORMATION mbi{};
        if (!VirtualQuery(&vtbl[i], &mbi, sizeof(mbi)) || mbi.State != MEM_COMMIT) {
            Log(L"helper: vtbl[" + std::to_wstring(i) + L"] unreadable");
            break;
        }
        void* fn = vtbl[i];
        HMODULE m = nullptr;
        std::wstring where = L"(not in any module)";
        if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               reinterpret_cast<LPCWSTR>(fn), &m) && m) {
            wchar_t name[MAX_PATH] = {};
            GetModuleFileNameW(m, name, MAX_PATH);
            const wchar_t* base = wcsrchr(name, L'\\');
            where = std::wstring(base ? base + 1 : name) + L"+0x" +
                    [&] { wchar_t b[32]; swprintf(b, 32, L"%llx", (unsigned long long)((char*)fn - (char*)m)); return std::wstring(b); }();
        }
        Log(L"helper: vtbl[" + std::to_wstring(i) + L"] -> " + where);
    }
}

// The actual undocumented call. Only ever executed inside the rundll32 helper.
bool SetDefaultEndpointRaw(const std::wstring& id, int variant) {
    if (variant < 0 || variant >= kVariantCount) return false;
    const Variant& v = kVariants[variant];
    Log(std::wstring(L"helper: variant ") + std::to_wstring(variant) + L" (" + v.name + L"): CoCreateInstance");
    Ptr<IUnknown> obj;
    const HRESULT hr = CoCreateInstance(*v.clsid, nullptr, CLSCTX_ALL, *v.iid, obj.put_void());
    if (FAILED(hr) || !obj) { Log(L"helper: CoCreateInstance failed, hr=" + std::to_wstring(static_cast<long>(hr))); return false; }
    LogVtable(obj.get());
    // Console + multimedia + communications, so every app follows the switch.
    const ERole roles[] = { eConsole, eMultimedia, eCommunications };
    for (ERole r : roles) {
        Log(L"helper: SetDefaultEndpoint role=" + std::to_wstring(static_cast<int>(r)));
        const HRESULT h = v.vista
            ? static_cast<IPolicyConfigVista*>(obj.get())->SetDefaultEndpoint(id.c_str(), r)
            : static_cast<IPolicyConfig*>(obj.get())->SetDefaultEndpoint(id.c_str(), r);
        if (FAILED(h)) { Log(L"helper: SetDefaultEndpoint failed, hr=" + std::to_wstring(static_cast<long>(h))); return false; }
    }
    Log(L"helper: done");
    return true;
}

// Runs one attempt in a throw-away `rundll32.exe <this dll>,AimpSwitchSystemDevice <variant> <id>`
// process so that a fault inside the undocumented interface can never take AIMP down.
bool RunHelper(int variant, const std::wstring& id) {
    wchar_t dll[MAX_PATH] = {};
    if (!GetModuleFileNameW(g_inst, dll, MAX_PATH)) return false;
    wchar_t shortDll[MAX_PATH] = {};
    const DWORD sn = GetShortPathNameW(dll, shortDll, MAX_PATH);   // avoids quoting pitfalls
    const std::wstring dllPath = (sn > 0 && sn < MAX_PATH) ? std::wstring(shortDll) : std::wstring(dll);

    wchar_t sysdir[MAX_PATH] = {};
    if (!GetSystemDirectoryW(sysdir, MAX_PATH)) return false;
    const std::wstring exe = std::wstring(sysdir) + L"\\rundll32.exe";
    std::wstring cmd = L"\"" + exe + L"\" \"" + dllPath + L"\",AimpSwitchSystemDevice " +
                       std::to_wstring(variant) + L" " + id;

    Log(L"launching helper, variant " + std::to_wstring(variant));
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_FORCEOFFFEEDBACK;                           // no busy cursor
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), &cmd[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                        nullptr, sysdir, &si, &pi)) {
        Log(L"CreateProcess failed, err=" + std::to_wstring(GetLastError()));
        return false;
    }
    const DWORD w = WaitForSingleObject(pi.hProcess, 5000);
    DWORD code = 1;
    if (w == WAIT_TIMEOUT) { TerminateProcess(pi.hProcess, 3); Log(L"helper timed out"); }
    else GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    Log(L"helper exit code " + std::to_wstring(code));
    if (w == WAIT_TIMEOUT) return false;

    const bool ok = GetDefaultSystemId() == id;     // trust the system, not the exit code
    Log(ok ? L"verified: default changed" : L"verify failed: default unchanged");
    return ok;
}

// Tries the remembered variant first, then the others; remembers the one that works.
bool SetDefaultSystem(const std::wstring& id) {
    std::wstring saved = CfgGetString(kCfgSysVariant);
    int first = saved.empty() ? 0 : _wtoi(saved.c_str());
    if (first < 0 || first >= kVariantCount) first = 0;
    for (int n = 0; n < kVariantCount; ++n) {
        const int variant = (first + n) % kVariantCount;
        if (RunHelper(variant, id)) {
            if (variant != first || saved.empty()) CfgSetString(kCfgSysVariant, std::to_wstring(variant));
            return true;
        }
    }
    return false;
}

// Volume automation intentionally removed in the safe build.
// Switching outputs must never modify endpoint or per-application volume.

void ToggleSystemOutput() {
    LogReset();
    Log(L"system toggle start");
    const std::wstring id1 = CfgGetString(kCfgSysDevice1);
    const std::wstring id2 = CfgGetString(kCfgSysDevice2);
    std::vector<std::wstring> ids;
    if (!id1.empty()) ids.push_back(id1);
    if (!id2.empty() && id2 != id1) ids.push_back(id2);
    if (ids.empty()) { Notify(Tr(L"aimp.switchoutput.msg.sysnotconfigured")); return; }

    ComScope com;
    if (!com.usable()) { Notify(TrFmt(L"aimp.switch.err.failed", L"Windows")); return; }

    const std::vector<SysDevice> devices = EnumSystemDevices();
    auto nameOf = [&](const std::wstring& id) {
        for (const auto& d : devices) if (d.id == id) return d.name;
        return id;
    };
    auto active = [&](const std::wstring& id) {
        return std::any_of(devices.begin(), devices.end(), [&](const SysDevice& d) { return d.id == id; });
    };

    const std::wstring current = GetDefaultSystemId();
    Log(L"current default: " + current);
    size_t start = 0;
    for (size_t i = 0; i < ids.size(); ++i)
        if (ids[i] == current) { start = (i + 1) % ids.size(); break; }

    std::wstring lastError;
    for (size_t n = 0; n < ids.size(); ++n) {
        const size_t idx = (start + n) % ids.size();
        const std::wstring& target = ids[idx];
        if (target == current) return;
        if (!active(target)) { lastError = TrFmt(L"aimp.switch.err.unavailable", nameOf(target)); continue; }
        Log(L"switching to: " + target);
        if (SetDefaultSystem(target)) {
            Log(L"notify");
            if (CfgGetBool(kCfgNotify, true))
                Notify(TrFmt(L"aimp.switchoutput.msg.system", nameOf(target)));
            return;
        }
        lastError = TrFmt(L"aimp.switch.err.failed", nameOf(target));
    }
    if (!lastError.empty()) Notify(lastError);
}

// ---------------------------------------------------------------------------
// Toggle logic
// ---------------------------------------------------------------------------

void ToggleOutput() {
    LogReset();
    Log(L"AIMP toggle start");
    const std::wstring dev1 = CfgGetString(kCfgDevice1);
    const std::wstring dev2 = CfgGetString(kCfgDevice2);

    // Build the candidate list in priority order, without empties/duplicates.
    std::vector<std::wstring> devices;
    if (!dev1.empty()) devices.push_back(dev1);
    if (!dev2.empty() && !EqualsNoCase(dev1, dev2)) devices.push_back(dev2);

    if (devices.empty()) {
        Notify(Tr(L"aimp.switchoutput.msg.notconfigured"));
        return;
    }

    const std::wstring current = GetCurrentOutput();

    // Rotate: start with the device after the current one (or the first one if
    // the current output is neither of the two).
    size_t start = 0;
    for (size_t i = 0; i < devices.size(); ++i)
        if (EqualsNoCase(devices[i], current)) { start = (i + 1) % devices.size(); break; }

    const std::vector<std::wstring> available = GetAvailableOutputs();
    const bool knowsAvailable = !available.empty();

    std::wstring lastError;
    for (size_t n = 0; n < devices.size(); ++n) {
        const size_t idx = (start + n) % devices.size();
        const std::wstring& target = devices[idx];

        if (EqualsNoCase(target, current)) {      // only one device configured
            return;                               // already there; nothing to do
        }
        if (knowsAvailable &&
            std::none_of(available.begin(), available.end(),
                         [&](const std::wstring& a) { return EqualsNoCase(a, target); })) {
            lastError = TrFmt(L"aimp.switch.err.unavailable", target);
            continue;                             // try the other device, if any
        }
        if (SetOutput(target)) {
            if (CfgGetBool(kCfgNotify, true))
                Notify(TrFmt(L"aimp.switchoutput.msg.switched", target));
            return;
        }
        lastError = TrFmt(L"aimp.switch.err.failed", target);
    }
    if (!lastError.empty()) Notify(lastError);
}

// ---------------------------------------------------------------------------
// Open "Settings > Player > Hotkeys" pre-filtered to our action
// ---------------------------------------------------------------------------

void OpenHotkeysPage() {
    if (!g.core) return;
    Ptr<IAIMPServiceOptionsDialog> svc;
    Ptr<IAIMPConfig> cfg;
    if (FAILED(g.core->QueryInterface(IID_IAIMPServiceOptionsDialog, svc.put_void())) || !svc) return;
    if (FAILED(g.core->CreateObject(IID_IAIMPConfig, cfg.put_void())) || !cfg) return;

    Ptr<IAIMPString> k1 = MakeString(AIMP_OPT_FRAME_ID), v1 = MakeString(kHotkeysFrameId);
    Ptr<IAIMPString> k2 = MakeString(kHotkeysSearch),    v2 = MakeString(L"SwitchOutput");
    if (!k1 || !v1 || !k2 || !v2) return;
    cfg->SetValueAsString(k1.get(), v1.get());
    cfg->SetValueAsString(k2.get(), v2.get());
    svc->FrameShow(cfg.get(), TRUE);
}

// ---------------------------------------------------------------------------
// Settings dialog (plain Win32, DPI aware, modal to AIMP's options window)
// ---------------------------------------------------------------------------

enum : int { ID_COMBO1 = 101, ID_COMBO2, ID_NOTIFY, ID_HINT, ID_SYS1, ID_SYS2 };

struct Dialog {
    HWND wnd = nullptr, parent = nullptr;
    HWND combo1 = nullptr, combo2 = nullptr, notify = nullptr, hint = nullptr;
    HWND sys1 = nullptr, sys2 = nullptr;
    std::vector<SysDevice> sysDevices;   // index 0 = "(none)"
    HFONT font = nullptr, linkFont = nullptr;
    bool done = false, accepted = false, openHotkeys = false;
    std::vector<std::wstring> devices;
};

const wchar_t kDlgClass[] = L"AIMP.SwitchOutput.Settings";

UINT DpiFor(HWND w) {
    using Fn = UINT(WINAPI*)(HWND);
    static Fn fn = reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow")));
    if (fn && w) { const UINT d = fn(w); if (d) return d; }
    HDC dc = GetDC(nullptr);
    const UINT d = dc ? static_cast<UINT>(GetDeviceCaps(dc, LOGPIXELSX)) : 96;
    if (dc) ReleaseDC(nullptr, dc);
    return d ? d : 96;
}

std::wstring ComboText(HWND combo) {
    const int len = GetWindowTextLengthW(combo);
    std::wstring s(static_cast<size_t>(len) + 1, L'\0');
    const int got = GetWindowTextW(combo, &s[0], len + 1);
    s.resize(got > 0 ? static_cast<size_t>(got) : 0);
    // trim
    const auto ws = [](wchar_t c) { return c == L' ' || c == L'\t'; };
    while (!s.empty() && ws(s.back())) s.pop_back();
    size_t b = 0; while (b < s.size() && ws(s[b])) ++b;
    return s.substr(b);
}

void FillCombo(HWND combo, const std::vector<std::wstring>& items, const std::wstring& selected) {
    for (const auto& d : items)
        SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(d.c_str()));
    // Show a stored device even if it is currently unplugged/unlisted.
    SetWindowTextW(combo, selected.c_str());
}

void FillSysCombo(HWND combo, const std::vector<SysDevice>& items, const std::wstring& selectedId) {
    int sel = 0;
    for (size_t i = 0; i < items.size(); ++i) {
        SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(items[i].name.c_str()));
        if (!selectedId.empty() && items[i].id == selectedId) sel = static_cast<int>(i);
    }
    SendMessageW(combo, CB_SETCURSEL, static_cast<WPARAM>(sel), 0);
}

std::wstring SysComboId(const Dialog& d, HWND combo) {
    const LRESULT i = SendMessageW(combo, CB_GETCURSEL, 0, 0);
    return (i > 0 && static_cast<size_t>(i) < d.sysDevices.size()) ? d.sysDevices[static_cast<size_t>(i)].id
                                                                    : std::wstring();
}

LRESULT CALLBACK DlgProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    Dialog* d = reinterpret_cast<Dialog*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    switch (msg) {
    case WM_NCCREATE: {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        break;
    }
    case WM_COMMAND:
        if (!d) break;
        switch (LOWORD(wp)) {
        case IDOK:     d->accepted = true; d->done = true; return 0;
        case IDCANCEL: d->done = true; return 0;
        case ID_HINT:
            if (HIWORD(wp) == STN_CLICKED) { d->openHotkeys = true; d->done = true; }
            return 0;
        }
        break;
    case WM_CTLCOLORSTATIC:
        if (d && reinterpret_cast<HWND>(lp) == d->hint) {
            SetTextColor(reinterpret_cast<HDC>(wp), RGB(0, 102, 204));
            SetBkMode(reinterpret_cast<HDC>(wp), TRANSPARENT);
            return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_BTNFACE));
        }
        break;
    case WM_SETCURSOR:
        if (d && reinterpret_cast<HWND>(wp) == d->hint) {
            SetCursor(LoadCursorW(nullptr, IDC_HAND));
            return TRUE;
        }
        break;
    case WM_CLOSE:
        if (d) d->done = true;
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

bool RegisterDlgClass() {
    WNDCLASSEXW wc{};
    if (GetClassInfoExW(g_inst, kDlgClass, &wc)) return true;
    wc = WNDCLASSEXW{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = DlgProc;
    wc.hInstance = g_inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    wc.lpszClassName = kDlgClass;
    return RegisterClassExW(&wc) != 0;
}

void ShowSettingsDialog(HWND parent) {
    if (g.dialogOpen) return;
    if (!RegisterDlgClass()) return;
    g.dialogOpen = true;

    Dialog d;
    d.parent = parent;
    d.devices = GetAvailableOutputs();
    {
        ComScope com;
        d.sysDevices.push_back({ L"", Tr(L"aimp.switchoutput.dlg.none"), L"" });
        if (com.usable())
            for (auto& dev : EnumSystemDevices()) d.sysDevices.push_back(std::move(dev));
        // Keep a saved-but-unplugged device selectable so Save doesn't drop it.
        for (const wchar_t* key : { kCfgSysDevice1, kCfgSysDevice2 }) {
            const std::wstring id = CfgGetString(key);
            if (!id.empty() && std::none_of(d.sysDevices.begin(), d.sysDevices.end(),
                                            [&](const SysDevice& x) { return x.id == id; }))
                d.sysDevices.push_back({ id, Tr(L"aimp.switchoutput.dlg.disconnected") + L" " + id, L"" });
        }
    }
    const UINT dpi = DpiFor(parent);
    auto S = [dpi](int v) { return MulDiv(v, static_cast<int>(dpi), 96); };

    NONCLIENTMETRICSW ncm{};
    ncm.cbSize = sizeof(ncm);
    SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0);
    d.font = CreateFontIndirectW(&ncm.lfMessageFont);
    LOGFONTW lf = ncm.lfMessageFont; lf.lfUnderline = TRUE;
    d.linkFont = CreateFontIndirectW(&lf);

    const int W = S(560), H = S(340), pad = S(14), cw = W - 2 * pad;
    RECT rc{ 0, 0, W, H };
    AdjustWindowRectEx(&rc, WS_CAPTION | WS_SYSMENU, FALSE, WS_EX_DLGMODALFRAME | WS_EX_CONTROLPARENT);

    const std::wstring title = Tr(L"aimp.switchoutput.dlg.settings");
    HINSTANCE inst = g_inst;

    d.wnd = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_CONTROLPARENT, kDlgClass, title.c_str(),
                            WS_POPUP | WS_CAPTION | WS_SYSMENU, CW_USEDEFAULT, CW_USEDEFAULT,
                            rc.right - rc.left, rc.bottom - rc.top, parent, nullptr, inst, &d);
    if (!d.wnd) { g.dialogOpen = false; DeleteObject(d.font); DeleteObject(d.linkFont); return; }

    auto mk = [&](const wchar_t* cls, const std::wstring& text, DWORD style, int x, int y, int w, int h, int id) {
        HWND c = CreateWindowExW(0, cls, text.c_str(), WS_CHILD | WS_VISIBLE | style, S(x), S(y), w, S(h),
                                 d.wnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), inst, nullptr);
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(d.font), TRUE);
        return c;
    };
    const int cx = 14;
    auto row = [&](const wchar_t* labelKey, int y, DWORD comboStyle, int comboId, HWND& combo) {
        mk(L"STATIC", Tr(labelKey), SS_LEFT, cx, y, cw, 16, -1);
        combo = mk(L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | comboStyle, cx, y + 18, cw, 200, comboId);
    };
    row(L"aimp.switchoutput.dlg.device1", 14,  CBS_DROPDOWN | CBS_AUTOHSCROLL, ID_COMBO1, d.combo1);
    row(L"aimp.switchoutput.dlg.device2", 66,  CBS_DROPDOWN | CBS_AUTOHSCROLL, ID_COMBO2, d.combo2);
    row(L"aimp.switchoutput.dlg.sys1",    128, CBS_DROPDOWNLIST,               ID_SYS1,   d.sys1);
    row(L"aimp.switchoutput.dlg.sys2",    180, CBS_DROPDOWNLIST,               ID_SYS2,   d.sys2);
    d.notify = mk(L"BUTTON", Tr(L"aimp.switchoutput.dlg.notify"), WS_TABSTOP | BS_AUTOCHECKBOX, cx, 234, cw, 20, ID_NOTIFY);
    d.hint   = mk(L"STATIC", Tr(L"aimp.switchoutput.dlg.hotkeyhint"), SS_NOTIFY | SS_LEFT, cx, 264, cw, 18, ID_HINT);
    SendMessageW(d.hint, WM_SETFONT, reinterpret_cast<WPARAM>(d.linkFont), TRUE);
    const int bw = S(88), by = H - S(14) - S(26);
    CreateWindowExW(0, L"BUTTON", Tr(L"aimp.switchoutput.dlg.ok").c_str(),
                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, W - pad - 2 * bw - S(8), by, bw, S(26),
                    d.wnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDOK)), inst, nullptr);
    CreateWindowExW(0, L"BUTTON", Tr(L"aimp.switchoutput.dlg.cancel").c_str(),
                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, W - pad - bw, by, bw, S(26),
                    d.wnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDCANCEL)), inst, nullptr);
    for (HWND c = GetWindow(d.wnd, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT))
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(c == d.hint ? d.linkFont : d.font), TRUE);

    FillCombo(d.combo1, d.devices, CfgGetString(kCfgDevice1));
    FillCombo(d.combo2, d.devices, CfgGetString(kCfgDevice2));
    FillSysCombo(d.sys1, d.sysDevices, CfgGetString(kCfgSysDevice1));
    FillSysCombo(d.sys2, d.sysDevices, CfgGetString(kCfgSysDevice2));
    SendMessageW(d.notify, BM_SETCHECK, CfgGetBool(kCfgNotify, true) ? BST_CHECKED : BST_UNCHECKED, 0);

    // Center on the parent (or the work area).
    RECT pr{}, wr{};
    GetWindowRect(d.wnd, &wr);
    if (!parent || !GetWindowRect(parent, &pr)) SystemParametersInfoW(SPI_GETWORKAREA, 0, &pr, 0);
    SetWindowPos(d.wnd, nullptr,
                 pr.left + ((pr.right - pr.left) - (wr.right - wr.left)) / 2,
                 pr.top + ((pr.bottom - pr.top) - (wr.bottom - wr.top)) / 2,
                 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);

    if (parent) EnableWindow(parent, FALSE);
    ShowWindow(d.wnd, SW_SHOW);
    SetFocus(d.combo1);

    MSG m;
    bool quit = false; int quitCode = 0;
    while (!d.done) {
        const BOOL r = GetMessageW(&m, nullptr, 0, 0);
        if (r <= 0) { quit = (r == 0); quitCode = static_cast<int>(m.wParam); break; }
        if (!IsDialogMessageW(d.wnd, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    }

    if (d.accepted) {
        CfgSetString(kCfgDevice1, ComboText(d.combo1));
        CfgSetString(kCfgDevice2, ComboText(d.combo2));
        CfgSetString(kCfgSysDevice1, SysComboId(d, d.sys1));
        CfgSetString(kCfgSysDevice2, SysComboId(d, d.sys2));
        CfgSetBool(kCfgNotify, SendMessageW(d.notify, BM_GETCHECK, 0, 0) == BST_CHECKED);
        if (g.config) g.config->FlushCache();
    }

    if (parent) EnableWindow(parent, TRUE);
    DestroyWindow(d.wnd);
    if (parent) SetForegroundWindow(parent);
    DeleteObject(d.font);
    DeleteObject(d.linkFont);
    g.dialogOpen = false;

    if (quit) PostQuitMessage(quitCode);        // don't swallow an application quit
    if (d.openHotkeys) OpenHotkeysPage();
}

// ---------------------------------------------------------------------------
// COM plumbing
// ---------------------------------------------------------------------------

class ActionEvent final : public IAIMPActionEvent {
public:
    explicit ActionEvent(bool system) : system_(system) {}
    HRESULT WINAPI QueryInterface(REFIID iid, void** out) override {
        if (!out) return E_POINTER;
        if (IsEqualIID(iid, IID_IUnknown) || IsEqualIID(iid, IID_IAIMPActionEvent)) {
            *out = static_cast<IAIMPActionEvent*>(this); AddRef(); return S_OK;
        }
        *out = nullptr; return E_NOINTERFACE;
    }
    ULONG WINAPI AddRef() override { return ++refs_; }
    ULONG WINAPI Release() override {
        const ULONG n = --refs_;
        if (n == 0) delete this;
        return n;
    }
    void WINAPI OnExecute(IUnknown*) override { if (system_) ToggleSystemOutput(); else ToggleOutput(); }

private:
    const bool system_;
    std::atomic<ULONG> refs_{1};
};

class Plugin final : public IAIMPPlugin, public IAIMPExternalSettingsDialog {
public:
    // IUnknown (shared by both bases; the object has static lifetime)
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
    ULONG WINAPI Release() override { return --refs_; }   // static object: never deleted

    // IAIMPPlugin
    TChar* WINAPI InfoGet(int index) override {
        switch (index) {
        case AIMP_PLUGIN_INFO_NAME:              return const_cast<TChar*>(kPluginName);
        case AIMP_PLUGIN_INFO_AUTHOR:            return const_cast<TChar*>(kPluginAuthor);
        case AIMP_PLUGIN_INFO_SHORT_DESCRIPTION: return const_cast<TChar*>(kPluginDesc);
        default:                                 return nullptr;
        }
    }
    LongWord WINAPI InfoGetCategories() override { return AIMP_PLUGIN_CATEGORY_ADDONS; }

    HRESULT WINAPI Initialize(IAIMPCore* core) override {
        if (!core) return E_INVALIDARG;
        g.core = Ptr<IAIMPCore>(core); core->AddRef();

        // Mandatory services: without them the plugin cannot work at all.
        Ptr<IUnknown> player;
        if (FAILED(core->QueryInterface(IID_IAIMPServicePlayer, player.put_void())) || !player ||
            FAILED(player->QueryInterface(IID_IAIMPPropertyList, g.player.put_void())) || !g.player ||
            FAILED(core->QueryInterface(IID_IAIMPServiceConfig, g.config.put_void())) || !g.config) {
            Cleanup();
            return E_NOINTERFACE;
        }
        // Optional services: degrade gracefully.
        core->QueryInterface(IID_IAIMPServiceMUI, g.mui.put_void());
        core->QueryInterface(IID_IAIMPServiceMessageDispatcher, g.dispatcher.put_void());

        if (FAILED(RegisterActions())) { Cleanup(); return E_FAIL; }
        return S_OK;
    }

    HRESULT WINAPI Finalize() override {
        Cleanup();
        return S_OK;
    }

    void WINAPI SystemNotification(int, IUnknown*) override {}

    // IAIMPExternalSettingsDialog
    void WINAPI Show(HWND parent) override { ShowSettingsDialog(parent); }

private:
    static HRESULT RegisterAction(const wchar_t* id, const wchar_t* nameKey, const wchar_t* groupKey,
                                  bool system, Ptr<IAIMPAction>& slot) {
        Ptr<IAIMPAction> a;
        if (FAILED(g.core->CreateObject(IID_IAIMPAction, a.put_void())) || !a) return E_FAIL;
        Ptr<IAIMPString> sid = MakeString(id);
        Ptr<IAIMPString> name = MakeString(Tr(nameKey));
        Ptr<IAIMPString> group = MakeString(Tr(groupKey));
        Ptr<ActionEvent> ev(new ActionEvent(system));
        if (!sid || !name || !group) return E_FAIL;

        HRESULT hr = a->SetValueAsObject(AIMP_ACTION_PROPID_ID, sid.get());
        if (SUCCEEDED(hr)) hr = a->SetValueAsObject(AIMP_ACTION_PROPID_NAME, name.get());
        if (SUCCEEDED(hr)) hr = a->SetValueAsObject(AIMP_ACTION_PROPID_GROUPNAME, group.get());
        if (SUCCEEDED(hr)) hr = a->SetValueAsObject(AIMP_ACTION_PROPID_EVENT, ev.get());
        if (SUCCEEDED(hr)) hr = g.core->RegisterExtension(IID_IAIMPServiceActionManager, a.get());
        if (FAILED(hr)) return hr;
        slot = a;
        return S_OK;
    }

    static HRESULT RegisterActions() {
        HRESULT hr = RegisterAction(kActionId, L"aimp.switchoutput.action.toggle",
                                    L"aimp.switchoutput.action.toggle.g", false, g.action);
        if (SUCCEEDED(hr))
            hr = RegisterAction(kActionIdSys, L"aimp.switchoutput.action.system",
                                L"aimp.switchoutput.action.toggle.g", true, g.actionSys);
        return hr;
    }

    static void Cleanup() {
        UnregisterClassW(kDlgClass, g_inst);
        if (g.core && g.action) g.core->UnregisterExtension(g.action.get());
        if (g.core && g.actionSys) g.core->UnregisterExtension(g.actionSys.get());
        g.action.reset();
        g.actionSys.reset();
        g.dispatcher.reset();
        g.mui.reset();
        g.config.reset();
        g.player.reset();
        g.core.reset();
    }

    std::atomic<ULONG> refs_{1};
};

Plugin g_plugin;

}  // namespace

extern "C" __declspec(dllexport) HRESULT WINAPI AIMPPluginGetHeader(IAIMPPlugin** header) {
    if (!header) return E_POINTER;
    *header = &g_plugin;
    g_plugin.AddRef();
    return S_OK;
}

// Entry point for rundll32.exe: `rundll32 aimp_switchOutput.dll,AimpSwitchSystemDevice <endpoint-id>`
extern "C" __declspec(dllexport) void CALLBACK AimpSwitchSystemDevice(HWND, HINSTANCE, LPSTR cmdline, int) {
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);   // no crash dialog from the helper
    std::string a = cmdline ? cmdline : "";
    while (!a.empty() && (a.back() == ' ' || a.back() == '"')) a.pop_back();
    size_t b = 0;
    while (b < a.size() && (a[b] == ' ' || a[b] == '"')) ++b;
    a = a.substr(b);
    const size_t sp = a.find(' ');
    const int variant = (sp == std::string::npos) ? -1 : atoi(a.substr(0, sp).c_str());
    const std::string rest = (sp == std::string::npos) ? std::string() : a.substr(sp + 1);
    std::wstring id(rest.begin(), rest.end());                      // endpoint IDs are plain ASCII
    Log(L"helper started, variant=" + std::to_wstring(variant) + L", id=" + id);
    ComScope com;
    const bool ok = !id.empty() && com.usable() && SetDefaultEndpointRaw(id, variant);
    ExitProcess(ok ? 0 : 2);
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) { g_inst = inst; DisableThreadLibraryCalls(inst); }
    return TRUE;
}
