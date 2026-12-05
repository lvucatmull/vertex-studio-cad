# 구조·검증·실제 한계

| 경계 | 역할 |
|---|---|
| native/core | 문서, 원자적 명령, Undo, 애니메이션, IK/제약/레이어, 스키닝, 렌더 데이터, 광원·BVH 차폐 계산 |
| native/assets | GLB 원형상·UV·관절·스킨 로드와 편집 형상 변형 |
| native/editor | 공용 Dear ImGui 메뉴·패널·입력·뷰포트·텍스처 요청 |
| platform/web | WASM/WebGPU, 브라우저 파일·PNG·복구·영상 어댑터 |
| platform/macos | Cocoa/Metal, 네이티브 파일·PNG·복구·AVFoundation 어댑터 |

텍스처는 ImGui의 텍스처 요청으로 전달하고 각 WebGPU/Metal 백엔드가 GPU 자원을 만듭니다. 코어는 ImGui·Cocoa·WebGPU SDK에 의존하지 않습니다. 런타임 메시를 JavaScript로 복사하지 않습니다. PNG 가져오기는 플랫폼 이미지 디코딩 결과를 경계에서 문서 명령으로 전달합니다.

```sh
cmake -S native -B /private/tmp/studio-tests
cmake --build /private/tmp/studio-tests -j4
ctest --test-dir /private/tmp/studio-tests --output-on-failure
npm run test:architecture
npm run test:e2e -- large-project.spec.mjs scene-export.spec.mjs
node scripts/verify-menu-native.mjs
FFMPEG=ffmpeg npm run test:scene
npm run test:export
```

영상 디코딩 검증에는 FFmpeg가 필요하며 FFMPEG 환경 변수로 실행 경로를 지정할 수 있습니다. 앱의 MOV/WebM 출력 자체는 FFmpeg를 사용하지 않습니다. 웹 E2E는 로컬 서버가 실행 중인 상태에서 사용하며 기본 포트는 Playwright 설정을 확인합니다. macOS 메뉴 검사는 웹 E2E가 생성한 `deliverables/modeling-rendering/rendered.animation.json`을 오프라인 앱에 전달합니다. 원래 애니메이션·축·타이밍·Tweener·IK·제약·레이어 검사도 함께 유지합니다.

코어 테스트는 입력 원자성·경계값·저장 호환·Undo/Redo·거래 취소·여러 광원 기여·방향광/점광원 가시성을 검사합니다. UI 검사는 메뉴 클릭, 정점 드래그 중간 형상, PNG 가져오기와 오류 보존, 두 광원 종류의 드래그 중 실제 차폐 마스크 이동, release 연속성, 저장·재열기 및 영상을 검사합니다. 검증 보고서는 저장소의 `deliverables/modeling-rendering/VALIDATION.ko.md`에 있습니다.

기능 범위는 이 설명서에 적은 제작 흐름까지입니다. 범용 메시 토폴로지 편집, 임의 CAD/GLB import, 전체 Maya 호환, PBR/전역 조명, 애니메이션 리타기팅, 네트워크 협업 기능은 포함하지 않습니다. 원래 CAD 커널은 별도 경로에 보존되어 있으며 완전한 OCCT급 B-Rep 커널로 설명하지 않습니다.

고정 프레임 출력 순서는 플랫폼 없는 `ExportSequence`가 관리합니다. GPU 렌더가 완료되고 인코더가 프레임을 수신한 뒤에만 진행합니다. macOS는 별도 Metal 타깃/AVFoundation, 웹은 별도 WebGPU surface/WebCodecs를 사용합니다. 편집기 픽셀을 잘라 출력하지 않습니다.
