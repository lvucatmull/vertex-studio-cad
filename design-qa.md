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
- Mermaid source-backed diagram: 10개
- 브라우저 SVG 렌더 성공: 10 / 10
- 작은 화면에서도 목차와 다이어그램 렌더 유지

## 기술 검증

- `npm run build`: Pass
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
