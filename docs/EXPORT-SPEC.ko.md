# 실제 제작 샷 재열기·장면 출력 Spec

## 파일 경계

- `tests/fixtures/hop-study.animation.json`은 앱 UI로 입력한 288프레임/24fps, 20포즈/1440키의 원본 저장본이다. 테스트가 생성하거나 덮어쓰지 않는다.
- 대형 JSON·포함 이미지 명령은 `_malloc`의 힙에 UTF-8로 기록하고 숫자 포인터로 전달한다. JSON 파싱 중에도 인자 메모리가 살아 있어야 하며 성공/오류 모두 `_free`한다.
- 실제 Open 파일 선택 → 연속 렌더 → 126/147 프레임 스크럽 → 채널/키 편집 → 별도 저장 → 재열기에서 채널·평가값·UI를 검증한다. WASM 예외가 없어야 한다.

## 고정 프레임

- 출력 시 문서·현재 프레임·재생 상태를 보존하고 문서 편집을 잠근다.
- 소스 프레임은 1..end를 정확히 한 번씩 인코더에 전달한다. GPU가 완료되기 전, 인코더가 받기 전에는 `ExportSequence`를 진행하지 않는다.
- 느린 GPU/인코더 또는 시험용 60ms 지연은 소스 프레임 선택에 영향을 주지 않는다. 벽시계 시간에 맞춘 seek, 프레임 복제, 사후 보간은 금지한다.
- 288프레임/24fps: MOV PTS 0..287, timebase 1/24, 길이 12초. WebM은 마이크로초 타임스탬프 반올림 오차 1µs 이내로 같은 시간표를 따른다.
- 끝과 오류 모두 원래 문서·카메라·프레임을 복원한다. MOV는 별도 임시 파일을 완성한 뒤 결과 경로로 옮겨 이전 결과를 조기에 덮어쓰지 않는다.

## 장면만 출력

- UI 화면/기존 영상의 크롭이나 스크린 레코딩을 사용하지 않는다.
- 공용 `Editor::paint_scene`/`render_scene`이 문서 카메라와 현재 스키닝 메시·재질·UV·광원·그림자를 별도 1280×720 타깃에 그린다.
- 메뉴, 패널, 타임라인, 격자, 본, 기즈모, 선택 점/선, 커서는 해당 드로 패스에 존재하지 않는다.
- 웹은 WebGPU surface 완료 → VideoFrame → VideoEncoder flush → 승인 순서다. macOS는 Metal 타깃 완료 → CVPixelBuffer → AVAssetWriter 수신 성공 → 승인 순서다.
- 모델링/렌더 패널과 본/Rotate 기즈모를 켠 실제 File > Export video 입력 E2E를 수행한다. MOV/WebM을 전 구간 디코딩해 프레임 수·모든 PTS·프레임 간격·길이를 검사한다. 126 도약/147 착지 프레임의 실제 픽셀 차이와 오버레이 부재도 검사한다.

WebCodecs 타임스탬프·flush는 [W3C 명세](https://www.w3.org/TR/webcodecs/), WebM의 시간 단위와 프레임 길이는 [Matroska 요소 명세](https://www.matroska.org/technical/elements.html)를 기준으로 했다.
