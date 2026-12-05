import fs from 'node:fs/promises';
import path from 'node:path';
import crypto from 'node:crypto';
const root=path.resolve(import.meta.dirname,'..'),dir=path.join(root,'deliverables/lamp-quality');
const read=async p=>JSON.parse(await fs.readFile(path.join(dir,p),'utf8'));
const native=await read('native/lamp-native-proof.json'),web=await read('web/proof.json'),temporal=await read('temporal-proof.json'),framing=await read('full-scene-framing.json');
const original=await fs.readFile(path.join(dir,'original/lamp-stage.mov'));
const uri=async p=>'data:image/png;base64,'+(await fs.readFile(path.join(dir,p))).toString('base64');
const sections=[];for(const [frame,label] of [[142,'도약 정점'],[166,'착지']])sections.push(`<section><h2>${label} · 소스 프레임 ${frame}</h2><div class="pair"><figure><figcaption>원본 MOV · 1280×720</figcaption><img src="${await uri(`original/decoded-${frame}.png`)}"></figure><figure><figcaption>새 네이티브 RayTracing MOV · 1920×1080</figcaption><img src="${await uri(`native/decoded-${frame}.png`)}"></figure></div></section>`);
sections.push(`<section><h2>166프레임 동일 시야 확대</h2><p>왼쪽: 원본 1.5배 최근접 확대 · 오른쪽: 새 영상 원본 픽셀. 갓의 명암, I 표면, 글자 윤곽과 접지 그림자를 함께 비교합니다.</p><img src="${await uri('landing-detail.png')}"></section>`);
const text=`# 네이티브 1080p Ray Tracing 검증

원본 MOV·decoded-142/166을 보존하고 같은 관절 키·카메라 키·렌더 카메라·288프레임/24fps를 유지했다. 갓의 곡면은 보간 법선과 세분화된 형상으로 연속 명암을 제공하고, 글자는 고밀도 곡선/베벨과 최근접 표면 교차로 거친 I 표면과 가림 오류를 제거했다. 그림자는 격자를 제거하고 면광원 광선으로 계산하며, 무한 수신면을 배경에 서서히 혼합해 무대 끝을 없앴다.

- 실제 출력: 1920×1080, H.264 High/yuv420p MOV, 288프레임, 24fps, 12초, UI 없는 카메라 장면. 각 프레임은 CPU Core에서 직접 렌더하며 업스케일하지 않았다. 인코더 설정 목표는 24 Mbps이고 단순한 장면의 실제 파일 비트레이트는 약 1.03 Mbps다.
- 전체 앱 UI 시작→출력→검증 소요: ${native.elapsedSeconds.toFixed(3)}초. 수락된 288프레임 Core 렌더 합계 ${native.raySeconds.toFixed(3)}초, 평균 ${(native.raySeconds/288).toFixed(3)}초/프레임, 최소 ${native.minRayMs.toFixed(1)}ms, 최대 ${native.maxRayMs.toFixed(1)}ms. Apple M1 Pro/16GB/8 CPU 스레드; 다른 빌드와 웹 회귀를 병행한 실측이다. 별도 단일 166프레임 사전 측정은 745.7ms였다.
- 모든 메시 정점의 전 프레임 여백: 최소 ${framing.minimumAllMeshMarginPixels.toFixed(2)}px(1080p). 램프만이 아니라 글자도 포함했다. 원본/새 관절 키와 카메라 키는 일치한다.
- 웹 실제 UI RayTracing/1080p 선택→저장→2프레임 WebM→Preview/720p 복귀 E2E 통과. 출력·검증 ${web.elapsedSeconds.toFixed(3)}초; WASM Core는 단일 CPU 스레드다. 웹 전체 288프레임 RayTracing 출력은 이번 수용 검사의 범위가 아니다.
- 시간 검사: 디코딩된 288개 모든 소스 PTS와 1/24초 간격 및 12초 길이 통과. 시간적 검사 최대 인접 프레임 평균 밝기 변화 ${temporal.maxMeanDelta.toFixed(4)}/255, 빈 배경 변화 ${temporal.maxBackdropMeanDelta.toFixed(4)}/255. 전체 화면 flash/배경 불안정 검출 휴리스틱이며, 모든 국소 시간적 aliasing의 부재를 증명하지 않는다. 반복 입력의 비트 단위 결정성은 별도 Core 유닛으로 검증했다.
- 회귀: CMake Core 13/13(교차·그림자·반사·재질·결정성 포함), architecture 4/4, command bridge/WebM 3/3, Sites 4/4, 기존 웹 편집 E2E 18/18, startup/램프 UI 2/2, 새 RayTracing UI/출력 1/1 통과. 네이티브 전체 조작/48프레임 MOV, 메뉴·정점·조명·PNG·Undo, 램프 720p 288프레임 MOV도 통과했다. 720p 웹 Preview 전체 288프레임 WebM은 재실행 54.7초에 통과했다(첫 병행 실행은 280초 다운로드 대기 제한 초과). 웹 E2E 합계 22개 통과다.\n- 원본 MOV SHA-256: ${crypto.createHash('sha256').update(original).digest('hex')}
- 새 MOV SHA-256: ${native.movieSHA256}
- 네이티브는 CPU BVH/보간 법선/4개 서브픽셀 표본/광원당 4개 그림자 광선/8% 바닥 단일 반사를 지원한다. Solid 및 UV 기반 Textured 재질, 방향광/점광원을 지원한다. Metal/WebGPU는 이미지를 표시하며 하드웨어 Ray Tracing 가속은 없다. 전역 조명·일반 PBR·투과·다중 반사·모션 블러는 지원하지 않는다.

재현: npm run build:desktop, node scripts/verify-lamp-quality-native.mjs, npx playwright test raytrace.spec.mjs. FFmpeg가 PATH에 없으면 FFMPEG 환경 변수로 지정한다. 원본 비교와 새 영상은 이 폴더의 original/ 및 native/에 있다. 실행 중 사용자 편집기를 종료하지 않았으며 자체 테스트 앱만 종료했다.
`;
await fs.writeFile(path.join(dir,'VALIDATION.ko.md'),text);
const html=`<!doctype html><html lang="ko"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>램프 Ray Tracing 비교</title><style>body{margin:0;background:#10151b;color:#e3e8ee;font:16px/1.7 system-ui}main{max-width:1600px;margin:auto;padding:36px}h1{font-size:32px}h2{margin-top:36px}.pair{display:grid;grid-template-columns:1fr 1fr;gap:18px}figure{margin:0}figcaption{padding:8px 0;color:#a7b8c9}img{width:100%;display:block}pre{white-space:pre-wrap;font:14px/1.8 system-ui;background:#1a222c;padding:24px;border-radius:12px}a{color:#8ec5ff}@media(max-width:800px){.pair{grid-template-columns:1fr}}</style><main><h1>같은 샷, 같은 포즈의 렌더 품질 개선</h1><p>왼쪽은 보존한 원본 MOV, 오른쪽은 공용 C++ CPU RayTracing으로 네이티브 앱에서 직접 출력한 1080p MOV입니다.</p>${sections.join('')}<h2>실측과 지원 범위</h2><pre>${text.replaceAll('&','&amp;').replaceAll('<','&lt;')}</pre></main></html>`;
await fs.writeFile(path.join(dir,'comparison.html'),html);console.log(path.join(dir,'comparison.html'));
