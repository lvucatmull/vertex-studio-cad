# 기능 패널 배치와 환경설정

## 사용 방법

기능 메뉴에서 Modeling Toolkit, Rig / Constraints / Layers, Render Settings, Texture Assets, Lights, Camera Attributes, Shot Review, Import Options 또는 Settings를 열면 오른쪽 기능 패널에 표시된다. 여러 기능을 열어 두었을 때 패널 위 선택 상자로 전환한다. 기능별 `Detach`는 창으로 분리하고 `Dock Right`는 오른쪽으로 되돌린다. `Close`와 제목 표시줄 닫기 모두 기능을 닫으며 같은 메뉴로 다시 열면 마지막 분리 여부를 유지한다.

macOS의 분리는 별도 `NSWindow`와 `MTKView`, 독립 ImGui 입력·렌더링 컨텍스트를 가진 실제 OS 창이다. 주 창과 같은 Engine/Editor를 사용하므로 샷 복제나 메시지 기반 상태 복사가 없다. OS 제목 표시줄의 이동·크기 조절·닫기를 사용할 수 있다. 오른쪽에 다시 붙일 때 주 창의 시스템 메뉴와 한 줄 통합 툴바를 유지한다.

웹에서는 단일 WebGPU 캔버스 안의 이동·크기 조절 가능한 ImGui 창으로 분리한다. 브라우저 팝업으로 독립 OS 창을 제공하지는 않는다. 별도 브라우저 창에 WebGPU 표면·입력·WASM 실행 상태를 공유하는 기반이 없으므로 새 팝업에 편집기를 복제하는 방식은 사용하지 않았다. 패널에 이 제약을 표시하며 `Dock Right`로 즉시 복귀할 수 있다.

Tool Box, Outliner, Channel Box, Tool Settings, Timeline은 기존 기본 작업 영역과 표시/숨기기 메뉴를 유지한다. 위의 기능 패널이 오른쪽을 사용할 때 Channel Box/Tool Settings 자리와 전환되며, 기능 패널을 닫거나 분리하면 기본 Inspector가 다시 나타난다.

## 설정

macOS: 앱 메뉴의 `Settings...`, `⌘,`. 웹: `Window > Settings...`.

| 설정 | 실제 적용 |
| --- | --- |
| Dark / Light / System | 공용 ImGui UI와 macOS 창 모양. System은 AppKit 또는 `prefers-color-scheme`를 읽는다. 장면 자체의 조명/색은 바꾸지 않는다. |
| UI size | 글자와 컨트롤 여백/간격의 배율, 0.80–1.35 |
| Font scale | 글꼴 추가 배율, 0.80–1.50 |
| Accent | Gold / Blue / Green / Purple의 선택·체크·슬라이더 강조색 |
| Right panel width | 320–620px. 작은 화면에서는 사용 가능한 폭으로 제한한다. |
| Reset panel layout | 기능 창 배치·열림 상태·기본 패널 표시를 초기화하고 설정 화면을 유지 |
| Restore defaults | 모양·배율·강조색과 배치를 모두 기본값으로 복원 |

변경은 즉시 적용되며 분리 창에도 반영된다. 입력값은 범위와 유한값을 검사하고, 손상된 배치나 형식 오류는 전체 적용을 거절한다. 저장 실패는 상태 메시지로 알린다. 화면 크기/모니터 구성이 바뀌어도 복원 창이 접근 불가능한 위치에 남지 않도록 제한한다.

## 저장과 편집 상태

환경설정 버전 1은 각 기능의 열림·분리 여부, 창 위치·크기, 활성 오른쪽 패널, 기본 패널 표시, 모양 설정을 저장한다. macOS는 사용자 `NSUserDefaults`, 웹은 현재 origin의 `localStorage` 키 `studio-workspace-preferences-v1`를 사용한다. 샷 JSON, 샷 Undo 기록, 복구 파일과는 별개다. OS 창 종료와 앱 전체 종료를 구분하므로 앱 종료가 분리 창의 열림 상태를 지워 버리지 않는다.

