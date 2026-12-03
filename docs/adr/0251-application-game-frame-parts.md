# ADR-0251. Application 의 게임 프레임 부품을 층으로 — 상태 기계 · 구간 시간 (런타임), 키 다시 묶기 진행 · 게임 UI 한 프레임 (게임 층)

- 상태: **Accepted** · 날짜: 2026-12-03
- 관련: [ADR-0250](0250-client-game-layer-library.md) (게임 앱 층 — 받을 자리), [ADR-0248](0248-client-runtime-library.md) (게임 런타임),
  [ADR-0243](0243-platform-program-separation-plan.md) (APP-B-02), [ADR-0102](0102-key-overrides-in-user-input-json.md) (키 다시 묶기)

## 맥락

`Application` (apps/client — SandboxClientApp) 은 3,100 줄이 넘는 한 클래스에 게임 프레임 (상태 기계 · 월드 진행 · 카메라 · 입력 · 게임 UI ·
오디오 · Player) 과 Studio (셸 · 패널 · 에디터 · 명령 · 빌드 · 테스트 세션) 를 섞어 갖는다. 게임 앱 층 (ADR-0250) 이 생겼지만 그 안의 코드는
아직 Application 의 멤버 함수라 Studio 없이 쓸 수 없다. 한 번에 둘로 쪼개면 검증할 수 없으니, Studio 를 모르는 부품부터 하나씩 꺼낸다.

## 결정

1. **런타임 (SandboxClientRuntime) — `apps/client/AppStates`**: `AppState` · `WorldMode` · 전이 표 (`transitionAllowed`) · 이름, `AppStateMachine`
   (요청 → 프레임 경계의 `applyPending` — 전이의 부수 효과 (자동 저장 마침 · 테스트 세션 끝 · 배치 저장) 는 앱이 결과를 보고 한다),
   `FrameTimings` · `FrameTimingStats` (0.5 초 평균 · 전체 · 상위 % — 6 만 표본까지), `describeEvent` (--log-input). UI · 창을 모른다.
2. **게임 층 (SandboxClientGame)**:
   - `KeyRebinder` (ui/KeysPanel): 편집기 · "키" 패널 상태 · 저장 파일 (input.json — 비면 안전 모드). `capture(raw, pointerBlocked)` ·
     `apply(request)` 이 바뀌었으면 true — 앱이 맵 · ActionId · 게임 키를 다시 쓴다. "포인터가 UI 위" 는 앱이 정해 넘긴다 (ImGui 창 ·
     GraphicsUI 작업 공간 — Studio 를 모르게).
   - `GameUiFrame` (ui/GameUiFrame): 게임 UI 층 · 폰트 사슬 글자 덮기 · 패드 스틱 방향. `route(world, raw, {창 크기 · 배율 · 도구 패널이
     마우스 · 키보드를 쓰나 · 마지막 자리})` 가 세션 → 층 · 배치 · 포인터 · 키보드 · 패드 → 세션 명령, `draw` 는 ImGui 배경 목록,
     `localize` 는 "@<키>" 표시 이름.
3. Application 은 이 부품을 멤버로 갖고 같은 차례로 부른다 — 동작 · 시험 접근자 (`state` · `timings` · `keyBindings` · `keysPanel` · `gameUi`)
   는 그대로. include 규칙 (`CLIENT_RUNTIME` · `CLIENT_GAME`) 에 새 파일을 더한다.

## 결과

- 얻는 것: 게임 앱 클래스 (다음 조각) 가 Studio 없이 쓸 부품 셋이 생겼고, 단위 시험 (test_app_states) 이 Application 없이 본다.
  Application 이 약 360 줄 줄었다.
- 잃는 것: 프레임 함수 (`frame`) 는 아직 하나다 — 월드 진행 · 카메라 · 입력 · 오디오 · Player 프레임과 Studio 셸을 나누는 일은 남는다
  (다음 조각: 게임 앱 클래스 → StudioApplication).
- 동작 · 형식 · 시뮬레이션은 같다.
