# 관절형 램프·촬영 카메라 제작 검증

2026-12-06. GitHub `lvucatmull/vertex-studio-cad`의 `animation-studio` 기준 `25b3329051f553152c890faecac1f3fe9c7999ad`를 별도 clone으로 작업했다. 기존 `/Users/seongjoo/Desktop/portfolio/animation-studio`의 미커밋 변경은 포함하거나 수정하지 않았다.

## 완성 샷

앱의 `Create > Lamp stage shot`으로 실제 스킨 메시 램프와 입체 PIXAR 글자를 생성했다. 접근 두 번, 프레임 100의 접근 종료, 110의 도약 준비, 142의 정점, 166의 I 착지, 173의 충격 흡수, 184의 회복을 일반 키프레임으로 편집할 수 있다. 240 이후 고개를 돌리고 288까지 유지한다. 렌더는 12초·24fps·1280×720 무음이다.

- [완성 MOV](../deliverables/lamp/native/lamp-stage.mov)
- [편집 가능한 샷](../deliverables/lamp/native/lamp-stage.animation.json)
- [동일 장면 WebM](../deliverables/lamp/web/lamp-stage.webm)
- [네이티브 카메라·게이트 UI](../deliverables/lamp/native/lamp-camera-gate.png)
- [MOV 정점 142](../deliverables/lamp/native/decoded-142.png), [MOV 착지 166](../deliverables/lamp/native/decoded-166.png), [마지막 288](../deliverables/lamp/native/decoded-288.png)

![도약 정점](../deliverables/lamp/native/decoded-142.png)
![I 착지](../deliverables/lamp/native/decoded-166.png)

## 카메라와 전 프레임 여백

`Create > Cameras > Camera` → Outliner 선택 → `Panels > Look Through Selected`로 촬영 뷰를 연다. Camera Attributes에서 XYZ·Euler 회전·초점거리(mm)를 드래그하고 Set camera key로 기록한다. Use as render camera는 편집 뷰와 별도로 출력을 지정한다. Resolution Gate 16:9와 렌더는 동일한 코어 투영 행렬을 사용한다.

이번 Lamp master 카메라는 1/288에 7채널 키를 가진다. Smooth 보간으로 x=0→0.35, y=3→3.15, z=23→22.5, 렌즈=35→36mm가 움직인다. 프레임 144 평가값은 x=0.1740854, y=3.0746081, z=22.7513065, 렌즈=35.4973869mm다. 회전은 (-2.5°,0°,0°)를 유지한다.

램프 소유 1,255정점 전체를 1..288의 각 출력 카메라로 투영했다. 최소 깊이는 양수이며 네 변 최소 여백은 **164.9787px**로 요구한 검사 기준 36px보다 크다. 정점 근처 142에서 가장 좁다. 원본 로봇 카메라를 억지로 바꾸지 않고 새 장면 카메라를 만들었다.

네이티브 UI의 게이트/출력 행렬은 일치했다. MOV/WebM 전 프레임의 카메라 값 최대 차이는 2.3842e-7, 램프 경계 최대 차이는 0.0001221px다. [288프레임 네이티브 기록](../deliverables/lamp/native/native-export-trace.json), [웹 기록](../deliverables/lamp/web/export-proof.json), [플랫폼 비교](../deliverables/lamp/cross-platform-camera-proof.json)에 원자료를 보존했다.

## 네이티브 직접 출력과 디코드

네이티브 앱의 File > Export video를 실제 ImGui 입력 큐로 실행했다. 메뉴·패널·본·기즈모가 켜진 UI와 별개인 Metal 장면 타깃에서 매 소스 프레임을 평가하고 AVFoundation이 H.264 MOV를 작성했다. 테스트는 경로 선택 대화상자만 대체한다. 직접 출력한 hop-study.mov와 보존용 lamp-stage.mov는 동일 바이트 복사이며 변환/크롭/보간을 하지 않았다.

| 결과 | 전체 디코드 | 길이 | PTS |
|---|---|---|---|
| 네이티브 MOV | 288, 24fps | 12초 | 0..287, timebase 1/24 |
| 웹 WebM | 288, 24fps | 12초 | 0..11958333, timebase 1/1000000 |

