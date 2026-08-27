# Vertex Studio

브라우저에서 파라메트릭 CAD 모델링, 리깅, 키프레임 애니메이션을 한 작업대로 연결하는 포트폴리오 프로젝트입니다. 실행 아키텍처는 C++ WebAssembly가 feature document, analytic solid, 메시, 모핑, 직접 WebGPU 렌더링, Dear ImGui UI를 함께 소유하며, 브라우저에는 캔버스와 Emscripten 부트스트랩만 남깁니다.

## 결과물

- `/` — 선택한 3안 기반 인터랙티브 CAD/DCC 와이어프레임
- `/native-runtime/index.html` — Three.js 없이 실제 파라메트릭 형상을 재생성하는 C++ WASM + Dear ImGui 런타임
- `/portfolio-vault/` — 제품 기획부터 프런트엔드, C++ WASM, 백엔드, 데이터, 배포, 테스트까지 다루는 교육용 HTML 문서
- `public/assets/meshes/` — 1안 로봇 암과 2안 사족보행 로봇의 rigged GLB 자산
- `public/assets/reference-quad-view.png` — 선택한 시각 방향 원본
- `design-qa.md` — 동일 해상도 비교와 브라우저 검증 기록

## 설계 핵심

1. C++ WASM 문서가 파라메트릭 feature, analytic solid, 리그, 애니메이션, 모핑, revision의 원본이다.
2. Dear ImGui와 WGSL 기반 직접 WebGPU 렌더러도 C++ 안에서 실행해 별도 JS 애플리케이션 계층을 제거한다.
3. 테셀레이션, 모핑, GPU 업로드가 같은 C++ vertex arena를 사용해 WASM → JS mesh 복사를 만들지 않는다.
4. CPU → GPU 업로드는 남는다. 현재 proof는 position buffer 전체를 WebGPU `queue.writeBuffer`로 갱신하고, production 단계에서는 알고리즘별 dirty range로 좁힌다.
5. 백엔드는 버전, 공유, 협업, 대형 import/export 작업을 담당하며 실시간 편집의 동기 경로에서는 빠진다.

## 메시 자산

- `industrial-robot-arm-rigged.glb` — 8개 rig point, 51개 skin, 63,024개 weighted vertex와 `RobotArm_Demo` clip
- `quadruped-robot-rigged.glb` — 14개 rig point, 91개 skin, 117,080개 weighted vertex와 `Quadruped_Walk` clip
- `manifest.json` — 좌표계, 단위, root node, joint 이름, animation clip, skinning 방식과 weighted mesh 수

두 GLB는 원본 레퍼런스를 바탕으로 새로 만든 프로젝트 고유 메시이며, 제조용 정밀 B-Rep가 아닌 리깅·모핑·렌더링 검증용 polygon asset입니다. 모든 primitive에 glTF `JOINTS_0`와 `WEIGHTS_0`가 있고, 기계 부품이 고무처럼 휘지 않도록 각 정점은 소유 joint 하나에 weight 1.0으로 결속합니다. `npm run test:meshes`는 모든 정점의 weight 합이 1인지 바이너리 accessor까지 읽어 검증합니다.

## 네이티브 WASM 런타임

`native/`에는 C++ runtime source가 있습니다.

- `native/include/cad_kernel.hpp`, `native/src/cad_kernel.cpp` — rectangle sketch → extrusion → cylindrical through-hole cut, topology summary, tessellation
- `native/include/morph_library.hpp`, `native/src/morph_library.cpp` — linear blend shape, RBF, lattice FFD
- `native/src/main.cpp` — Dear ImGui, cgltf skin·GLB loader, C++ mesh arena, WebGPU surface/frame lifecycle
- `native/include/webgpu_renderer.hpp` — WGSL mesh·rig·viewport pipeline, uniform/bind group, depth texture
- `native/shell.html` — canvas와 Emscripten bootstrap만 제공하는 최소 HTML shell
- `public/native-runtime/` — 생성된 `index.wasm`, loader `index.js`, preload asset pack `index.data`, 실행 HTML

현재 CAD 기능은 실제 C++ 파라미터와 topology를 다시 계산하는 lightweight analytic-solid kernel입니다. 제조용 전체 B-Rep/OCCT, 범용 Boolean, fillet, STEP/IGES는 후속 범위이며 아직 구현됐다고 주장하지 않습니다.

## WASM 빌드 흐름

`npm run build:native`는 `scripts/build-wasm-runtime.sh`를 실행합니다. Emscripten `em++`가 CAD kernel, morph library, runtime, Dear ImGui core와 공식 GLFW/WebGPU backend를 C++20/O3로 하나의 WASM 모듈로 컴파일합니다. Emscripten 6.0.8의 `--use-port=emdawnwebgpu`와 WGSL shader를 사용하고, `public/assets/meshes`는 가상 파일시스템 `/assets/meshes`에 preload합니다. Three.js는 GLB를 미리 만드는 개발 스크립트에서만 사용하며 브라우저 runtime에는 포함되지 않습니다.

런타임은 WebGPU 지원 브라우저를 요구합니다. WebGL fallback은 포함하지 않으며, WebGPU를 사용할 수 없으면 shell에서 지원 필요 상태를 명확하게 표시합니다.

## 로컬 실행

```bash
npm install
npm run dev
```

검증 빌드:

```bash
npm run build
npm run test:cad
npm run test:morph
npm run test:meshes
npm run test:sites
```

Emscripten과 공식 Dear ImGui/cgltf checkout이 준비된 환경에서는 다음 명령으로 네이티브 결과물을 다시 생성합니다.

```bash
npm run generate:meshes
npm run build:native
```
