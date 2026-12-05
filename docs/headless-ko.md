# UI 없는 CLI와 로컬 MCP

`studio-headless`는 기존 앱과 동일한 `studio_core` 정적 라이브러리, GLB 로더/스키닝, Document, 카메라 평가, CPU ray tracer를 호출한다. CLI와 MCP는 하나의 `Service`를 공유한다. 창, ImGui, Metal, 브라우저, 공개 서버 없이 실행된다. 기존 앱·샷·동작은 변경하지 않는다.

## 빌드와 이 컴퓨터의 실행 경로

```sh
cd '/Users/seongjoo/Desktop/portfolio/animation-studio-lamp'
npm run build:headless
npm run test:headless
```

CMake/C++20 및 cgltf 헤더가 필요하다. `CAD_CGLTF_DIR`로 헤더 디렉터리를 지정할 수 있으며 이 컴퓨터 기본값은 `/private/tmp/animation-cgltf`다. POSIX 파일/프로세스 어댑터는 macOS에서 검증했다. Windows 어댑터는 아직 없다. FFmpeg는 PNG 및 H.264 MOV 인코딩에만 사용하며 ray tracing은 C++ Core에서 수행한다. `--encoder`에는 신뢰하는 실행 파일의 경로를 전달한다. 이 컴퓨터에는 아래 경로로 실제 실행 파일을 보존했다. 바이너리와 결과물은 Git의 `release/`, `deliverables/` 제외 규칙을 따른다.

- CLI/MCP: `/Users/seongjoo/Desktop/portfolio/animation-studio-lamp/release/headless/studio-headless`
- 인코더: `/Users/seongjoo/Desktop/portfolio/animation-studio-lamp/release/headless/ffmpeg`
- 원본 복사본: `/Users/seongjoo/Desktop/portfolio/animation-studio-lamp/deliverables/headless/final/lamp-original.animation.json`
- CLI 최종 영상: `/Users/seongjoo/Desktop/portfolio/animation-studio-lamp/deliverables/headless/final/lamp-288-1080p.mov`

## CLI 사용 예시

다음은 실제 원본 복사본의 마지막 동작 키를 확인하는 명령이다. 모든 플래그 값과 JSON은 작은따옴표로 감싼다.

```sh
'/Users/seongjoo/Desktop/portfolio/animation-studio-lamp/release/headless/studio-headless' \
  --root '/Users/seongjoo/Desktop/portfolio/animation-studio-lamp/deliverables/headless/final' \
  --assets '/Users/seongjoo/Desktop/portfolio/animation-studio-lamp/public/assets/meshes' \
  --encoder '/Users/seongjoo/Desktop/portfolio/animation-studio-lamp/release/headless/ffmpeg' \
  --shot 'lamp-original.animation.json' cli info
```

출력은 JSON 한 줄이다. 성공은 `{"ok":true,"result":...}`와 종료 코드 0, 실패는 `{"ok":false,"error":{"code":"operation_failed","message":"..."}}`와 종료 코드 1이다. `--shot`으로 매번 파일을 열거나, `batch` 모드에서 JSONL 요청을 한 프로세스에 보낼 수 있다. `batch`는 각 요청 결과를 한 줄씩 쓰고 오류 뒤에도 다음 요청을 처리한다. 하나라도 실패하면 최종 종료 코드는 1이다. 저장 전 메모리 편집은 해당 프로세스에만 남는다.

위 명령의 `cli info` 부분을 다음처럼 바꿔 사용한다.

| 기능 | 명령 끝부분 |
| --- | --- |
| 프레임 288 평가 리그 | `cli rig '{"frame":288}'` |
| 카메라 및 카메라 키 | `cli cameras` |
| 리그·레이어·카메라 전체 트랙 | `cli tracks` |
| 프레임 PNG | `cli render_png '{"path":"frame-166.png","frame":166,"width":1920,"height":1080}'` |
| 포함 구간 MOV | `cli render_mov '{"path":"another-full-shot.mov","first":1,"last":288,"width":1920,"height":1080,"samples":4,"shadow_samples":4}'` |

키 생성→수정→다른 파일로 저장→재열기는 `batch`로 처리한다. 요청 파일을 만든 뒤 같은 공통 플래그에 `batch < requests.jsonl`을 붙인다. 같은 이름의 저장 파일이 이미 있으면 새 이름을 써야 한다.

```jsonl
{"tool":"open","arguments":{"path":"lamp-original.animation.json"}}
{"tool":"set_key","arguments":{"target":"rig","index":0,"channel":0,"frame":12,"value":0.125,"mode":"smooth"}}
{"tool":"set_key","arguments":{"target":"rig","index":0,"channel":0,"frame":12,"value":0.25,"mode":"linear"}}
{"tool":"set_key","arguments":{"target":"camera","index":0,"channel":6,"frame":12,"value":36}}
{"tool":"save","arguments":{"path":"edited-copy.animation.json"}}
{"tool":"open","arguments":{"path":"edited-copy.animation.json"}}
{"tool":"tracks","arguments":{}}
```

리그 채널 0..8은 TX/TY/TZ/RX/RY/RZ/SX/SY/SZ, 카메라 0..6은 TX/TY/TZ/RX/RY/RZ/초점거리(mm)다. `set_key`는 기본 리그 트랙 또는 카메라의 해당 프레임 키를 생성/교체한다. 레이어 설정은 보존하고 레이어 직접 편집은 지원하지 않는다. interpolation 기본은 linear, 선택은 linear/smooth/step/cubic이다. 기존 cubic 키의 접선은 Core upsert 규칙에 따라 보존된다.

