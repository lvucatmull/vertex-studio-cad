#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
mkdir -p "$ROOT/release/headless"
c++ -std=c++20 -O2 -pthread "$ROOT/native/headless/"*.cpp "$ROOT/platform/posix/headless_host.cpp" "$ROOT/native/assets/asset_data.cpp" "$ROOT/native/core/"*.cpp "$ROOT/native/src/cad_kernel.cpp" "$ROOT/native/src/morph_library.cpp" -I"${CAD_CGLTF_DIR:-/private/tmp/animation-cgltf}" -o "$ROOT/release/headless/studio-headless"
echo "$ROOT/release/headless/studio-headless"
