# Lamp Left Forward — Reference Edit GPU 외형 및 MOV 검증

2026-12-06 KST. 기존 `animation-studio` 브랜치에서 작업했다. 원본 샷과 기존 결과물을 덮어쓰지 않았다.

## 전달 파일

- MOV: `/Users/seongjoo/Movies/Animation Studio/Lamp Left Forward/lamp-left-forward-metal-gpu-1080p24-288f.mov`
- H.264 MOV, 1920×1080, 24 fps, 288프레임, 12초, 596,296 bytes.
- MOV SHA-256: `d19cc71c8c111a0173a3f0a83e34d19fe6bb95670486187e85d54b2dffae2910`.
- 원본: `/Users/seongjoo/Movies/Animation Studio/Lamp Left Forward/lamp-left-forward.animation.json`.
- 원본 SHA-256: `9973484a8e80c47f4cacf547f76b384b9bfe4bc27f6d631b11648d15fb88592a`.
- 상세 근거: 저장소의 `deliverables/lamp-left-forward-gpu/`. MOV, CPU 비교 MOV, 웹 GPU WebM, 원본 복사본, JSON trace/metrics, 전체 디코드 로그 및 PNG를 보관했다. 생성물은 기존 `.gitignore` 정책에 따라 Git에 넣지 않았다.

## 누락 원인과 변경

작업 시작 시 `native/core/raytrace.cpp`, `native/core/rendering.cpp`, `native/tests/raytrace_test.cpp`에 CPU Reference Edit 변경이 미커밋 상태로 있었다. 이 변경은 `rendering.backgroundColor`, `groundColor`, `groundReflection`, `surfaceRanges`를 검증하고 CPU에서 읽지만 GPU `ray_packet`에는 전달하지 않았다. WGSL과 생성된 Metal은 배경 `(24,30,38)/255`, 바닥 `.43`, 반사 `.08`, 기본 물체 알베도를 하드코딩하고 있었다.

시작 당시 패치를 `preexisting-cpu-work.patch`로 보존하고, 해당 세 파일의 기존 변경만 먼저 `79a88b9`에 그대로 커밋했다. 삭제·reset·stash·브랜치 전환 없이 후속 변경을 별도 커밋했다.

Core의 `RayAppearance`가 CPU와 GPU 패킷 양쪽에서 같은 기본값과 설정을 해석한다. GPU 파라미터 vec4 16은 배경 RGB와 반사율, vec4 17은 바닥 RGB를 담는다. 기존 16개 샘플쌍과 앞선 파라미터 오프셋은 유지했다. 삼각형별 알베도는 기존 face padding을 사용하여 8-vec4 stride를 유지한다. 원래 삼각형 ID로 범위를 평가하므로 BVH 정렬 후에도 알베도가 맞고, 검정색 override와 텍스처 우선순위도 보존된다. 중복 범위는 CPU와 같이 첫 번째 일치가 우선한다.

`raytrace.wgsl`이 설정을 소비하며 `generate-ray-metal.py`가 같은 식의 MSL을 생성한다. 플랫폼 어댑터는 기존 업로드·dispatch·완료 대기·readback·인코딩 경로를 그대로 사용한다. 반사율은 물체를 맞힌 바닥 반사 광선에 적용되며, 미스와 원거리 fog 처리는 기존 CPU 의미를 유지한다.

원본 설정은 배경 `[.52,.62,.78]`, 바닥 `[.62,.67,.80]`, 반사율 `0`, 램프 삼각형 `0..2943` 알베도 `[.88,.87,.82]`, 문자 삼각형 `2944..27303` 알베도 `[.018,.020,.023]`이다. 이 값을 변경하지 않고 GPU backend만 실제 UI로 선택하여 출력했다.

## 유닛·Spec 및 실제 양 GPU

- CMake/CTest **15/15 통과**. 패킷 필드별 독립 변경, 과거 기본값, 반사율 범위/비유한 값 거부, BVH 정렬 후 알베도 ID 보존 포함.
- Core GPU 계약 **18케이스**를 CPU RGBA와 실제 Apple M1 Pro Metal, Chrome 158 Apple `metal-3` WebGPU에서 각각 비교했다. WebGPU `isFallbackAdapter=false`.
- 케이스 0–8: 기존 Solid/Textured/custom texture, ground/shadow/reflection off, point light/disabled light, 1/4/16 sampling 회귀.
- 케이스 9: 배경만 변경. 10: 바닥색만 변경. 11/12/13: 반사율 0/.5/1. 14: 알베도만 변경. 15: 실제 샷 외형 조합. 16: 과거 기본값 명시와 생략의 이미지 동일성. 17: 텍스처와 중복 알베도 범위의 우선순위.
- 케이스 9–14는 기본 이미지와 달라짐을 확인했고, 반사율 0은 반사 옵션 off와 동일했다. 설정별 패킷 변경은 자신의 슬롯만 바뀌고 geometry/light/texture는 유지됨을 확인했다.
- 양 GPU 모두 18케이스 최대 MAE **0.000257202/255**, 최대 채널 오차 **1**, 오차 10 초과 채널 **0**. 새 외형 케이스 9–17은 CPU와 RGB가 동일했다.
- Playwright GPU Spec **2/2 통과**: 실제 WGSL 계약 비교 및 GPU 실패 시 CPU fallback 없이 명시적 실패/샷 상태 복구.
- architecture **4/4**, export unit **3/3**, 생성 Metal stale check 통과. 네이티브 앱과 WASM을 모두 새로 빌드했다.

