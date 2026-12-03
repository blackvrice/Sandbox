# ADR-0259. 게임 앱 GameApp — 프레임 루프는 게임 층, Studio 는 IGameAppHost 로 끼어든다

- 상태: **Accepted** · 날짜: 2026-12-03
- 관련: [ADR-0258](0258-game-world-frame-runtime.md) (GameWorldFrame — 조각 6), [ADR-0257](0257-world-step-session-flow-runtime.md) (조각 5),
  [ADR-0251](0251-application-game-frame-parts.md) (조각 3), [ADR-0250](0250-client-game-layer-library.md) (게임 층),
  [ADR-0243](0243-platform-program-separation-plan.md) (APP-B-02 · C-02)

## 맥락

조각 3 ~ 6 으로 게임 프레임의 부품 (상태 기계 · 구간 시간 · 게임 UI · 키 다시 묶기 · 월드 입력 · 월드 진행 · 세션 흐름 · GameWorldFrame) 은
런타임 · 게임 층에 있지만, 그것을 한 프레임으로 엮는 루프 (`Application::frame`) 는 Studio 클래스 안에 Studio 일과 섞여 있었다. Client 가
제작 코드를 링크하지 않으려면 (C-02) 게임만 도는 프레임 루프가 Studio 밖에 있어야 한다.

## 결정

1. **게임 층 (SandboxClientGame) — `apps/client/GameApp`**: 창 · 입력 · 엔진 키 · 상태 기계 · 프레임 수 · 종료 코드 · 제목 · GameWorldFrame ·
   GameUiFrame · KeyRebinder · "행동" 상태를 갖고 `frame(host)` 가 차례를 그대로 돈다 — 창 이벤트 → 입력 (패드) → ImGui 입력 · 게임 UI
   길 · 캡처 · 게임 UI 글자 입력 → 키 다시 묶기 · 엔진 키 → 종료 키 → 오디오 → 월드 → UI (호스트 화면 → 쥔 행동 정리 · 게임 UI · 스크립트
   글자) → 렌더 · 구간 시간 → 세션 흐름 → 끝 조건 → 상태 전이 → 제목. `run(host, pacer)`, 진단 줄 `statusLine`.
2. **`GameConfig`** — 게임 프레임의 설정 칸 (maxFrames · renderer · world · fixedDt · ui · quitWhen · 로케일 · 키 · 게임 UI 배율 · 패드).
   `AppConfig : GameConfig` (칸 이름 그대로 — main · 시험 변경 없음). GameApp 은 Application 의 설정을 참조로 빌린다 (Studio 가 세션을
   바꾸면 world 칸이 바뀐다).
3. **`IGameAppHost`** — Studio 가 끼어드는 자리 (기본은 아무것도 안 함 — 게임만): ImGui 프레임 앞 (레이아웃), 호스트 UI 캡처 · 다시 묶기 중
   막는 자리 (GraphicsUI 작업 공간), 키가 바뀜 (Studio 키), 엔진 키 뒤 (늦은 소식), 월드 클릭 훅 (에디터) · 월드 입력 뒤 (빠른 저장) ·
   에디터 오버레이, UI (셸 · 패널 · 홈 · Player 화면), 렌더 뒤 (홈 · 빌드 · 자동 저장 · 레이아웃 · 리플레이), 상태 전이 (끝낼 때 저장),
   제목 · 진단 줄의 월드 칸. `Application` 은 `private IGameAppHost` 로 이것만 구현하고 `frame()` · `run()` 은 GameApp 에 넘긴다.
4. **"행동" 창 (ActionPanel) 은 게임 층으로** — 쥔 행동은 게임 입력의 일부 (GameApp 이 갖는다). 행동 목록이 없어지면 쥔 것을 놓는 일은
   GameApp (UI 단계).
5. include 규칙 `CLIENT_GAME` 에 GameApp · ActionPanel. 단위 시험 test_game_app (Studio 없이 — 상태 흐름 · 진행 · 렌더 · 제목 · 끝 조건 · 실패
   종료 코드 · 호스트 훅 차례).

## 결과

- 얻는 것: Studio 없이 게임 프레임이 돈다 — 게임 실행 파일 (C-02) 이 GameApp 위에 설 수 있다. Application 에서 창 이벤트 · 입력 ·
  상태 기계 · 제목 · 월드 진행 코드가 빠지고 Studio 일만 남았다.
- 잃는 것: 차례 사이의 Studio 일이 훅 이름으로 흩어진다 (UI 하나는 큰 drawUi). 게임 UI · 스크립트 글자는 호스트 화면 뒤에 그린다 —
  둘 다 ImGui 배경 목록이라 보이는 것은 같다.
- 동작 · 구간 시간의 뜻은 같다 (클라이언트 · 작업 공간 · 에디터 시험 그대로 통과).
