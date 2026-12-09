#pragma once

#include <string>
#include "apiCore.h"

struct PluginConfig {
    std::wstring headphonesDeviceId;
    std::wstring speakerDeviceId;

    int headphonesVolume = 25;         // 0..100%
    int speakerVolume = 50;            // 0..100%

    bool applyHeadphonesVolume = true;
    bool applySpeakerVolume = true;

    bool applyToWindowsEndpoint = true;
    bool applyToAimpVolume = false;

    void Load(IAIMPCore* core);
    void Save(IAIMPCore* core) const;
};
