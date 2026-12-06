# 출시 기능 보강 — 검증과 증거

2026-12-06 KST, Apple M1 Pro arm64. 브랜치 `animation-studio`. 기능 판단과 자료 링크는 [조사 보고](LAUNCH-RESEARCH.ko.md)에 있다. 아래 통과는 통제된 예제와 실행 환경의 범위이며 정식 출시 승인이 아니다.

## 구현 커밋

- `d2546e9` — 외부 GLB skin/조인트/inverse-bind/4 weights 및 단일 source clip 가져오기. 노드 계층·샘플 채널·기하 자체 포함 저장/reopen과 기존 exporter의 custom IBM 지원.
- `97ffc54` — Shot Review 마커/삭제/탐색·저장·Undo, 정지 시 전후 skeleton ghosts, Tool Settings 기본 숨김. 기존 메뉴·기능은 유지.
- `e925a12` — 실제 휴머노이드 Blender parity, zero-weight joint slot 정리, 마커 작업 시 미기록 draft 보존.

## 실행 결과

| 항목 | 실제 결과와 범위 |
|---|---|
| C++ unit/spec CTest | 19/19 통과. 기존 18개 + review spec. 외부 weighted asset의 25프레임 정점 기대값, non-joint parent, mesh world, IBM, mixed weights, STEP/CUBICSPLINE/quaternion 회전, 키 수정, 저장/reopen/reexport, Undo/Redo, 실패 원자성을 검사한다. |
| Review spec | 마커 저장·재열기·삭제·Undo/Redo, 잘못된 마커 거부, ghost 프레임 평가와 문서/히스토리 불변성, ghost의 draft 제외와 마커 편집의 draft 보존. |
| Web 새 기능 E2E | Chrome/Metal WebGPU의 실제 File Import/Animation Shot Review/Save/Export Scene GLB 메뉴와 file chooser/download. 기존 램프 키·범위·카메라 보존, 5개 가져온 transform(자산 root 포함), source clip, 키 수정, 마커, ghost toggle, draft 보존, 저장/reopen/GLB 통과. |
| Native 새 기능 E2E | 별도 macOS 앱 실제 ImGui 메뉴·마우스 입력으로 import/review/export. 원본 이동 후 embedded reopen, 변형 좌표 수정, marker/ghost UI와 원본 유지 등 proof 11개 모두 true. |
| 기존 native static import | 실제 메뉴·Outliner·gizmo·저장/reopen·원본 이동·이름충돌·Undo/Redo·손상파일·취소·2프레임 MOV 완료. |
| 기존 web static import | 288프레임 Preview 출력, 실제 붉은 소품 픽셀과 GPU 완료, 저장/reopen/Undo/Redo·손상파일·취소 통과. render-proof에서 3078 붉은 픽셀, 288 frames/24fps. |
| 기존 GLB export E2E | 웹과 native 램프/소품·이동 카메라에서 실제 메뉴 저장, 취소, 쓰기/다운로드 오류 시 샷 보존 통과. 기존 fixture/파일은 지우지 않았다. |
| Architecture/command bridge/WebM unit | 4개 architecture + 3개 export unit 통과. Core/shared UI 플랫폼 경계 보존. |
| Build/packaging | native desktop·WASM·Vite production build 성공, Sites 4/4 통과. Vite의 500kB 이상 chunk 경고는 남아 있다. |
| Blender 독립 weighted fixture | 실제 Blender 4.5.1 기본 importer, 원본과 Studio 재수출의 전체 정점 양방향 비교 25프레임. 최대 `1.1920929e-7` < `2e-4`. |
| Blender 실제 휴머노이드 | in-repo `portfolio-human-rigged.glb`를 일반 importer로 읽고 재수출. 43,740정점 × 97프레임, 모든 정점 양방향 KD-tree 거리 최대 `2.3841858e-7` < `2e-4`. PBR factor는 명시적으로 무광 변환했다. 상용 캐릭터/텍스처/얼굴 리그 검증으로 확대하지 않는다. |
| Khronos Validator | 독립 weighted·휴머노이드·native 메뉴·web 메뉴의 최종 Studio 재수출 GLB 4개 모두 오류 0·경고 0. 결과 JSON을 증거에 포함. 독립 원본 fixture는 0 errors지만 의도적인 skinned mesh local transform 및 zero-weight slot 경고가 있다. importer가 이 경우에도 실제 Blender 결과와 일치하는지 검증했다. |
| macOS 배포 | `codesign --verify --deep --strict`는 로컬 서명 무결성 통과. `codesign -dv`는 ad-hoc, `spctl --assess`는 rejected. Developer ID/공증 배포가 완료된 것이 아니다. |

새 native E2E의 진입점은 검증 환경 변수로만 켜지며, 실제 File chooser 어댑터에 파일 경로를 주고 실제 메뉴 hit rectangle에 입력을 보낸다. Core 명령을 사용하는 키 수정의 수치 검증과 UI 입력 검증을 구분한다. ghost는 현재 체크박스와 Core pose 검증이며 메시 실루엣이나 특정 화면 픽셀의 자동 판정이 아니다. Maya/Cascadeur 앱을 실행한 호환 검사는 없다.

## 실제 전후 증거

아래 전후는 같은 새 빌드에서 외부 자산을 추가하기 전과 검토 기능을 켠 후다. 이전 릴리스 UI의 사용자 연구 전후 비교가 아니다.

![웹 가져오기 전](evidence/launch/web-before-import.png)
![웹 가져오기·마커·고스트 이후](evidence/launch/web-after-review.png)
![macOS 실제 검토 화면](evidence/launch/native-review.png)
![Blender 재수출 휴머노이드 source frame 49](evidence/launch/human-blender-source49.png)

