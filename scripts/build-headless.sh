#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
mkdir -p "$ROOT/release/headless"
cmake -S "$ROOT/native" -B "$ROOT/release/headless/build" -DCMAKE_BUILD_TYPE=Release -DCGLTF_INCLUDE_DIR="${CAD_CGLTF_DIR:-/private/tmp/animation-cgltf}"
cmake --build "$ROOT/release/headless/build" --target studio-headless -j 6
cp "$ROOT/release/headless/build/studio-headless" "$ROOT/release/headless/.studio-headless.new.$$"
mv -f "$ROOT/release/headless/.studio-headless.new.$$" "$ROOT/release/headless/studio-headless"
echo "$ROOT/release/headless/studio-headless"
