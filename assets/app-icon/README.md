# Keyflow — Animation Studio Native

Original app identity: a warm keyframe diamond riding a mint animation curve on
a midnight tile. No macOS default artwork, stock marks, fonts or third-party logos.
Palette: midnight #0A1225 / #1F2D4D, mint #4CE0CC, keyframe #FFDB97 / #FF9E5A.
16 and 24 px use one thicker trajectory; larger sizes add a subdued echo curve.

The editable vector drawing is `scripts/icon-tools/draw.swift` (1024-point grid,
AppKit paths and gradients). Run `sh scripts/generate-app-icon.sh` on macOS with
Xcode command-line tools. No Python packages or downloaded artwork are required.
Outputs include nine RGBA PNG sizes, a standard ten-image Retina iconset, ICNS,
and a Windows Vista+ ICO containing seven PNG-compressed RGBA32 frames.

`scripts/build-native-desktop.sh` regenerates, copies and registers the icon in
Info.plist before ad-hoc signing. `sh scripts/apply-app-icon.sh` updates an existing
release without replacing its executable or restarting it. The currently running
process can retain its cached Dock image until a normal relaunch; no process was
terminated to refresh caches.

Verification: capture the old `NSWorkspace.shared.icon(forFile:)` result as
`before.png`, then run `xcrun swift scripts/icon-tools/verify.swift "$PWD" <evidence-dir>`.
The verifier extracts and independently decodes every ICO frame with AppKit,
checks exact sizes, RGBA32 and transparent/opaque pixels, and captures the actual
post-install NSWorkspace icon, comparing it to the baseline and checking its warm
diamond. The evidence directory must contain the genuine before-install baseline.

2026-12-06 validation: all seven ICO sizes (16/24/32/48/64/128/256) decoded;
ICNS round-trip via iconutil succeeded; strict deep codesign verification passed;
NSWorkspace changed from its previous default image to the Keyflow mark.
Evidence is in `verification/`. Existing process PID 74778 remained running with
its original 05:37:48 start time and lamp project SHA-256
`99bbaf8e5e3d621bfcbb113babd1a2ceb2a4a6dec5716d4a03750fb78c1d8bce` unchanged.

Delivered to `/Users/seongjoo/Downloads/Animation Studio/`:
`Animation Studio Custom.ico` and `Animation Studio Custom.png` (1024px preview).
The pre-existing `Animation Studio.ico` was preserved.
