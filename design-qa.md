# Design QA — Vertex Studio

## 기준

- 선택한 방향: 3안, 산업용 4분할 CAD/DCC 작업대
- 레퍼런스: `public/assets/reference-quad-view.png`
- 구현 캡처: `implementation-quad-view.png`
- 비교 해상도: 1487 × 1058 px
- 비교 상태: Animate workspace, Wrist_Controller 선택, frame 48, 4개 뷰포트 표시
- 문서 캡처: `architecture-vault-preview.png`

## 시각 비교

레퍼런스와 구현을 같은 비교 입력에 나란히 놓고 두 차례 점검했다.

| 항목 | 결과 | 관찰 |
|---|---|---|
| 전체 구조 | Pass | 상단 도구막대, 좌측 계층, 중앙 2×2 뷰, 우측 속성, 하단 타임라인과 상태바 순서가 일치한다. |
| 패널 비율 | Pass | 좌·우 레일과 타임라인의 상대 비율이 레퍼런스의 작업 밀도를 유지한다. |
| 정보 밀도 | Pass | scene tree, transform, controller, limits, track, clip, engine 상태를 한 화면에서 읽을 수 있다. |
| 색과 대비 | Pass | 짙은 회색 chrome, 흰 CAD canvas, 파란 활성 상태, 흑백 기계 렌더 방향을 유지한다. |
| 에셋 배치 | Pass | 네 시점에 맞는 실제 생성 이미지 에셋을 사용하며 stretching이나 빈 placeholder가 없다. |
| 타이포그래피 | Pass | 데스크톱 제작 도구에 맞춘 작은 산세리프 UI와 문서용 serif heading 계층이 안정적이다. |
| 오버플로·잘림 | Pass | 기준 해상도에서 주요 버튼, 입력값, track label, 상태 정보가 잘리지 않는다. |

최종 구현은 레퍼런스의 구조와 시각 언어를 충실하게 유지하되, viewport 이미지와 아이콘은 프로젝트 고유 에셋 및 Phosphor 아이콘으로 구성했다.

## 상호작용 검증

| 시나리오 | 기대 결과 | 실제 결과 |
|---|---|---|
| Scene hierarchy에서 `R_Finger_Joint_02` 선택 | Inspector와 status selection 갱신 | Pass |
| Perspective 최대화 후 복귀 | 1개 뷰 활성, 3개 형제 뷰 숨김, 복귀 가능 | Pass |
| Play 후 Pause | frame 48에서 65까지 진행 후 정지 | Pass |
| Open node graph | evaluation graph drawer 표시·닫기 | Pass |
| Architecture navigation | `#architecture`로 이동 | Pass |
| 모바일 문서 목차 | 390 px 폭에서 drawer 열림 | Pass |

## 문서·다이어그램 검증

- 교육 문서 chapter: 12개
- Mermaid source-backed diagram: 12개
- 브라우저 SVG 렌더 성공: 12 / 12
- 작은 화면에서도 목차와 다이어그램 렌더 유지

## Native WASM runtime QA

- URL: `/native-runtime/index.html`
- Browser path: 인앱 브라우저 사용, 별도 Playwright fallback 없음
- Page identity: `Vertex Studio — Native WASM Runtime`
- DOM fallback: runtime-ready 문구와 접근 가능한 application canvas 확인
- Runtime: C++ WASM + Dear ImGui + 직접 WebGPU, 커스텀 JS scene/mesh 계층 및 WebGL context 없음
- GPU adapter: Apple / Metal 3, backendType `WebGPU`, validation error 0
- Render graph: WGSL viewport·mesh·rig pipeline, `Depth24Plus`, 한 render pass에서 Dear ImGui까지 합성
- Build guard: WebGPU canvas context 필수, WASM OpenGL import 검출 시 native build 실패
- Parametric CAD: rectangle sketch 3.60 × 2.60 → 0.90 extrusion → radius 0.52 through-hole cut
- Boolean suppress: 416 → 12 triangles, analytic topology 7 / 14 → 6 / 12 faces/edges, volume 7.659 → 8.424
- Sketch edit: width 3.60 → 5.38, volume 8.424 → 12.589, topology revision 증가
- Boolean restore: cylindrical hole과 7 / 14 topology 복원, volume 11.825
- Robot arm: 63,024 vertices / 25,892 triangles, 렌더 성공
- Quadruped: 117,080 vertices / 51,172 triangles, C++ UI에서 전환 성공
- CAD rig overlay: sketch corner 4개, root, extrude distance, hole axis를 합친 7개 feature control 표시
- Robot arm skin: 51 / 51 mesh에 JOINTS_0·WEIGHTS_0, 8 rig point, 63,024 / 63,024 vertex weight 합 1.0
- Quadruped skin: 91 / 91 mesh에 JOINTS_0·WEIGHTS_0, 14 rig point, 117,080 / 117,080 vertex weight 합 1.0
- Rig viewport: 모든 모델에서 주황색 joint point와 청색 parent-child bone line 표시, Inspector 토글·수치 확인
- Morph: linear blend, RBF handles, lattice FFD를 같은 WASM vertex arena에서 적용
- Timeline: robot arm frame 48 → 92 재생, morph arena revision 3 → 141 갱신
- 콘솔 error/warning: 0
- 증빙: `native-runtime-preview.png`, `native-quadruped-preview.png`

GPU 경계의 “zero-copy”는 WASM → JS mesh clone 제거를 의미한다. CPU 메모리에서 GPU buffer로 가는 WebGPU `queue.writeBuffer` 업로드는 남는다. 현재 proof는 단일 position buffer 전체를 갱신하며, production 설계는 알고리즘이 기록한 dirty byte range만 전송하도록 확장한다.

## 기술 검증

- `npm run build`: Pass
- `npm run build:native`: Pass
- `npm run test:meshes`: 2 / 2 GLB Pass
- `npm run test:cad`: sketch / extrusion / cylindrical cut / invalid topology Pass
- `npm run test:morph`: blend shape / RBF / FFD / reset Pass
- `npm run test:sites`: 4 / 4 Pass
- 프로토타입 콘솔 error/warning: 0
- 교육 문서 콘솔 error/warning: 0

## 이슈 등급

- P0: 0
- P1: 0
- P2: 0
- 최종 결과: **Passed**

## 비교 이력

1. 1440 × 1024 초안 비교: 구조, 밀도, 패널 비율 확인.
2. 레퍼런스 원본 크기 1487 × 1058로 재캡처 후 최종 비교: 가시적 회귀 없음, Passed.
