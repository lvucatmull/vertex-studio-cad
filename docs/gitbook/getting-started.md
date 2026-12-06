# 시작과 작업 공간

소스 빌드는 Node.js와 npm, CMake, C++20 컴파일러가 필요합니다. macOS 앱은 Xcode Command Line Tools와 Cocoa/Metal/AVFoundation을 사용합니다. WASM은 Emscripten과 Dawn WebGPU 포트를 사용합니다.

```sh
npm ci
npm run build:all
npm run preview:production
```

기본 빌드 도구 경로는 `/private/tmp/animation-emsdk`, `/private/tmp/animation-imgui`, `/private/tmp/animation-cgltf`입니다. 다른 설치 경로는 `CAD_EMSDK_DIR`, `CAD_IMGUI_DIR`, `CAD_CGLTF_DIR`로 설정합니다. Dear ImGui는 저장소 빌드 스크립트와 맞는 1.92 계열의 텍스처 API가 필요합니다. 소스 저장소에는 이 도구들의 설치본·캐시를 포함하지 않습니다.

웹 배포 파일은 `dist/client/`, macOS 앱은 `release/Animation Studio Native.app`에 생성됩니다. 완성된 앱은 서버나 인터넷 연결 없이 실행됩니다. 브라우저는 WebGPU를 지원해야 합니다. 로컬 서버 주소는 실행 명령이 출력하는 주소를 확인하세요.

| 메뉴 | 실제 지원 명령 |
|---|---|
| File | New shot, Open project..., Import..., Import Options..., Save project, Restore recovery, Export video... |
| Edit | Undo, Redo, Select, Move, Rotate, Scale |
| Modeling | Modeling Toolkit |
| Rigging | Rig / Constraints / Layers, Show rig |
| Animation | Play/Pause, Set pose key, Graph Editor |
| Examples | Wave example |
| Rendering | Render Settings, Texture Assets, Lights |
| Window | 패널 표시 전환, Restore workspace |

도구는 Q/W/E/R, 실행 취소는 Cmd/Ctrl+Z, 다시 실행은 Cmd/Ctrl+Shift+Z, 재생은 Space입니다. 텍스트 입력 중에는 도구 단축키를 적용하지 않습니다. 드래그 거래 중에는 다른 파일 작업과 Undo를 잠급니다.

툴박스는 변환 도구와 Modeling Toolkit 진입점, Outliner는 리그 계층, Channel Box는 TRS 채널, Tool Settings는 축 방향과 스냅, Timeline은 키·구간·곡선을 담당합니다. 패널을 닫았다면 Window에서 다시 켜세요. `Window > Restore workspace`는 기본 패널을 복구하고 떠 있는 제작 패널을 닫습니다. 편집 중 거래는 취소하며 문서의 확정된 편집을 초기화하지 않습니다.
