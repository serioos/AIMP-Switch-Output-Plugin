#include "AudioEngine.h"
#include "AimpHelpers.h"

#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <mmreg.h>
#include <algorithm>
#include <cwctype>
#include <cstring>

namespace {

// PKEY_Device_FriendlyName: {a45c254e-df1c-4efd-8020-67d146a850e0}, 14
constexpr PROPERTYKEY kPkeyDeviceFriendlyName = {
    { 0xa45c254e, 0xdf1c, 0x4efd, { 0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0 } },
    14
};

// Render device interface class GUID used by Windows AudioPolicyConfig
constexpr wchar_t kRenderInterfaceGuid[] = L"{e6327cad-dcec-4949-ae8a-991e976a79d2}";
constexpr wchar_t kMmDevApiPrefix[] = L"\\\\?\\SWD#MMDEVAPI#";

// Undocumented IPolicyConfig for system-wide default endpoint switching (Windows 7 - Windows 11)
constexpr CLSID kClsidPolicyConfigClient = {
    0x870af99c, 0x171d, 0x4f9e, { 0xaf, 0x0d, 0xe6, 0x3d, 0xf4, 0x0c, 0x2b, 0xc9 }
};
constexpr CLSID kClsidPolicyConfigVistaClient = {
    0x294935ce, 0xf637, 0x4e7c, { 0xa4, 0x1b, 0xab, 0x25, 0x54, 0x60, 0xb8, 0x62 }
};
constexpr IID kIidPolicyConfig = {
    0xf8679f50, 0x850a, 0x41cf, { 0x9c, 0x72, 0x43, 0x0f, 0x29, 0x02, 0x90, 0xc8 }
};
constexpr IID kIidPolicyConfig10 = {
    0xca286fc3, 0x91fd, 0x42c3, { 0x8e, 0x9b, 0xca, 0xaf, 0xa6, 0x62, 0x42, 0xe3 }
};
constexpr IID kIidPolicyConfigVista = {
    0x568b9108, 0x44bf, 0x40b4, { 0x90, 0x06, 0x86, 0xaf, 0xe5, 0xb5, 0xa6, 0x20 }
};

// Windows 7 / 10 / 11 layout: SetDefaultEndpoint is at vtable slot 13
struct IPolicyConfig : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetMixFormat(PCWSTR, WAVEFORMATEX**) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDeviceFormat(PCWSTR, INT, WAVEFORMATEX**) = 0;
    virtual HRESULT STDMETHODCALLTYPE ResetDeviceFormat(PCWSTR) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDeviceFormat(PCWSTR, WAVEFORMATEX*, WAVEFORMATEX*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetProcessingPeriod(PCWSTR, INT, PINT64, PINT64) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetProcessingPeriod(PCWSTR, PINT64) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetShareMode(PCWSTR, void*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetShareMode(PCWSTR, void*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPropertyValue(PCWSTR, const PROPERTYKEY&, PROPVARIANT*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetPropertyValue(PCWSTR, const PROPERTYKEY&, PROPVARIANT*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDefaultEndpoint(PCWSTR wszDeviceId, ERole eRole) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetEndpointVisibility(PCWSTR, INT) = 0;
};

// Vista fallback layout: omits ResetDeviceFormat, so SetDefaultEndpoint is at vtable slot 12
struct IPolicyConfigVista : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetMixFormat(PCWSTR, WAVEFORMATEX**) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDeviceFormat(PCWSTR, INT, WAVEFORMATEX**) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDeviceFormat(PCWSTR, WAVEFORMATEX*, WAVEFORMATEX*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetProcessingPeriod(PCWSTR, INT, PINT64, PINT64) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetProcessingPeriod(PCWSTR, PINT64) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetShareMode(PCWSTR, void*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetShareMode(PCWSTR, void*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPropertyValue(PCWSTR, const PROPERTYKEY&, PROPVARIANT*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetPropertyValue(PCWSTR, const PROPERTYKEY&, PROPVARIANT*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDefaultEndpoint(PCWSTR wszDeviceId, ERole eRole) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetEndpointVisibility(PCWSTR, INT) = 0;
};

// Minimal WinRT HSTRING / IInspectable definitions so we don't depend on C++/WinRT headers
using HSTRING_LOCAL = void*;

struct IInspectableLocal : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetIids(ULONG*, IID**) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetRuntimeClassName(HSTRING_LOCAL*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetTrustLevel(int*) = 0;
};

// Windows 11 (21H2+, build 21390+): {ab3d4648-e242-459f-b02f-541c70306324}
constexpr IID kIidAudioPolicyConfig21H2 = {
    0xab3d4648, 0xe242, 0x459f, { 0xb0, 0x2f, 0x54, 0x1c, 0x70, 0x30, 0x63, 0x24 }
};
// Windows 10 (1803 - 21H1) fallback: {2a59116d-6c4f-45e0-a74f-707e3fef9258}
constexpr IID kIidAudioPolicyConfigDownlevel = {
    0x2a59116d, 0x6c4f, 0x45e0, { 0xa7, 0x4f, 0x70, 0x7e, 0x3f, 0xef, 0x92, 0x58 }
};

// VTable matches Windows.Media.Internal.AudioPolicyConfig (slots 25-27)
struct IAudioPolicyConfigFactory : public IInspectableLocal {
    virtual HRESULT STDMETHODCALLTYPE Reserved01() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved02() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved03() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved04() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved05() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved06() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved07() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved08() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved09() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved10() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved11() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved12() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved13() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved14() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved15() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved16() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved17() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved18() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved19() = 0;
    virtual HRESULT STDMETHODCALLTYPE SetPersistedDefaultAudioEndpoint(
        UINT32 processId, EDataFlow flow, ERole role, HSTRING_LOCAL deviceId) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPersistedDefaultAudioEndpoint(
        UINT32 processId, EDataFlow flow, ERole role, HSTRING_LOCAL* deviceId) = 0;
    virtual HRESULT STDMETHODCALLTYPE ClearAllPersistedApplicationDefaultEndpoints() = 0;
};

struct ComScope {
    bool shouldUninit = false;
    ComScope() {
        HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        shouldUninit = (hr == S_OK || hr == S_FALSE);
    }
    ~ComScope() {
        if (shouldUninit) CoUninitialize();
    }
};

struct WinRtApi {
    using FnRoGetActivationFactory = HRESULT(WINAPI*)(HSTRING_LOCAL, REFIID, void**);
    using FnWindowsCreateString = HRESULT(WINAPI*)(LPCWSTR, UINT32, HSTRING_LOCAL*);
    using FnWindowsDeleteString = HRESULT(WINAPI*)(HSTRING_LOCAL);
    using FnWindowsGetStringRawBuffer = LPCWSTR(WINAPI*)(HSTRING_LOCAL, UINT32*);

    HMODULE combase = nullptr;
    bool loadedByUs = false;
    FnRoGetActivationFactory roGetActivationFactory = nullptr;
    FnWindowsCreateString createString = nullptr;
    FnWindowsDeleteString deleteString = nullptr;
    FnWindowsGetStringRawBuffer getStringRawBuffer = nullptr;
    bool ready = false;

    WinRtApi() {
        combase = GetModuleHandleW(L"combase.dll");
        if (!combase) {
            combase = LoadLibraryW(L"combase.dll");
            loadedByUs = (combase != nullptr);
        }
        if (!combase) return;

        roGetActivationFactory = reinterpret_cast<FnRoGetActivationFactory>(
            reinterpret_cast<void*>(GetProcAddress(combase, "RoGetActivationFactory")));
        createString = reinterpret_cast<FnWindowsCreateString>(
            reinterpret_cast<void*>(GetProcAddress(combase, "WindowsCreateString")));
        deleteString = reinterpret_cast<FnWindowsDeleteString>(
            reinterpret_cast<void*>(GetProcAddress(combase, "WindowsDeleteString")));
        getStringRawBuffer = reinterpret_cast<FnWindowsGetStringRawBuffer>(
            reinterpret_cast<void*>(GetProcAddress(combase, "WindowsGetStringRawBuffer")));

        ready = (roGetActivationFactory && createString && deleteString && getStringRawBuffer);
    }

    ~WinRtApi() {
        if (loadedByUs && combase) {
            FreeLibrary(combase);
        }
    }

    WinRtApi(const WinRtApi&) = delete;
    WinRtApi& operator=(const WinRtApi&) = delete;
};

const WinRtApi& GetWinRtApi() {
    static const WinRtApi instance;
    return instance;
}

bool CreateAudioPolicyConfig(const WinRtApi& api, ComPtr<IAudioPolicyConfigFactory>& outFactory) {
    if (!api.ready) return false;

    const wchar_t* className = L"Windows.Media.Internal.AudioPolicyConfig";
    HSTRING_LOCAL hClass = nullptr;
    if (FAILED(api.createString(className, static_cast<UINT32>(wcslen(className)), &hClass))) {
        return false;
    }

    HRESULT hr = api.roGetActivationFactory(hClass, kIidAudioPolicyConfig21H2, outFactory.PutVoid());
    if (FAILED(hr) || !outFactory) {
        hr = api.roGetActivationFactory(hClass, kIidAudioPolicyConfigDownlevel, outFactory.PutVoid());
    }

    api.deleteString(hClass);
    return SUCCEEDED(hr) && static_cast<bool>(outFactory);
}

// Normalize either a WinRT device-interface path ("\\?\SWD#MMDEVAPI#{0.0.0.00000000}.{guid}#{iface}")
// or a bare MMDevice endpoint ID ("{0.0.0.00000000}.{guid}") into a canonical bare endpoint ID.
std::wstring NormalizeEndpointId(const std::wstring& raw) {
    if (raw.empty()) return L"";

    const size_t prefixLen = wcslen(kMmDevApiPrefix);
    size_t start = 0;
    if (raw.size() >= prefixLen && _wcsnicmp(raw.c_str(), kMmDevApiPrefix, prefixLen) == 0) {
        start = prefixLen;
    }

    size_t end = raw.find(L'#', start);
    if (end == std::wstring::npos) {
        return raw.substr(start);
    }
    return raw.substr(start, end - start);
}

std::wstring ReadDeviceFriendlyName(IMMDevice* device) {
    if (!device) return L"";
    ComPtr<IPropertyStore> store;
    if (FAILED(device->OpenPropertyStore(STGM_READ, store.Put())) || !store) {
        return L"";
    }
    PROPVARIANT var;
    PropVariantInit(&var);
    std::wstring name;
    if (SUCCEEDED(store->GetValue(kPkeyDeviceFriendlyName, &var))) {
        if (var.vt == VT_LPWSTR && var.pwszVal) {
            name = var.pwszVal;
        }
        PropVariantClear(&var);
    }
    return name;
}

// Lightweight enumeration returning only active render endpoint IDs (avoids opening IPropertyStore).
std::vector<std::wstring> EnumerateActiveOutputDeviceIds() {
    ComScope com;
    std::vector<std::wstring> ids;

    ComPtr<IMMDeviceEnumerator> enumerator;
    HRESULT hr = CoCreateInstance(
        __uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
        __uuidof(IMMDeviceEnumerator), enumerator.PutVoid());
    if (FAILED(hr) || !enumerator) return ids;

    ComPtr<IMMDeviceCollection> collection;
    hr = enumerator->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, collection.Put());
    if (FAILED(hr) || !collection) return ids;

    UINT count = 0;
    if (FAILED(collection->GetCount(&count))) return ids;

    ids.reserve(count);
    for (UINT i = 0; i < count; ++i) {
        ComPtr<IMMDevice> dev;
        if (FAILED(collection->Item(i, dev.Put())) || !dev) continue;

        LPWSTR rawId = nullptr;
        if (FAILED(dev->GetId(&rawId)) || !rawId) continue;

        ids.emplace_back(rawId);
        CoTaskMemFree(rawId);
    }

    return ids;
}

// Extract the "{guid}" registry subkey portion from an MMDevice ID "{0.0.0.00000000}.{guid}"
std::wstring ExtractEndpointGuid(const std::wstring& deviceId) {
    const size_t dotPos = deviceId.rfind(L'.');
    if (dotPos != std::wstring::npos && dotPos + 1 < deviceId.size()) {
        return deviceId.substr(dotPos + 1);
    }
    return deviceId;
}

bool ReadRoleOrderValue(HKEY renderRoot, const std::wstring& guidSubkey, const wchar_t* valueName, ULONGLONG& outOrder) {
    HKEY devKey = nullptr;
    if (RegOpenKeyExW(renderRoot, guidSubkey.c_str(), 0, KEY_READ | KEY_WOW64_64KEY, &devKey) != ERROR_SUCCESS) {
        return false;
    }

    BYTE buf[32]{};
    DWORD type = 0;
    DWORD cb = sizeof(buf);
    const LONG rc = RegQueryValueExW(devKey, valueName, nullptr, &type, buf, &cb);
    RegCloseKey(devKey);

    if (rc != ERROR_SUCCESS) {
        return false;
    }

    // Windows 10/11 stores monotonically increasing 64-bit Level:0 / Level:1 / Level:2 values (REG_QWORD)
    if (type == REG_QWORD && cb == sizeof(ULONGLONG)) {
        ULONGLONG val = 0;
        memcpy(&val, buf, sizeof(val));
        outOrder = val;
        return true;
    }
    if (type == REG_DWORD && cb == sizeof(DWORD)) {
        DWORD val = 0;
        memcpy(&val, buf, sizeof(val));
        outOrder = static_cast<ULONGLONG>(val);
        return true;
    }
    // Windows 7/8 stores 16-byte UTC SYSTEMTIME values under Role:0 / Role:1 / Role:2 (REG_BINARY)
    if (type == REG_BINARY && cb == sizeof(SYSTEMTIME)) {
        SYSTEMTIME st{};
        memcpy(&st, buf, sizeof(st));
        FILETIME ft{};
        if (!SystemTimeToFileTime(&st, &ft)) {
            return false;
        }
        ULARGE_INTEGER uli{};
        uli.LowPart = ft.dwLowDateTime;
        uli.HighPart = ft.dwHighDateTime;
        outOrder = uli.QuadPart;
        return true;
    }
    if (type == REG_BINARY && cb == sizeof(ULONGLONG)) {
        ULONGLONG val = 0;
        memcpy(&val, buf, sizeof(val));
        outOrder = val;
        return true;
    }
    return false;
}

// Query the true global Windows default render endpoint from HKLM\...\MMDevices\Audio\Render.
// Unlike IMMDeviceEnumerator::GetDefaultAudioEndpoint, this is unaffected by per-app audio routing
// set on the calling process (AIMP.exe) via IAudioPolicyConfigFactory.
std::wstring QueryGlobalDefaultRenderDeviceFromRegistry(const std::vector<std::wstring>& activeDeviceIds) {
    if (activeDeviceIds.empty()) return L"";

    HKEY renderRoot = nullptr;
    if (RegOpenKeyExW(
            HKEY_LOCAL_MACHINE,
            L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\MMDevices\\Audio\\Render",
            0,
            KEY_READ | KEY_WOW64_64KEY,
            &renderRoot) != ERROR_SUCCESS) {
        return L"";
    }

    auto findHighestForValue = [&](const wchar_t* valueName) -> std::wstring {
        std::wstring bestId;
        ULONGLONG bestOrder = 0;
        bool found = false;
        for (const auto& devId : activeDeviceIds) {
            ULONGLONG order = 0;
            if (ReadRoleOrderValue(renderRoot, ExtractEndpointGuid(devId), valueName, order)) {
                if (!found || order > bestOrder) {
                    bestOrder = order;
                    bestId = devId;
                    found = true;
                }
            }
        }
        return bestId;
    };

    // Windows 10/11 uses Level:0 (eConsole) / Level:1 (eMultimedia); Windows 7/8 uses Role:0 / Role:1
    std::wstring result = findHighestForValue(L"Level:0");
    if (result.empty()) result = findHighestForValue(L"Level:1");
    if (result.empty()) result = findHighestForValue(L"Role:0");
    if (result.empty()) result = findHighestForValue(L"Role:1");

    RegCloseKey(renderRoot);
    return result;
}

} // namespace

std::vector<AudioDeviceInfo> AudioEngine::EnumerateOutputDevices() {
    ComScope com;
    std::vector<AudioDeviceInfo> devices;

    ComPtr<IMMDeviceEnumerator> enumerator;
    HRESULT hr = CoCreateInstance(
        __uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
        __uuidof(IMMDeviceEnumerator), enumerator.PutVoid());
    if (FAILED(hr) || !enumerator) return devices;

    ComPtr<IMMDeviceCollection> collection;
    hr = enumerator->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, collection.Put());
    if (FAILED(hr) || !collection) return devices;

    UINT count = 0;
    if (FAILED(collection->GetCount(&count))) return devices;

    devices.reserve(count);
    for (UINT i = 0; i < count; ++i) {
        ComPtr<IMMDevice> dev;
        if (FAILED(collection->Item(i, dev.Put())) || !dev) continue;

        LPWSTR rawId = nullptr;
        if (FAILED(dev->GetId(&rawId)) || !rawId) continue;

        AudioDeviceInfo info;
        info.id = rawId;
        CoTaskMemFree(rawId);

        info.friendlyName = ReadDeviceFriendlyName(dev.Get());
        if (info.friendlyName.empty()) {
            info.friendlyName = info.id;
        }
        devices.push_back(std::move(info));
    }

    return devices;
}

bool AudioEngine::IsDeviceActive(const std::wstring& deviceId) {
    const std::wstring normalized = NormalizeEndpointId(deviceId);
    if (normalized.empty()) return false;
    ComScope com;

    ComPtr<IMMDeviceEnumerator> enumerator;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
            __uuidof(IMMDeviceEnumerator), enumerator.PutVoid())) || !enumerator) {
        return false;
    }

    ComPtr<IMMDevice> dev;
    if (FAILED(enumerator->GetDevice(normalized.c_str(), dev.Put())) || !dev) {
        return false;
    }

    DWORD state = 0;
    if (FAILED(dev->GetState(&state))) {
        return false;
    }
    return state == DEVICE_STATE_ACTIVE;
}

std::wstring AudioEngine::GetSystemDefaultDeviceId() {
    const std::vector<std::wstring> activeDeviceIds = EnumerateActiveOutputDeviceIds();
    std::wstring globalDefault = QueryGlobalDefaultRenderDeviceFromRegistry(activeDeviceIds);
    if (!globalDefault.empty()) {
        return globalDefault;
    }

    // Fallback if Role timestamps are unavailable in the registry
    ComScope com;
    ComPtr<IMMDeviceEnumerator> enumerator;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
            __uuidof(IMMDeviceEnumerator), enumerator.PutVoid())) || !enumerator) {
        return L"";
    }

