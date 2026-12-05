# 메뉴·모델링·렌더링 검증 — 2026-12-05

> 2026-12-06 업데이트: 아래는 최초 메뉴/모델링 검증 기록입니다. 영상 출력은 이후 UI 없는 고정 프레임 장면 출력으로 개선했습니다. 최신 동작은 [출력 수정 보고서](../../docs/EXPORT-REGRESSION.ko.md)를 확인하세요.

## 결과

공용 C++ ImGui 편집기의 File/Edit/Modeling/Rigging/Animation/Rendering/Window 메뉴와 실제 정점 편집, PNG 텍스처, 장면 조명 및 ray visibility 그림자를 구현했다. 기존 작업 폴더의 미커밋 애니메이션 작업을 보존하고, 공개 저장소 main에서 시작한 별도 이식 트리에서 기능별 커밋으로 정리했다. 원본 CAD 커널·모핑·기존 main 진입점 파일의 diff는 없다.

- 원 작업 폴더: CMake 9/9, 플랫폼 경계 3/3, 공용 웹 Spec/E2E **19/19 통과**.
- 게시용 이식 트리: CMake 9/9, 플랫폼 경계 3/3, Sites 4/4, CAD·모핑·가중 GLB 검사 통과. macOS 및 WASM 실빌드, Vite/Sites 배포 빌드 통과.
- 조명 RGB·강도·제거·Undo 및 0 방향 입력의 원자적 거절을 추가 단위 검사했고, 색/강도 드래그·광원 제거까지 확장한 통합 UI 검사도 별도로 통과했다.
- 이식 트리 핵심 브라우저 검사: 네이티브 왕복, 메뉴/정점/PNG/조명/그림자/영상, World 변환·선택 키, 초기화 중 상태 조회 **4/4 통과**.
- macOS 새 메뉴 검사: 실제 메뉴 클릭, 정점 두 중간 형상, Undo·저장 재열기, 네이티브 PNG 디코더, 방향광·점광원 두 중간 차폐 마스크·release·Undo, 포함 이미지의 오프라인 샷 왕복 및 Metal MOV 출력 통과.
- 게시용 트리에서 `STUDIO_TEST_DPI=1 npm run test:desktop` 전체 실행도 통과했다. 48프레임 MOV, 샷 일치, 네이티브 바이너리 의존성과 원래 9축 변환·회전 링·Tweener·IK·레이어·제약·선택 키·World snap·그래프·재생 결과도 모두 참이다. 최초 검증 스크립트가 실제 1x 화면을 2x로 가정한 문제는 시작 화면의 실제 DPI 또는 명시한 테스트 DPI를 비교하도록 고쳤다.

## 실제 그림자와 중간 화면

바닥 48×48 지점에서 **광원별 차폐 비트**를 기록한다. diffuse 값이 변하는 것만으로 그림자 테스트를 통과하지 않는다. 아래는 고정 카메라·동일 메시에서 마우스를 누른 두 중간 위치 사이 값이다.

| 광원 | 바뀐 실제 차폐 셀 | 웹 CPU 렌더 구간 표본 | release |
|---|---:|---:|---|
| 점광원 | 190 | 49–52.9 ms | 유지 |
| 방향광 | 84 | 47.7–51 ms | 유지 |

63,024 정점 로봇과 두 광원으로 측정했다. renderMs는 BVH 재구축·광선 검사·ImGui 제출의 CPU 구간이며 GPU 완료나 OS 입력 전달까지 포함한 전체 지연 수치가 아니다. 네이티브에서도 두 중간 화면에 서로 다른 그림자 경계가 출력되고 마지막 화면이 release 후 유지된다. 작은 경계는 바닥 격자 및 삼각형 중심 해상도에 제한된다.

[전후 비교 HTML](comparison.html) · [한국어 설명서](../../docs/gitbook/README.md) · [기능 Spec](../../docs/MODELING-RENDERING-SPEC.ko.md)

![웹 첫 화면](../../docs/gitbook/images/web-start.png)
![정점 편집](../../docs/gitbook/images/web-vertex.png)
![네이티브 그림자 첫 중간 위치](../../docs/gitbook/images/native-shadow-first.png)
![네이티브 그림자 두 번째 중간 위치](../../docs/gitbook/images/native-shadow-second.png)

