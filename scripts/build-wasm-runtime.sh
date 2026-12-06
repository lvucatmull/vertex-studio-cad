#!/bin/sh
set -eu

PROJECT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
EMSDK_DIR=${CAD_EMSDK_DIR:-/private/tmp/animation-emsdk}
IMGUI_DIR=${CAD_IMGUI_DIR:-/private/tmp/animation-imgui}
CGLTF_DIR=${CAD_CGLTF_DIR:-/private/tmp/animation-cgltf}
OUTPUT_DIR="$PROJECT_DIR/public/native-runtime"
EMCXX="$EMSDK_DIR/upstream/emscripten/em++"
EMSDK_PYTHON=${CAD_EMSDK_PYTHON:-$EMSDK_DIR/python/3.13.3_64bit/bin/python3}
EM_CONFIG=${CAD_EM_CONFIG:-$EMSDK_DIR/.emscripten}

export EMSDK_PYTHON
export EM_CONFIG

if [ ! -x "$EMCXX" ]; then
  echo "Emscripten compiler not found: $EMCXX" >&2
  exit 1
fi

if [ ! -f "$IMGUI_DIR/imgui.cpp" ]; then
  echo "Dear ImGui source not found: $IMGUI_DIR" >&2
  exit 1
fi

if [ ! -f "$CGLTF_DIR/cgltf.h" ]; then
  echo "cgltf source not found: $CGLTF_DIR" >&2
  exit 1
fi

mkdir -p "$OUTPUT_DIR"

"$EMCXX" \
  "$PROJECT_DIR/platform/web/main.cpp" \
  "$PROJECT_DIR/native/core/"*.cpp \
  "$PROJECT_DIR/native/assets/asset_data.cpp" "$PROJECT_DIR/native/assets/import_glb.cpp" \
  "$PROJECT_DIR/native/editor/"*.cpp \
  "$PROJECT_DIR/native/src/cad_kernel.cpp" \
  "$PROJECT_DIR/native/src/morph_library.cpp" \
  "$IMGUI_DIR/imgui.cpp" \
  "$IMGUI_DIR/imgui_draw.cpp" \
  "$IMGUI_DIR/imgui_tables.cpp" \
  "$IMGUI_DIR/imgui_widgets.cpp" \
  "$IMGUI_DIR/backends/imgui_impl_glfw.cpp" \
  "$IMGUI_DIR/backends/imgui_impl_wgpu.cpp" \
  -I"$PROJECT_DIR/native/include" \
  -I"$IMGUI_DIR" \
  -I"$IMGUI_DIR/backends" \
  -I"$CGLTF_DIR" \
  -std=c++20 \
  -O2 \
  -DIMGUI_IMPL_WEBGPU_BACKEND_DAWN \
  -sUSE_GLFW=3 \
  -sASYNCIFY=1 \
  -sALLOW_MEMORY_GROWTH=1 \
  -sINITIAL_MEMORY=268435456 \
  -sMAXIMUM_MEMORY=2147483648 \
  -sFILESYSTEM=1 \
  -sEXPORTED_FUNCTIONS='["_main","_malloc","_free"]' \
  -sEXPORTED_RUNTIME_METHODS=ccall,cwrap,lengthBytesUTF8,stringToUTF8,HEAPU8 \
  -sDISABLE_EXCEPTION_CATCHING=0 \
  -sENVIRONMENT=web \
  --use-port=emdawnwebgpu \
  --preload-file "$PROJECT_DIR/public/assets/meshes@/assets/meshes" \
  --preload-file "$PROJECT_DIR/public/assets/textures@/assets/textures" \
  --preload-file "$PROJECT_DIR/public/assets/fonts@/assets/fonts" \
  --shell-file "$PROJECT_DIR/platform/web/shell.html" \
  -o "$OUTPUT_DIR/index.html"

cp "$PROJECT_DIR/native/core/raytrace.wgsl" "$OUTPUT_DIR/raytrace.wgsl"
cp "$PROJECT_DIR/platform/web/raytrace.js" "$OUTPUT_DIR/raytrace.js"
cp "$PROJECT_DIR/platform/web/webm.js" "$OUTPUT_DIR/webm.js"
cp "$PROJECT_DIR/platform/web/scene-export.js" "$OUTPUT_DIR/scene-export.js"
cp "$PROJECT_DIR/platform/web/command-bridge.js" "$OUTPUT_DIR/command-bridge.js"
cp "$PROJECT_DIR/platform/web/bridge.js" "$OUTPUT_DIR/bridge.js"

node "$PROJECT_DIR/scripts/sanitize-native-runtime.mjs" \
  "$OUTPUT_DIR/index.js" \
  "$PROJECT_DIR"

chmod 0644 "$OUTPUT_DIR"/index.html "$OUTPUT_DIR"/index.js "$OUTPUT_DIR"/index.wasm "$OUTPUT_DIR"/index.data

if grep -Eq '[:,]_gl[A-Z]' "$OUTPUT_DIR/index.js"; then
  echo "Unexpected OpenGL import found in the native runtime" >&2
  exit 1
fi

if ! grep -q 'getContext("webgpu")' "$OUTPUT_DIR/index.js"; then
  echo "WebGPU canvas context was not emitted by the Dawn port" >&2
  exit 1
fi

echo "Built native runtime in $OUTPUT_DIR"
