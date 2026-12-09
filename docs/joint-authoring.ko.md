# Joint 생성과 위치 편집

`Create > Joint...` 또는 `Rigging > Create Joint...`로 시작한다. macOS에서는 시스템 메뉴를 사용한다. 기존 Original 아이콘과 통합 툴바는 유지한다.

1. **Parent**에서 `Root (no parent)` 또는 부모 Joint를 선택한다. 최초 값은 Outliner에서 선택한 Joint이다.
2. **World rest coordinates**를 켜면 월드 rest 좌표, 끄면 부모의 rest 로컬 좌표이다. 부모가 회전·스케일된 경우에도 변환한다.
3. **Position XYZ**를 입력하거나 뷰포트를 클릭해 미리보기를 배치한다. 클릭은 현재 미리보기 깊이의 월드 XY 평면을 사용한다. 깊이는 Z 수치로 바꾼다. 미리보기는 부모의 현재 애니메이션 pose를 반영한다.
4. **Create at position**으로 생성한다. 새 Joint가 선택된다. **Continue as child chain**을 켜면 방금 만든 Joint를 다음 부모로 사용한다. **Finish creating (Esc)** 또는 Esc로 끝낸다. 입력 중 Esc는 먼저 텍스트 편집을 취소하므로 한 번 더 누를 수 있다.
5. 생성 뒤 Rig 패널의 **Selected Joint / Rest**에서 좌표계를 고르고 **Rest position X / Y / Z**를 입력한 뒤 Enter를 누른다. 한 번의 확정은 Undo 한 단계이다.
6. 애니메이션 이동은 **W / Move** 축 드래그 또는 **Channel Box > Translate X/Y/Z**를 사용하고 **Record pose key**로 기록한다. 이 값은 rest 위치와 별개이다.
7. 미기록 pose가 있으면 rest 편집을 막는다. Channel Box에서 기록하거나 **Revert unrecorded pose**로 되돌린 뒤 진행한다. rest 편집에는 pose 채널 잠금이 적용되지 않으며, 잠금은 애니메이션 채널에 적용된다.
8. **File > Save project**로 저장한다. 새 Joint, 부모, bind, 가져온 inverse bind 보정은 프로젝트에 저장되며 Undo/Redo와 재열기를 지원한다.

rest 이동은 자식 서브트리를 이동시킨다. 기존 계층, 키, 레이어, 스킨 가중치를 보존하지만 새 pivot 주변의 애니메이션 결과는 바뀔 수 있다. 새 Joint는 가중치가 없으므로 기존 메시를 자동으로 변형하지 않는다. 자동 웨이트, rest 전용 뷰포트 gizmo, 임의 평면 클릭 배치는 현재 제공하지 않는다.

웹 Detach는 페이지 안 이동 창이며 macOS Detach는 독립 OS 창이다. 두 창은 같은 문서를 편집한다. Settings의 테마·강조색·배율은 샷 파일과 별도로 기기에 저장한다.

## 검증

Core: `cmake -S native -B /private/tmp/studio-joint-cmake -DCGLTF_INCLUDE_DIR=/private/tmp/animation-cgltf`, 빌드 후 `ctest --test-dir /private/tmp/studio-joint-cmake --output-on-failure`.

macOS 실화면: 실행 중 앱을 먼저 보호·종료한 뒤 `STUDIO_JOINT_AUDIT=<출력 폴더>` 환경으로 앱을 실행한다. 이 opt-in 검사는 실제 ImGui 포인터·키보드 큐, 별도 복구 파일과 테스트 설정 저장소를 사용한다. 동시 앱을 실행하지 않는다.

웹 실화면: 실행 중인 Orca 페이지를 대상으로 `node scripts/audit-editor-web.mjs <browserPageId>`를 실행한다. 이 캡처 스크립트는 감사용 페이지에 저장한 Joint 프로젝트를 요구한다. 실제 키보드 입력과 클릭은 별도로 확인하고 캡처 결과를 직접 열어 검토한다.
