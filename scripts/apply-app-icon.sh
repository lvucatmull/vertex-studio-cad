#!/bin/sh
# Update only icon resources: preserves the running executable and authored project.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
APP="$ROOT/release/Animation Studio Native.app"
test -f "$APP/Contents/Info.plist"
sh "$ROOT/scripts/generate-app-icon.sh"
cp "$ROOT/assets/app-icon/AnimationStudioKeyflow.icns" "$APP/Contents/Resources/AnimationStudioKeyflow.icns"
python3 -c 'import plistlib,sys; p=sys.argv[1]; d=plistlib.load(open(p,"rb")); d["CFBundleIconFile"]="AnimationStudioKeyflow.icns"; plistlib.dump(d,open(p,"wb"))' "$APP/Contents/Info.plist"
codesign --force --sign - "$APP"
codesign --verify --deep --strict "$APP"
/System/Library/Frameworks/CoreServices.framework/Frameworks/LaunchServices.framework/Support/lsregister -f "$APP"
touch "$APP"
