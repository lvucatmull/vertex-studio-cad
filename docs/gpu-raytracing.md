# CPU / GPU ray tracing

Render Settings → RayTracing → Ray backend CPU / GPU selects the export backend.
The editor viewport continues to use Preview. GPU failures stop the export and
restore the shot; select CPU explicitly to retry. Saved projects retain the
backend choice. Old projects default to CPU.

Core `ray_packet` evaluates the same render camera, mesh, smooth normals, UVs,
material texture, enabled lights and CPU-built median BVH that CPU tracing uses.
The packet contains ordered faces and BVH nodes, inverse camera matrix, settings
and the original deterministic subpixel offsets. Export uses four pixel samples,
four shadow samples, an infinite ground receiver and one ground reflection (8% by default).
Optional Core rendering settings `backgroundColor`, `groundColor` and
`groundReflection` override the historical defaults. `surfaceRanges` assigns
inclusive original triangle IDs an RGB albedo before the texture/default material;
the first matching range wins. BVH sorting preserves this association.
`RayAppearance` resolves these settings for both CPU synthesis and GPU packet
construction. Packet vec4 16 contains background RGB and reflection amount;
vec4 17 contains ground RGB. Existing face padding carries the albedo flag and
RGB, keeping the eight-vec4 face stride and all earlier parameter offsets stable.
Both WGSL and its generated Metal shader consume these values.
No stochastic seed, adaptive sampling or denoiser differs between backends.

`native/core/raytrace.wgsl` implements image synthesis. The deliberately restricted
build-time translator generates `raytrace.metal` from those same expressions;
`python3 scripts/generate-ray-metal.py --check` checks the committed generated
shader. Platform adapters contain buffer transfer, dispatch, synchronization and
readback. Web uploads use WASM heap views, without a JavaScript mesh clone.
Metal uses shared storage. Both return completed RGBA to the existing shared
editor image and the platform's existing scene-only encoder.

WebGPU waits for `queue.onSubmittedWorkDone()` and `mapAsync()` before reading
output. The asynchronous WASM export call is awaited, including failures.
Metal waits for command-buffer completion and checks its status before copying
RGBA. Neither path reports GPU submission time as completed render time.

These are GPU **compute BVH traversal** implementations. They do not invoke a
Metal intersector, hardware ray-query API or dedicated RT cores. In particular,
`MTLDevice.supportsRaytracing` is an API capability, not proof of dedicated RT
hardware. M1 Pro is Apple GPU family 7; Apple's hardware RT architecture described
for M3/A17 Pro is family 9. See [Apple feature tables](https://developer.apple.com/metal/Metal-Feature-Set-Tables.pdf)
and [Apple's M3/A17 Pro GPU talk](https://developer.apple.com/videos/play/tech-talks/111375/).

## Validation and reproduction

```sh
npm run build:native
npm run build:desktop
cmake -S native -B /private/tmp/studio-gpu-comparison-cmake
cmake --build /private/tmp/studio-gpu-comparison-cmake -j4
ctest --test-dir /private/tmp/studio-gpu-comparison-cmake --output-on-failure
sh scripts/verify-ray-metal.sh
npm run test:architecture
npm run test:export
# Installed Chrome, rather than the Playwright bundled Chromium:
STUDIO_CHROME=chrome STUDIO_TEST_URL=http://127.0.0.1:5186 \
  FFMPEG=/private/tmp/lamp-ffmpeg npx playwright test \
  tests/e2e/gpu-ray-contract.spec.mjs tests/e2e/raytrace.spec.mjs \
  tests/e2e/lamp-camera.spec.mjs tests/e2e/scene-export.spec.mjs \
  tests/e2e/runtime-startup.spec.mjs
```

Start the Vite server on the URL supplied through `STUDIO_TEST_URL`, then run
`sh scripts/run-ray-comparison.sh` after all builds and tests finish. The script
runs native GPU, native CPU, web GPU and web CPU in sequence and waits for each
application/browser process to close. Source files are copied verbatim for the
288-frame comparison. Optional two-frame smoke runs use trimmed derived inputs;
they are not substituted for a full run.

The fixed input is `~/Movies/Animation Studio/Lamp Camera Turn/lamp-camera-turn.animation.json`.
Results, browser hardware information, original input copies, selected source
PNGs, per-frame timing traces, PTS decode logs and RGB comparison metrics are
under `deliverables/gpu-ray-comparison`. Each full run is 1920×1080, 24 fps,
source frames 1–288. Web uses the same VP9 WebCodecs configuration (6 Mbps,
prefer-software) for both backends; native uses the same existing H.264
AVFoundation configuration (24 Mbps) for both. Compare speed **within** each
platform; different codecs and CPU threading make cross-platform speed claims
inappropriate.

Timings are synchronized wall-clock measurements, not GPU timestamp-query
measurements. Web's adapter features record whether timestamp-query is available;
the benchmark does not instrument it. Pipeline initialization is recorded
separately and is also included in the full export total. The first frame and
remaining-frame timings distinguish initialization from steady operation.
Separate two-frame smoke runs warm OS/driver caches, but each full run starts
a new process/profile and creates its own device/pipeline. This is not a claim
of a cold OS/driver cache or a statistically averaged benchmark.

Exports include encoding and final mux/writer completion. The four selected
uncompressed source captures add small observable overhead to totals. Native
Core CPU uses up to eight threads on this machine; WASM CPU remains the existing
single-threaded path. Float arithmetic/triangle-edge ties and lossy codec choices
can yield small nonzero differences; full decoded comparisons and pre-encode
stills distinguish those effects. There is no claim of bit-identical output.

For a different preserved source shot, set `STUDIO_RAY_SOURCE` to its absolute
JSON path, `STUDIO_RAY_ROOT` to a separate evidence directory and
`STUDIO_RAY_NAME` to the output filename stem before the benchmark/compare
scripts. Full 288-frame inputs are copied byte-for-byte and never edited in place.
See [Lamp Left Forward appearance validation](lamp-left-forward-gpu-2026-12-06.md)
for the reference-edit shot, real-device parity and MOV delivery evidence.
