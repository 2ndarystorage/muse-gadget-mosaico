#!/usr/bin/env bash
set -eu
root=$(cd "$(dirname "$0")" && pwd)
cd "$root/esp32"
defaults='sdkconfig.defaults;devices/sdkconfig.muse;devices/sdkconfig.muse-esp-mosaico;devices/sdkconfig.muse-esp-mosaico-iris;devices/sdkconfig.muse-esp-mosaico-vibe2;devices/sdkconfig.muse-wakeword;devices/sdkconfig.muse-esp-mosaico-camera'
idf.py --preview -G 'Unix Makefiles' -B build -DIDF_TARGET=esp32s31 \
    -DMOSAICO_UTILS="$root/utils" -DSDKCONFIG="$PWD/build/sdkconfig" \
    -DSDKCONFIG_DEFAULTS="$defaults" build
bash "$root/package.sh"
