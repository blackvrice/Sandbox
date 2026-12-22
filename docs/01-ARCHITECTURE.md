# 01. 아키텍처

> **규범 문서.** 타깃 경계, 의존 방향, 스레드 소유권, 데이터 흐름을 정합니다.
> 세부는 각 주제 문서에 있고, 이 문서는 **경계**만 다룹니다. 상태: 타깃 경계·의존 방향 검사는 Phase 1, Worker Pool(5장)은
> Phase 5B 의 `foundation/job/JobSystem`(경로 Job 만 — T3 계약 그대로). Simulation 스레드는 Phase 8A 의 `--direct-sim`
> 창 실행에서 처음 클라이언트 프로세스 안에 생겼다 (T1 · T2 — 불변 스냅숏, [ADR-0021](adr/0021-direct-sim-simulation-thread-snapshot.md)).
> 서버의 Simulation 스레드 + Network IO 스레드는 Phase 9 의 ServerHost (4장, [ADR-0024](adr/0024-network-foundation-enet-serverhost-two-halves.md)).
> Phase 10B 부터 클라이언트 안의 Simulation 스레드는 LocalServerHost(같은 프로세스의 ServerHost)의 것이다 — `--direct-sim` 은
> 지웠다 ([ADR-0026](adr/0026-network-session-local-server-inspect.md)). 클라이언트는 Main 스레드에서 스냅숏을 받아 ClientWorld 에
> 적용하고 그린다. 클라이언트의 Main·Render 분리와 클라이언트 Network IO 스레드(디코드 · 적용)는 `[계획]`.
> v0.2: 게임 프로젝트 · 패키지 · 게임 규칙 · 트리거는 Core 안 (core/project · package · game · trigger) — 타깃 경계는 그대로.
> v0.3: 타깃 GenesyraScript (컴파일러 · 검증기 · VM · Host 표 — Foundation 만, ADR-0056 9) 를 GenesyraCore 가 링크하고, 스크립트는
> 시뮬레이션 단계 16b · 17d 에서 Simulation 스레드가 부른다 (03 2장, 19).

---

## 1. 큰 그림

```text
                   ┌───────────── GenesyraClient ─────────────┐
                   │ Editor(ImGui) · Presentation · Input     │
                   │        │                                  │
                   │  ClientWorld (복제본 Registry)            │
                   │        │ Render Extraction                │
                   │  RenderWorld → Renderer → RHI             │
                   │                   ├─ D3D12  (Windows)     │
                   │                   ├─ Vulkan (Linux)       │
                   │                   └─ Metal  (macOS)       │
                   └──────────┬───────────────────────────────┘
                              │  SimCommand ↑      ↓ Snapshot / Delta
                     INetworkTransport (ENet | Loopback | Simulated)
                              │
                   ┌──────────┴──────── GenesyraServer ────────┐
                   │ Session · Permission · Interest          │
                   │ Authoritative SimulationWorld (30 TPS)    │
                   │   ECS · Chunk World · Spatial · Behavior  │
                   │   Rule · Pathfinding Job · Replay · Hash  │
                   └──────────────────────────────────────────┘
```

### 세 가지 불변 규칙

```text
A1. 월드를 바꾸는 유일한 경로는 서버가 적용하는 SimCommand 다. (편집 포함)
A2. 싱글플레이도 in-process Server + LoopbackTransport 다. 다른 코드 경로를 만들지 않는다. (ADR-0003)
A3. 아래 계층은 위 계층을 모른다. 의존은 2장의 방향으로만.
```

---

## 2. CMake 타깃과 의존 방향

