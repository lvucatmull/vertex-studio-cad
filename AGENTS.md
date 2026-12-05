# Prototype Instructions

Run the local server yourself and open the preview in the browser available to this environment. Do not give the user server-start instructions when you can run it.

Before making substantial visual changes, use the Product Design plugin's `get-context` skill when the visual source is unclear or no longer matches the current goal. When the user gives durable prototype-specific design feedback, preferences, or decisions, record them in `AGENTS.md`.

When implementing from a selected generated mock, treat that image as the source of truth for layout, component anatomy, density, spacing, color, typography, visible content, and hierarchy.

Build app UI in `src/`. Keep `.openai/hosting.json`, `worker/index.js`, `scripts/prepare-sites-build.mjs`, and `tests/sites-worker.test.mjs` intact so the same local prototype can be handed to Sites. Before a Sites handoff, run `npm run build` and `npm run test:sites`; the build must leave `dist/client/index.html`, `dist/server/index.js`, and `dist/.openai/hosting.json`.

## Durable product direction

- The approved visual target is the third generated concept: a professional desktop CAD/DCC production workspace built around synchronized Perspective, Top, Front, and Side viewports.
- The product combines precise CAD modeling with rigging, animation clips, keyframes, joint limits, and real-time playback.
- Production runtime has no React/Three.js application layer. C++ WebAssembly owns CAD topology, scene evaluation, rigging, constraints, morphing, Dear ImGui UI, and direct WebGPU rendering through Emscripten's Dawn port.
- The React screen under `src/` is a UX wireframe only. The runtime proof is built from `native/` into `public/native-runtime/`.
- Mesh data stays in a C++ vertex arena; direct WebGPU queue uploads may copy CPU data to GPU buffers, but must not add a WASM-to-JS mesh copy. Do not reintroduce WebGL as a production fallback unless explicitly requested.
- Every polygon showcase asset must be an actual glTF skin: all primitives carry JOINTS_0 and WEIGHTS_0, every vertex is weighted, and mechanical parts use a rigid 1.0 binding to their owning joint. The native viewport must expose rig points and bone links for every showcase model; the procedural CAD part uses feature control points instead of a skeletal skin.
- The native runtime must open on a genuinely computed CAD document, not an image or imported showcase mesh. The minimum proof is rectangle sketch → extrusion → cylindrical through-hole cut with live C++ topology/tessellation rebuilds.
- Describe the in-repo kernel accurately as a lightweight parametric analytic-solid kernel. Do not call it a full OCCT-class B-Rep kernel until OCCT or an equivalent exact boundary-representation engine is actually integrated.
- The portfolio deliverable includes an interactive wireframe plus Korean educational HTML documentation covering product planning, frontend architecture, backend architecture, the WASM boundary, data flow, lifecycle state, testing, and rollout.
- Keep the UI original and portfolio-safe; do not use Autodesk or Maya logos or copy proprietary branding.
- After each coherent CAD milestone is implemented and verified, commit it and immediately push the CAD subtree to `lvucatmull/vertex-studio-cad` `main`. Never push CAD work to the unrelated parent `HarnessFarm` remote.

- Animation camera direction: named scene cameras use Create > Cameras, Outliner selection and Panels > Look Through Selected. Keep the editor view separate from the render camera; share keyed transform/lens evaluation and the 16:9 resolution gate with native MOV and web WebM export. Preserve the existing robot shot when producing the articulated lamp stage.

- Render quality direction: keep fast editor Preview and legacy 720p behavior, while high-quality native 1080p MOV uses the platform-independent C++ Core CPU ray tracer at actual output resolution. Preserve authored shot/camera/blocking and baseline MOV/stills; use smooth curved-surface normals, clean letter edges, contact-dependent soft shadows, subpixel sampling and an unbounded ground receiver. Keep image synthesis in Core and display/files/encoding in platform adapters; claim hardware ray tracing only when implemented and verified.
