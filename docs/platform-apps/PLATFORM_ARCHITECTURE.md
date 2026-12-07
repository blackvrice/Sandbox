# 플랫폼 아키텍처 — 목표와 지금 (APP-A-01 · A-02)

> 분석 기준: 2026-12-02, 커밋 3fd2c65 (refactor/graphics-ui-integration). 근거는 저장소의 CMake · 소스 · CTest (아래 표마다).
> 이 문서는 [01-ARCHITECTURE](../01-ARCHITECTURE.md) (모듈 층 · 의존 규칙) 와 [18-PLATFORM](../18-PLATFORM.md) (버전 계획) 을 대신하지 않는다 —
> 실행 프로그램 단위의 경계를 더한다.

## 1. 프로그램 여섯 — 목표 · 지금

| 프로그램 (CMake 타깃) | 목표 책임 | 지금 (근거) | 차이 |
|-----------------------|-----------|-------------|------|
| **GenesyraHub** | 진입점 · 프로그램 설치 · 버전 · 실행 · 프로젝트 목록 · 게임 라이브러리 · (계정 · 스토어) | 실행 파일 있음 (APP-E-01, ADR-0246 — `GenesyraHubGui` · `GenesyraHubServices` · 공통 `GenesyraAppServices`). 프로그램 찾기 · 판 · 띄우기 (spawnDetached), Studio · IDE 최근 목록 · 게임 라이브러리 · 띄운 서버 — 다른 프로그램의 파일은 같은 코드로 읽기만 | 계정 · 스토어 · 설치 · 업데이트 (플랫폼 서비스 없음 — E-02 · F-03), 하나의 프로젝트 목록 서비스 (B-04), 실제 창 QA |
| **GenesyraClient** | 게임 실행 (패키지 · 렌더 · 게임 UI · 입력 · 오디오 · 접속 · 예측 · 설정 · 무결성) | 실행 경로는 게임 전용 (ADR-0242 — 늘 Player 모드, 제작 옵션 거절). ✅ 실행 파일도 제작 코드를 링크하지 않는다 — 자기 main (`apps/client/main.cpp` — 공용 준비 `GameLaunch` + `PlayerApplication`) 이 게임 층 `GenesyraClientGame` 만 링크 (ADR-0262 · 0263, `sbx_forbid_link` 가 Editor · EditorServices · StudioGui · GuiKit · StudioApp 을 막는다) | 실제 창 QA (수동 — 개발 창 없음은 player_mode 가 자동으로, APP-C-05 ✅) |
| **GenesyraStudio** | 비주얼 제작 (월드 · 엔티티 · 컴포넌트 · Prefab · 에셋 · UI 디자이너 · 테스트 · 빌드 · 게시 요청) | 실행 파일 있음 (ADR-0241) — 자기 main (`apps/client/studio/main.cpp` — 같은 `GameLaunch` + Studio 서비스 + `StudioApplication`) 이 `GenesyraStudioApp` 을 링크 (ADR-0263). 스크립트는 콘텐츠 패널의 편집 · 진단 · 완성 · 디버거 + "IDE 에서 열기" (ADR-0235) | 게임 런타임 공통 라이브러리 위의 Studio 앱으로 (APP-B-02). 게시는 [계획] (PS-13-1) |
| **GenesyraIDE** | 스크립트 개발 (편집 · 언어 서비스 · 서식 · Git · 터미널 · 디버그 · 빌드) | 독립 실행 파일 (ADR-0217 — `GenesyraIdeGui` · `GenesyraIdeServices`, 네트워크 · ImGui 패널 · Studio 화면 링크 금지). IDE 태스크 52 중 42 Done ([ide/CURRENT_STATUS](../ide/CURRENT_STATUS.md)) | 라이브 디버그 프로토콜 (지금은 기록 재생 디버거 — APP-D-06), 렌더 과도기 경로 (GUI-UP-01) |
| **GenesyraServer** | 권위 서버 (헤드리스 · ECS · 스크립트 · 틱 · 세션 · 인증 검증 · 관리자 명령 · 잘못된 패킷) | 헤드리스 실행 파일 (`GenesyraNetwork` · `GenesyraCore` · `GenesyraCrash` 만 — Platform · Render · Editor · ImGui · UiHost · GraphicsUI · StudioGui 링크 금지 규칙). 권위 시뮬레이션 · 속도 제한 · 역할 | 서버 전용 빌드 (클라이언트 · GUI 끈 구성) 의 시험이 없다 (APP-C-03), 인증은 LAN 한정 (PS-14-1 보안 전송) |
| **GenesyraCLI** | 만들기 · 열기 · 빌드 · 실행 · 시험 · 검사 · 패키징 · 게시 · 설치 · 업데이트 · 서버 시작 / 중지 · doctor · version | `sbx` 실행 파일 — new · check · templates · build · sdk · digest · fetch · resolve · install · update · add · remove · test · doctor · report · asset · resave · ui (`tools/sbx`, Core · EditorServices · Process 만 — 네트워크 · 플랫폼 · 렌더 링크 금지) | ✅ `sandbox` 실행 파일 (APP-E-03, ADR-0245) — create · validate · package · open · run · server start / stop / list · version, 그 밖은 sbx 명령 (같은 구현 GenesyraCliCore). publish 는 "서비스 없음" (종료 3) |

