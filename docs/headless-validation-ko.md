# 헤드리스 수용 조건과 검증 결과

2026-12-06, macOS 26 / Apple M1 Pro, `animation-studio` 브랜치.

| 수용 조건 | 실제 검증 |
| --- | --- |
| UI 없는 실행 | 독립 C++ executable, ImGui/Metal/Cocoa 의존 없이 CLI와 stdio MCP 실행 |
| 같은 코어 | CMake `studio_core`를 앱과 공유, 같은 Document/camera/AssetData/raytrace 호출 |
| 샷 정보 | 1..288, 24fps, 마지막 리그 키 288, 리그 동작 키 240, 카메라 동작 키 288 |
| 리그·카메라·트랙 | CLI 및 공식 MCP SDK에서 구조/곡선 조회, 리그의 지정 프레임 local/world 평가 |
| 키 생성·수정 | 리그 f12 값 0.125 생성 후 0.25 교체, 카메라 초점거리 키 36 생성 |
| 다른 파일 저장·재열기 | CLI/MCP 각각 별도 편집 복사본 저장 후 실제 재열기 및 키 검증 |
| 동일 프레임 | 320x180 f166와 1920x1080 f288의 CLI/MCP PNG 바이트 완전 일치 |
| 포함 구간 MOV | CLI/MCP 각각 1..288, 320x180, 24fps MOV를 전부 디코드, 모든 PTS와 최종 픽셀 일치 |
| 최종 고품질 CLI MOV | 별도 `lamp-288-1080p.mov`, 실제 1920x1080, 4 samples/4 shadow samples, Core CPU ray tracer |
| 잘림 방지 | 288프레임 전체 디코드, PTS 0..287/24, time base 1/12288, duration 12초, 소스 f288 PNG와 마지막 디코드 프레임 비교 |
| 후반 홀드 | Core 리그 평가 f240..288 전부 동일, 카메라의 동작 마지막 키는 288 |
| 마지막 프레임 압축 오차 | RGB 절대오차 평균 0.4436715535/255; PNG 대비 손실 H.264/yuv420p 변환 오차 |
| 원본 보존 | 원본 샷 SHA256 `e18750ae0c8d90c1882c2646347745781012cbe3db1a45b1c80eb98c423d679c` 유지, 기존 앱과 기존 영상 보존 |
| 안전한 파일 처리 | 경로 탈출/외부 symlink/기존 파일 저장 거부, 셸 문자 파일명, 인코더 실패 시 최종·임시 파일 정리 통과 |
| MCP 표준 동작 | 공식 SDK 연결 및 initialize/list/call, notification 무응답, parse/request/method/params 오류, 초기화 전 호출 거부, tool isError 통과 |

최종 MOV SHA256: `11080cbdc53b1ea104fa608c6d19c8d777f8b97b83bada2d2bbe5cf897ad77db`.

## 회귀

- CMake/CTest: core, timing, curves, tweener, character, graphics, panels, modeling, rendering, export, camera, lamp, raytrace **13/13 통과**.
- Node headless lifecycle/state rollback/path/encoder: **4/4 통과**.
- Architecture **4/4**, command bridge/webm **3/3**, Sites **4/4 통과**.
- Playwright lamp-camera 2개, raytrace 1개, runtime-startup 1개 **4/4 통과**. 기존 production 자산을 별도 5192 포트에서 제공. 최초 5184는 다른 오래된 서버를 가리켜 실패했고, 별도 production 서버로 수정했다. 인코더 PATH 누락은 명시적 FFMPEG 절대경로로 해결했다.
- macOS 네이티브 `verify-native.mjs` 통과: Move/Rotate/Scale 각 3축, Undo, ring interaction, 저장·열기, 기존 1280x720/288프레임 MOV. 별도 `deliverables/headless-native-regression` 사용.
- 테스트가 재생성한 기존 추적 스크린샷/증거/영상은 원래 Git 내용으로 복구했다.

## 증거와 재현

[CLI 1080p MOV](../deliverables/headless/final/lamp-288-1080p.mov) · [288 PTS와 SHA 포함 결과](../deliverables/headless/final/final-proof.json) · [전 프레임 디코드 로그](../deliverables/headless/final/decode-all-frames.log) · [최종 디코드 PNG](../deliverables/headless/final/decoded-288-1080p.png) · [실제 렌더 명령](../deliverables/headless/final/render-command.txt).

[공식 MCP SDK 1.32.2 E2E 결과](../deliverables/headless/e2e/proof.json) · [실제 MCP 호출 기록](../deliverables/headless/e2e/mcp-transcript.json) · [CLI 288프레임 E2E MOV](../deliverables/headless/e2e/cli-288.mov) · [MCP 288프레임 E2E MOV](../deliverables/headless/e2e/mcp-288.mov) · [CLI/MCP 설정과 한국어 예제](headless-ko.md) · [복사 가능한 설정 JSON](mcp-animation-studio.example.json).

검증은 기존 램프 샷의 복사본으로 수행했다. 로컬 신뢰 환경에서의 직렬 작업만 지원하며 다중 사용자 격리, 렌더 중 취소, 공개 서버, 다른 플랫폼 어댑터는 추가 작업이다. `lastRigActionKey`는 키 구간 기준이므로 일반적인 절차적 IK/constraint 동작의 종료를 추론한다고 주장하지 않는다.