```text
                                GenesyraFoundation
                 ┌──────────────────┼──────────────────┐
                 ▼                  ▼                  │
           GenesyraCore        GenesyraPlatform          │
           │        │               │                  │
           ▼        │               ▼                  │
     GenesyraNetwork │         GenesyraRender ◀──────────┘
        │     │     │               │
        │     │     ▼               ▼
        │     │   GenesyraEditor ◀───┘   (Core + Render + Platform)
        │     │         │
        │     ▼         ▼
        │   GenesyraClient (exe)   = Editor + Network + Render + Platform + Core
        ▼
   GenesyraServer (exe)            = Network + Core   ← 이것만

   GenesyraTests (exe)             = Foundation + Script + Core + Network
   sbx_render_tests (exe)         = Render + Platform  (GPU 필요)
   sbx_sim_check / sbx_bench      = Core (+ Network)
   GenesyraScript (v0.3)           = Foundation 만 — 스크립트 컴파일러 · VM · Host 표. Core 가 링크한다 (core/script — 바인딩 · 시스템)
   GenesyraGameUI (v0.7)           = Foundation 만 — 게임 UI 문서 모델 · 검사 (ui/). Core 가 링크한다 (프로젝트 검사 — ADR-0101)
   sbx (exe)                      = Core (+ Script) — 게임 프로젝트 도구 (v0.2)
   GenesyraUiHost (UI-R1)          = Foundation + Platform (common 타입) + GraphicsUI::Core — GraphicsUI 통합 계층 (uihost/).
                                    Client · 시험만 링크한다 (ADR-0174)
```

| 타깃              | 종류   | 책임                                                                           | 의존 (PUBLIC)                           | 절대 의존 금지                                    |
|-------------------|--------|--------------------------------------------------------------------------------|-----------------------------------------|---------------------------------------------------|
| GenesyraFoundation | static | 기본 타입, 수학, 핸들, 컨테이너, 로그, 해시, 파일 IO, Job System, UTF-8, SemVer — 구현은 Axiontela 바이너리 패키지, 여기는 sbx:: 전달 헤더 + WAV · 보고 묶음 (ADR-0292) | Axiontela (외부 패키지)                 | 그 외 전부                                        |
| GenesyraScript     | interface | 게임 API 표 (script/profile) — 컴파일러 · 검증기 · VM · SDK 생성은 Semantoryta 바이너리 패키지 (ADR-0301) | Foundation, Semantoryta::SandboxScriptLanguage (외부 패키지)                              | Core, Network, Platform, Render, Editor, 그래픽/OS 헤더 |
| GenesyraGameUI     | static | 게임 UI (HUD · 메뉴 · 버튼) 문서 모델 · 검사 U1 ~ U8 · 배치 · 그리기 명령 · 포인터 라우팅 (v0.7 M3-T1 ~ T3 — ADR-0079 · 0101). 바인딩 · 문자열은 [계획] M3-T4 ~ M4 | Foundation                              | Core, Network, Platform, Render, Editor, ImGui, 그래픽/OS 헤더 |
| GenesyraDesignTokens | static | 디자인 토큰 — 색의 정본 (theme/ — UI 기술과 무관, Studio · IDE · Hub · Client 가 같이 — APP-B-02, ADR-0249) | Foundation | Core 이상, Platform, Render, ImGui, GraphicsUI |
| GenesyraCore       | static | ECS, Simulation, World, Content, Command, Serialization, Replay, Random, 게임 · 트리거 · 프로젝트 · 패키지, 스크립트 Host 바인딩 · 시스템 (core/script). 컴포넌트 바이너리 와이어는 Serivexa 바이너리 패키지 (ADR-0294), ECS 구현은 Cytoryta 바이너리 패키지 (ADR-0295), 원 충돌 · 스윕 · 속도 명령 계산은 Dynamoryta 바이너리 패키지 (ADR-0296), ai.behavior FSM 상태 수명은 Cognoryta 바이너리 패키지 (ADR-0299), 격자 A* 탐색은 Navoryta 바이너리 패키지 (ADR-0300) | Foundation, Script, Serivexa::Binary · Cytoryta::World · Command (외부 패키지) (+ GameUI · Dynamoryta::Physics · Cognoryta::StateMachine · Navoryta::Pathfinding — PRIVATE) | Platform, Render, Editor, Network, 그래픽/OS 헤더 |
| GenesyraNetwork    | static | Transport, Protocol, Session, Snapshot, Replication, Interest, ServerHost      | Core                                    | Platform, Render, Editor                          |
| GenesyraPlatform   | static | IWindow, Input, IAudioBackend, 플랫폼 구현                                     | Foundation                              | Core, Render, Network                             |
| GenesyraCrash      | static | 충돌 처리기 (SEH 미니덤프 · POSIX 시그널 → 보고 묶음, v0.5 M1-T1 — platform/crash) | Foundation                              | Core, Network, Platform, Render, Editor, ImGui    |
| GenesyraProcess    | static | 셸 없는 프로세스 실행 (sbx 의 git · 클라이언트의 curl, v0.5 M1-T4 — platform/process, ADR-0084) | Foundation                              | Core, Network, Platform, Render, Editor, ImGui    |
| GenesyraRender     | static | RHI + 백엔드, Renderer, Shader, Asset, ImGui 렌더러                            | Platform                                | **Core**, Network, Editor                         |
| GenesyraEditorServices | static | UI 를 모르는 Studio 서비스 (editor/services — v0.8 ST-06-1, ADR-0089 · 0108): 명령 표 (CommandService) · 파일 문서 (DocumentService) · 하나의 되돌리기 줄 (UndoService — Editor 가 World 참여자, ADR-0110) · Game UI Designer 모델 (UiDesignService — ui/ 의 문서 모델 · 배치를 쓴다, v0.10 ST-06-4, ADR-0145) | Core                                    | Network, Platform, Render, Editor, ImGui, 그래픽/OS 헤더 |
| GenesyraUiHost     | static | GraphicsUI 통합 계층 (uihost/ — UI-R1, ADR-0174): GraphicsUI Core 의 트리 · 상태 · 입력을 소유하는 응용 호스트 · PlatformEvent → GraphicsUI 입력 · 글자 측정 계약 | Foundation, Platform, GraphicsUI::Core (Graphics 패키지 — ADR-0291) | Core, Network, Render, Editor, EditorServices, ImGui |
| GenesyraStudioGui  | static | GraphicsUI 로 그리는 Studio 화면 (editor/gui — UI-R2-01, ADR-0175): 홈 (StudioHomeScreen) | EditorServices, UiHost (GraphicsUI::Core) | Network, Render, Editor, ImGui |
| GenesyraImGuiTheme | static | ImGui 테마 (토큰 → ImGuiStyle) · 공통 위젯 (theme/imgui — Studio 패널 · Client 의 Player 화면, ADR-0249) | DesignTokens, ImGui | Core 이상, Platform, Render, Editor, Studio 서비스 · 화면 |
| GenesyraEditor     | static | 패널, 툴, 선택, Inspector, 편집 명령 빌더                                      | Core, Render, EditorServices            | Network (ICommandSink로 분리)                     |
| GenesyraClient     | exe    | 앱 상태기계, Presentation(Extraction/Interpolation), LocalServerHost           | Editor, Network, Render, Platform, Core, Crash, Process | —                                          |
| GenesyraServer     | exe    | 인자 파싱 → ServerHost                                                         | Network, Core, Crash                    | Platform, Render, Editor, ImGui, UiHost · GraphicsUI |