배치 이동은 샷을 다시 로드하거나 샷 명령을 만들지 않는다. 편집 트랜잭션 중 패널 이동을 막아 진행 중인 드래그를 중간에 끊지 않는다. 통합 테스트에서 발견한 기존 `renderSettings`/`lights` 명령의 미기록 포즈 소실도 수정했다. 렌더·조명 변경 뒤에도 초안과 Undo/Redo가 유지된다.

## 재현 가능한 검증

```sh
npm run build:desktop
npm run build:native
npm run test:workspace
node scripts/verify-workspace-native.mjs
STUDIO_TEST_URL=http://127.0.0.1:5186 npx playwright test tests/e2e/workspace.spec.mjs tests/e2e/modeling-rendering.spec.mjs tests/e2e/multiclip.spec.mjs
```

네이티브 검증기는 실행 중인 Animation Studio가 있으면 새 인스턴스를 만들지 않고 중단한다. 테스트용 사용자 설정 suite와 복구 파일을 사용하고, 첫 프로세스가 종료된 다음 두 번째 프로세스로 저장·복원을 검증한다. 실제 NSMenu 항목과 ImGui 포인터 입력을 사용하며, 실제 Metal 출력 화면을 저장한다. 테스트 결과와 선별 화면은 `docs/evidence/workspace/`에 둔다.

## 결과와 실제 화면

네이티브 통합 검증은 실제 메뉴 열기, 오른쪽 위치, Detach/Dock Right 클릭, 서로 다른 NSWindow, 분리 창에서 샷 변경, 미기록 포즈 유지, 닫기·재열기, OS 닫기·재열기, `⌘,`, 시스템 메뉴/통합 툴바 유지, 텍스처 분리·재도킹을 확인한다. 별도 프로세스 재실행으로 테마·배율·분리 창·열린 패널 복원을 검증하고 실제 기본값 복원 버튼을 누른다. [네이티브 근거](evidence/workspace/native-proof.json), [재실행 근거](evidence/workspace/native-restore-proof.json).

실제 OS 창은 Orca Computer Use로도 관찰했다. `Render Settings`라는 독립 standard window와 운영체제 닫기·확대·최소화 버튼이 확인된다. [OS 창 관찰](evidence/workspace/native-os-window.json).

![macOS 독립 OS 창](evidence/workspace/native-os-window.png)

![macOS 오른쪽 도킹](evidence/workspace/native-docked.png)

![macOS 밝은 모양 설정](evidence/workspace/native-settings-light.png)

![macOS 분리 창의 밝은 테마](evidence/workspace/native-detached-light.png)

![macOS 텍스처 재도킹 후 이미지 유지](evidence/workspace/native-texture-redocked.png)

웹 검증은 같은 메뉴·컨트롤을 실제 포인터와 키보드로 조작한다. 잘못된 배치는 원자적으로 거절하며, 새로고침 뒤 정확한 환경설정 복원, 기본값 복원, 브라우저의 light/dark 시스템 모드 변경을 확인한다. [웹 근거](evidence/workspace/web-proof.json).

![웹 오른쪽 도킹](evidence/workspace/web-docked.png)

![웹 분리 패널과 플랫폼 제약 안내](evidence/workspace/web-detached.png)

![웹 모양 설정과 분리 패널](evidence/workspace/web-settings-light.png)

![웹 재시작 후 모양과 배치 복원](evidence/workspace/web-restored.png)

코어 회귀는 렌더·조명 변경의 초안 유지, 한 번의 Undo/Redo와 잘못된 값의 원자적 거절을 확인한다. 기존 코어·플랫폼 경계·영상/명령 브리지·Sites 검사도 실행한다. 전체 명령과 결과는 [검증 로그](evidence/workspace/validation.txt)에 정리한다. 소스와 증거는 기존 게시 방식에 따라 `animation-studio`에만 커밋·push하며, CAD `main`에는 변경을 보내지 않는다.
