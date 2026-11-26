#!/bin/bash
# Build TLM AMP on macOS and install it over the previous version.
# Usage:  chmod +x build_mac.sh && ./build_mac.sh
set -e
cd "$(dirname "$0")"

cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release -j 8

VST3="$HOME/Library/Audio/Plug-Ins/VST3/TLM AMP.vst3"
AU="$HOME/Library/Audio/Plug-Ins/Components/TLM AMP.component"
APP="build/TLMAmp_artefacts/Release/Standalone/TLM AMP.app"

# Apple Silicon refuses unsigned plugins -> ad-hoc sign them
for b in "$VST3" "$AU" "$APP"; do
  [ -e "$b" ] && codesign --force --deep -s - "$b" && echo "signed: $b"
done

# make Logic / GarageBand / MainStage re-scan Audio Units
killall -9 AudioComponentRegistrar 2>/dev/null || true

echo
echo "Done. Installed to:"
echo "  $VST3"
echo "  $AU"
echo "Standalone app: $APP"