    ComPtr<IMMDevice> dev;
    if (FAILED(enumerator->GetDefaultAudioEndpoint(eRender, eMultimedia, dev.Put())) || !dev) {
        if (FAILED(enumerator->GetDefaultAudioEndpoint(eRender, eConsole, dev.Put())) || !dev) {
            return L"";
        }
    }

    LPWSTR rawId = nullptr;
    if (FAILED(dev->GetId(&rawId)) || !rawId) return L"";
    std::wstring result(rawId);
    CoTaskMemFree(rawId);
    return result;
}

bool AudioEngine::SetSystemDefaultDevice(const std::wstring& deviceId) {
    const std::wstring normalized = NormalizeEndpointId(deviceId);
    if (normalized.empty()) return false;
    ComScope com;

    // 1. Standard IPolicyConfig (Windows 7 / 10 / 11) and IPolicyConfig10 (slot 13 = SetDefaultEndpoint)
    ComPtr<IPolicyConfig> policy;
    HRESULT hr = CoCreateInstance(
        kClsidPolicyConfigClient, nullptr, CLSCTX_ALL,
        kIidPolicyConfig, policy.PutVoid());
    if (FAILED(hr) || !policy) {
        hr = CoCreateInstance(
            kClsidPolicyConfigClient, nullptr, CLSCTX_ALL,
            kIidPolicyConfig10, policy.PutVoid());
    }
    if (SUCCEEDED(hr) && policy) {
        HRESULT hr1 = policy->SetDefaultEndpoint(normalized.c_str(), eConsole);
        HRESULT hr2 = policy->SetDefaultEndpoint(normalized.c_str(), eMultimedia);
        HRESULT hr3 = policy->SetDefaultEndpoint(normalized.c_str(), eCommunications);
        return SUCCEEDED(hr1) || SUCCEEDED(hr2) || SUCCEEDED(hr3);
    }

    // 2. Properly typed IPolicyConfigVista fallback (slot 12 = SetDefaultEndpoint)
    ComPtr<IPolicyConfigVista> vistaPolicy;
    hr = CoCreateInstance(
        kClsidPolicyConfigClient, nullptr, CLSCTX_ALL,
        kIidPolicyConfigVista, vistaPolicy.PutVoid());
    if (FAILED(hr) || !vistaPolicy) {
        hr = CoCreateInstance(
            kClsidPolicyConfigVistaClient, nullptr, CLSCTX_ALL,
            kIidPolicyConfigVista, vistaPolicy.PutVoid());
    }
    if (SUCCEEDED(hr) && vistaPolicy) {
        HRESULT hr1 = vistaPolicy->SetDefaultEndpoint(normalized.c_str(), eConsole);
        HRESULT hr2 = vistaPolicy->SetDefaultEndpoint(normalized.c_str(), eMultimedia);
        HRESULT hr3 = vistaPolicy->SetDefaultEndpoint(normalized.c_str(), eCommunications);
        return SUCCEEDED(hr1) || SUCCEEDED(hr2) || SUCCEEDED(hr3);
    }

    return false;
}

