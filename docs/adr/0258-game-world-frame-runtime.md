# ADR-0258. 게임의 월드 프레임을 한 곳에 — GameWorldFrame (게임 키 · 월드 입력 차례 · RenderWorld · 구간 시간)

- 상태: **Accepted** · 날짜: 2026-12-03
- 관련: [ADR-0252](0252-world-input-controls-runtime.md) (월드 입력 부품 — 조각 4), [ADR-0257](0257-world-step-session-flow-runtime.md)
  (월드 진행 · 세션 흐름 — 조각 5), [ADR-0251](0251-application-game-frame-parts.md) (상태 기계 · 구간 시간), [ADR-0248](0248-client-runtime-library.md)
  (게임 런타임), [ADR-0243](0243-platform-program-separation-plan.md) (APP-B-02)

## 맥락

조각 4 · 5 로 부품 (CameraControl · BoxSelect · PlayInput · stepWorld) 은 런타임에 있지만, 그 상태 (RenderWorld · 자세히 보기 · 구간 시간 ·
스크립트 소리 수) 와 게임 엔진 키 (종료 · Esc · 카메라 · 선택 · 시뮬레이션 · 격자 · 자세히) 와 월드 입력의 차례는 여전히 Application 의
멤버 · 함수였다. 게임 앱 클래스가 Studio 없이 같은 차례를 돌리려면 그것이 한 덩어리로 런타임에 있어야 한다.

## 결정

1. **런타임 (SandboxClientRuntime) — `apps/client/GameWorldFrame`**:
   - `GameKeys::lookup(ActionMap)` — 게임 프레임이 읽는 엔진 키. 맵이 바뀌면 `keysChanged` (게임 키도 다음 프레임에 다시).
   - `syncViewport(프레임버퍼)` · `input(세션, GameWorldInput, 쥔 행동, 에디터 훅)` — 차례는 그대로: 카메라 → 쥔 행동 (클릭 = PlayerAction,
     Esc = 놓기) → 게임 키 (PlayInput) → 클릭 (훅이 있으면 훅, 없으면 박스 선택) → 격자 · 자세히 → 휠 → 시뮬레이션 키. 결과 = 제목 줄을
     다시 · 행동 키 이름표가 바뀜.
   - `step(세션, dt, 끄는 박스)` = stepWorld + 박스 오버레이 (추출 구간에), `addTimings`, `setDetailOverlay` (바뀔 때만 세션에).
   - 상태: RenderWorld · CameraControl · BoxSelect · PlayInput · 자세히 보기 · FrameTimingStats · 스크립트 소리 수.
2. **에디터는 훅으로** — `WorldPointerHook (Camera2D&, 커서 픽셀) → bool`. Studio (Application) 가 편집 통로가 있을 때 에디터 툴 · F 초점을
   넘긴다. 런타임은 에디터를 모른다. Studio 키 (툴 · 되돌리기 · 초점 · 빠른 저장 · 패널) 와 에디터 오버레이는 Application 에 남는다.
3. include 규칙 `CLIENT_RUNTIME` 에 새 파일. 단위 시험 test_game_world_frame (가짜 세션 — 키 · 뷰포트 · 시뮬레이션 키 · 격자 · 자세히 ·
   박스 선택 ↔ 훅 · 쥔 행동 · step · 구간 시간).

## 결과

- 얻는 것: 게임 앱 클래스가 월드 프레임을 멤버 하나로 갖는다 — Application 의 월드 쪽 멤버 일곱 · 게임 키 열여섯이 빠졌다.
- 잃는 것: 앱이 입력 값을 `GameWorldInput` 으로 옮겨 담는 줄, 에디터 훅의 람다.
- 동작 · 차례 · 구간 시간의 뜻은 같다 (시험 · 골든 영향 없음 — 시뮬레이션 밖).