### 2.1 원본 요구와 다른 점: Render는 Core를 모른다

요구사항 예시는 `GenesyraCore ← GenesyraRender`였습니다. 이 프로젝트는 **Render가 Core에 의존하지 않게** 합니다.

```text
ECS → RenderWorld 변환(Extraction)은 GenesyraClient/presentation 에 둔다.
이득: "Renderer 코드 변경 없이 Simulation Content 변경"(G4)이 링크 수준에서 보장된다.
      Render 단위 테스트가 ECS 없이 돈다. Render 를 다른 도구(에셋 뷰어)에 재사용할 수 있다.
비용: Extraction 코드가 Client 에 있다. 작다.
```

근거: [ADR-0005](adr/0005-dependency-boundaries.md).

### 2.2 강제 수단

**Phase 1에서 구현됨.** `cmake/SbxBoundaries.cmake`(전이적 링크 그래프 검사), `tools/check_includes.py`(include 방향·금지 헤더),
둘 다 자체 시험이 CTest `arch` 라벨에 있습니다. include 검사는 링크와 별개로 **모듈 방향**도 봅니다 —
include 루트가 저장소 루트라 링크하지 않은 모듈의 헤더도 경로상으로는 보이기 때문입니다.

| 규칙                                                                        | 수단                                                     | 실패 시       |
|-----------------------------------------------------------------------------|----------------------------------------------------------|---------------|
| Server가 Platform/Render/Editor를 링크하지 않음                             | CMake 구성 시 링크 그래프 재귀 검사                      | `FATAL_ERROR` |
| Script(GenesyraScript)가 Core 이상을 링크 · include 하지 않음 (v0.3, ADR-0056 9) | 같은 검사 + `check_includes.py` (script/ → foundation · script) | `FATAL_ERROR` · 테스트 실패 |
| GameUI(GenesyraGameUI)가 Core · Render · ImGui 를 include 하지 않음 (v0.7, ADR-0079 3) | `check_includes.py` (ui/ → foundation · ui, ui/ 아래 그래픽 · ImGui 헤더 금지) | 테스트 실패                 |
| EditorServices 가 Render · Platform · ImGui · 나머지 editor/ 를 모름 (v0.8 ST-06-1, ADR-0108) | 링크 경계 (sbx_forbid_link) + `check_includes.py` 하위 경로 규칙 (editor/services/ → foundation · script · ui · core · editor/services — ui 는 v0.10 ADR-0145) | 구성 오류 · 테스트 실패 |
| Render가 Core를 링크하지 않음                                               | 같은 검사                                                | `FATAL_ERROR` |
| GraphicsUI (`<graphics-ui/…>` · GenesyraUiHost · GraphicsUI::Core) 는 uihost/ · editor/gui/ · apps/ · tests/ · bench/ · tools/ 만 — 아래 계층 · 서비스 · Render · Server 금지, uihost 는 Render · ImGui · Core 를 모름 (UI-R1, ADR-0174) | 링크 경계 (sbx_forbid_link — 같은 타깃의 규칙은 더한다) + `check_includes.py` (graphics-ui 규칙 · uihost 모듈 방향) | 구성 오류 · 테스트 실패 |
| foundation/script/core/network 및 render/rhi·render/renderer에 그래픽·OS 헤더 없음 | `tools/check_includes.py` (CTest 라벨 `arch`)            | 테스트 실패   |
| 플랫폼 소스가 다른 OS에서 컴파일되지 않음                                   | CMake `if(WIN32)/APPLE/UNIX` + 백엔드 헤더 `#error` 가드 | 컴파일 에러   |