## 2. 공통 라이브러리 — 지금 (CMake)

```text
GenesyraFoundation  ← 모두 (타입 · 오류 · 로그 · 수학 · IO · 해시 · 직렬화 기반)
GenesyraScript      ← Foundation          (렉서 · 파서 · 검사기 · 코드 생성 · VM · 언어 서비스 · 서식 — 한 라이브러리)
GenesyraGameUI      ← Foundation          (게임 UI 문서 · 바인딩 · 문자열 — GraphicsUI 를 모른다)
GenesyraCore        ← Foundation · Script · GameUI   (ECS · 시뮬레이션 · 콘텐츠 · 프로젝트 · 패키지 · 에셋 DB · 세이브 · 스크립트 Host)
GenesyraNetwork     ← Core (+ ENet)        (프로토콜 · 클라이언트 · 서버 · 로컬 서버)
GenesyraPlatform    ← Foundation           (창 · 입력 · 오디오 · 시각 — OS)
GenesyraRender      ← Foundation · Platform · GraphicsSDK   (RHI · 렌더러 · 에셋)
GenesyraCrash · GenesyraProcess ← Foundation
GenesyraUiHost      ← Foundation · Platform(common) · GraphicsUI Core
GenesyraEditorServices ← Core              (문서 · 되돌리기 · 프로젝트 파일 · 빌드 · 테스트 세션 · 디버그 · IdeLink …)
GenesyraGuiKit      ← EditorServices · UiHost      (공용 GraphicsUI 컨트롤 — 도크 · 코드 편집기 · 팔레트 …)
GenesyraStudioGui   ← GuiKit                (Studio GraphicsUI 화면)
GenesyraEditor      ← Core · Render · EditorServices · ImGui   (옛 ImGui 편집기 · 툴 · Undo)
GenesyraAppShell    ← Platform · UiHost · GraphicsUI · ImGui    (앱 셸 — 창 · ImGui 레이어 · 과도기 브리지)
GenesyraIdeServices ← EditorServices · GenesyraIdeGui ← IdeServices · GuiKit · UiHost
GenesyraClientRuntime ← Network · Render · Platform · Core · GameUI   (게임 런타임 — 제작 코드 링크 금지)
GenesyraClientGame  ← ClientRuntime · AppShell · ImGuiTheme · AppServices · Crash   (게임 앱 층 — GameApp · PlayerApplication · GameLaunch)
GenesyraStudioApp   ← ClientGame · Editor · EditorServices · StudioGui · GuiKit · UiHost   (StudioApplication)
실행 파일: GenesyraClient ← ClientGame (main.cpp) · GenesyraStudio ← StudioApp (studio/main.cpp) — ADR-0263
```

요청 9 장의 후보 (Foundation · Core · ECS · Runtime · Script · Compiler · Language Service · Network · Protocol · Serialization · Asset · Project ·
Package · Build · Debug · Profiler · Platform API · Editor Framework · Client Runtime · Server Runtime) 와의 대응:

