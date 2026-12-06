# 소규모 캐릭터 애니메이터 출시 판단

조사일 2026-12-06 KST. 대상은 외부 캐릭터 → 짧은 샷 제작 → Blender 납품이다. CAD/범용 DCC 대체나 시장 규모 추정이 아니다. 공식 기능 문서와 공개 문제 사례를 실제 코드·실행 증거에 대조했다. 사용자 인터뷰, 유료 전환, 사용성 실험을 수행한 것으로 해석하면 안 된다.

## 시장·작업 근거

- Maya [Import Options](https://help.autodesk.com/cloudhelp/2023/ENU/Maya-Animation/files/GUID-37B31221-7BBC-40DA-AB33-47C333EF4E14.htm)는 기존/가져온 시간 범위와 적용 정책을 구분한다. [Time Slider](https://help.autodesk.com/cloudhelp/2024/ENU/Maya-Basics/files/GUID-827ED8CD-C6AA-4495-8B5E-2FC98C8D49EE.htm)와 [Visualize](https://help.autodesk.com/cloudhelp/2022/ENU/Maya-Animation/files/GUID-8363B4BF-6BD6-4385-ABCD-6293DBDB1B2E.htm)는 타이밍 북마크와 고스트를 작업 문맥에 둔다. 결론: 원래 샷을 지키는 Import, 프레임 단위 검토, 익숙한 키/그래프는 유지한다. Maya 자체 실행·MA/MB/FBX 호환 검증은 하지 않았다.
- Blender [공식 glTF 문서 소스](https://github.com/KhronosGroup/glTF-Blender-IO/blob/main/docs/blender_docs/scene_gltf2.rst)는 스킨·키 애니메이션과 형식별 제약을 다룬다. [Markers](https://docs.blender.org/manual/en/latest/animation/markers.html)는 중요한 사건의 이름과 정수 프레임을, [Motion Paths](https://docs.blender.org/manual/en/latest/animation/motion_paths.html)는 시간별 관절 위치를 다룬다. 결론: Blender를 납품 검증기로 두고 이름 마커·시각적 포즈 검토를 보강한다. latest 문서는 움직이는 대상이며 이번 실실행 버전은 4.5.1 LTS다.
- Cascadeur [GLB/GLTF/VRM Import](https://cascadeur.com/help/category/282)는 모델/씬/애니메이션과 선택 대상 프리셋을 구분한다. [Ghosts](https://cascadeur.com/help/tools/animation_tools/ghosts)는 전후 포즈의 실루엣으로 간격을 검토한다. [FBX/DAE Export](https://cascadeur.com/help/getting_started/export_fbxdae)는 모델/애니메이션/씬 목적을 나눈다. 따라서 외부 캐릭터 수용을 P0, 검토를 P1로 정했다. FAQ의 GLB 미지원 문구는 별도 전용 import 문서와 상충하므로 최신 지원을 FAQ 한 페이지만으로 단정하지 않았다. Cascadeur 앱 직접 실행은 하지 않았다.

공개 사용자 문제는 빈도·시장 점유율이 아니라 검증 항목의 근거다.

| 공개 사례 | 관찰과 이 제품의 대응 |
|---|---|
| [Blender glTF #2610](https://github.com/KhronosGroup/glTF-Blender-IO/issues/2610) | Blender 안에서는 정상인 애니메이션이 glTF에서 깨진다는 공개 보고. 구조 검증 외에 프레임별 실제 Blender 변형 비교를 수행한다. 일반적인 Blender 결함으로 확대하지 않는다. |
| [Maya FBX scale inheritance](https://forums.autodesk.com/t5/maya-animation-and-rigging-forum/error-when-importing-fbx-rig/td-p/9564880) | 리그 가져오기 시 스케일 상속 차이 사례. 조인트 이름/Euler 숫자보다 행렬·변형을 검사하고 shear/reflection 편집 제한을 명시한다. |
| [Cascadeur rest pose](https://www.reddit.com/r/Cascadeur/comments/1duc2jv/is_there_a_way_to_manage_the_rest_pose/) | rest pose가 다른 애니메이션의 적용 문제. 같은 계층 이름만으로 리타게팅 성공을 주장하지 않고 원본 mesh+skin+clip을 함께 수용한다. |
| [Cascadeur control rig 왕복](https://www.reddit.com/r/Cascadeur/comments/1v2xd4o/cascadeur_breaks_models_on_export/) | 납품 후 원래 control rig·shape key·재질을 함께 유지하고 싶다는 사례. 현재 GLB의 baked skeleton 납품과 원본 컨트롤 리그 복원을 구분한다. |

## 현 기능의 처리

| 분류 | 결정 | 이유/검증 |
|---|---|---|
| 유지 | File Import/Open/Save/Recovery/GLB/MOV/WebM, Outliner, TRS, 키/그래프, 범위, 레이어, IK/제약, 카메라 | 외부 자산부터 샷·납품까지 직접 쓰인다. 기존 샷/정적 소품 회귀를 보존한다. |
| 기본 화면 축소 | Tool Settings 패널 기본 숨김. Window → Tool Settings 및 Restore workspace로 복구 | 채널 편집과 뷰포트 공간 확보. 기능 삭제 없음. Modeling/Rendering/Rigging의 기존 메뉴도 보존한다. |
| 이번 P0 구현 | 자체 포함 GLB 스킨/조인트/IBM/4 weight + 단일 소스 TRS clip, 편집/저장/reopen/reexport | 이전 importer는 모든 skin/animation을 거부했다. 단순 고스트만 추가하면 외부 캐릭터의 작업 시작 자체가 막힌다. |
| 이번 P1 구현 | 이름 마커, 탐색·삭제, 저장·Undo/Redo; 전후 프레임 skeleton pose ghost | 착지/응시 지점을 다시 찾기와 관절 간격 비교. 실루엣 mesh 고스트와는 다르다. |
| 후순위 | 전체 메시 실루엣 고스트, motion trail, 다중 clip 선택/배치, retargeting, 기존 Blender control rig로 복원 | 복잡성·성능·계층 매핑 검증이 더 필요하다. skeleton ghost로 실루엣 검토까지 된다고 주장하지 않는다. |
| 누락/제약 | 텍스처/모프/외부 GLTF/압축 확장, FBX/MA/MB, 애니메이션 전용 타깃 매핑 | 실제 구매 캐릭터 상당수의 재질·얼굴·컨트롤 리그 흐름은 아직 범위 밖이다. 일반 캐릭터용 정식 출시의 차단 요인이다. |

## 가져오기 계약과 손실

File → Import는 현재 샷에 자산을 추가한다. 기존 키·FPS·길이·카메라·현재 프레임을 보존한다. 클립은 현재 샷 FPS로 t=(frame−1)/fps에서 정수 프레임 샘플링하고, 프레임 1부터 별도 가져온 조인트 채널에 넣는다. LINEAR 위치/스케일, shortest-arc quaternion 회전, STEP, CUBICSPLINE을 샘플링하지만 결과 편집 채널은 integer-frame LINEAR다. 원본 곡선/접선, subframe 동일성, 소스 IK/control rig는 보존하지 않는다. 클립 길이가 현재 샷을 넘으면 샷을 먼저 늘리라는 오류를 내며 자동 절단하지 않는다. 파일당 한 clip만 수용하며 다중 clip은 설명 후 거부한다.

활성 scene의 비조인트 부모 transform까지 부모 우선 순서로 포함한다. 메시 world로 정점·법선을 변환하고 `IBM * inverse(meshWorld)`를 저장해 Core skin 계산과 재수출에 사용한다. IBM은 정적 rest transform의 역행렬로 덮어쓰지 않는다. 여러 skin이 같은 joint에 다른 inverse bind를 요구하면 거부한다. node별 parent/bind/IBM·정점 owner/weight·샘플 채널을 프로젝트 JSON에 포함한다. 원본 파일 이동 후에도 재열기가 된다. 편집은 기존 TRS/키/레이어를 사용한다. 최대 8MB, 65,536 expanded 정점, 모델 32개, 자산당 transform node 256개, influence 4개다. 캐릭터 다수를 위한 성능 한도가 검증된 것은 아니다.

불투명 base-color factor만 기본 수용한다. PBR factor가 있으면 기본 거부하며 Import Options → Convert PBR factors to matte를 명시적으로 켜면 metallic/roughness를 무광으로 바꾸고 변환 안내와 프로젝트 기록을 남긴다. 텍스처·투명·발광·정점 색은 계속 거부한다. 음수/특이/표현 불가 scale/shear를 조용히 왜곡하지 않는다. 이름 충돌은 자산 prefix에 suffix를 붙이며 각 가져온 node는 인덱스로 구분한다.

검토 마커는 샷 JSON에 포함하고 128개를 제한한다. 고스트는 과거 파랑·미래 초록의 스켈레톤만, 정지 상태에서 두 포즈를 평가하며 default off다. draft는 제외하고 기존 IK/제약/레이어 최종 평가를 사용한다. 문서·히스토리를 바꾸지 않고 렌더/GLB에 섞지 않는다. UI 샘플링은 geometry나 undo 전체를 복사하지 않는다.

## 출시 차단과 다음 조건

1. **일반 배포 차단:** 현재 build script는 `codesign --sign -`다. 실제 codesign은 ad-hoc, 실제 `spctl --assess --type execute`는 rejected다. Developer ID·hardened runtime·notarization·staple·깨끗한 별도 Mac에서 설치/제거/업데이트가 필요하다. 이번 작업은 계정 자격이나 인증서를 만들지 않았다.
2. **파일 복구 차단:** native recovery/before-open backup 경로는 존재하고 새 기능의 저장/reopen을 검증했다. crash 중 write·디스크 가득 참·전원 손실·복구 파일 손상·이전 버전 downgrade는 이번 실험에서 증명하지 않았다. GLB atomic write의 기존 검증을 프로젝트 복구 전체의 보장으로 확대하지 않는다.
3. **자산 호환 차단:** 통제한 weighted fixture, in-repo humanoid 43,740정점·97프레임 실제 Blender 양방향 비교, 실제 Blender 비교는 통과 범위가 제한적이다. 텍스처/모프/다중 clip/상용 control rig는 미지원이다. Mixamo·Rigify·구매 캐릭터 각 라이선스가 허용한 실제 샷 corpus와 roundtrip을 추가해야 한다.
4. **성능 조건:** 두 ghost pose는 정지 시에만 평가하고 geometry/history 복사를 피한다. M1 Pro의 33-node humanoid에서 두 skeleton pose Core 평가 100회는 p50 0.334ms/p95 0.962ms였다(비최적화 CMake, 동시 빌드 부하, GPU/드로우/import 제외; 기록된 한 실행이며 보편값이 아님). 대형 리그/다중 캐릭터/4K/저사양 GPU/메모리 압박의 p50/p95, import 실패 비용, 장시간 작업은 아직 측정하지 않았다. 288프레임 기존 렌더 성공은 보편적인 real-time 보장이 아니다.
5. **사용자 검증 조건:** 독립 애니메이터 3–5명에게 외부 캐릭터 가져오기→착지 수정→마커 검토→Blender 납품을 설명 없이 수행하게 해 실패 단계·완료 시간·도움 요청·납품 재작업을 기록해야 한다. 인터뷰나 가격 수요의 실측은 없다.

판정: 제한된 GLB 기반 기술 프리뷰의 진입 장벽은 낮췄다. 일반 캐릭터 제작용 정식 출시는 서명·복구 내구성·실제 사용자/자산 corpus 검증 전에는 보류한다. 가격/수요/경쟁 우위는 공개 문서만으로 확정하지 않는다.

검증 결과·커밋·재현 명령·증거는 [LAUNCH-VALIDATION.ko.md](LAUNCH-VALIDATION.ko.md)에 기록한다.
