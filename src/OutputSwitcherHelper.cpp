// OutputSwitcherHelper.exe
// Changes the Windows default render endpoint for Console, Multimedia and
// Communications. This is isolated from AIMP because IPolicyConfig is an
// undocumented Windows interface and should not be allowed to crash AIMP.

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
#include <shellapi.h>
#include <string>

// Long-standing Windows PolicyConfig COM interface. Microsoft does not publish
// a supported setter for the system default render endpoint. See README.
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

// Older Vista-era PolicyConfig vtable (ResetDeviceFormat is absent).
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
const CLSID kClsidPolicyConfig =
    {0x870af99c, 0x171d, 0x4f9e, {0xaf, 0x0d, 0xe6, 0x3d, 0xf4, 0x0c, 0x2b, 0xc9}};
const IID kIidPolicyConfig =
    {0xf8679f50, 0x850a, 0x41cf, {0x9c, 0x72, 0x43, 0x0f, 0x29, 0x02, 0x90, 0xc8}};
const CLSID kClsidPolicyConfigVista =
    {0x294935ce, 0xf637, 0x4e7c, {0xa4, 0x1b, 0xab, 0x25, 0x54, 0x60, 0xb8, 0x62}};
const IID kIidPolicyConfigVista =
    {0x568b9108, 0x44bf, 0x40b4, {0x90, 0x06, 0x86, 0xaf, 0xe5, 0xb5, 0xa6, 0x20}};

struct ComPtrBase {
    template<class T> static void Release(T*& p) { if (p) { p->Release(); p = nullptr; } }
};
template<class T> class ComPtr : private ComPtrBase {
public:
    ComPtr() = default;
    ~ComPtr() { Release(p_); }
    ComPtr(const ComPtr&) = delete;
    ComPtr& operator=(const ComPtr&) = delete;
    T* get() const { return p_; }
    T** put() { Release(p_); return &p_; }
    T* operator->() const { return p_; }
    explicit operator bool() const { return p_ != nullptr; }
private:
    T* p_ = nullptr;
};

bool GetDefaultId(ERole role, std::wstring& id) {
    ComPtr<IMMDeviceEnumerator> enumerator;
    HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                  __uuidof(IMMDeviceEnumerator),
                                  reinterpret_cast<void**>(enumerator.put()));
    if (FAILED(hr) || !enumerator) return false;
    ComPtr<IMMDevice> device;
    hr = enumerator->GetDefaultAudioEndpoint(eRender, role,
                                              reinterpret_cast<IMMDevice**>(device.put()));
    if (FAILED(hr) || !device) return false;
    LPWSTR raw = nullptr;
    hr = device->GetId(&raw);
    if (FAILED(hr) || !raw) return false;
    id.assign(raw);
    CoTaskMemFree(raw);
    return true;
}

bool IsActiveRenderDevice(const std::wstring& id) {
    ComPtr<IMMDeviceEnumerator> enumerator;
    HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                  __uuidof(IMMDeviceEnumerator),
                                  reinterpret_cast<void**>(enumerator.put()));
    if (FAILED(hr) || !enumerator) return false;
    ComPtr<IMMDevice> device;
    hr = enumerator->GetDevice(id.c_str(), reinterpret_cast<IMMDevice**>(device.put()));
    if (FAILED(hr) || !device) return false;
    DWORD state = 0;
    return SUCCEEDED(device->GetState(&state)) && (state & DEVICE_STATE_ACTIVE) != 0;
}

template<class Policy>
bool SetAllRoles(Policy* policy, const std::wstring& id) {
    const ERole roles[] = {eConsole, eMultimedia, eCommunications};
    std::wstring oldIds[3];
    for (int i = 0; i < 3; ++i) {
        if (!GetDefaultId(roles[i], oldIds[i])) return false;
    }

    int changed = 0;
    for (; changed < 3; ++changed) {
        const HRESULT hr = policy->SetDefaultEndpoint(id.c_str(), roles[changed]);
        if (FAILED(hr)) break;
    }
    if (changed == 3) {
        bool verified = true;
        for (int i = 0; i < 3; ++i) {
            std::wstring current;
            if (!GetDefaultId(roles[i], current) || current != id) verified = false;
        }
        if (verified) return true;
    }

    // Best-effort rollback of all roles that may have changed.
    for (int i = 0; i < changed; ++i)
        policy->SetDefaultEndpoint(oldIds[i].c_str(), roles[i]);
    return false;
}

template<class Policy>
bool TryPolicy(const CLSID& clsid, const IID& iid, const std::wstring& id) {
    ComPtr<IUnknown> object;
    const HRESULT hr = CoCreateInstance(clsid, nullptr, CLSCTX_ALL, iid,
                                        reinterpret_cast<void**>(object.put()));
    if (FAILED(hr) || !object) return false;
    return SetAllRoles(static_cast<Policy*>(object.get()), id);
}

bool SetDefaultEndpoint(const std::wstring& id) {
    // The first variant is the Windows 7+ interface. The other two cover
    // older/alternate registrations encountered on some Windows installations.
    return TryPolicy<IPolicyConfig>(kClsidPolicyConfig, kIidPolicyConfig, id) ||
           TryPolicy<IPolicyConfigVista>(kClsidPolicyConfigVista, kIidPolicyConfigVista, id) ||
           TryPolicy<IPolicyConfigVista>(kClsidPolicyConfig, kIidPolicyConfigVista, id);
}
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) return 10;

    std::wstring id;
    if (argc == 3 && _wcsicmp(argv[1], L"--set-default") == 0) id = argv[2];
    LocalFree(argv);
    if (id.empty()) return 11;

    const HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(init) && init != RPC_E_CHANGED_MODE) return 12;
    const bool uninit = SUCCEEDED(init);

    int result = 0;
    if (!IsActiveRenderDevice(id)) {
        result = 13;
    } else {
        if (!SetDefaultEndpoint(id)) result = 15;
    }

    if (uninit) CoUninitialize();
    return result;
}
