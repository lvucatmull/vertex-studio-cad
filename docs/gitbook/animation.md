# 포즈 키·타이밍·Tweener

`Examples > Wave example`은 사람형의 포즈 키가 있는 예제를 엽니다. 새 샷의 로봇과 사람형 선택은 상단 모델 선택과 `File > New shot`을 사용합니다.

Outliner 또는 뷰포트에서 관절을 고르고 Move/Rotate/Scale 도구로 축을 드래그합니다. 부모가 회전해도 Local 축이 실제 관절 좌표를 따릅니다. Tool Settings에서 Local/World 이동·회전과 상대 간격 스냅을 선택할 수 있습니다. Scale은 Local입니다. 비균일·전단 부모에서 표현할 수 없는 World 회전은 오류로 거절합니다.

Channel Box의 TRS 숫자로 포즈를 조정한 뒤 `Record pose key` 또는 `Animation > Set pose key`로 기록합니다. 채널 이름을 클릭해 선택하고 Cmd/Ctrl/Shift로 토글한 뒤 `Key selected channels`를 누르면 해당 채널만 기록합니다. 기록 전의 draft 포즈는 프레임 이동 시 버려집니다.

Timeline의 Dope Sheet에서 키를 선택하고 Shift로 추가 선택한 뒤 드래그하면 그룹 타이밍을 변경합니다. 겹치는 목적지 키나 샷 밖으로의 이동은 원자적으로 거절합니다. `Animation > Graph Editor`에서는 여러 채널의 곡선을 비교하고 선택 키의 시간·값·보간과 cubic 입출력 탄젠트를 편집합니다.

Tweener는 선택 채널마다 현재 프레임 앞뒤 키가 있어야 활성화됩니다. 슬라이더가 이웃 포즈 사이 값을 미리 보여 주며, 손을 떼면 한 번의 Undo 거래가 됩니다. Esc나 포커스 상실은 취소합니다. 이웃 키가 부족하면 비활성 상태와 이유를 표시합니다.

`Rigging > Rig / Constraints / Layers`는 두 본 IK, 제약 및 레이어 편집을 엽니다. 현재 구현은 FK/IK 대상·pole, point/orient/parent 제약, offset 및 레이어 가중치·mute·additive/override 조합을 지원합니다. 범용 DCC 리그 노드 그래프나 임의 파일 import를 뜻하지 않습니다.


`Animation > Shot Review`에서 현재 프레임에 이름 마커를 넣고 목록으로 이동·삭제합니다. 마커는 프로젝트에 저장되고 Undo/Redo됩니다. Skeleton pose ghosts는 전후 간격의 관절·bone만 표시하며 정지 상태에서만 평가합니다. mesh silhouette가 아니며 미기록 draft와 영상/GLB에는 포함하지 않습니다. Tool Settings는 `Window > Tool Settings`로 엽니다.