금지 헤더 목록: `d3d12.h dxgi*.h d3dcompiler.h vulkan/*.h Metal/*.h QuartzCore/*.h Cocoa/*.h AppKit/*.h
windows.h X11/*.h wayland-*.h xcb/*.h imgui*.h miniaudio.h enet/*.h nexoryta/* serivexa/* dynamoryta/* kinetoryta/* cognoryta/* navoryta/*`(nexoryta 는 network/transport 만 허용 — ADR-0293. serivexa 는 core/serialization 만 — ADR-0294. dynamoryta 는 CollisionSystem · ScriptHost · SimulationWorld 의 .cpp 만 — ADR-0296. kinetoryta 는 apps/client/presentation/Animation 만 — ADR-0298. cognoryta 는 core/systems/BehaviorSystem.cpp 만 — ADR-0299. navoryta 는 core/path/Pathfinder.cpp 만 — ADR-0300. enet 은 어디서도).

---

## 3. Client 구성

```text
GenesyraClient
 ├─ Application          상태기계: Boot → MainMenu → Connecting → InWorld(Play|Edit) → Shutdown
 ├─ PlatformLayer        IWindow, InputSystem, IAudioBackend                       → 07-PLATFORM
 ├─ ClientSession        연결·핸드셰이크·명령 송신·스냅샷 수신                      → 08-NETWORK
 ├─ ClientWorld          GenesyraCore Registry 재사용. 게임 System 은 돌지 않는다
 │    ├─ NetEntityMap    NetEntityId ↔ EntityId
 │    ├─ SnapshotBuffer  보간용 최근 스냅샷
 │    └─ ClientTerrain   복제된 청크 지형
 ├─ Presentation         InterpolationSystem → ExtractionSystem → RenderWorld
 │                       AudioExtraction → AudioEvent 큐
 ├─ Editor               ImGui 패널·툴 → SimCommand → ICommandSink(=ClientSession)     → 10-EDITOR
 ├─ Renderer             RenderWorld → RHI                                         → 06-RENDERING
 └─ LocalServerHost      싱글플레이: 같은 프로세스에서 ServerHost + LoopbackTransport
```

클라이언트 프레임:

```text
pollEvents → InputState
ClientSession.receive → ClientWorld 적용 + SnapshotBuffer
Interpolation (renderTime = 추정 서버 시각 − 보간 지연)
Editor.update → SimCommand → send
Extraction → RenderWorld
Renderer.render(RenderWorld, ImGui DrawData) → Present
```

