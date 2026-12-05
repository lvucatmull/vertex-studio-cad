#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
OUT="$ROOT/assets/app-icon"
xcrun swift "$ROOT/scripts/icon-tools/draw.swift" "$OUT"
SET="$OUT/AnimationStudioKeyflow.iconset"
mkdir -p "$SET"
for SIZE in 16 32 128 256 512; do
 cp "$OUT/keyflow-$SIZE.png" "$SET/icon_${SIZE}x${SIZE}.png"
 DOUBLE=$((SIZE * 2))
 cp "$OUT/keyflow-$DOUBLE.png" "$SET/icon_${SIZE}x${SIZE}@2x.png"
done
iconutil -c icns "$SET" -o "$OUT/AnimationStudioKeyflow.icns"
python3 "$ROOT/scripts/icon-tools/pack-ico.py" "$OUT"