## MCP 설정

다음 설정은 이 컴퓨터에서 그대로 실행할 수 있다. 프로젝트별 신뢰 루트를 고정한 로컬 stdio 프로세스이며 HTTP 수신 포트나 공개 배포가 없다.

```json
{
  "mcpServers": {
    "animation-studio": {
      "command": "/Users/seongjoo/Desktop/portfolio/animation-studio-lamp/release/headless/studio-headless",
      "args": [
        "--root", "/Users/seongjoo/Desktop/portfolio/animation-studio-lamp/deliverables/headless/final",
        "--assets", "/Users/seongjoo/Desktop/portfolio/animation-studio-lamp/public/assets/meshes",
        "--encoder", "/Users/seongjoo/Desktop/portfolio/animation-studio-lamp/release/headless/ffmpeg",
        "mcp"
      ]
    }
  }
}
```

클라이언트는 `initialize` 후 `notifications/initialized`, `tools/list`, `tools/call`을 호출한다. 도구는 open/info/rig/cameras/tracks/set_key/set_local_rule/save/render_png/render_mov 10개다. JSON Schema에 타입·필수 인자·범위·열거형·미지 인자 거부를 명시하고 런타임에서도 검사한다. JSON-RPC 오류는 parse -32700, invalid request -32600, method -32601, params -32602, 초기화 전 호출 -32002다. 실제 도구 작업 실패는 표준 `result.isError:true`와 text content로 전달한다. stdout은 newline-delimited JSON-RPC만 쓰며 인코더 진단은 stderr로 간다. 긴 MOV 호출은 클라이언트 요청 timeout을 충분히 설정해야 한다(검증 클라이언트는 30분).

MCP는 직렬 실행한다. 렌더 도중 취소/병렬 작업은 구현하지 않았다. SIGINT/SIGTERM으로 강제 종료하면 숨김 `.studio-*` 임시 파일이 남을 수 있으나 최종 이름으로 불완전 출력을 게시하지 않는다.

## 파일 경계와 저장

샷 입력/출력은 `--root` 내부로 제한한다. 상대 경로는 이 루트 기준이며 절대 경로도 루트 내부만 허용한다. canonical 경로로 `..`와 외부 symlink 탈출을 거부한다. 입력은 일반 파일 32 MiB 이하, JSONL 요청은 1 MiB 이하로 제한한다. GLB는 별도의 읽기 전용 `--assets` 루트에서 모델 식별자로 찾는다. 모델 이름의 경로 구분자는 거부한다.

저장/렌더 출력은 기존 파일과 symlink를 덮어쓰지 않는다. 출력 디렉터리 fd, O_EXCL/O_NOFOLLOW 임시 파일, fsync와 atomic linkat 게시를 사용한다. 오류 시 임시 출력은 제거한다. 셸 실행 없이 posix_spawn 인자 배열과 파이프로 인코딩하므로 파일명 속 `$()` 등은 문자 그대로 취급한다. 로컬 사용자와 그 사용자가 선택한 루트/에셋/인코더를 신뢰하는 모델이다. 같은 사용자가 작업 중 상위 디렉터리를 교체하는 적대적 다중 사용자 파일시스템 격리는 범위 밖이다.

## 288프레임과 후반 홀드

원본 샷은 1..288, 24fps, 12초다. `lastRigKey=288`은 마지막 저장 키이며 `lastRigActionKey=240`은 값 변화가 끝나는 마지막 구간의 끝 키다. 동일 값 cubic 구간이라도 접선이 0이 아니면 동작 구간으로 계산한다. `rig`의 240과 288 평가 결과가 일치하므로 후반 리그 홀드는 실제 저작 내용이다. `lastCameraActionKey=288`이므로 후반에도 카메라 변화는 남는다. 이 메타데이터는 키 기반 판정이며 IK/constraints 등 절차적 동작의 마지막 시점을 일반적으로 추론하는 도구는 아니다.

MOV는 요청 구간 양 끝을 포함하며 매 프레임을 순서대로 Core에서 평가한다. 타임스탬프는 소스 순번/fps로 고정된다. RGBA를 H.264 yuv420p로 인코딩하므로 디코드 픽셀은 PNG와 손실 압축 오차가 있고, 같은 설정의 CLI/MCP PNG는 완전히 일치한다. MOV는 파이프 출력이 가능한 fragmented QuickTime 컨테이너다. 오디오는 없다. 기본 크기는 1920x1080, 샘플/그림자 샘플은 각각 4이며 MOV 크기는 짝수여야 한다.

## 재현 검증

```sh
npm install --prefix '/private/tmp/studio-headless-mcp-sdk' '@modelcontextprotocol/sdk@1.32.2'
FFMPEG='/Users/seongjoo/Desktop/portfolio/animation-studio-lamp/release/headless/ffmpeg' npm run verify:headless
```

공식 SDK Client/StdioClientTransport로 실제 MCP 프로세스를 구동한다. 원본 복사본에 키 생성/수정, 저장/재열기, 스키마 오류, 경로 탈출, 덮어쓰기 거부, PNG 바이트 일치, CLI와 MCP의 288프레임 MOV 디코드/PTS/마지막 픽셀 일치, 원본 SHA 보존을 확인한다. SDK 설치 위치는 `MCP_SDK_DIR`, 출력은 `HEADLESS_OUTPUT`, 인코더는 `FFMPEG`로 지정한다. 각 검증은 새 출력 디렉터리를 만든다. 최종 1080p 검증은 `node scripts/verify-headless-final.mjs`로 실행한다.
