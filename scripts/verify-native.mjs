import { spawn, execFileSync } from "node:child_process";
import { readFile, rm, writeFile } from "node:fs/promises";
import path from "node:path";
import assert from "node:assert/strict";
const root = path.resolve(import.meta.dirname, ".."),
  output = process.env.STUDIO_TEST_OUTPUT || path.join(root, "deliverables"),
  binary = path.join(
    root,
    "release/Animation Studio Native.app/Contents/MacOS/AnimationStudioNative",
  );
await Promise.all(
  [
    "native-ui-verification.json",
    "native-video-status.json",
    "native-open-state.json",
    "native-save-state.json",
  ].map((f) => rm(path.join(output, f), { force: true })),
);
// Freeze the exact input: the web smoke run may replace its download concurrently.
const project = path.join(output, "native-input.animation.json");
await writeFile(project,await readFile(process.env.STUDIO_TEST_PROJECT || path.join(root,"deliverables/web-imgui.animation.json")));
const nativeProcess = spawn(
  binary,
  ["--self-test", "--output", output, "--project", project],
  { stdio: ["ignore", "pipe", "pipe"] },
);
let stderr = "";
nativeProcess.stderr.on("data", (d) => (stderr += d));
let exited = false;
nativeProcess.on("exit", () => (exited = true));
try {
  const deadline = Date.now() + 300000;
  let video;
  while (Date.now() < deadline) {
    try {
      video = JSON.parse(
        await readFile(path.join(output, "native-video-status.json"), "utf8"),
      );
      break;
    } catch {}
    if (exited) throw Error("Native app exited: " + stderr);
    await new Promise((r) => setTimeout(r, 200));
  }
  assert.equal(video?.completed, true, "native AVFoundation video export");
  const result = JSON.parse(
    await readFile(path.join(output, "native-ui-verification.json"), "utf8"),
  );
  for (const axis of result.slice(0, 9)) {
    assert.equal(axis.selectedJoint, axis.mode === "Rotate" ? 8 : 6);
    assert.equal(axis.capturedAxis, axis.axis);
    assert.equal(axis.parentUnchanged, true);
    assert.equal(axis.beforeMouseUpMeshChanged, true);
    assert.equal(axis.axesChanged, true);
    assert.equal(axis.releaseContinuous, true);
    assert.equal(axis.oneUndoRestores, true);
  }
  assert.equal(result[8].focusLossPreservesPose, true);
  const ringProof = JSON.parse(await readFile(path.join(output,"native-ring-proof.json"),"utf8"));
  for (const flag of ["hoverMatchesCapture","axisLocked","escapeRestores","minusShrinks","plusRestores","modifierGuard"])
    assert.equal(ringProof[flag],true,flag);
  const initialDPI=JSON.parse(await readFile(path.join(output,"native-open-state.json"),"utf8")).framebufferScale;
  assert.deepEqual(ringProof.framebufferScale,process.env.STUDIO_TEST_DPI?[Number(process.env.STUDIO_TEST_DPI),Number(process.env.STUDIO_TEST_DPI)]:initialDPI);
  for (const file of ["native-tweener-proof.json","native-character-proof.json","native-panels-proof.json"]) {
    const proof=JSON.parse(await readFile(path.join(output,file),"utf8"));
    for(const [name,value] of Object.entries(proof))assert.equal(value,true,file+": "+name);
  }
  assert.equal(result.at(-1).playbackAdvanced, true);
  for (const flag of [
    "pointHitOtherJoint",
    "pointHitShoulder",
    "graphPointerEditsKey",
    "graphOneUndoRestores",
  ])
    assert.equal(result.at(-1)[flag], true, flag);
  const web = JSON.parse(await readFile(project, "utf8")),
    native = JSON.parse(
      await readFile(path.join(output, "native-open-state.json"), "utf8"),
    );
  assert.deepEqual(native.joints, web.joints);
  assert.equal(native.model, web.model);
  const dependencies = execFileSync("otool", ["-L", binary], {
    encoding: "utf8",
  });
  assert(!/Electron|Chromium|WebKit/i.test(dependencies));
  assert(/Metal/.test(dependencies));
  console.log(
    JSON.stringify(
      {
        nativeBinary: true,
        metal: result.at(-1).metalDevice,
        axes: result
          .slice(0, 9)
          .map(
            ({
              mode, axis,
              beforeMouseUpMeshChanged,
              axesChanged,
              releaseContinuous,
              oneUndoRestores,
            }) => ({
              mode, axis,
              beforeMouseUpMeshChanged,
              axesChanged,
              releaseContinuous,
              oneUndoRestores,
            }),
          ),
        webProjectLoadedExactly: true,
        ringProof,
        nativeMOV: video,
        source:
          "same native/editor and native/core compiled for Metal and WASM",
      },
      null,
      2,
    ),
  );
} finally {
  nativeProcess.kill("SIGTERM");
}
