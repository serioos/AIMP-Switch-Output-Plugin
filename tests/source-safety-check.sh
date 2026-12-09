#!/usr/bin/env bash
set -euo pipefail

bash -n source/build.sh

if grep -R -n -E 'IAudioEndpointVolume|SetMasterVolumeLevel|SetMute|AIMP_PLAYER_PROPID_VOLUME' src; then
  echo "ERROR: a volume/mute API was introduced; this project must remain output-only." >&2
  exit 1
fi

grep -q 'audiooutputs.switch.aimp' src/OutputSwitcher.cpp
grep -q 'audiooutputs.switch.windows' src/OutputSwitcher.cpp
grep -q 'IsNoSoundOutput' src/OutputSwitcher.cpp
grep -q 'eConsole, eMultimedia, eCommunications' src/OutputSwitcherHelper.cpp

# These SDK / Windows methods require interface-specific T** out-parameters.
grep -Fq 'GetValueAsString(key.get(), value.put())' src/OutputSwitcher.cpp
grep -Fq 'collection.put())' src/OutputSwitcher.cpp
grep -Fq 'collection->Item(i, device.put())' src/OutputSwitcher.cpp
grep -Fq 'OpenPropertyStore(STGM_READ, properties.put())' src/OutputSwitcher.cpp
grep -Fq 'GetDefaultAudioEndpoint(eRender, eConsole, device.put())' src/OutputSwitcher.cpp

if grep -n -E 'GetValueAsString\([^;]*put_void\(\)|collection->Item\([^;]*put_void\(\)|OpenPropertyStore\([^;]*put_void\(\)|GetDefaultAudioEndpoint\([^;]*put_void\(\)' src/OutputSwitcher.cpp; then
  echo "ERROR: a typed COM out-parameter is incorrectly passed as void**." >&2
  exit 1
fi

echo "Source safety and COM out-parameter checks passed."
