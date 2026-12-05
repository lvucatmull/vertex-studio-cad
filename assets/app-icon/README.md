# Animation Studio Original icon

The source is the leftmost Original symbol in the supplied `Motion Study.svg`.
`Original.svg` extracts its three children without changing their geometry, colors,
1-point border, or 128 × 128 proportions. The comparison background and labels are excluded.
The AppKit renderer in `scripts/icon-tools/draw.swift` uses exactly the same paths,
with an SVG-style downward Y axis. Every size uses identical geometry.

Run `sh scripts/generate-app-icon.sh` on macOS. The historical Keyflow ICNS,
iconset and PNG basenames remain stable for the existing bundle/build/signing paths;
they now contain Original artwork. No app or bundle identifier was renamed.
`Animation Studio Original.ico` contains 16/24/32/48/64/128/256 RGBA PNG frames.
The obsolete Custom ICO is a historical artifact, not the current output.

`sh scripts/build-native-desktop.sh` builds and ad-hoc signs the existing
`release/Animation Studio Native.app`. `sh scripts/apply-app-icon.sh` can update
its resources and signature independently. Validate with
`xcrun swift scripts/icon-tools/verify.swift <repo> <evidence-directory> <pid>`.
The optional PID checks the actual NSRunningApplication icon and bundle path.

For a separate session, use `--project <file> --recovery <separate-file>`.
`--look-through-render-camera` opens the authored render camera and resolution gate.
These opt-in arguments preserve the default session behavior and avoid sharing the
original user session recovery file. See `verification/original-results.txt` for this run.