매 PTS/간격과 1280×720 크기를 검사했다. MOV 정점/착지의 17,378픽셀, WebM의 17,305픽셀이 달라 실제 다른 포즈가 디코드된다. 메뉴·패널·격자·리그·기즈모가 없는 출력임을 검사했다. FFmpeg는 검증과 스틸 추출에만 사용했다. [네이티브 증거](../deliverables/lamp/native/lamp-native-proof.json), [MOV 디코드](../deliverables/lamp/native/decoded-proof.json), [WebM 디코드](../deliverables/lamp/web/decoded-proof.json).

## 회귀 결과

- CTest 12/12: 기존 10개와 카메라·램프 Spec 유닛. 카메라 양끝/중간 보간·렌즈·회전·게이트/렌더 투영·Undo·원자적 오류·구버전·재열기, 램프 타이밍 재구성/Undo/288프레임 평가 포함.
- 공용 웹 UI 전체 27개 중 첫 실행 25개 통과. clone에 미추적 reach-study.animation.json과 기존 캐릭터 MOV가 없어 2개가 실패했다. 원본 생성 입력을 복원하고 두 항목 재실행 2/2 통과. 신규 램프/카메라 UI 2개는 전체 실행에서도 통과했다. 정점 타이밍을 UI에서 142→132로 바꾸고 재구성한 뒤 Undo로 142를 복원하는 추가 UI 검사도 통과했다.
- 네이티브 기존 전체 UI 회귀 통과: XYZ Move/Rotate/Scale의 중간 메시·연속 해제·Undo, 회전 링, Tweener, 캐릭터, 패널, 저장/재열기, 직접 MOV. 새 카메라 UI 8개 플래그 모두 통과: live, one Undo, release, Undo restore, gate/output, look through, roundtrip, separate editor view.
- 아키텍처 4/4, 명령 경계/WebM 3/3, 메시 4개 자산 검증, Sites 4/4, 문서 링크 통과. macOS/WASM/프로덕션 빌드 성공.
- 가려진 네이티브 창은 MTKView display-link가 멈추므로 회귀 모드만 타이머·별도 Metal UI 타깃으로 보강했다. 실제 앱과 같은 ImGui 입력/메뉴/렌더를 실행한다.

[검증 요약 JSON](../deliverables/lamp/validation.json), [기존 네이티브 UI 결과](../deliverables/lamp/regression-native/native-ui-verification.json), [네이티브 카메라 UI 결과](../deliverables/lamp/native/lamp-native-ui-proof.json), [웹 카메라 UI 결과](../deliverables/lamp/web/ui-proof.json).

재현: `npm ci`, `npm run build:native`, `npm run build:desktop`, CMake/CTest, `FFMPEG=<ffmpeg 실행파일> node scripts/verify-lamp-native.mjs`, 로컬 서버에서 `FFMPEG=<실행파일> STUDIO_TEST_URL=<URL> npx playwright test tests/e2e/lamp-camera.spec.mjs`. 기존 전체 회귀에는 위 생성 입력 파일이 필요하다.

## 보존 경로와 범위

작업·배포 브랜치: `/Users/seongjoo/Desktop/portfolio/animation-studio-lamp`, `animation-studio`. 네이티브 앱: `release/Animation Studio Native.app`. 새 샷·MOV·스틸·카메라 근거는 이 clone의 `deliverables/lamp/` 아래 보존했다.

원본 로봇 샷: `/Users/seongjoo/Desktop/portfolio/animation-studio/tests/fixtures/hop-study.animation.json`, SHA-256 `3ed018fecd4b9e274baea67d5f5ee1eab88a2866889a42f6b52c8f4497101128`. 원본 MOV: `/Users/seongjoo/Desktop/portfolio/animation-studio/deliverables/export-fixes/native/hop-study.mov`, SHA-256 `46cedea7e4aad27dc4d467f4b6a5bb4785f8df4a71611b0836ca9402e02c24c4`. [원본 보존 기록](../deliverables/lamp/preserved-originals.json).

지원하는 촬영 기능은 이름 있는 perspective 장면 카메라의 위치·Euler 회전·렌즈 키/보간·구도·출력이다. 하드웨어 촬영 입력·트래킹·DOF·모션 블러·오디오·컷 트랙은 없다. 전용 램프 스테이지와 관절 편집을 제공하며 범용 문자/다중 메시 제작 툴이나 영화 원본 수준 렌더러는 아니다. 메뉴/데이터 경계와 Maya 참조는 [Spec](LAMP-CAMERA-SPEC.ko.md)에 기록했다.
