# ADR-0257. 월드 진행 · 세션 흐름을 게임 런타임으로 (WorldStep), 스크립트 오버레이를 게임 층으로

- 상태: **Accepted** · 날짜: 2026-12-03
- 관련: [ADR-0251](0251-application-game-frame-parts.md) (상태 기계 · 구간 시간 — 조각 3), [ADR-0252](0252-world-input-controls-runtime.md)
  (월드 입력 — 조각 4), [ADR-0248](0248-client-runtime-library.md) (게임 런타임), [ADR-0250](0250-client-game-layer-library.md) (게임 층),
  [ADR-0067](0067-client-scripts-domain-client-onupdate-read-only-display.md) (개체 위 스크립트 글자), [ADR-0243](0243-platform-program-separation-plan.md) (APP-B-02)

## 맥락

`Application::frame` 은 InWorld 한 프레임의 월드 진행 (관심 영역 → update → client 스크립트 소리 이벤트 → RenderWorld 다시 채우기) 과
프레임 끝의 세션 흐름 (접속 · 월드 실패 → 종료, MainMenu → Connecting → InWorld) 을 직접 적는다. 게임 앱 클래스 (B-02 다음 조각) 가
Studio 없이 같은 차례로 돌려면 이 둘이 UI · 제작 코드를 모르는 런타임에 있어야 한다. 개체 위 스크립트 글자 (`drawScriptOverlay`) 는
"스크립트 프로파일" 패널 (Studio 쪽 진단) 과 한 파일에 있어 게임 층이 쓸 수 없었다.

## 결정

1. **런타임 (SandboxClientRuntime) — `apps/client/WorldStep`**:
   - `stepWorld(IWorldSession&, RenderWorld&, Camera2D&, dt)` → `WorldStepResult {worldS, extractS, scriptSounds}` — `setView(카메라가 보는 곳)`
     → `update(dt)` → `takeScriptSounds` (세기 · debug 기록만 — v0.5 M2-T6 그대로) → `reset` · `extract`. 오버레이 (끄는 박스 · 에디터 자리)
     는 부른 쪽이 뒤에 더하고 그 시간을 extractS 에 더한다. 오디오 듣는 자리 (`setListener`) 는 앱이 그 앞에서.
   - `advanceSession(AppStateMachine&, const IWorldSession&)` — 요청이 이미 있으면 그대로. Connecting · InWorld 에서 세션 실패면 Shutdown 을
     요청하고 실패 글자를 돌려준다 (기록 · 종료 코드 1 은 앱). MainMenu → Connecting (세션이 있으면 메뉴를 거치지 않는다), Connecting ·
     준비됨 → InWorld.
2. **게임 층 (SandboxClientGame) — `apps/client/ui/ScriptOverlay`**: `drawScriptOverlay` (ImGui 배경 목록에 개체 위 글자) 를 ScriptPanel 에서
   꺼낸다. ScriptPanel 에는 "스크립트 프로파일" 패널만 남는다 (SandboxClientApp).
3. include 규칙 — `CLIENT_RUNTIME` 에 WorldStep, `CLIENT_GAME` 에 ScriptOverlay. 단위 시험 test_world_step (가짜 세션 — 차례 · 시간 · 소리 수 ·
   상태 흐름, Application 없이).

## 결과

- 얻는 것: 게임 앱 클래스가 쓸 게임 프레임의 몸통 (월드 진행 · 세션 흐름 · 개체 위 글자) 이 층에 있다 — 조각 3 · 4 와 합쳐 Application 에
  남은 게임 쪽은 부르는 차례뿐.
- 잃는 것: 없음 (함수 두 개 · 파일 하나 옮김).
- 동작 · 차례 · 구간 시간의 뜻은 같다 (월드 = update, 추출 = reset · extract + 오버레이).