## 영상과 파일

실제 WebM/MOV에서 프레임을 디코딩해 텍스처·모델과 바닥 그림자를 확인했다. 웹 영상은 무음 캔버스 기록, macOS는 AVFoundation MOV이며 현재 편집기 전체를 기록한다. 샷에 custom PNG RGBA와 정점 오프셋·광원 배열을 포함한다. 잘못된 PNG 시그니처 및 손상된 포함 픽셀을 거절하고 이전 문서를 보존했다. 새 파일뿐 아니라 필드가 없는 이전 샷의 기본값 호환도 단위 검사했다.

## 재현과 실제 산출물

- 로컬 네이티브 앱: `release/Animation Studio Native.app`, 실행 파일 `Contents/MacOS/AnimationStudioNative`.
- 웹 배포 트리: `dist/client/`, WASM 빌드: `public/native-runtime/`.
- 원본 자체 제작 텍스처: `public/assets/textures/checker.png`, `fabric.png`, CC0 설명 `LICENSE.md`. macOS Resources와 WASM 데이터 패키지에도 포함한다.
- 테스트 기준 샷은 `tests/fixtures/`, 새 UI 증거·영상은 로컬 `deliverables/modeling-rendering/`에 생성한다. 생성 영상·빌드 도구·캐시는 Git에 게시하지 않는다.
- GitBook 원본·목차·이미지는 `docs/gitbook/`, 루트 `.gitbook.yaml`이 Git Sync용 경로를 지정한다. README에는 사용자가 만든 조직 로그인용 GitBook Space 링크와 저장소 상대 링크를 모두 제공한다. 공개 URL이나 자동 동기화 완료를 추측하지 않는다.

## 수정한 회귀 문제

메뉴 높이 추가로 900px 창의 Undo가 잘리던 문제는 상단 메뉴 24px + 기존 도구 영역 64px로 고쳤다. 초기화 중 상태 조회는 준비 전 최소 응답만 반환하도록 보호했다. 새 네이티브 검사와 기존 단계 번호 충돌, 메뉴 저장이 원래 사람형 테스트 파일을 덮어쓰던 문제를 고쳤다. 테스트 간 가변 생성 파일 의존성은 고정된 네이티브/WASM 쌍으로 분리했다. 이후 19개 공용 웹 묶음을 한 번에 다시 실행해 모두 통과했다.

## 지원 범위·성능 한계

정점 단위 이동만 지원하며 엣지·면 편집/익스트루드/용접/스킨 웨이트/UV 편집은 없다. 분리 정점은 자동으로 함께 움직이지 않고 화면 선택은 숨은 정점이 잡힐 수 있다. PNG는 최대 512×512 및 8MB이며 재질 노드·투명 재질·PBR·색 관리 기능은 없다. UV 없는 메시의 고정 X/Y 매핑은 언랩을 대체하지 않는다.

광원은 최대 8개의 방향광·점광원, Lambert 직접광과 거리 감쇠다. 메시 BVH는 매 프레임 최신 변형 형상에서 다시 계산한다. 바닥은 원형상 최저 Y 아래의 고정 평면이며 수광 샘플은 48×48, 메시 수광은 삼각형 중심이라 hard shadow 경계·bias 흔적이 보일 수 있다. 깊이 정렬한 ImGui 삼각형이므로 교차 표면·완전한 깊이 해법·반사/굴절/간접광/soft shadow는 제공하지 않는다. 대형 메시와 광원 수 증가 시 CPU 비용이 커지며 고정 60fps를 보장하지 않는다. 웹 영상의 실시간 기록도 이 성능 영향을 받는다.

## 게시 범위

원격 공개 main 이력을 조상으로 보존하고 animation-studio 브랜치에만 일반 push한다. 전체 로컬 독립 이력을 올리지 않는다. 소스·테스트·필수 재배포 가능 자산·선별 문서 화면만 포함하며 로컬 사용자 파일·비밀·빌드 캐시·영상은 제외한다. 각 커밋은 코어 기반→공용 애니메이션 UI→정점 문서→메뉴/Toolkit→렌더/PNG→장면 조명→실제 그림자→검증 안정화→문서 순서다.