## 실제 샷 전체 출력과 이미지 비교

Metal GPU와 native CPU를 각각 원본 JSON의 바이트 동일 복사본으로 **288프레임 전체** 출력했다. 두 trace의 sourceFrame 1–288, 평가 camera/framing/meshProbe가 일치하고 각 프레임 완료를 확인했다. Metal은 `MTLCommandBufferStatusCompleted` 이후 readback을 사용한다. 결과 장치명은 **Apple M1 Pro**, Metal pipeline 초기화는 138.327 ms였다. GPU compute BVH traversal이며 전용 RT 코어 사용은 `false`다.

양 MOV를 끝까지 디코드하여 각 288프레임·1920×1080·24fps를 확인했다. 두 PTS 배열은 동일하고 `PTS=i/24` 오차는 **0초**였다. 전체 decoded RGB 비교 MAE는 **0.014016146/255**, 최대 채널 오차 **62**, 채널 오차 10 초과 픽셀의 최악 프레임 비율은 **0.0158179%**다.

인코딩 전 실제 source PNG 비교:

| 프레임 | Native CPU ↔ Metal MAE /255 | 최대 채널 오차 | 오차 >10 픽셀 |
|---|---:|---:|---:|
| 1 | 0.001688368 | 49 | 76 |
| 142 | 0.002094907 | 49 | 108 |
| 166 | 0.002061793 | 49 | 104 |
| 288 | 0.002024659 | 49 | 95 |

원본·비교 PNG와 8배 차영상의 시각 검토에서 차이는 문자/램프/그림자의 드문 경계 샘플에 국한됐다. 부동소수점 광선 경계 판정 및 MOV 손실 압축으로 완전한 bit 동일성은 없다. 배경·바닥·알베도가 통째로 달라지는 누락은 해소됐다.

Chrome WebGPU도 같은 원본 복사본으로 **1080p24 전체 288프레임 WebM**을 직접 출력했다. 오류 0, backend GPU 288프레임, nonfallback Apple Metal adapter, 원래 frame 1 복구를 확인했다. 전체 디코드 288 PTS의 최대 오차는 **0.333334 마이크로초**였다. 웹 GPU 인코딩 전 PNG와 native CPU의 MAE는 프레임 1/142/166/288에서 각각 **0.005957915 / 0.007142811 / 0.006758456 / 0.006927726**(255 스케일), 최대 채널 오차 97이다. 이 비교에는 WASM/native 카메라와 계산의 부동소수점 차이도 포함된다.

관측 export 완료 시간은 native GPU 21.842초, native CPU 133.537초, web GPU 98.532초다. CPU와 웹 GPU 실행이 겹쳤고 다른 테스트 및 앱이 열려 있었으므로 통제된 성능 벤치마크나 플랫폼 간 속도 비교로 해석하지 않는다.

## 재현과 근거 파일

```sh
cmake -S native -B /private/tmp/studio-gpu-comparison-cmake
cmake --build /private/tmp/studio-gpu-comparison-cmake -j4
ctest --test-dir /private/tmp/studio-gpu-comparison-cmake --output-on-failure
sh scripts/verify-ray-metal.sh
STUDIO_CHROME='chrome' STUDIO_TEST_URL='http://127.0.0.1:5191' npx playwright test tests/e2e/gpu-ray-contract.spec.mjs
```

내보내기/비교 스크립트에 `STUDIO_RAY_SOURCE`(원본 절대 경로), `STUDIO_RAY_ROOT='deliverables/lamp-left-forward-gpu'`, `STUDIO_RAY_NAME='lamp-left-forward'`를 주고 `benchmark-ray-native.mjs GPU 288`, `CPU 288`, `benchmark-ray-web.mjs GPU 288`, `compare-ray-videos.mjs native`를 순서대로 실행할 수 있다. 웹 테스트용 로컬 Vite 서버는 실행자가 직접 시작했다.

주요 증거: `ctest.log`, `metal-contract.log`, `webgpu-spec.log`, `acceptance.log`, `native-comparison.json`, `web-shot-verification.json`, `native-{cpu,gpu}-288/{proof.json,native-export-trace.json,lamp-left-forward.mov.decode.log}`, `web-gpu-288/{proof.json,chrome-system.json,full-decode.log}`. 원본 보존을 세 출력 입력 복사본과 종료 시 다시 검증했다.

기능별 커밋: `79a88b9` 기존 CPU 작업 보존, `d9982ce` 공용 Core/양 GPU 연결, `fe3a77e` CPU/실제 GPU 검증, `0ca92f8` 별도 샷 입력과 출력 검증 경로. 후속 문서 커밋은 이 보고서를 포함한다. 기존 `animation-studio` 브랜치에 fast-forward 가능한 커밋만 추가했다.