std::wstring AudioEngine::GetProcessOutputDeviceId(DWORD processId) {
    ComScope com;
    const WinRtApi& api = GetWinRtApi();
    ComPtr<IAudioPolicyConfigFactory> factory;
    if (!CreateAudioPolicyConfig(api, factory)) return L"";

    HSTRING_LOCAL hResult = nullptr;
    HRESULT hr = factory->GetPersistedDefaultAudioEndpoint(processId, eRender, eMultimedia, &hResult);
    if (FAILED(hr) || !hResult) {
        if (hResult) {
            api.deleteString(hResult);
            hResult = nullptr;
        }
        hr = factory->GetPersistedDefaultAudioEndpoint(processId, eRender, eConsole, &hResult);
    }
    if (FAILED(hr) || !hResult) {
        if (hResult) api.deleteString(hResult);
        return L"";
    }

    UINT32 len = 0;
    LPCWSTR buf = api.getStringRawBuffer(hResult, &len);
    std::wstring out = (buf && len > 0) ? std::wstring(buf, len) : L"";
    api.deleteString(hResult);
    return out;
}

bool AudioEngine::SetProcessOutputDevice(DWORD processId, const std::wstring& deviceId) {
    ComScope com;
    const WinRtApi& api = GetWinRtApi();
    ComPtr<IAudioPolicyConfigFactory> factory;
    if (!CreateAudioPolicyConfig(api, factory)) return false;

    HSTRING_LOCAL hDevice = nullptr;
    if (!deviceId.empty()) {
        std::wstring fullPath = (deviceId.rfind(L"\\\\?\\", 0) == 0)
            ? deviceId
            : (std::wstring(kMmDevApiPrefix) + deviceId + L"#" + kRenderInterfaceGuid);
        if (FAILED(api.createString(fullPath.c_str(), static_cast<UINT32>(fullPath.size()), &hDevice))) {
            return false;
        }
    }

    HRESULT hr1 = factory->SetPersistedDefaultAudioEndpoint(processId, eRender, eConsole, hDevice);
    HRESULT hr2 = factory->SetPersistedDefaultAudioEndpoint(processId, eRender, eMultimedia, hDevice);
    HRESULT hr3 = factory->SetPersistedDefaultAudioEndpoint(processId, eRender, eCommunications, hDevice);

    if (hDevice) {
        api.deleteString(hDevice);
    }
    return SUCCEEDED(hr1) || SUCCEEDED(hr2) || SUCCEEDED(hr3);
}

