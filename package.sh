#!/usr/bin/env bash
set -eu
root=$(cd "$(dirname "$0")" && pwd)
cd "$root/esp32"
build_dir=${1:-build}
version=$(tr -d '\r\n' < version.txt)
partition_table="$build_dir/partition_table/partition-table.bin"
stage="$build_dir/system-update"
utils="$root/utils"
python=${PYTHON:-python3}
"$python" "$utils/mosaico-tools/tools/prepare_system_update.py" \
    --partition-csv partitions_mosaico_vibe2.csv --partition-table "$partition_table" \
    --application "$build_dir/muse-gadget.bin" --stage-dir "$stage" --release "$version"
"$python" "$utils/ESP-Iris/components/esp_iris/tools/system_update_bundle.py" \
    "$stage/manifest.json" --component-root "$stage" --target-layout "$partition_table" \
    --output "$build_dir/Muse-Gadget-Mosaico-v$version.irisfw"
