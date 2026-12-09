# Animation Studio

같은 C++ 코어와 Dear ImGui 편집기를 웹 WASM/WebGPU와 오프라인 macOS Cocoa/Metal에서 실행합니다. 작업 목적별 상단 메뉴, 정점 모델 편집, 스키닝·리깅, 키·타이밍·곡선·Tweener, PNG 텍스처, 장면 조명과 실제 hard shadow를 제공합니다.

**한국어 설명서:** [GitBook — 조직 로그인 필요](https://app.gitbook.com/o/P6X6h7LAPikAPRbwMbMe/s/8Wm60vjmM7vl7U3KGooE/readme) · [GitHub에서 읽는 문서](docs/gitbook/README.md). Git Sync용 목차와 설정은 `docs/gitbook/SUMMARY.md`, `.gitbook.yaml`에 있습니다.

**UI 없는 자동화:** [CLI 사용법과 로컬 stdio MCP 설정](docs/headless-ko.md) · [실제 CLI 1080p/288프레임 MOV](deliverables/headless/final/lamp-288-1080p.mov) · [전체 PTS 및 최종 프레임 검증](deliverables/headless/final/final-proof.json). 같은 C++ Core를 사용하며 기존 앱과 샷을 보존합니다.

**출시 판단:** [공식 자료·공개 사용자 문제와 기능 우선순위](docs/LAUNCH-RESEARCH.ko.md) · [구현·실제 Blender/E2E 증거와 출시 차단 조건](docs/LAUNCH-VALIDATION.ko.md). 현재 정식 배포 서명/공증과 사용자 검증은 완료하지 않았습니다.

## 작업 흐름

- `File > Import...`: 현재 샷을 유지하며 자체 포함 GLB의 정적 메시 또는 skin·조인트·inverse bind·weight와 단일 TRS 애니메이션 clip을 추가합니다. 이름 충돌, Outliner·변환, Undo/Redo와 임베드 저장을 지원합니다. 첫 지원 범위와 제한은 [GLB Import Spec](docs/IMPORT-GLB-SPEC.ko.md)을 참고하세요.

- `Modeling > Modeling Toolkit`: 정점을 선택하고 모델 공간 XYZ를 드래그합니다. 실시간 형상·법선 갱신, 한 번의 Undo, 저장/재열기와 기존 스킨 웨이트를 유지합니다.
- `Animation > Shot Review`: 이름 프레임 마커와 전후 skeleton pose ghosts를 사용합니다. 마커는 저장·Undo/Redo되며 고스트는 editor-only입니다. Tool Settings는 기본 숨김이고 `Window > Tool Settings`에서 엽니다.
- `Animation`: 포즈 키, 재생, Graph Editor를 제공하며, `Examples > Wave example`은 사람형 예제를 제공합니다. 기존 Dope Sheet, 탄젠트, Tweener, IK·제약·레이어도 같은 명령/히스토리를 사용합니다.
- `Rendering > Texture Assets`: 자체 제작 checker/fabric 또는 사용자 PNG를 적용합니다. PNG 픽셀을 샷에 포함해 오프라인에서 다시 엽니다.
- `Rendering > Lights`: 방향광/점광원을 추가·선택하고 위치/방향·색·강도·활성을 편집합니다. 최신 변형 삼각형 BVH로 바닥과 메시의 실제 광원 가시성을 다시 계산합니다.
- `Window > Restore workspace`: 기본 패널을 복구합니다. `File` 메뉴는 열기·저장·복구·영상 출력을 제공합니다.
- 기능 패널의 `Detach` / `Dock Right`로 오른쪽 도킹과 분리를 전환합니다. macOS는 독립 OS 창, 웹은 캔버스 안의 이동 가능한 창을 사용합니다. macOS 앱 메뉴 `Settings...` (`⌘,`), 웹 `Window > Settings...`에서 테마·UI/글꼴 배율·강조색과 저장된 배치를 관리합니다. [사용법·플랫폼 제약·검증 화면](docs/workspace-panels-settings-ko.md).

[조작·수용 조건 Spec](docs/MODELING-RENDERING-SPEC.ko.md) · [검증 및 실제 한계](deliverables/modeling-rendering/VALIDATION.ko.md) · [전후 비교 HTML](deliverables/modeling-rendering/comparison.html).

## 빌드

```sh
npm ci
npm run build:all
open "release/Animation Studio Native.app"
npm run preview:production
```

웹 산출물은 `dist/client/`, macOS 산출물은 `release/Animation Studio Native.app`입니다. 빌드된 앱은 개발 서버·인터넷·Electron/Chromium/WebView 없이 실행됩니다. 이 Mac의 arm64/macOS 26에서 검증했습니다. 로컬 서버 주소는 실행 명령의 출력을 확인하세요.

C++20, CMake, Xcode CLI 도구와 Emscripten/Dawn, Dear ImGui 1.92 계열, cgltf가 필요합니다. 빌드 스크립트 기본 경로는 `/private/tmp/animation-emsdk`, `/private/tmp/animation-imgui`, `/private/tmp/animation-cgltf`이며 `CAD_EMSDK_DIR`, `CAD_IMGUI_DIR`, `CAD_CGLTF_DIR`로 바꿀 수 있습니다. 설치 도구·빌드 캐시·앱·WASM 생성물은 Git에 넣지 않으며 소스에서 생성합니다.

## 구조와 검증

`native/core`는 문서·명령·애니메이션·스키닝·광원·차폐 계산, `native/assets`는 GLB 로드·변형, `native/editor`는 공용 ImGui UI입니다. `platform/web`와 `platform/macos`는 파일·PNG·입력·GPU·영상 경계를 담당합니다. GPU 텍스처는 ImGui의 공용 요청을 각 백엔드가 처리하며 런타임 메시를 JS로 복사하지 않습니다.

```sh
cmake -S native -B /private/tmp/studio-tests
cmake --build /private/tmp/studio-tests -j4
ctest --test-dir /private/tmp/studio-tests --output-on-failure
npm run test:architecture
npm run test:sites
```

서버를 실행한 상태에서 공용 편집기 회귀 검사를 실행합니다:

```sh
npm run test:e2e -- runtime-startup.spec.mjs character-roundtrip.spec.mjs character.spec.mjs imgui.spec.mjs panels.spec.mjs timing.spec.mjs tweener.spec.mjs modeling-rendering.spec.mjs
node scripts/verify-menu-native.mjs
STUDIO_TEST_DPI=1 npm run test:desktop
```

고정 네이티브/WASM 비교 샷은 `tests/fixtures/`에 있습니다. 새 메뉴 네이티브 검사는 웹 모델링 검사가 저장한 샷을 입력으로 사용합니다. 최초부터 검증하려면 위 순서를 따릅니다. 별도 DOM wireframe/영상 디코딩 검사는 추가 환경과 FFmpeg가 필요할 수 있습니다.

원본 CAD 커널과 CAD 테스트 및 원격 `main` 이력은 보존했습니다. 이 브랜치는 `animation-studio`이며 원래 CAD 진입점도 별도 소스로 남깁니다. 커널은 lightweight parametric analytic-solid kernel이며 OCCT급 B-Rep 엔진이 아닙니다.

[288프레임 출력·재열기 수정 보고서](docs/EXPORT-REGRESSION.ko.md) · [고정 프레임 Spec](docs/EXPORT-SPEC.ko.md).

## 자산과 한계

`public/assets/textures`의 checker/fabric은 직접 제작한 CC0 이미지입니다. 사람형은 동봉 CC0 라이선스, 폰트는 동봉 OFL, 원래 로봇 자산은 프로젝트의 기존 사용 조건을 따릅니다. 사용자 파일·외부 사진·비밀·빌드 캐시는 새 게시 범위에 넣지 않았습니다.

모델 편집은 정점 이동까지이며 토폴로지/UV 편집, 범용 파일 import, PBR·전역 조명은 지원하지 않습니다. 빠른 편집 Preview는 기존 격자/hard shadow 경로를 유지합니다. Render Settings에서 CPU RayTracing을 선택하면 공용 Core가 실제 BVH 최근접 교차, 보간 법선, 면광원 그림자, 단일 바닥 반사와 4× 서브픽셀 샘플링으로 출력합니다. UI 없는 카메라 장면을 1280×720 또는 1920×1080으로 출력합니다. [지원 범위와 수용 Spec](docs/RAYTRACE-SPEC.ko.md). macOS는 MOV, 웹은 WebCodecs VP9/WebM이며 느린 렌더는 누락 대신 처리 시간만 늘어납니다. 전체 기능과 제한은 [설명서](docs/gitbook/architecture-and-limits.md)에 있습니다.
