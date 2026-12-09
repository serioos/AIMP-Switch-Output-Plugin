#include "Config.h"
#include "AimpHelpers.h"

#include <algorithm>

namespace {

constexpr wchar_t kKeyHeadphonesId[]       = L"AudioSwitcher\\HeadphonesDeviceId";
constexpr wchar_t kKeySpeakerId[]          = L"AudioSwitcher\\SpeakerDeviceId";
constexpr wchar_t kKeyHeadphonesVol[]      = L"AudioSwitcher\\HeadphonesVolume";
constexpr wchar_t kKeySpeakerVol[]         = L"AudioSwitcher\\SpeakerVolume";
constexpr wchar_t kKeyApplyHeadphonesVol[] = L"AudioSwitcher\\ApplyHeadphonesVolume";
constexpr wchar_t kKeyApplySpeakerVol[]    = L"AudioSwitcher\\ApplySpeakerVolume";
constexpr wchar_t kKeyApplyWindowsVol[]    = L"AudioSwitcher\\ApplyToWindowsEndpoint";
constexpr wchar_t kKeyApplyAimpVol[]       = L"AudioSwitcher\\ApplyToAimpVolume";

std::wstring ReadStr(IAIMPCore* core, IAIMPServiceConfig* cfg, const wchar_t* key) {
    ComPtr<IAIMPString> keyStr(AimpStringHelper::Create(core, key));
    if (!keyStr) return L"";
    ComPtr<IAIMPString> valStr;
    if (SUCCEEDED(cfg->GetValueAsString(keyStr.Get(), valStr.Put())) && valStr) {
        return AimpStringHelper::ToWString(valStr.Get());
    }
    return L"";
}

void WriteStr(IAIMPCore* core, IAIMPServiceConfig* cfg, const wchar_t* key, const std::wstring& val) {
    ComPtr<IAIMPString> keyStr(AimpStringHelper::Create(core, key));
    ComPtr<IAIMPString> valStr(AimpStringHelper::Create(core, val));
    if (keyStr && valStr) {
        cfg->SetValueAsString(keyStr.Get(), valStr.Get());
    }
}

int ReadInt(IAIMPCore* core, IAIMPServiceConfig* cfg, const wchar_t* key, int defaultVal) {
    ComPtr<IAIMPString> keyStr(AimpStringHelper::Create(core, key));
    if (!keyStr) return defaultVal;
    int val = defaultVal;
    if (SUCCEEDED(cfg->GetValueAsInt32(keyStr.Get(), &val))) {
        return val;
    }
    return defaultVal;
}

void WriteInt(IAIMPCore* core, IAIMPServiceConfig* cfg, const wchar_t* key, int val) {
    ComPtr<IAIMPString> keyStr(AimpStringHelper::Create(core, key));
    if (keyStr) {
        cfg->SetValueAsInt32(keyStr.Get(), val);
    }
}

} // namespace

void PluginConfig::Load(IAIMPCore* core) {
    if (!core) return;
    ComPtr<IAIMPServiceConfig> cfg;
    if (FAILED(core->QueryInterface(IID_IAIMPServiceConfig, cfg.PutVoid())) || !cfg) {
        return;
    }

    headphonesDeviceId     = ReadStr(core, cfg.Get(), kKeyHeadphonesId);
    speakerDeviceId        = ReadStr(core, cfg.Get(), kKeySpeakerId);
    headphonesVolume       = std::clamp(ReadInt(core, cfg.Get(), kKeyHeadphonesVol, 25), 0, 100);
    speakerVolume          = std::clamp(ReadInt(core, cfg.Get(), kKeySpeakerVol, 50), 0, 100);
    applyHeadphonesVolume  = ReadInt(core, cfg.Get(), kKeyApplyHeadphonesVol, 1) != 0;
    applySpeakerVolume     = ReadInt(core, cfg.Get(), kKeyApplySpeakerVol, 1) != 0;
    applyToWindowsEndpoint = ReadInt(core, cfg.Get(), kKeyApplyWindowsVol, 1) != 0;
    applyToAimpVolume      = ReadInt(core, cfg.Get(), kKeyApplyAimpVol, 0) != 0;
}

void PluginConfig::Save(IAIMPCore* core) const {
    if (!core) return;
    ComPtr<IAIMPServiceConfig> cfg;
    if (FAILED(core->QueryInterface(IID_IAIMPServiceConfig, cfg.PutVoid())) || !cfg) {
        return;
    }

    WriteStr(core, cfg.Get(), kKeyHeadphonesId, headphonesDeviceId);
    WriteStr(core, cfg.Get(), kKeySpeakerId, speakerDeviceId);
    WriteInt(core, cfg.Get(), kKeyHeadphonesVol, std::clamp(headphonesVolume, 0, 100));
    WriteInt(core, cfg.Get(), kKeySpeakerVol, std::clamp(speakerVolume, 0, 100));
    WriteInt(core, cfg.Get(), kKeyApplyHeadphonesVol, applyHeadphonesVolume ? 1 : 0);
    WriteInt(core, cfg.Get(), kKeyApplySpeakerVol, applySpeakerVolume ? 1 : 0);
    WriteInt(core, cfg.Get(), kKeyApplyWindowsVol, applyToWindowsEndpoint ? 1 : 0);
    WriteInt(core, cfg.Get(), kKeyApplyAimpVol, applyToAimpVolume ? 1 : 0);
}