클라이언트는 **게임플레이를 예측하지 않습니다**. 에디터 드래그만 `EditPreview`로 즉시 그립니다 ([10-EDITOR](10-EDITOR.md) 6장).

---

## 4. Dedicated Server 구성

```text
GenesyraServer --world ecosystem01 [--port 7777] [--tick-rate 30] [--max-clients 16]
              [--content content/ecosystem] [--autosave 300] [--record-replay]
              [--ticks N --exit]          # CI·벤치용: N틱 후 종료, 최종 WorldHash 출력
```

```text
ServerHost (GenesyraNetwork/server)
 ├─ Simulation 스레드   SimulationWorld (GenesyraCore)
 ├─ Network IO 스레드   INetworkTransport
 ├─ SessionManager      클라이언트 상태, 토큰, 역할
 ├─ CommandValidator    권한·대상·값 검증 → CommandQueue
 ├─ InterestManager     구독 청크 → 관련 엔티티
 ├─ ReplicationWriter   클라이언트별 Delta 직렬화
 ├─ PersistenceService  오토세이브, 종료 시 저장
 └─ ReplayRecorder      권한 명령 로그 + 해시 체크포인트
```

Phase 12D 구현 ([ADR-0031](adr/0031-world-ops-generation-replay-playback.md)): PersistenceService · ReplayRecorder 몫은 ServerHost
Sim 절반의 "월드 요청" — 클라이언트가 보낸 저장 · 불러오기 · 기록 · 재생을 틱 사이에 (Simulation 스레드에서 동기, --saves 폴더).
불러오기 · 재생은 월드를 통째로 바꾸고 generation 을 올린다 (복제는 새 epoch). 오토세이브 · `--record-replay` 는 `[계획]`.

서버는 `render.*` 같은 클라이언트 전용 컴포넌트를 **Opaque Component(불투명 바이트)** 로 보존·저장·복제만 하고
해석하지 않습니다. 새 렌더 컴포넌트를 추가해도 서버를 다시 빌드할 필요가 없습니다 ([02-ECS](02-ECS.md) 9장).

---

## 5. 스레드와 소유권

### 5.1 스레드 목록

| 스레드          | 위치                                 | 주기            | 소유(Write)                                     |
|-----------------|--------------------------------------|-----------------|-------------------------------------------------|
| Main / Platform | Client                               | 이벤트 + 프레임 | Window, InputState, Editor UI 상태, ClientWorld |
| Render          | Client                               | 프레임          | RHI 디바이스, GPU 리소스, RenderWorld(소비)     |
| Simulation      | Server (싱글이면 Client 프로세스 안) | 30 TPS          | `SimulationWorld` 전부                          |
| Network IO      | 둘 다                                | 이벤트          | Transport, 송수신 큐                            |
| Worker Pool     | 둘 다                                | Job             | 없음 (입력 복사 → 결과 반환)                    |
| Audio           | Client                               | 백엔드 콜백     | 보이스, 오디오 버퍼                             |

**초기에는 Main과 Render를 한 스레드로 합칩니다.** 단 경계는 처음부터 코드에 둡니다 —
Render 쪽 입력은 불변 패킷 `RenderFrameInput` 하나뿐입니다. CPU 렌더가 6 ms를 넘으면 분리합니다.

### 5.2 소유권 규칙

```text
T1. SimulationWorld 는 Simulation 스레드만 읽고 쓴다. 다른 스레드는 락으로 들여다보지 않는다.
T2. 스레드 간 데이터는 복사해서 소유권을 넘긴다. 공유 가변 상태 없음.
T3. Worker 는 입력 복사본/불변 스냅샷만 읽고 결과 객체를 반환한다. ECS 를 직접 건드리지 않는다.
    결과는 Simulation 스레드가 **요청 순서대로** 적용한다.
T4. GPU 리소스 생성/파괴는 Render 스레드만 한다. Worker 는 CPU 디코드까지만.
T5. 오디오는 Simulation EventStream → 복제 → Client AudioExtraction → AudioEvent 큐로 간다.
T6. 공유 가변 전역(싱글턴 레지스트리 등)을 만들지 않는다. 필요한 것은 World 또는 Application 이 소유하고 참조로 넘긴다.
```

### 5.3 채널

