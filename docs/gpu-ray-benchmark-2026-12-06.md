# Lamp shot: completed CPU / GPU exports

The frozen application build at `8b70b8dd314d2bdcb677aa096a43ab6be50542a2` completed all four 288-frame exports. The source was the unmodified `lamp-camera-turn.animation.json`, SHA-256 `99bbaf8e5e3d621bfcbb113babd1a2ceb2a4a6dec5716d4a03750fb78c1d8bce`. Every export is 1920×1080, 24 fps, source frames 1–288, four pixel samples, four shadow samples and one ground reflection.

| Platform | Backend | Sum of rayMs | Export including encoding/mux | Pipeline initialization, included |
| --- | --- | ---: | ---: | ---: |
| Web/WASM | CPU | 666.840 s | 715.627 s | 0 ms |
| Web/WebGPU | GPU | 30.126 s | 79.585 s | 8.700 ms |
| Native | CPU | 162.955 s | 173.200 s | 0 ms |
| Native/Metal | GPU | 10.873 s | 23.674 s | 1.481 ms |

Web CPU/GPU speed ratios are **22.135× for rayMs** and **8.992× for the complete export**. Native ratios are **14.987×** and **7.316×**, respectively. CPU rayMs includes BVH construction; GPU rayMs begins after packet preparation and includes dispatch, completion and readback. Full export totals include packet preparation, shared scene drawing, encoding and final mux/writer completion. These are single-run measurements, not averages or cross-platform comparisons. Web encoder flush totals were 27.878 s CPU and 27.665 s GPU; native residual time is not isolated encoder time.

## System and measurement boundaries

Apple M1 Pro, 8 CPU cores, 14 GPU cores, 16 GB, macOS 26.6.2 (25G83). Installed Chrome **158.0.8127.108**, headless, ANGLE Metal, separate CPU/GPU persistent profiles. Chrome SystemInfo identifies `ANGLE Metal Renderer: Apple M1 Pro`; WebGPU reports `apple`, `metal-3`, `isFallbackAdapter=false`. No software substitute or dedicated hardware RT core is claimed. Both GPU paths run compute BVH traversal.

GPU submission completion and readback are awaited. Timings are synchronized wall time; timestamp-query is supported by the web adapter but was not instrumented. Pipeline initialization is separately recorded above and included in total time. Earlier two-frame smoke exports warmed driver/OS caches; the full exports created fresh processes and pipelines. This is not a cold-cache experiment. Normal user applications remained running.

Native GPU/CPU ran sequentially at 21:50–21:54 UTC on December 5; their source hashes, 288-frame traces and build hashes were verified when the interrupted task resumed. Web GPU ran 23:08:55–23:10:16 UTC, then CPU ran 23:10:27–23:22:25 UTC. Their measured export intervals are shorter than those process intervals. No benchmark processes overlapped. The original shot and existing user application session were preserved.

Web uses identical VP9 6 Mbps WebCodecs settings with `prefer-software` for both backends; native uses identical H.264 24 Mbps AVFoundation settings. Native CPU uses up to eight threads; the existing WASM CPU path is single threaded. Four source PNG captures add small overhead included in the totals.

## Decoded and pre-encode parity

All four videos decode to 288 frames. CPU/GPU PTS sequences match within each platform, and source PTS match `i / 24` within 1.1 microseconds. All 288 camera/framing records and mesh probes match per platform. All frame submissions completed before encoding.

| Platform | Decoded mean RGB MAE, 0–255 | Maximum channel error | Largest frame fraction with any channel error >10 |
| --- | ---: | ---: | ---: |
| Web | 0.040823 | 57 | 0.029755% |
| Native | 0.048100 | 71 | 0.016155% |

The decoded frame with the most >10-error pixels is web frame 6 (617 pixels, bounding box x=388–1345/y=521–707) and native frame 46 (335 pixels, x=568–1342/y=544–708). These are sparse pixels inside those boxes, not solid erroneous rectangles. The highest-count 120×120 cells start at (360,600) for web and (600,600) for native; complete per-frame region grids are retained in the comparison JSON.

| Platform | First (1) MAE | Apex (142) MAE | Landing (166) MAE | Final gaze (288) MAE |
| --- | ---: | ---: | ---: | ---: |
| Web, pre-encode | 0.002151 | 0.002250 | 0.001969 | 0.001971 |
| Native, pre-encode | 0.002441 | 0.001926 | 0.001981 | 0.002275 |

The eight paired first/apex/landing/final-gaze images were visually inspected. Framing, lamp pose, lettering, ground reflections and contact-shadow placement agree; no missing object, camera jump or broad shading discrepancy was observed. Amplified RGB differences are sparse at silhouettes and shadow boundaries. Pre-encode stills have only 81–129 pixels with a channel error >10 out of 2,073,600 pixels. Floating point intersection/normalization rounding is consistent with this localized source error; lossy encoding spreads it over blocks and frames. Outputs are not bit identical. Nine synthetic material/light/ground/shadow/reflection/sample contracts independently match WGSL and Metal within one channel level.

The comparison heat map was corrected to compute RGB differences in planar RGB and amplify each channel directly; the previous YUV `eq` visualization produced a misleading green background. Numerical MAE and region metrics are computed directly from RGB bytes and were unchanged on rerun.

## Completed regression checks

- CMake/CTest: 15/15 Core and Spec tests passed, including ray tracing, GPU packets, animation, camera, rendering, export and local rules.
- Generated Metal shader matches the WGSL translation; nine native Metal contract variants passed (maximum channel error 1).
- Architecture: 4/4 tests passed; export/command bridge/WebM mux: 3/3 tests passed.
- Installed Chrome E2E: 7/7 passed in 4.3 minutes. Covered explicit GPU failure with no CPU fallback and shot restoration, nine real WGSL contract variants, camera editing/roundtrip, complete 288-frame lamp export, CPU 1080p export/Preview restoration, WASM startup and deliberately slow scene-only 288-frame output with editor panels/rig/gizmo enabled.
- All frozen runtime binary/shader hashes still match the original build manifest after verification. No renderer rebuild or changes were introduced between measured runs.

## Evidence and reproduction

`deliverables/gpu-ray-comparison/report.md` is the full local report. Its companion `summary.json`, `web-comparison.json`, `native-comparison.json`, `build-manifest.json` and `system.txt` retain timings, SHA-256 identities, per-frame RGB errors, 120-pixel error-region grids and PTS evidence. Each `web-{cpu,gpu}-288` directory contains the final `lamp-camera-turn.webm`, exact input copy, settings capture, uncompressed source PNGs, Chrome SystemInfo and complete timing trace in `proof.json`. Native directories contain the final MOV, exact input, source PNGs and native timing trace. The curated evidence bundle excludes browser profiles.

Use the build and test commands in [the implementation guide](gpu-raytracing.md). With the built runtime served locally, run `STUDIO_TEST_URL=http://127.0.0.1:5187 FFMPEG=/private/tmp/lamp-ffmpeg sh scripts/run-ray-comparison.sh`, then `node scripts/report-ray-comparison.mjs`. The report generator rejects wrong frame counts, dimensions, fps, source hashes, different Chrome versions and overlapping CPU/GPU process intervals.
