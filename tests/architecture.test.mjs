import test from 'node:test';
import assert from 'node:assert/strict';
import {readFile,readdir,stat} from 'node:fs/promises';
const read = p => readFile(new URL('../'+p,import.meta.url),'utf8');
test('core and shared UI do not depend on platform entry points or SDKs',async()=>{
  for (const dir of ['native/core','native/editor']) {
    for (const file of await readdir(new URL('../'+dir,import.meta.url))) {
      if (!/\.(cpp|hpp)$/.test(file)) continue;
      const source = await read(dir+'/'+file);
      assert(!/#(?:include|import).*?(Cocoa|Metal|emscripten|GLFW|webgpu|platform\/)/.test(source),file);
      if (dir==='native/core') assert(!/#include.*?(imgui|editor|assets)/.test(source),file);
    }
  }
});
test('platform sources moved and both builds compile the single shared editor and core',async()=>{
  for (const file of ['platform/macos/main.mm','platform/web/main.cpp','platform/web/shell.html','platform/web/bridge.js'])
    assert((await stat(new URL('../'+file,import.meta.url))).isFile());
  const mac = await read('scripts/build-native-desktop.sh'), web=await read('scripts/build-wasm-runtime.sh');
  assert(mac.includes('platform/macos/main.mm'));assert(web.includes('platform/web/main.cpp'));
  for (const source of [mac,web]) {
    assert(source.includes('native/core/'));assert(source.includes('native/editor/'));
    assert(!source.includes('native/adapters/'));assert(!source.includes('native/src/main.cpp'));
  }
  assert(!(await read('native/editor/editor.hpp')).includes('optional<Document>'));
});
test('graphics snapshots and projection belong to the platform-free engine',async()=>{
 const graphics=await read('native/core/graphics.cpp'),viewport=await read('native/editor/viewport.cpp'),scene=await read('native/editor/scene.cpp');
 for(const symbol of ['ViewCamera::project','scene_drawing','rig_drawing','rotation_pointer_angle','local_axis_tip'])assert(graphics.includes(symbol),symbol);
 for(const forbidden of ['perspective(','look_at(','asset.posed_normals[','struct Triangle','auto ring_basis'])assert(!(viewport+scene).includes(forbidden),forbidden);
 for(const symbol of ['scene_drawing(','rig_drawing(','rotation_pointer_angle('])assert((viewport+scene).includes(symbol),symbol);
 assert(viewport.includes('paint_scene('));assert(scene.includes('SceneDrawing Editor::paint_scene'));
 assert(!(await read('native/core/engine.hpp')).includes('ImVec'));
});
test('scene export shares camera/material/light/shadow drawing, never the editor framebuffer or crop',async()=>{
 const scene=await read('native/editor/scene.cpp'),mac=await read('platform/macos/main.mm'),web=await read('platform/web/main.cpp'),encoder=await read('platform/web/scene-export.js');
 for(const overlay of ['show_rig','modeling_open','remember(','AddText(','MousePos','rings['])assert(!scene.includes(overlay),overlay);
 assert(scene.includes('ViewCamera camera(engine.document.camera'));assert(scene.includes('lighting.surface('));assert(scene.includes('ShadowScene shadows('));
 assert(mac.includes('editor->render_scene('));assert(mac.includes('[scene_target() getBytes:'));
 assert(web.includes('shared_editor->render_scene('));assert(web.includes('OnSubmittedWorkDone'));
 for(const realtime of ['captureStream(','MediaRecorder','drawImage('])assert(!encoder.includes(realtime),realtime);
 assert(encoder.includes('await encoder.flush()'));assert(encoder.includes('studio_export_accept'));
});
