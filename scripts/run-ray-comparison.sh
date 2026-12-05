#!/bin/sh
# Run only after the WASM/native builds and regression suites have finished.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT"
date -u
node scripts/benchmark-ray-native.mjs GPU 288
date -u
node scripts/benchmark-ray-native.mjs CPU 288
date -u
node scripts/benchmark-ray-web.mjs GPU 288
date -u
node scripts/benchmark-ray-web.mjs CPU 288
date -u
node scripts/compare-ray-videos.mjs
date -u
