# ADR-0241. SandboxStudio 독립 실행 파일 — 같은 앱 코드 (정적 라이브러리 SandboxClientApp), main 의 앱 종류만 다르게 (IDE-P13-01)

- 상태: **Accepted** · 날짜: 2026-12-02
- 관련: [ADR-0089](0089-studio-editor-services-layer-imgui-first.md) 결정 1 ("새 실행 파일을 만들지 않는다" — 이 ADR 이 Studio 에 대해 바꾼다, IDE 는
  [ADR-0217](0217-sandbox-ide-separate-executable-shared-gui-libraries.md) 이 먼저 바꿨다), [ADR-0240](0240-release-bundle-includes-sandbox-ide.md) (배포 묶음),
  [docs/25-STUDIO-ARCHITECTURE](../25-STUDIO-ARCHITECTURE.md) 2장, [docs/ide](../ide/README.md)

## 맥락

IDE-P13-01 은 Todo 였다 — "SandboxStudio 독립 실행 파일". 지금 SandboxClient 하나가 Player (게임) 와 Studio (제작) 를 다 한다. 목표 구조
(ADR-0217): 게임 = SandboxClient, 제작 = SandboxStudio, 스크립트 · 데이터 = SandboxIDE. 그 뒤 IDE-P14 가 SandboxClient 에서 제작 기능을 뺀다
("기능 동등 검증 뒤"). Studio 는 월드 · 로컬 서버 · 네트워크 · 렌더를 다 쓴다 — 클라이언트와 앱 코드가 거의 같다.

## 결정

1. **앱 코드는 정적 라이브러리 `SandboxClientApp`** (apps/client 의 main.cpp 밖 전부 — 소스 · 의존은 그대로, 위치도 그대로). 실행 파일 둘이 링크한다:
   - `SandboxClient` = main.cpp + SandboxClientApp (지금과 같다).
   - `SandboxStudio` = 같은 main.cpp + `SBX_APP_STUDIO=1` + SandboxClientApp.
   한 번 컴파일하고 두 번 링크한다 (빌드 시간 · 동작이 갈라지지 않는다 — 기능 동등은 같은 코드라서).
2. **main 의 앱 종류**가 다르게 하는 것:
   - 이름 — `--version` · 사용법 · 끝 줄 ("SandboxStudio 끝: …") · 충돌 보고 · 보고 묶음 (`AppConfig::appName`) · 창 제목 "SandboxStudio".
   - 게임 열기 거절 — `--play` · `--player` · `.sbpkg` 하나 (파일 연결) 는 "게임 열기는 SandboxClient 로" (종료 코드 2).
   - 테스트 세션의 클라이언트 — 옆의 `SandboxClient` (자기 자신이 아니라 — Studio 가 게임 창을 띄운다).
3. **배포 묶음 · 빌드** — `sbx_release` 가 SandboxStudio 를 넣고 (BUILD.txt "제작: SandboxStudio --world …"), CTest `release_bundle` 이 푼 묶음의 Studio 를
   헤드리스로 돌린다. 매니페스트 (Per-Monitor DPI v2) · GUI 서브시스템은 둘이 같다.
4. **이번에 하지 않는 것** — SandboxClient 에서 제작 기능 빼기 (IDE-P14 — 기능 동등 · 사용자 이전 뒤), Studio 의 파일 연결 · 아이콘 · 바로 가기,
   SandboxStudio 만의 사용자 설정 폴더 (지금은 클라이언트와 같은 studio.json).

## 결과

- 얻는 것: 제작 도구를 이름으로 띄운다 (SandboxStudio · SandboxIDE · SandboxClient). 코드가 하나라 동작이 갈라지지 않는다.
- 잃는 것: 실행 파일 하나 더 (링크 시간 · 묶음 크기). SandboxClient 는 아직 Studio 를 품는다 (IDE-P14 까지).
- IDE-P13-01 Done.
- 시험: CTest `studio_version` · `studio_rejects_player` · `studio_headless_smoke`, `release_bundle` (푼 묶음의 SandboxStudio --headless --world samples/rabbit_guard).
  클라이언트 CTest (`client_*`) 는 그대로 통과.
