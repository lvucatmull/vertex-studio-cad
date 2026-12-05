# 메뉴·모델링·렌더링 Spec

공용 `native/editor`가 웹과 macOS의 화면·입력을 소유하고, 문서·명령·저장·Undo·조명·차폐 계산은 플랫폼 없는 `native/core`에 둔다. PNG 파일 선택·디코딩과 GPU 텍스처 생성·영상 기록은 플랫폼 어댑터와 ImGui 백엔드가 담당한다.

| 기능 | 수용 조건 | 검사 |
|---|---|---|
| 상단 메뉴 | File/Edit/Modeling/Rigging/Animation/Rendering/Window에 실제 명령만 배치 | 공용 메뉴 좌표를 클릭하는 웹·macOS UI |
| 파일·Undo | 기존 버튼과 동일 콜백/command/history, 진행 중 거래 잠금 | 메뉴 Undo/Redo/Save와 코어 거래 검사 |
| 패널 | Window 표시 전환·Restore workspace, 모델 도구 진입점 | UI toggle/restore |
| 정점 | 인덱스 또는 화면 클릭 선택, 모델 공간 XYZ 이동, 연속 스킨/법선 갱신 | modeling_test, held-pointer UI |
| 정점 거래 | drag 한 번=Undo 한 번, Redo·Esc·원자적 잘못된 값 거절 | 코어·UI |
| 저장 | 원본 GLB를 바꾸지 않는 오프셋, 기존 리그·키 유지, 이전 샷 호환 | 저장/새 샷/다시 열기 및 리그 변형 |
| 표시 | Solid/Textured/Wireframe, 환경 밝기·바닥 | 실제 GPU 출력 화면 |
| 이미지 | 자체 checker/fabric, 미리보기·재질 적용, PNG 선택·유효성 검사 | rendering_test, 브라우저 PNG import 및 네이티브 PNG 디코더 |
| 오프라인 | RGBA를 샷에 포함, 누락·손상 파일은 이전 문서 보존 | custom PNG 포함 왕복·잘못된 payload 원자성 |
| 조명 | 최대 8개, 방향/점광원 추가·선택·삭제·활성·RGB·강도·방향/위치 | 코어 기여 검사와 실제 패널 드래그 |
| 그림자 | 최신 변형 삼각형 BVH, 각 광원까지의 실제 가시성, 바닥/메시 수광 | occlusion unit, 광원별 차폐 마스크·중간 화면 |
| 연속성 | 고정 카메라에서 down 상태의 두 위치에 실제 마스크 경계 이동, release 유지·Undo 복원 | 웹·macOS 점광원 및 방향광 |
| 영상 | 현재 텍스처·광원·그림자 포함 캔버스 출력 | WebM/MOV 생성·디코딩 프레임 검사 |
| 기존 기능 | 축·포즈·키·그래프·타이밍·Tweener·IK·제약·레이어 유지 | 기존 공용 UI 및 코어 회귀 |

지원 범위는 정점 이동·Lambert 직접광·hard shadow다. 바닥 48×48 셀과 삼각형 중심 가시성은 고해상도 shadow map과 같지 않으며, 수광 경계가 격자·면 단위로 변할 수 있다. 그림자는 광원별로 독립 계산하며 점광원은 유한한 광원 거리까지만 검사한다. UV가 없는 메시의 X/Y 평면 매핑은 원본 모델 좌표에서 고정되며, 엣지·면 편집, UV 언랩, PBR, 반사·굴절·간접광은 제공하지 않는다.

성능 수치는 `renderMs`로 잰 CPU BVH·광원·삼각형 제출 구간이며 OS 입력 전달부터 GPU 표시까지의 전체 지연을 뜻하지 않는다. 측정 환경·메시·광원 수와 함께 보고한다. 결과·비교 화면은 [검증 기록](../deliverables/modeling-rendering/VALIDATION.ko.md)을 참조한다.
