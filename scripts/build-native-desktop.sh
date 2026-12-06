#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
IMGUI=${CAD_IMGUI_DIR:-/private/tmp/animation-imgui}
CGLTF=${CAD_CGLTF_DIR:-/private/tmp/animation-cgltf}
APP="$ROOT/release/Animation Studio Native.app"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources/assets"
python3 "$ROOT/scripts/generate-ray-metal.py"
cp "$ROOT/native/core/raytrace.metal" "$APP/Contents/Resources/raytrace.metal"
sh "$ROOT/scripts/generate-app-icon.sh"
cp "$ROOT/assets/app-icon/AnimationStudioKeyflow.icns" "$APP/Contents/Resources/AnimationStudioKeyflow.icns"
xcrun clang++ -std=c++20 -O2 -fobjc-arc \
 "$ROOT/platform/macos/main.mm" "$ROOT/native/assets/asset_data.cpp" "$ROOT/native/assets/import_glb.cpp" \
 "$ROOT/native/editor/"*.cpp "$ROOT/native/core/"*.cpp "$ROOT/native/src/cad_kernel.cpp" "$ROOT/native/src/morph_library.cpp" \
 "$IMGUI/imgui.cpp" "$IMGUI/imgui_draw.cpp" "$IMGUI/imgui_tables.cpp" "$IMGUI/imgui_widgets.cpp" \
 "$IMGUI/backends/imgui_impl_osx.mm" "$IMGUI/backends/imgui_impl_metal.mm" \
 -I"$IMGUI" -I"$IMGUI/backends" -I"$CGLTF" -I"$ROOT/native/include" \
 -framework Cocoa -framework Metal -framework MetalKit -framework QuartzCore -framework GameController -framework AVFoundation -framework CoreMedia -framework CoreVideo -framework UniformTypeIdentifiers \
 -o "$APP/Contents/MacOS/AnimationStudioNative.next"
# Replace the executable inode only after compilation; preserve any running image.
mv -f "$APP/Contents/MacOS/AnimationStudioNative.next" "$APP/Contents/MacOS/AnimationStudioNative"
ditto "$ROOT/public/assets/meshes" "$APP/Contents/Resources/assets/meshes"
ditto "$ROOT/public/assets/textures" "$APP/Contents/Resources/assets/textures"
ditto "$ROOT/public/assets/fonts" "$APP/Contents/Resources/assets/fonts"
python3 -c 'import plistlib,sys;plistlib.dump({"CFBundleName":"Animation Studio Native","CFBundleExecutable":"AnimationStudioNative","CFBundleIdentifier":"studio.animation.native","CFBundleIconFile":"AnimationStudioKeyflow.icns","CFBundlePackageType":"APPL","CFBundleVersion":"1","LSMinimumSystemVersion":"26.0","NSHighResolutionCapable":True,"NSPrincipalClass":"NSApplication"},open(sys.argv[1],"wb"))' "$APP/Contents/Info.plist"
python3 "$ROOT/scripts/native-document-types.py" "$APP/Contents/Info.plist"
codesign --force --sign - "$APP"
echo "$APP"