| 후보 | 지금 | 결정 (이 단계) |
|------|------|----------------|
| Foundation | GenesyraFoundation | 그대로 |
| Core · ECS · Runtime · Serialization · Asset · Project · Package | GenesyraCore 한 라이브러리 (core/ecs · simulation · content · project · package · asset · persist) | **나누지 않는다** — 서버 · 클라이언트 · Studio · CLI 가 거의 다 같이 쓰고, 나누면 링크 차례만 늘어난다. 폴더 경계 + include 검사로 둔다 (과도한 세분화 금지 — 20 장 5) |
| Script · Compiler · Language Service | GenesyraScript 한 라이브러리 | APP-B-03 에서 측정 뒤 결정 — 서버 · 클라이언트가 컴파일러 · 언어 서비스까지 링크하는 비용 · 경계 |
| Network · Protocol | GenesyraNetwork (network/protocol 폴더) | 그대로 (Protocol 만 쓰는 쪽이 없다) |
| Build · Debug · Profiler | EditorServices (BuildService · ScriptDebugService) · Core (ScriptClock) | 공통 Toolchain 은 BuildService — Studio · IDE · sbx 가 같이 (중복 없음, APP-E-04). 라이브 디버그는 APP-D-06 |
| Platform API | GenesyraPlatform | 그대로 |
| Editor Framework | EditorServices + GuiKit | 그대로 |
| **Client Runtime** | ◐ `GenesyraClientRuntime` (ADR-0248 — NetworkSession · WorldSession · presentation · 입력 · 설정, 제작 코드 링크 금지). 그 위 게임 화면 층 `GenesyraClientGame` (ADR-0250 — Player 화면 · 게임 UI 그리기 · 키 창 · 렌더러). 게임 프레임 부품 (상태 기계 · 구간 시간 · 키 다시 묶기 · 게임 UI 한 프레임 — ADR-0251, 월드 입력 — ADR-0252, 월드 진행 · 세션 흐름 · 스크립트 오버레이 — ADR-0257, 그 상태 · 게임 키 · 입력 차례를 한 곳에 (GameWorldFrame) — ADR-0258) 은 층으로 옮겼고, 프레임 루프는 게임 층 `GameApp` (ADR-0259 — Studio 는 IGameAppHost 로 끼어든다). Studio 는 `GenesyraStudioApp` 의 `StudioApplication` (ADR-0260), Player (GenesyraClient) 는 게임 층의 `PlayerApplication` (ADR-0262 — 리플레이 뷰어는 런타임 `ReplayViewer`). 실행 파일마다 main — 공용 준비 · 끝 보고는 게임 층 `GameLaunch` (ADR-0263) | ✅ 게임 프레임을 게임 층으로 (APP-B-02 · C-02) |
| Server Runtime | apps/server (main + Network 의 ServerHost) | 그대로 — 서버 실행 파일이 이미 헤드리스 라이브러리만 |

## 3. 원칙 (요청 20 장을 이 저장소에 맞춰)

1. 실행 파일은 서로를 링크하지 않는다 (CMake 실행 파일은 링크할 수 없다 — 대신 **앱 라이브러리 사이** 금지 규칙: APP-A-03).
2. 같은 코드를 두 번 만들지 않는다 — Studio 와 Client 가 같은 게임 런타임 라이브러리를 쓴다 (APP-B-01), Studio · IDE · CLI 가 같은 BuildService.
3. GraphicsSDK · GraphicsUI 는 Genesyra 를 모른다 (벤더 그대로 — 고치지 않는다). 모자란 것은 UPSTREAM 요구로.
4. 서버 · CLI 는 GraphicsSDK · GraphicsUI · ImGui · 창 · 오디오를 링크하지 않는다 (지금 규칙 있음 — 서버 전용 빌드로 검증: APP-C-03).
5. 미구현 (Hub 계정 · 스토어 · 게시 · 플랫폼 서비스 · 라이브 디버그 · 서버 / 클라이언트 패키지 분리) 은 [계획] 으로 두고 가짜 데이터로 보이지 않는다.
