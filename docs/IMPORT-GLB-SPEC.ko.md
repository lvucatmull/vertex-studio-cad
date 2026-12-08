# 멀티클립 선택 추가 — 2026-12-08

File > Import...에서 GLB를 고르면 0·1클립 파일은 기존처럼 바로 가져온다. 2개 이상이면 공용 ImGui 선택 창에 파일 순서 번호, 원래 이름과 초 단위 길이를 표시한다. 빈 이름은 `(unnamed)`로 표시하고 중복 이름은 순서 번호로 구분한다. 선택은 이름 문자열이 아니라 파일 내 animation 인덱스다.

선택 창의 **Import selected clip**을 눌러야 현재 샷에 리그와 선택한 클립의 채널만 추가한다. **Cancel** 또는 Esc는 샷/히스토리를 변경하지 않는다. 원본 클립 메타데이터(sourceClip, sourceClipIndex)와 선택한 샘플 채널을 프로젝트에 포함한다. 원본 파일 없이 편집·저장·재열기와 현재 샷 GLB 재출력을 지원한다. 다른 클립의 키를 합치거나 재출력에 원본 모든 클립을 복사하지 않는다.

진행 중 편집/내보내기와 미기록 채널은 가져오기를 차단한다. 선택 후에도 다시 검사하며, 잘못된 파일·지원하지 않는 선택 동작·샷보다 긴 동작은 원자적으로 실패한다. 샷 길이는 자동 변경하지 않는다. 실패 설명은 선택 창 안에 표시하고 다른 동작을 골라 재시도하거나 취소할 수 있다. 클립 리스트는 8행 높이로 스크롤한다. 인덱스는 현재 파일에만 유효하고 새 파일/새 샷/프로젝트 재열기 때 대기 데이터를 버린다.

공용 assets의 inspect_glb_clips/parse_static_glb가 검사와 선택한 채널 파싱을, 공용 ImGui Editor가 대기 바이트/선택 UI를, 기존 Core importModel이 트랜잭션과 임베드 저장을 맡는다. 플랫폼은 파일 바이트 전달만 맡으며 웹과 macOS의 선택 규칙이 같다.

검증과 실제 Walk/Run 사용 예는 [멀티클립 검증 보고](MULTICLIP-VALIDATION.ko.md)를 참조한다. 아래는 이전 구현 시점의 기록이다.

# 현재 지원 범위 업데이트 — 2026-12-06

리깅/단일 clip 가져오기, PBR factor 명시적 무광 변환, 편집·저장·재열기·재수출이 추가되었습니다. 계약과 제한은 [출시 조사/설계](LAUNCH-RESEARCH.ko.md), 실행 증거는 [검증 보고](LAUNCH-VALIDATION.ko.md)를 따릅니다. 아래는 정적 가져오기 최초 구현의 기록이며 skin/animation 미지원 문구는 그 시점의 범위입니다. 텍스처/모프/리타게팅은 여전히 미지원입니다.

# File > Import — GLB 모델 추가

`File > Open project...`는 편집 샷을 바꾸고, `File > Import...`는 현재 샷에 외부 모델을 추가합니다. `File > Import Options...`에서 이름 접두어와 가져온 모델 자동 선택을 설정할 수 있습니다. 파일 이름을 기본 모델 이름으로 쓰며 기존 관절·모델과 이름이 겹치면 `_2`, `_3`을 붙입니다. 원본 샷의 키, 현재 프레임, FPS, 전체 길이, 재생 범위와 카메라는 유지합니다.

## 첫 지원 범위

- 자체 포함된 GLB 2.0의 활성 scene에 속한 정적 삼각형 메시. 여러 node/primitive는 한 모델로 결합합니다.
- node의 월드 변환을 메시 좌표에 반영하며 모델 중심을 변환 피벗으로 둡니다. 원본 법선은 역전치로 변환하고, 법선이 없으면 삼각형 법선을 생성합니다. 반사 변환의 winding도 보정합니다.
- 불투명 무광 diffuse 기본색: `baseColorFactor`, metallic 0, roughness 1. primitive별 기본색을 보존합니다.
- 최대 파일 8 MB, 합계 65,536 정점, 모델 32개. 삼각형을 펼친 뒤 정점 수를 검사합니다.
- Outliner 선택, 기존 Move/Rotate/Scale 기즈모와 채널 입력, 선택 채널 키 기록을 사용할 수 있습니다. 모델 추가 한 번은 Undo 한 번이며 Redo와 저장·재열기를 지원합니다.
- 기하·법선·색·피벗을 `.animation.json`에 포함하므로 GLB 원본을 이동하거나 삭제해도 다시 열립니다. 외부 경로를 참조하지 않습니다.
- 실제 편집 뷰포트, 장면 Preview 출력, Core CPU ray tracing과 GPU ray packet에 기하를 포함합니다. 현재 씬의 전역 Textured 모드는 기존의 공용 텍스처 의미를 따릅니다.

소스 스킨/리그, 소스 애니메이션, 모프, 카메라/조명, 정점 색, 텍스처 맵, 투명/발광/금속 재질, 확장·외부 버퍼, 비삼각형 데이터는 지원하지 않습니다. 해당 데이터나 손상된 파일은 문서·히스토리를 바꾸지 않고 설명을 표시합니다. 소스 애니메이션을 가져오는 기능과 가져온 정적 모델에 기존 편집기로 새 변환 키를 작성하는 기능은 다릅니다. 미기록 포즈나 진행 중 편집이 있으면 Import를 먼저 거부합니다. 취소는 문서를 바꾸지 않습니다.

## 구조와 검증

파일 선택·바이트 전달은 macOS NSOpenPanel / 웹 File input 어댑터에 있습니다. cgltf 파싱은 공용 assets 계층, 임베드 모델 검증·이름 충돌·직렬화·히스토리는 플랫폼 독립 Core, 기즈모·Outliner·옵션은 공용 ImGui Editor가 맡습니다. Core는 경로를 읽거나 운영체제 API를 호출하지 않습니다. WASM 입력 버퍼는 명시적으로 내보낸 HEAPU8에 복사한 뒤 C++ 소유 메모리로 읽으며, 렌더용 메시 arena는 계속 C++에 있습니다.

`native/tests/imports_test.cpp`는 키/카메라/범위/레이어 보존, 이름 충돌, 원자적 실패, draft 보호, Undo/Redo와 외부 경로 없는 재열기를 검증합니다. `native/tests/import_glb_test.cpp`는 실제 GLB 노드 변환·기본색·손상/스킨 거부, 메시 arena 확장/축소, 강체 변환, CPU 렌더의 실제 붉은 모델 픽셀과 GPU packet 포함을 검사합니다. `tests/e2e/import.spec.mjs`와 `scripts/verify-import-native.mjs`는 실제 파일·File 메뉴·Outliner·변환·저장·재열기·실제 장면 출력을 검증합니다.

메뉴와 옵션의 작업 분리는 Autodesk의 [Import Options 문서](https://help.autodesk.com/cloudhelp/ENU/MayaCRE-Basics/files/GUID-37B31221-7BBC-40DA-AB33-47C333EF4E14.htm)를 참고했습니다. 해당 제품의 UI·기능 전체를 복제하거나 Maya 파일 형식을 지원한다는 의미는 아닙니다.