```text
Main → Sim(로컬서버)   SimCommand           LoopbackTransport 경유 (멀티와 동일)
Sim  → Net IO         ClientSnapshot[]     클라이언트별 직렬화 완료 바이트
Net IO → Sim          ValidatedCommand[]   역직렬화 + 형식 검증 완료
Net IO → Main         SnapshotPacket[]
Main → Render         RenderFrameInput     RenderWorld + 카메라 + ImGui DrawData 복사본
Sim/Main → Worker     Job (값 캡처)
```

큐 구현: SPSC는 lock-free 링, 그 외는 `mutex + vector swap`(배치 단위로 락 한 번).

---

### 5.4 Runtime v2 — 논리 실행 도메인 [계획]

T1 ~ T6 은 그대로다. 그 위에 실행 도메인 아홉 (Server · Network · Client · Physics Execution · Render Preparation · Render Submission ·
Worker · Asset I/O · NetworkModule) 을 소유 데이터 · 큐 · 주기 · 동기화 지점으로 정의하고 OS 스레드는 늘리지 않는다 — 규칙 T7 ~ T10
(복사본만 넘김 · 비결정적 결과는 명령으로 · 큐마다 순서 키 하나 · 새 스레드는 측정 + ADR). 표 · 상세는 [22-RUNTIME-V2](22-RUNTIME-V2.md) 2장,
결정은 [ADR-0086](adr/0086-runtime-architecture-v2.md). 예정된 새 스레드: NetworkModule I/O 하나 (v0.8 서버), Render (5.1 의 6 ms 조건).

## 6. 데이터 흐름 요약

```text
입력      Platform Event → InputSystem → Editor/Play 컨트롤 → SimCommand → Transport → Server
적용      Server Net IO → CommandValidator → CommandQueue → [Tick Stage 2] 적용
시뮬      [Tick] Spatial → Sensor → Behavior → Path → Movement → Interaction → Resolve → … → Structural
복제      [Tick Stage 18] Replication → 클라이언트별 Delta → Transport → ClientWorld
표현      ClientWorld → Interpolation → Extraction → RenderWorld → Renderer → RHI → Present
오디오    EventStream → (복제 Event) → AudioExtraction → IAudioBackend
저장      [EndTick] 스냅샷 복사 → Worker 직렬화 → 디스크
리플레이  적용된 SimCommand → ReplayRecorder (+ 30틱마다 WorldHash)
```

상세: 시뮬레이션 [03](03-SIMULATION.md) 8장, 네트워크 [08](08-NETWORK.md) 10장, 렌더링 [06](06-RENDERING.md) 9장.

---

## 7. 세 주기의 분리

```text
Simulation   30 TPS 고정                   (03-SIMULATION)
Snapshot     15 Hz 기본 = 2틱마다           (08-NETWORK) — 틱레이트의 약수만 허용
Rendering    60 FPS 이상, 가변              (06-RENDERING) — 스냅샷 사이를 보간
```

세 값은 서로 독립입니다. 어느 하나를 바꿔도 다른 둘의 코드가 바뀌지 않아야 합니다.

---

## 8. 확장 지점

| 무엇을 추가하나                   | 어디에                                                       | 건드리지 않는 것                 |
|-----------------------------------|--------------------------------------------------------------|----------------------------------|
| 새 콘텐츠(시뮬레이션 종류)        | `content/<pack>/` JSON                                       | 모든 C++                         |
| 새 범용 컴포넌트                  | `core/components/` + 리플렉션 + 버전                         | Render, Network(리플렉션이 처리) |
| 새 렌더 컴포넌트                  | `apps/client/presentation/components/`                       | Server, Core                     |
| 새 System                         | `core/systems/` + 파이프라인 Stage 등록 + `kSimVersion` 증가 | Render                           |
| 새 Rule effect op / Behavior 노드 | `core/rules/ops/`, `core/behavior/nodes/`                    | Render, Network                  |
| 새 렌더 백엔드                    | `render/<backend>/` + `IRenderDevice` 구현                   | Renderer 상위, Core, Editor      |
| 새 플랫폼                         | `platform/<os>/` + `IWindow` 구현                            | Core, Renderer 상위              |
| 새 Transport                      | `network/transport/` + `INetworkTransport` 구현              | Session 이상                     |
| 새 편집 명령                      | `core/command/` payload + Validator 규칙 + 에디터 툴         | Render                           |
