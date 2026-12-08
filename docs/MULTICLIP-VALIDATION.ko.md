# 외부 리깅 GLB 멀티클립 선택 — 2026-12-08

현재 샷을 유지하면서 GLB의 한 동작을 골라 가져오고, 기존 채널 편집기로 수정·저장·재열기·GLB 재출력할 수 있다. 선택 UI는 웹/macOS 공용 C++ ImGui이며 플랫폼은 파일 선택과 바이트 전달만 한다.

## 사용법

1. **File > Import...**에서 [자체 제작 Walk/Run 원본](../tests/fixtures/import/walk-run-character.glb)을 고른다.
2. **Walk (2.000 s)** 또는 **Run (2.000 s)**을 선택하고 **Import selected clip**을 누른다. 같은 캐릭터의 Walk는 2사이클, Run은 3사이클이다. 0·1클립 파일은 기존처럼 바로 가져온다.
3. 가져온 Outliner 관절의 채널을 편집하고 **Save project**로 저장한다. 원본 GLB를 제거해도 프로젝트를 다시 열 수 있다.
4. **File > Export Scene > GLB...**로 현재 샷을 출력한다. 원본의 다른 클립은 섞지 않는다. 현재 샷 전체를 출력하므로 원래 모델도 결과 GLB에 남는다.

소스 시간 0초는 Studio 프레임 1이다. 24 FPS 2초 동작은 Studio 1…49프레임이며 Blender 기본 glTF 가져오기에서는 0…48프레임이다. 샷을 먼저 49프레임 이상으로 설정한다. 더 짧으면 기존 문서를 유지하고 선택 창에 오류를 표시하며 다른 동작 선택/취소를 허용한다. 미기록 채널은 Record 또는 Revert 후 가져온다.

## 실제 보행 예제

외부 에셋/모션캡처를 사용하지 않은 자체 제작 CC0 캐릭터다. [라이선스와 보행 설정](../tests/fixtures/import/WALK-RUN-LICENSE.md), [생성 스크립트](../scripts/generate-walk-run.py)를 포함한다. 이름만 다른 두 동작을 만들지 않았다.

| 항목 | Walk | Run |
|---|---:|---:|
| 한 사이클 | 24프레임 | 16프레임 |
| 발별 접지 비율 | 62% | 36% |
| 가상 전진 보폭 | 0.56 m | 0.88 m |
| 팔 | 작게 흔듦 | 팔꿈치를 굽혀 크게 흔듦 |
| 양발 5 cm 초과 체공 | 0/49프레임 | 30/49프레임 |

발의 접지 구간은 가상 전진 속도를 상쇄하는 제자리 보행이다. 스윙, 무릎 굽힘, 상체 기울기와 상하 움직임도 다르다. 프레임별 원본 Walk/Run 정점 차이는 최대 약 1.15477 m다.

## 검증 결과

- CMake Core/Spec 19/19, 아키텍처 4/4 통과.
- 기존 정적 GLB/단일 리깅 GLB 웹 테스트 2개 통과. 멀티클립 선택/취소/중복·빈 이름/draft/편집·저장·재열기·출력, 긴 동작 실패 후 짧은 동작 재선택, 동일 파일 Walk/Run 각각 선택·출력의 웹 테스트 3개 통과.
- macOS 실제 앱의 ImGui 입력 큐로 메뉴·클립 선택·취소·재열기·출력을 조작한 8개 검증 전부 통과. [macOS 증거](evidence/multiclip/proof.json).
- Reach 1초/Turn 2초 별도 예제도 유지. Blender 4.5.1 LTS 기본 glTF importer로 원본 각 동작과 출력 전체 정점을 25/49프레임 비교, 최대 오차 0.000000506 m. [증거](evidence/multiclip/blender-proof.json).
- 동일 Walk/Run 원본 GLB를 실제 공용 Import UI로 두 번 열고 각각 선택해 출력. Blender 기본 importer로 49프레임 전부를 양방향 최근접 정점 비교했다. Walk 최대 오차 0.000001242 m, Run 0.000002175 m, 허용 오차 0.0002 m. [원본 대조/체공 증거](evidence/multiclip/blender-comparison.json). 두 출력이 각각 원본과 일치하므로 잘못된 선택/혼입을 검출한다.

## Blender GUI 기본 Play 실연

별도 Blender GUI 인스턴스에서 실제 두 출력 GLB를 기본 importer로 각각 가져오고 `bpy.ops.screen.animation_play()`로 재생했다. `frame_set` 반복이나 헤드리스 렌더로 재생을 대신하지 않았다. `frame_change_post`가 각 동작의 0…48 모든 프레임과 실제 경과 시간, 재생 상태를 기록했고 48 도달 후 정지했다. 로그에는 입력 GLB SHA-256도 있다. [GUI 재생 로그](evidence/multiclip/gui-playback-events.json).

GUI 증거는 실제 Blender 창의 뷰포트와 Timeline 캡처다. 원래 샷의 정적 로봇은 비파괴 Mask modifier로 화면에서만 가리고 접지 기준용 바닥만 추가했다. 원본 GLB와 가져온 리그·키·가중치는 수정하지 않았다. 소유자의 기존 Blender 문서는 열거나 덮어쓰지 않았고 새 검증 `.blend`에만 저장했다.

| 실제 UI | 캡처 |
|---|---|
| 같은 GLB에서 Walk 선택 | [Walk 선택](evidence/multiclip/walk-selection.png) |
| 같은 GLB에서 Run 선택 | [Run 선택](evidence/multiclip/run-selection.png) |
| Blender Walk 기본 재생 | [Walk 실루엣/Timeline](evidence/multiclip/walk-gui-near-7.png) |
| Blender Run 기본 재생 | [Run 실루엣/Timeline](evidence/multiclip/run-gui-near-7.png) |
| Blender 끝 프레임 | [Walk 48](evidence/multiclip/walk-gui-near-48.png), [Run 48](evidence/multiclip/run-gui-near-48.png) |

실제 결과: [Walk GLB](evidence/multiclip/walk.glb), [Run GLB](evidence/multiclip/run.glb). 전체 프로젝트·스크린샷·재생 `.blend`는 로컬 `deliverables/multiclip/gait/`, 편집/재열기 확인용 결과는 `deliverables/multiclip/web/turn-edited.animation.json`과 `turn-edited.glb`에 있다. 전달용 ZIP은 `deliverables/multiclip/walk-run-results.zip`이다.

## 재현

`tests/e2e/multiclip.spec.mjs`, `tests/e2e/walk-run.spec.mjs`, `scripts/verify-multiclip-native.mjs`, `scripts/verify-multiclip-blender.py`, `scripts/verify-gait-blender.py`, `scripts/verify-gait-gui.py`를 사용한다. GUI 검증은 소유자의 작업과 분리한 새 인스턴스에서 `--factory-startup --python scripts/verify-gait-gui.py -- <repo>`로 실행한다. macOS Desktop 접근 권한이 없는 별도 앱 프로세스에서는 스크립트와 두 결과 GLB를 `/private/tmp`의 같은 상대 경로로 복사해 실행할 수 있다.

지원 제한은 기존과 같다. 정수 프레임 TRS 샘플링 결과를 편집하며 소스 곡선/접선·서브프레임·모프·텍스처·리타게팅을 보존하지 않는다. 다른 클립을 샷의 클립 라이브러리로 저장하는 기능은 추가하지 않았다. 이 변경은 `animation-studio` 브랜치에만 push하며 main·배포 인증서·공증·배포는 변경하지 않았다.
