# ADR-0243. 플랫폼 프로그램 분리 — 여섯 프로그램 · APP-* 작업 줄 · 지금 형식 유지 · 게임 런타임 라이브러리로 Client / Studio 를 가른다

- 상태: **Accepted** · 날짜: 2026-12-02
- 관련: [docs/platform-apps](../platform-apps/README.md), [ADR-0217](0217-sandbox-ide-separate-executable-shared-gui-libraries.md) (IDE), [ADR-0241](0241-sandbox-studio-separate-executable.md)
  (Studio), [ADR-0242](0242-sandbox-client-game-only.md) (Client 게임 전용), [ADR-0039](0039-platform-scope-version-line-after-phase-15.md) (플랫폼 버전 줄)

## 맥락

사용자 요청 (2026-12-02): Sandbox 를 Hub · Client · Studio · IDE · Server · CLI 여섯 독립 프로그램과 공통 기술 기반의 플랫폼으로 — 소스 · 모듈 의존 ·
프로세스 경계 · 데이터 소유 · 책임을 실제로 나누고, 기존 기능 · 로드맵을 보존하며 단계마다 빌드 · 시험. 분석 결과 ([PLATFORM_ARCHITECTURE](../platform-apps/PLATFORM_ARCHITECTURE.md)):
Server · CLI · IDE 는 이미 링크 경계가 있고, Studio · Client 는 실행 파일이 둘이지만 같은 앱 라이브러리 (`SandboxClientApp` — Application 3,155 줄) 를 쓰며,
Hub · 플랫폼 서비스 · 라이브 디버그 · Client / Server 패키지 분리는 없다.

## 결정

1. **작업 줄 APP-A ~ G** ([PLATFORM_ROADMAP](../platform-apps/PLATFORM_ROADMAP.md)) — 기존 등록부 (roadmap · ide) 를 그대로 두고 선행으로 적는다.
2. **공통 라이브러리를 잘게 나누지 않는다** — Core (ECS · 시뮬레이션 · 콘텐츠 · 프로젝트 · 패키지 · 에셋) 는 하나로 둔다. 새로 만드는 경계는 실제로 프로그램을 가르는
   것만: **게임 클라이언트 런타임** (SandboxClientRuntime — Client 와 Studio 가 같이, APP-B-01) 과 Script 의 컴파일러 / VM (측정 뒤 — APP-B-03).
3. **형식은 바꾸지 않는다** — 프로젝트 (sandbox.project.json · content/ · assets/ · worlds/) · .sbpkg 3 · 프로토콜 22 그대로. Client / Server 패키지 분리만 나중의 형식 4
   (APP-C-04 — 그때 ADR).
4. **경계는 configure 가 막는다** — 새 라이브러리 · 실행 파일은 만들 때 `sbx_forbid_link` 규칙을 같이 (실행 파일끼리는 링크할 수 없으니 앱 라이브러리 사이).
5. **순서** — 작고 가치가 바로 나는 것 먼저 (서버 전용 빌드 검증 → `sandbox` CLI → Hub), 가장 큰 Client 분리 (B-01 → B-02 → C-02) 는 작은 커밋 조각으로.
6. **플랫폼 서비스는 인터페이스와 "없음" 만** — 서비스가 생기기 전 (PS-12-*) Hub · CLI 는 계정 · 스토어 · 게시를 "서비스 없음" 으로 알린다 (가짜 데이터 금지).

## 결과

- 얻는 것: 요청의 목표 구조와 지금 코드의 차이가 태스크 · 완료 조건으로 남는다. 기존 형식 · 기능 · 로드맵이 깨지지 않는다.
- 잃는 것: 요청 예시의 폴더 이름 (Apps/ · Libraries/ · project.manifest) 은 쓰지 않는다 — 이름 바꾸기만의 이동은 가치가 없고 위험하다 (요청 1 · 14 장도 같은 뜻).
- 문서: docs/platform-apps (13 문서 + 이 ADR).
