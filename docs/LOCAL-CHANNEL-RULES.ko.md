# 로컬 채널 잠금과 회전 범위

## 의미와 저장 계약

- 이동 XYZ 및 회전 XYZ에 독립 잠금을 설정한다. 잠금은 설정 순간 **제어 평가 뒤 로컬 채널값**을 캡처하며, 프레임·레이어·IK·제약이 바뀌어도 그 값을 유지한다. 부모 이동에 따른 월드 이동까지 고정하는 기능은 아니다.
- 회전 XYZ의 최솟값과 최댓값은 각각 독립적으로 활성화한다. 단위는 도, 로컬 XYZ Euler 채널 기준이며 bind 변환 뒤 적용한다. 두 경계가 켜진 경우 min ≤ max를 검증한다. 비활성 경계값도 저장한다.
- 잠금 채널 직접 값/키/곡선/리타임/Tweener 편집은 거부한다. 다축 기즈모에서는 잠긴 성분만 유지한다. 전체 포즈 키는 잠금 채널을 건너뛴다.
- 원본 곡선과 레이어 데이터는 변경하지 않는다. 초과 키와 cubic overshoot는 합성 뒤 클램프하므로 해제하면 원래 움직임이 복원된다. 드래그는 평가된 값에서 시작하여 매 preview에 제한을 적용하고 기존 beginDrag/endDrag 거래의 한 번 Undo를 유지한다.
- FK/레이어 → 로컬 제한 → 제약 → 제한을 투영한 2본 IK 순서다. 제어의 각 월드 변환을 bind/부모 기준 로컬 TRS로 변환하여 제한한 뒤 자식 트리에 전파한다. `posed`, Channel Box, state/rig 평가값, world/skin, 화면 및 Core 렌더가 같은 결과를 사용한다. 그래프와 tracks는 보존한 **원본 곡선**을 보여 준다. 활성 레이어 Channel Box는 기존처럼 레이어 원시값을 보여 준다.
- 저장은 기존 v2 joint에 선택적 `localRules[6]`를 추가한다. 필드: locked, lockValue, minEnabled, maxEnabled, minimum, maximum. 설정이 없는 v1/v2는 모든 잠금/경계가 해제된다. 기존 샷에 기본 경첩 범위를 설치하지 않는다. 이전 바이너리는 새 필드를 무시할 수 있으므로 새 기능 파일은 새 바이너리로 열어야 한다.
- 잠긴 값 밖으로 경계를 옮기는 설정은 원자적으로 거부한다. 먼저 잠금을 해제하고 범위를 변경한다. 실패는 이력·데이터를 변경하지 않는다. 설정 변경은 Undo/Redo 및 recovery/save 경로를 사용한다.
- draft는 원래 제품 계약처럼 미기록 포즈다. 저장 전 Record pose key로 기록한다. 설정 자체는 draft와 무관하게 저장된다.

## UI와 자동화

Rigging → Rig / Constraints / Layers 또는 Rig / Layers → Local channel locks / rotation limits를 연다. Joint 선택, Translate/Rotate XYZ Lock, 회전 Min/Max 체크와 각도 입력을 제공한다. 잠금 행의 LOCKED, 범위 경계 상태, 비활성 Channel Box 입력과 툴팁으로 차단 상태를 표시한다. 각도 숫자는 Enter로 확정한다.

Core/웹 bridge 명령 예:

```json
{"op":"localRule","joint":2,"channel":5,"minEnabled":true,"minimum":-25,"maxEnabled":true,"maximum":35}
```

CLI/MCP의 새 도구 `set_local_rule`은 op를 제외한 같은 인자를 받는다. `rig`는 제한 및 제어 평가 결과, `tracks`는 원본 키와 joint의 localRules를 제공한다. CLI batch/MCP/웹 bridge 모두 같은 Core 명령을 호출한다.

## Maya 공식 기능과 저장소 지원은 별개

