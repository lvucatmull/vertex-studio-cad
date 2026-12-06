# GLB 장면 내보내기와 Blender 검증

2026-12-06 KST. `animation-studio` 전용 작업. File → Export Scene → GLB…가 macOS와 WASM의 같은 Dear ImGui 메뉴에서 동작한다. 기존 프로젝트 저장·복구와 MOV/WebM 메뉴를 보존했다.

## 지원 범위와 손실

Core `export_glb(Document, GlbMesh)`는 파일·브라우저·GPU에 의존하지 않는 스냅샷 작성기다. 원본 Document를 복사하고 기존 `evaluate_scene()`를 각 정수 프레임에 호출한다. 따라서 레이어 합성, IK, 제약, 로컬 규칙의 최종 결과를 공통 평가로 얻는다. 평가 world를 parent inverse로 local로 바꿔 TRS로 분해하며 quaternion 부호를 연속으로 정리한다. 음수 bind scale은 분해하고, glTF TRS로 표현할 수 없는 local shear와 singular transform은 오류로 거부한다. 원본 키·Undo·현재 프레임·재생 상태는 변경하지 않는다.

- 내장 램프와 글자 및 현재 지원하는 가져온 static 소품을 모두 포함한다. 삼각형, 정점 편집, normal, 4개 관절 인덱스와 weight, inverse bind matrix, 관절 이름·부모 관계를 저장한다. 모든 실제 자산은 skin으로 나간다. 소품도 자체 관절에 rigid binding되므로 소품의 TRS 애니메이션이 보존된다. 여러 root는 공통 skeleton root 아래에 둔다.
- 모든 named scene camera의 TRS, 16:9 perspective, near/far, frame 1의 초점거리로 계산한 수직 FOV를 저장한다. active render camera 번호와 샷 FPS/길이는 scene extras에 기록한다. 소비 프로그램이 active camera를 자동 선택한다는 보장은 없다. 제공하는 `.blend`에서는 선택했다.
- 기본 PBR 재질, 삼각형별 `surfaceRanges` 색 우선순위, 가져온 소품의 정점 색을 저장한다. lamp/letter 색을 vertex color로 다시 곱해 어둡게 만들지 않는다. 하나의 self-contained GLB JSON/BIN이며 외부 URI·텍스처 파일은 없다.
- IK·제약·레이어·원래 곡선과 tangent는 편집 가능한 제어 구조로 전달되지 않는다. 최종 정수 프레임 local TRS로 베이크된다. 프레임 사이에는 glTF LINEAR 보간이므로 원본 cubic/step/IK의 임의 subframe 평가까지 동일하다고 주장하지 않는다.
- **animated focal length는 frame 1로 고정**한다. 표준 glTF core animation이 직접 다루는 TRS/weights 범위를 사용하며 별도 pointer extension은 쓰지 않는다. texture/custom PNG, procedural texture, light, 무한 ground receiver, shadow/reflection, render settings, editor overlays는 내보내지 않는다. 파일 extras에도 손실 목록을 포함한다. 이 버전의 가져오기는 static 소품만 지원하며 외부 skin GLB를 다시 편집하는 roundtrip importer를 새로 제공하는 것은 아니다.

macOS 어댑터는 NSSavePanel 취소 시 즉시 반환하고, 같은 디렉터리의 UUID 임시 파일에 완전히 쓴 뒤 rename한다. 실패 시 임시 파일을 지우며 기존 최종 파일과 원본 장면을 보존한다. 웹은 완성된 GLB 바이트만 WASM arena에서 Blob으로 복사해 다운로드한다. mesh 평가나 스킨 계산을 JS로 옮기지 않았다. 브라우저 다운로드 취소는 장면에 영향을 주지 않으며, 브라우저가 사용자의 디스크 저장 완료를 앱에 통지하는 API는 사용하지 않는다.

## 시간·좌표 규칙

샷의 `fps`를 각각 읽는다. Lamp Left Forward와 소품·이동 카메라 검증 샷은 둘 다 **24fps / 288 source frames / 12초**다. glTF에는 고정 FPS 필드가 없으므로 시간은 초 단위로 저장하고 extras에 FPS를 둔다. source frame `f`는 `t=(f-1)/fps`다. source 288의 마지막 포즈는 `287/24`초에 있으며 동일 포즈를 12초에도 한 번 더 기록해 마지막 한 프레임을 유지한다.