휴머노이드 이미지는 재가져온 실제 GLB에 증거용 카메라와 Workbench 조명을 추가한 presentation이다. 원본 장면 렌더와 pixel-identical 비교가 아니다.

작은 초록 삼각형은 손으로 제작한 독립 weighted fixture다. 외형이 실제 캐릭터라고 주장하지 않는다. 별도로 43,740정점 휴머노이드를 Blender 전체 프레임 수치 비교에 사용했다.

[weighted Blender proof](evidence/launch/blender-rig-proof.json), [humanoid Blender proof](evidence/launch/blender-human-proof.json), [native proof](evidence/launch/native-proof.json), [web proof](evidence/launch/web-proof.json), [CTest](evidence/launch/ctest.txt), [static web render](evidence/launch/static-web-render-proof.json), [performance](evidence/launch/performance.json), [서명 검사](evidence/launch/codesign.txt).

로컬 생성물 `deliverables/launch/`에는 `weighted-isolated.glb`, `human-isolated.glb`, `weighted-roundtrip.glb`, `weighted.animation.json`, `weighted-verified.blend`, `human-verified.blend`, `native/native-rig.glb`, `native/native-human.animation.json`, `web/weighted.glb`, `web/weighted.animation.json`과 화면이 있다. 큰 생성물은 기존 `.gitignore` 정책에 따라 commit하지 않았다. Blender 파일은 weighted fixture와 휴머노이드 각각 제공하며, humanoid 파일은 source 1…97에 해당하는 Blender 0…96 범위와 source 49(Blender 48) 증거용 카메라를 설정했다.

두 skeleton pose의 순수 Core 평가 100회는 33-node/43,740정점 휴머노이드 문서에서 p50 0.334ms, p95 0.962ms였다. 비최적화 CMake 및 동시 빌드 부하의 한 실행이다. geometry·undo history를 clone하지 않지만 drawing/GPU/import 시간은 측정에 포함하지 않았다. 큰 scene/낮은 사양의 실시간 성능을 보장하지 않는다.

## 검증 중 발견하고 처리한 사항

- 최초 웹 시작 검사는 WASM 재빌드와 겹쳐 ready timeout이 났다. 빌드 완료 후 고정 산출물에서 다시 검사했다.
- 최초 Blender 정점 집계는 importer가 만든 bone display helper를 포함했다. Armature modifier가 붙은 실제 skin mesh만 비교하도록 수정했다. 삼각형 원본 3정점과 43,740정점 휴머노이드 모두 전체 정점을 비교한다.
- Validator가 zero-weight 슬롯의 nonzero joint ID를 경고했다. exporter가 0 weight 슬롯의 ID를 0으로 쓰도록 고쳤다. 가중치 있는 관절 매핑과 변형은 그대로 유지한다.
- 최종 draft E2E는 수정 이전 Core로 이미 컴파일된 WASM 산출물도 검출했다. 소스 변경 중 빌드/검사를 겹치지 않고 최종 WASM을 다시 빌드한 뒤 같은 검사를 반복했다.
- 마커가 진행 중 draft를 지우지 않도록 기존 Document mutation의 draft 보존 경로에 포함했고 unit 및 웹 E2E를 추가했다.

## 재현

```sh
node scripts/generate-import-fixtures.mjs
cmake -S native -B /private/tmp/studio-launch-cmake -DCGLTF_INCLUDE_DIR=/private/tmp/animation-cgltf
cmake --build /private/tmp/studio-launch-cmake -j4
ctest --test-dir /private/tmp/studio-launch-cmake --output-on-failure
STUDIO_LAUNCH_PROOF=deliverables/launch /private/tmp/studio-launch-cmake/studio_import_glb_tests
npm run build:desktop
npm run build:native
node scripts/verify-rig-native.mjs
node scripts/verify-import-native.mjs
node scripts/verify-glb-native.mjs
STUDIO_CHROME=chrome STUDIO_TEST_URL=http://127.0.0.1:5197 npx playwright test tests/e2e/rig-import.spec.mjs tests/e2e/glb-export.spec.mjs tests/e2e/import.spec.mjs
BLENDER_USER_CONFIG=/private/tmp/studio-glb-blender-private/config /private/tmp/studio-glb-blender-private/Blender.app/Contents/MacOS/Blender --background --python scripts/verify-rig-blender.py -- /Users/seongjoo/Desktop/portfolio/animation-studio-lamp
node scripts/verify-launch-validator.mjs
npm run test:architecture
npm run test:export
npm run build
npm run test:sites
```

웹 서버는 검증 중 직접 실행했다. 위 테스트는 로컬 Lamp Left Forward 프로젝트와 cgltf/Emscripten/Blender private 도구 경로를 사용하는 환경 의존성도 가진다. 다른 환경에서 경로 조정이 필요하다. Blender 스크립트의 실제 assertion 실패 여부는 로그와 proof 파일을 확인해야 한다(Blender는 Python 예외에도 프로세스 code 0을 반환할 수 있다).

## 보존 및 남은 조건

원본 Lamp Left Forward JSON SHA-256은 기존 보고와 동일한 `9973484a8e80c47f4cacf547f76b384b9bfe4bc27f6d631b11648d15fb88592a`다. 기존 샷·MOV 경로를 쓰거나 교체하지 않았다. remote main은 시작 시 `80897eddaea27c7334dcb2a590976cf1726a3dba`였으며 push 대상은 animation-studio만이다.

추가된 복구 메타데이터를 포함해 프로젝트 reopen은 검증했지만 충돌/강제종료 중 저장, 전원손실, disk-full, 복구 파일 손상, 이전 버전 downgrade는 검증하지 않았다. 실제 사용자 task test·상용 asset corpus·배포 공증을 완료하기 전 정식 출시 준비 완료라고 말하지 않는다.
