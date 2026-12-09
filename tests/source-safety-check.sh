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

echo "Source safety checks passed."
