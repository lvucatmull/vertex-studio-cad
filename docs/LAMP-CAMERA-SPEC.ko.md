# 관절형 램프 샷과 촬영 카메라 Spec

## 제작 동선

`Create > Lamp stage shot`은 실제 관절형 램프와 입체 PIXAR 문자 5개를 배치하고 접근·도약·I 착지를 일반 관절 채널 키로 만든다. 타임라인의 각 키와 채널 값은 기존 도프시트/그래프/Undo로 편집한다. Camera Attributes의 Approach end, Leap apex, I landing과 Rebuild editable blocking은 새로운 블로킹을 만든다. 재구성은 관절 키를 교체하며 Undo가 복원한다. 카메라 키는 보존한다.

램프는 베이스·하부 평행 암·엘보·상부 평행 암·헤드 힌지·열린 갓·전구로 구성한다. 스킨은 모든 정점을 소유 관절에 1.0으로 바인딩한다. 문자도 별도 관절로 이동/회전/크기 조작할 수 있는 실제 삼각형 메시다. 로봇 샷 파일과 카메라는 수정하지 않는다.

## 카메라 동선과 계약

- `Create > Cameras > Camera`: 고유 이름 Camera N을 가진 장면 카메라 생성. Outliner의 Camera 항목으로 선택하고 Camera Attributes에서 조작한다.
- `Panels > Look Through Selected`: 선택한 카메라로 편집 뷰 전환. `Panels > Perspective editor`는 기존 orbit 뷰로 돌아간다. 출력 카메라와 독립적이다.
- `Use as render camera`: 출력 카메라 지정. File > Export video는 이 카메라를 매 소스 프레임에서 평가한다.
- Camera X/Y/Z, Camera Rotate X/Y/Z, Focal length mm: 드래그 중 실시간 평가, 한 드래그당 Undo 한 번, Escape 취소. 비애니메이션 채널은 정적 값, 이미 키가 있는 채널은 현재 프레임의 키를 수정/추가한다.
- `Set camera key`: 현재 프레임에서 7채널을 기록. 타임라인 Current frame/스크럽/재생으로 평가. Smooth 보간은 양끝 사이 XYZ·Euler 각도·초점거리에 동일한 smoothstep을 적용한다.
- `Resolution Gate 16:9`: 출력 비율의 영역을 편집 뷰 안에 맞춰 표시. 가로 필름 폭 36mm, 렌즈 10..300mm, local -Z 시선, `T * Rz * Ry * Rx` 변환이다. 렌더와 게이트가 동일한 코어 투영을 쓴다.
- 카메라는 프로젝트에 함께 저장한다. cameras가 없는 v1/v2 파일은 기존 orbit 렌더로 연다. 잘못된 이름/키/렌즈/선택 인덱스는 문서와 Undo를 바꾸기 전에 거부한다.

## 승인 검사

| 항목 | 검증 |
|---|---|
| 코어 카메라 | 양끝·중간 위치/렌즈, 회전 시선, 렌즈 배율, 게이트/출력 투영, 저장/로드, 구버전, Undo, 원자적 오류 |
| 코어 램프 | 접근/정점/착지 키, 타이밍 재구성, Undo, 재열기, 288개 프레임 평가 |
| 웹 UI | 실제 메뉴 생성, Outliner 카메라, 렌즈·회전 연속 조작, 프레임 이동·보간, 뷰/렌더 분리, 키 기록, Save/Open |
| 네이티브 UI | 실제 ImGui 마우스 큐로 샷 생성·위치 연속 조작·Undo·뷰 전환·Save·File > Export video |
| 여백 | 출력 카메라로 램프 소유 모든 정점 투영, 1..288 매 프레임 네 변 최소 36px, 모든 깊이 양수 |
| 출력 | macOS Metal → AVFoundation MOV, 웹 WebGPU → WebCodecs WebM, 1280×720, 12초, 24fps, 288개 고유 소스 평가, 전체 PTS·디코드 |

네이티브 테스트 모드는 창 가림에도 타이머와 별도 Metal UI 타깃을 사용한다. 앱의 같은 ImGui 입력/메뉴/렌더/AVFoundation 경로이며 저장/내보내기 경로 선택 대화상자만 자동 지정한다. 영상은 UI 타깃을 녹화하거나 크롭하지 않고 별도의 장면 타깃에서 출력한다. FFmpeg는 사후 전체 디코드와 스틸 추출에만 사용한다.

## 지원 범위

촬영용 perspective 카메라의 이름·선택·위치·회전·렌즈·키·구도·출력을 지원한다. 하드웨어 웹캠/실사 촬영 입력, 카메라 트래킹, DOF, 모션 블러, 오디오, film-fit/overscan 옵션, 카메라 컷 트랙, Euler 최단 경로/회전 언랩은 구현하지 않았다. 범용 다중 메시 가져오기/문자 편집기가 아니라 이번 램프/문자 스테이지 자산과 관절 편집을 제공한다. 영화 원본의 재현품이나 시네마급 렌더러로 주장하지 않는다.

Maya의 [Look Through Selected](https://help.autodesk.com/cloudhelp/2027/ENU/Maya-Rendering/files/GUID-C3F010F9-674E-418D-AA65-3A25EB05C41B.htm), [Create Camera Options](https://help.autodesk.com/cloudhelp/2025/ENU/Maya-Basics/files/GUID-35B872B1-840E-4DEE-B80F-F2715B1E8BF0.htm), [Resolution Gate](https://help.autodesk.com/cloudhelp/2027/ENU/Maya-Basics/files/GUID-C092B9DA-C523-4566-9209-ACCBFAEE8285.htm)를 메뉴 의미와 구도 가이드의 참조로 사용했다. 이 앱의 지원 범위는 위 계약으로 한정한다.
