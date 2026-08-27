# Prototype Instructions

Run the local server yourself and open the preview in the browser available to this environment. Do not give the user server-start instructions when you can run it.

Before making substantial visual changes, use the Product Design plugin's `get-context` skill when the visual source is unclear or no longer matches the current goal. When the user gives durable prototype-specific design feedback, preferences, or decisions, record them in `AGENTS.md`.

When implementing from a selected generated mock, treat that image as the source of truth for layout, component anatomy, density, spacing, color, typography, visible content, and hierarchy.

Build app UI in `src/`. Keep `.openai/hosting.json`, `worker/index.js`, `scripts/prepare-sites-build.mjs`, and `tests/sites-worker.test.mjs` intact so the same local prototype can be handed to Sites. Before a Sites handoff, run `npm run build` and `npm run test:sites`; the build must leave `dist/client/index.html`, `dist/server/index.js`, and `dist/.openai/hosting.json`.

## Durable product direction

- The approved visual target is the third generated concept: a professional desktop CAD/DCC production workspace built around synchronized Perspective, Top, Front, and Side viewports.
- The product combines precise CAD modeling with rigging, animation clips, keyframes, joint limits, and real-time playback.
- Three.js owns browser viewport rendering and interaction; a C++ WebAssembly engine owns CAD topology, scene evaluation, rigging, constraints, and animation sampling.
- The portfolio deliverable includes an interactive wireframe plus Korean educational HTML documentation covering product planning, frontend architecture, backend architecture, the WASM boundary, data flow, lifecycle state, testing, and rollout.
- Keep the UI original and portfolio-safe; do not use Autodesk or Maya logos or copy proprietary branding.