Blender 4.5.1 기본 importer는 `t=0` 키를 **Blender frame 0**에 만든다. 원본 GLB를 그대로 import해 수치 비교하려면 source `f`를 Blender `f-1`에서 읽어야 한다. 이번 제공 `.blend`와 GUI 검증 스크립트는 import 후 액션 키를 명시적으로 **+1프레임 이동**하고 FPS 24, 재생 1…288을 설정했다. 추가 hold 키는 289에 있으며 재생 범위 밖이다. 이것은 exporter가 자동으로 Blender 설정을 바꿨다는 뜻이 아니다.

Core/glTF는 right-handed Y-up. Blender의 기본 importer 결과는 `C(x,y,z)=(x,-z,y)`인 right-handed Z-up으로 비교한다. 카메라는 `C * sourceCameraWorld`, skin deformation matrix는 `C * sourceSkin * inverse(C)`로 변환한다. source joint 축과 Blender display bone 축은 importer가 다르게 정렬할 수 있으므로 단순 Euler 숫자 대신 joint head와 bone rest 보정 후의 전체 skin matrix를 비교한다.

## 실제 검증과 제공 파일

공식 배포본 [Blender 4.5.1 ARM64](https://download.blender.org/release/Blender4.5/blender-4.5.1-macos-arm64.dmg)를 `/private/tmp/studio-glb-blender-private/`에 내려받아 실제 실행했다. 별도 private 설정 디렉터리를 사용해 사용자의 Blender 환경설정과 기존 문서를 변경하지 않았다. 사용한 importer는 번들 `bpy.ops.import_scene.gltf`이며 사용자 정의 glTF evaluator가 아니다.

검증 폴더: `deliverables/glb-export/`.

| 파일 | 용도 |
|---|---|
| `lamp.glb`, `lamp-prop.glb` | 자체 포함 램프 샷과 소품·이동 카메라 샷 |
| `lamp-verified.blend`, `lamp-prop-verified.blend` | 카메라·24fps·1…288을 맞춘 검증 장면 |
| `lamp-gui-played.blend` | 실제 GUI Play를 끝낸 frame 288 상태 |
| `lamp-{jump,landing,gaze}.png`, `lamp-prop-{jump,landing,gaze}.png` | Blender에서 렌더한 142/205/288 스틸 |
| `gui-start.png`, `gui-playback-near-{126,142,166,205,288}.png` | 보이는 GUI 전체 화면 |
| `gui-playback-events.json` | 실제 정상 GUI 재생 frame-change 이벤트·시간·정지 상태 |
| `*-expected.json`, `*-blender-proof.json`, `blender-summary.json` | 원본 Core 평가와 Blender 수치 비교 |
| `*-validator.json` | Khronos glTF Validator 검사 결과 |
| `native-lamp/`, `native-lamp-prop/`, `web/` | 실제 File 메뉴로 저장/다운로드한 파일과 E2E 증거 |

전체 source 1…288에서 관절 위치·관절 전체 skin matrix·카메라 전체 matrix·관절별 mesh probe를 비교한다. source 1/126/142/147/166/205/288에서는 모든 **참조된 삼각형 정점**을 양방향 최근접 거리로 비교한다. Blender가 생성하는 숨겨진 bone-display Icosphere는 제품 메시가 아니므로 제외한다. GLB primitive별 분리/정점 재배열을 허용하기 위해 vertex index 동일성을 가정하지 않는다. 단위 허용 오차는 `2e-4`이다. 세부 최대 오차와 파일 SHA는 proof JSON에 기록한다.

초기 검증은 실제로 1프레임 어긋남을 검출했고, Blender의 0 시작 규칙을 확인해 수정했다. 숨겨진 bone-display 메시를 전체 메시로 잘못 포함하던 검증도 제거했다. 이 두 오류를 감춘 채 통과시키지 않고 원인과 올바른 비교 대상을 명시했다.

166프레임은 중간 재도약 구간이다. 실제 지면 착지 스틸은 source 205를 사용했다.

스틸의 조명·유한 floor는 검증 스크립트가 추가한 presentation이다. GLB 자체에 원본 ray tracer 환경이 포함된 것으로 해석하면 안 된다. source와 Blender의 이미지를 pixel-identical이라고 주장하지 않는다. 위치·변형·타이밍을 수치로 검증하고 렌더의 시각 차이는 지원 범위대로 남긴다.

## 검증 결과

| 검증 | 결과 |
|---|---|
| Core CTest | 18/18 통과. GLB spec는 독립적인 quaternion/TRS 재구성으로 전체 프레임 world 행렬을 비교하며 IK, point constraint, layer, 스냅샷 불변성, 잘못된 weight, shear와 카메라 없는 장면을 포함한다. |
| Native 메뉴 E2E | 램프 및 소품·이동 카메라 2개 샷에서 생성/취소/쓰기 실패/원본 유지 전부 통과 |
| Web 메뉴 E2E | 다운로드, 다운로드 취소, 소품 import 후 export, 다운로드 예외와 원본 유지 통과 |
| 기존 저장·영상 회귀 | native import/저장/reopen/undo/redo/2프레임 MOV 완료. 웹 288프레임 WebM 24fps·12초 생성 및 전체 디코드 확인. 최초 ffmpeg 미설치 실패 후 private ARM64 검증 바이너리로 재검사했다. |
| Architecture/command bridge/WebM unit | 7/7 통과 |
| Khronos glTF Validator | 두 최종 GLB 모두 오류 0·경고 0·info 0·hint 0 |
| 실제 Blender | 4.5.1 LTS 기본 importer, 두 샷 각각 전체 288프레임 수치 비교 통과 |

최종 파일은 native 실제 메뉴가 쓴 GLB다. 독립 Core fixture는 기대 평가값을 만들고, 최적화 빌드가 쓴 최종 파일을 다시 importer로 평가한다. JSON 구조는 같고 compiler 최적화에 따른 BIN 부동소수점 차이가 있어 byte 동일성 대신 수치 허용오차로 검증했다.

| Blender 수치 최대 오차 | Lamp | 소품·이동 카메라 |
|---|---:|---:|
| 관절 head | 4.808e-6 | 4.808e-6 |
| 전체 관절 skin matrix | 4.292e-6 | 4.292e-6 |
| 카메라 world matrix | 1.491e-8 | 2.832e-7 |
| 매 프레임 스킨 probe | 3.828e-6 | 3.828e-6 |
| 대표 7프레임 전체 메시 양방향 Hausdorff | 2.151e-6 | 2.151e-6 |

Lamp GLB SHA-256 `bbd59b9a82898cd5adc6012ef84fab4bd9280f72f445ae4803172d4c198648b4`.
소품 GLB SHA-256 `15d51b79ef9e062a4d1125c5ee7f05a938850d8bc37154cc2b12f681a5895e11`.

Blender GUI 검증은 별도 실제 창에서 24fps를 설정하고, source 1…288의 실제 frame-change 이벤트 288개를 모두 기록했다. 288에서 루프 전에 정지한 뒤 `animationPlaying=false`와 frame 288을 다시 저장했다. 동시 빌드/검증 부하와 화면 캡처로 실제 wall time은 달라질 수 있으며, frame-skip 없는 검증을 고정 24fps 실시간 성능 벤치마크로 주장하지 않는다. 정확한 마지막 실행 wall time은 `gui-playback-events.json`의 마지막 elapsed 값이다. source 재생 시간은 두 샷 모두 12초다.

![Blender 도약 142](gitbook/images/glb-jump.png)
![Blender 착지 205](gitbook/images/glb-landing.png)
![Blender 응시 288](gitbook/images/glb-gaze.png)

## 재현

```sh
cmake -S native -B /private/tmp/studio-glb-cmake -DCGLTF_INCLUDE_DIR=/private/tmp/animation-cgltf
cmake --build /private/tmp/studio-glb-cmake -j4
ctest --test-dir /private/tmp/studio-glb-cmake --output-on-failure
/private/tmp/studio-glb-cmake/studio-glb-fixture "$PWD" '/Users/seongjoo/Movies/Animation Studio/Lamp Left Forward/lamp-left-forward.animation.json' 'deliverables/glb-export'
npm run build:desktop
npm run build:native
node scripts/verify-glb-native.mjs
STUDIO_CHROME=chrome STUDIO_TEST_URL='http://127.0.0.1:5193' npx playwright test tests/e2e/glb-export.spec.mjs
/private/tmp/studio-glb-blender-private/Blender.app/Contents/MacOS/Blender --background --python scripts/verify-glb-blender.py -- deliverables/glb-export
BLENDER_USER_CONFIG=/private/tmp/studio-glb-blender-private/config /private/tmp/studio-glb-blender-private/Blender.app/Contents/MacOS/Blender --no-window-focus --python scripts/verify-glb-gui.py -- deliverables/glb-export
```

GUI 스크립트는 1로 초기화한 뒤 `animation_play`를 한 번 실행한다. frame_set 순회는 없다. `sync_mode=NONE`으로 프레임을 건너뛰지 않고, 288의 실제 이벤트에서 `animation_cancel(restore_frame=False)`로 멈춘다. 화면과 `.blend`를 저장하고 창은 열어둔다.

원본 Lamp Left Forward JSON SHA-256 `9973484a8e80c47f4cacf547f76b384b9bfe4bc27f6d631b11648d15fb88592a`를 종료 시 다시 확인했다. 원본 MOV와 기존 커밋은 보존했으며 `main`에는 push하지 않았다.