bool AudioEngine::SetDeviceVolumePercent(const std::wstring& deviceId, int volumePercent) {
    const std::wstring normalized = NormalizeEndpointId(deviceId);
    if (normalized.empty()) return false;
    volumePercent = std::clamp(volumePercent, 0, 100);

    ComScope com;
    ComPtr<IMMDeviceEnumerator> enumerator;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
            __uuidof(IMMDeviceEnumerator), enumerator.PutVoid())) || !enumerator) {
        return false;
    }

    ComPtr<IMMDevice> dev;
    if (FAILED(enumerator->GetDevice(normalized.c_str(), dev.Put())) || !dev) {
        return false;
    }

    ComPtr<IAudioEndpointVolume> endpointVol;
    if (FAILED(dev->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr, endpointVol.PutVoid())) || !endpointVol) {
        return false;
    }

    float scalar = static_cast<float>(volumePercent) / 100.0f;
    return SUCCEEDED(endpointVol->SetMasterVolumeLevelScalar(scalar, nullptr));
}

std::wstring AudioEngine::GetDeviceFriendlyName(const std::wstring& deviceId) {
    const std::wstring normalized = NormalizeEndpointId(deviceId);
    if (normalized.empty()) return L"";
    ComScope com;

    ComPtr<IMMDeviceEnumerator> enumerator;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
            __uuidof(IMMDeviceEnumerator), enumerator.PutVoid())) || !enumerator) {
        return L"";
    }

    ComPtr<IMMDevice> dev;
    if (FAILED(enumerator->GetDevice(normalized.c_str(), dev.Put())) || !dev) {
        return L"";
    }
    return ReadDeviceFriendlyName(dev.Get());
}

bool AudioEngine::DeviceIdMatches(const std::wstring& candidate, const std::wstring& targetId) {
    if (candidate.empty() || targetId.empty()) return false;
    const std::wstring c = NormalizeEndpointId(candidate);
    const std::wstring t = NormalizeEndpointId(targetId);
    if (c.empty() || t.empty()) return false;
    return _wcsicmp(c.c_str(), t.c_str()) == 0;
}
