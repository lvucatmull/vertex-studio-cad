# Vertex Studio

브라우저에서 정밀 CAD 모델링, 리깅, 키프레임 애니메이션을 한 작업대로 연결하는 포트폴리오 프로젝트입니다. 화면은 Three.js 기반 4분할 뷰포트를 전제로 하고, 정확한 B-Rep 문서와 평가 로직은 C++ WebAssembly 엔진이 소유하도록 설계했습니다.

## 결과물

- `/` — 선택한 3안 기반 인터랙티브 CAD/DCC 와이어프레임
- `/portfolio-vault/` — 제품 기획부터 프런트엔드, C++ WASM, 백엔드, 데이터, 배포, 테스트까지 다루는 교육용 HTML 문서
- `public/assets/reference-quad-view.png` — 선택한 시각 방향 원본
- `design-qa.md` — 동일 해상도 비교와 브라우저 검증 기록

## 설계 핵심

1. C++ WASM 문서가 B-Rep, 리그, 애니메이션, revision의 원본이다.
2. Three.js scene과 GPU buffer는 화면 표시와 picking을 위한 파생 데이터다.
3. React는 UI 상태를 관리하고, 모든 확정 편집은 직렬화 가능한 Command로 엔진에 전달한다.
4. 무거운 형상 연산은 Web Worker에서 수행해 메인 스레드를 입력과 렌더링에 남겨 둔다.
5. 백엔드는 버전, 공유, 협업, 대형 import/export 작업을 담당하며 실시간 편집의 동기 경로에서는 빠진다.

## 로컬 실행

```bash
npm install
npm run dev
```

검증 빌드:

```bash
npm run build
npm run test:sites
```