Autodesk [transformLimits 공식 명령](https://help.autodesk.com/cloudhelp/2025/ENU/Maya-Tech-Docs/Commands/transformLimits.html)은 XYZ 회전 한계값과 두 enable 플래그를 독립 제공한다. [Joint 속성 설명](https://help.autodesk.com/cloudhelp/2022/ENU/Maya-CharacterAnimation/files/GUID-5A8BB621-96E0-4CE8-9792-085EC8F07164.htm)은 관절의 이동·회전·크기 제한 및 특정 축만 움직이는 경첩을 설명한다. [Maya IK 제한 튜토리얼](https://help.autodesk.com/cloudhelp/2020/ENU/Maya-GettingStarted/files/GUID-A26D5DB5-31DB-4F24-9A53-98AE268C70D3.htm)은 Rotate 축 잠금과 범위 설정을 함께 사용한다. 이 구현은 개념을 참조하며 Maya 평가기/파일 포맷과 동등하다고 주장하지 않는다.

| 영역 | 현 저장소 지원 | 아직 없는 기능 |
|---|---|---|
| FK | 계층 bind/TRS, 로컬/월드 기즈모, 키·곡선·기록·이력 | Maya rotate-order/jointOrient/segmentScaleCompensate 전체 |
| IK | root-mid-tip 2본 analytic IK, world target/pole, on/off, 목표 키 | spline IK, 일반 N본 solver, constrained 목표 최적화 |
| 제약 | point/orient, offset, 의존 순서, cycle 및 IK 중첩 거부 | parent/aim/scale, 다중 source weight, 일반 dependency graph |
| 스키닝 | glTF JOINTS_0/WEIGHTS_0, Core 선형 블렌드 스킨, 기계 부품 rigid weighting | UI bind/unbind, 웨이트 페인트, dual quaternion |
| 리그 제작 | 준비된 glTF 스켈레톤 선택·포즈, IK/제약/레이어 생성 | 자유 joint 생성/삭제/재부모화, autorig, 컨트롤러 빌더 |
| 로컬 규칙 | 이동/회전 잠금, 회전 축별 독립 min/max, 저장·평가·UI·CLI/MCP | 이동 범위, scale 잠금/범위, soft limit/stiffness |

## 검증과 재현

- `cmake -S native -B /private/tmp/studio-rig-limits-tests -DCGLTF_INCLUDE_DIR=/private/tmp/animation-cgltf -DCMAKE_BUILD_TYPE=Release`, `cmake --build /private/tmp/studio-rig-limits-tests -j6`, `ctest --test-dir /private/tmp/studio-rig-limits-tests --output-on-failure`.
- `native/tests/local_rules_test.cpp`: 램프 계층 경첩, 로컬/월드 연속 preview, lock, 독립 경계, 키 및 cubic overshoot, 레이어, IK/제약, Undo/Redo, v2 구버전 및 저장 재열기. 기존 13개 Core Spec도 회귀한다.
- `npm run build:headless`, `FFMPEG='<실행파일>' npm run test:headless`: CLI/MCP rig 결과 동일, 잠금 키 편집 실패, 잘못된 범위 원자성, 재열기, 제한 95°와 명시 30°의 32×32 Core CPU PNG 바이트 동일.
- `npm ci`, `npm run build:native`, `npm run dev -- --host 127.0.0.1 --port 5191`, `STUDIO_TEST_URL='http://127.0.0.1:5191' npx playwright test tests/e2e/local-rules.spec.mjs`: 실제 웹 checkbox 입력, live preview/skin, 이력, 키 기록 후 파일 저장 재열기. 기존 character 레이어/제약 UI도 회귀한다.
- `npm run build:desktop`, `STUDIO_RIG_RULES_TEST='1' 'release/Animation Studio Native.app/Contents/MacOS/AnimationStudioNative' --self-test --output '/private/tmp/studio-local-rules-native'`: 실제 네이티브 ImGui 포인터로 Lock/Min/Max 클릭 및 Undo/Redo/재열기. `native-local-rules-proof.json`의 6개 항목이 모두 true여야 한다.

## 한계

제한은 hard projection이다. IK 목표가 도달 불가능하면 제한을 우선하며 목표와 오차가 남는다. 반복 최적화·부드러운 접촉·물리 경첩이 아니다. XYZ Euler 분해 특성상 ±180도 경계 및 gimbal 부근의 연속 다회전 각도 보장은 없다. 월드 회전은 기존처럼 비균일/전단 부모를 거부한다. 제약 투영은 TRS로 재구성하므로 전단 보존을 보장하지 않는다. 웹 신규 E2E의 연속 drag 부분은 bridge 명령으로 구동하며 실제 checkbox/파일 입력을 UI로 검증한다. 네이티브 신규 E2E는 포인터 설정과 파일/이력 검증이며 별도의 제한 기즈모 포인터 드래그 시나리오는 없다.

## 통합 검증 기록 (2026-12-06 KST)

`origin/animation-studio`의 `10938e5` (Original 아이콘 보존 검증)까지 별도 `rig-channel-limits` 브랜치에 rebase했다. 아이콘 파일·기존 shot/fixture는 이 작업에서 수정하지 않았다. Core CTest 14/14, headless CLI/MCP 5/5, Sites 4/4, architecture 4/4가 통과했으며 WASM·Vite production·macOS 빌드가 성공했다. Vite의 기존 500kB chunk 경고는 남아 있다. 네이티브 신규 pointer proof의 lock/min/max/undo/redo/reopen 6개 값이 모두 true다. 최신 WASM으로 웹 UI 5/5 (기존 IK/레이어/제약/다중 그래프 및 신규 램프 로컬 규칙)가 50.7초에 통과했다.

로컬 증거는 `deliverables/local-rules/web.png`, `web-proof.json`, `web.animation.json`, `native/native-local-rules-proof.json`, `native/native-local-rules.animation.json`, `native/native-local-rules.png`에 있다. deliverables는 저장소 정책에 따라 gitignore되며 문서와 자동 테스트만 버전 관리한다. 초기 웹 저장 검증은 미기록 draft를 저장하려 해서 실패했고, 기존 제품 계약대로 poseKey를 기록한 뒤 저장하도록 시나리오를 수정했다. 초기 headless 검증은 새 checkout에 ffmpeg가 없어 실패했고, 연결된 기존 인코더의 절대경로를 FFMPEG로 전달한 뒤 전부 통과했다.
