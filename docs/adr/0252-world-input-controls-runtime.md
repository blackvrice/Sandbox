# ADR-0252. 월드 입력 부품을 게임 런타임으로 — 카메라 · 박스 선택 · 게임 키 (WorldControls)

- 상태: **Accepted** · 날짜: 2026-12-03
- 관련: [ADR-0251](0251-application-game-frame-parts.md) (부품 꺼내기 — 조각 3), [ADR-0248](0248-client-runtime-library.md) (게임 런타임),
  [ADR-0049](0049-game-keys-pack-presentation-camera-start-demo-mode.md) (게임 키 · 카메라 처음 자리), [ADR-0143](0143-input-contexts-menu-consumes-game-keys.md)
  (입력 Context), [ADR-0243](0243-platform-program-separation-plan.md) (APP-B-02)

## 맥락

Application::handleWorldInput 은 게임 쪽 (카메라 · 선택 · 게임 키 · 시뮬레이션 단축키) 과 Studio 쪽 (에디터 툴 · 초점 · 쥔 행동 · 빠른 저장) 을 한
함수에서 다룬다. 게임 앱 클래스 (B-02 다음 조각) 가 Studio 없이 월드를 움직이려면, UI · 에디터를 모르는 월드 입력이 런타임에 있어야 한다.

## 결정

1. **런타임 (SandboxClientRuntime) — `apps/client/WorldControls`**:
   - `CameraControl` — 처음 자리 (game.camera_start 는 월드 generation 마다 한 번, 없으면 월드 전체에 맞춤) · Home · 키 이동 · 끌기 (`update`),
     휠 확대 (`zoom` — 클릭 처리 뒤에, 같은 프레임의 클릭이 확대 전 화면을 보게).
   - `BoxSelect` — 점 · 4 px 넘게 끌면 박스 · 더하기 · Esc 해제 · 끄는 박스 그리기 (에디터가 없을 때).
   - `PlayInput` — 팩 게임 키 (바인딩 · 행동이 바뀌면 다시), 입력 Context · 트리거 시계, client 스크립트 입력, play.action.<id> → 커서 자리
     PlayerAction. 행동 키 이름표가 바뀌면 새 표를 돌려준다 ("행동" 창은 앱 쪽). 엔진 맵이 바뀌면 `invalidate`.
2. 부품은 엔진 키 (ActionMap · ActionState) 를 모른다 — 앱이 그 프레임의 눌림을 값으로 넘긴다 (`CameraInput` · 불 값). 에디터 · 쥔 행동 ·
   시뮬레이션 단축키 · 빠른 저장은 Application 에 남는다 (다음 조각에서 게임 앱 · Studio 로 나눈다).
3. include 규칙 `CLIENT_RUNTIME` 에 새 파일. 단위 시험 test_world_controls (Application 없이).

## 결과

- 얻는 것: 게임 앱 클래스가 쓸 월드 입력이 런타임에 있다 — 상태 기계 · 구간 시간 (ADR-0251) 과 함께 게임 프레임의 바닥.
- 잃는 것: 앱이 눌림을 값으로 옮겨 적는 줄이 는다 (CameraInput).
- 동작 · 차례 (처음 자리 → 이동 → 끌기 → 행동 · 게임 키 → 에디터 · 선택 → 휠) 는 같다.
