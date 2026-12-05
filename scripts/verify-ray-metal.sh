#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
BUILD=/private/tmp/studio-gpu-comparison-cmake
cmake -S "$ROOT/native" -B "$BUILD"
cmake --build "$BUILD" --target studio_gpu_contract_tests -j4
"$BUILD/studio_gpu_contract_tests" /private/tmp/studio-gpu-contract.json
APP="$ROOT/release/Animation Studio Native.app"
xcrun clang++ -std=c++20 -O2 -fobjc-arc "$ROOT/native/tests/gpu_metal_test.mm" "$BUILD/libstudio_core.a" -framework Foundation -framework Metal -o "$APP/Contents/MacOS/StudioGpuContract"
"$APP/Contents/MacOS/StudioGpuContract" /private/tmp/studio-gpu-contract.json
