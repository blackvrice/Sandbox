# ADR-0198. UI 디자이너 — 이벤트 · 바인딩은 서비스가 모양을 맞춰 쓰고, 패널은 모드 탭, 화면 비율은 한꺼번에 (UI-R6-04 일부)

- 상태: **Accepted** · 날짜: 2026-11-29
- 관련: [ADR-0197](0197-workspace-ui-designer-panel.md) (작업 공간 "UI 디자이너" 패널), [ADR-0196](0196-game-ui-format-keep-sandbox-documents.md)
  (형식 유지), [ADR-0103](0103-game-ui-input-controls-var-state-focus.md) (입력 컨트롤 — value 는 var:, on.change 는 signal),
  [ADR-0079](0079-game-ui-runtime-declarative-documents-renderer-adapter.md) (문서 · 바인딩)

## 맥락

ADR-0197 의 패널은 속성을 "키 — 값 JSON" 으로 하나씩 고친다. 이벤트 (`on.click` · `on.change`) 와 바인딩 (`{"bind": "var:…"}`) 도 그 칸으로 고칠
수는 있지만, 모양 (signal · action · ui · game 중 하나, ui 의 op · target, change 는 signal 만, 입력 컨트롤의 value 는 var: 만, 식의 접두와
칸) 을 사람이 JSON 으로 맞춰야 하고, 틀리면 검사 (U1 · U3 · U4) 가 저장 때 알린다. 미리보기는 해상도 하나씩만 본다 — 앵커가 비율마다 맞는지
보려면 ‹ › 를 여러 번 눌러야 한다. 스타일 편집 (styles.json) 은 다른 문서를 여는 일이라 따로 한다.

## 결정

1. **모양은 서비스가.** `UiDesignService` 에 UI 와 무관한 도우미 · 편집을 둔다 (ImGui 창도 쓸 수 있게 — Editor Services):
   `uiEventName` (button = click, 입력 컨트롤 = change, 그 밖 = 없음) · `uiEventOf` · `setEvent` (`UiEventSpec` — 종류 · 대상 · op · 값 → 검사와
   같은 모양의 `on` 하나, 없음 = `on` 빼기), `uiBindingSlots` (요소마다 값 칸 — text · button 의 `args/<i>` (+ 끝 다음 칸 — 8 개까지), progress 의
   value (꼭) · max, list 의 items (바인딩만), 입력 컨트롤의 value (var: 만 · 꼭), button · 입력 컨트롤의 disabled) · `uiBindingOf` · `setBinding`
   (`UiBindingSpec` — 고정 수 (disabled 는 true · false 도) 또는 var · session · component 접두 + 식, 식은 `ui::checkBinding` 으로 보고 틀리면
   거절) · `removeBinding` (꼭 있어야 하는 칸은 거절, args 는 뒤가 당겨지고 비면 뺀다). 틀린 것은 문서를 바꾸지 않는다 (되돌리기 칸도 없다).
2. **후보.** ui show · hide · toggle 의 대상 = 이 문서의 `"<문서 id>.<노드 id>"` (`targetCandidates`), theme = 문서 옆 styles.json 의 themes 와
   "none" (`themeCandidates` — 열 때 읽는다). 신호 · 행동 id 는 콘텐츠의 것이라 후보가 없다 (검사 U6 은 프로젝트 검사 — 디자이너는 콘텐츠 표 없이).
3. **패널은 모드 탭.** 오른쪽 칸 위에 [속성 · 이벤트 · 바인딩]. 이벤트 = ‹ 종류 › · ‹ op › · 대상 칸 · 값 칸 · 후보 › · 적용 (Enter) + 안내 줄
   (지금의 on JSON · 그 종류의 뜻), 바인딩 = 값 칸 목록 (지금 값 · 꼭 있어야 하면 *) · ‹ 출처 › (칸이 받는 것만) · 식 칸 · 적용 (Enter) · 빼기 +
   안내 둘. 보이지 않는 모드의 컴포넌트는 크기 0 상자 (GraphicsUI 배치는 트리의 모든 컴포넌트에 배치 하나를 요구한다 — 컴포넌트를 다시 게시해
   보임을 바꾸는 대신): 그리지 않고, 누를 수 없고, 단추 · 칸은 꺼서 포커스 차례에서 빠진다.
4. **화면 비율.** `kUiPreviewSizes` 에 1024 × 768 (4:3) · 2560 × 1080 (21:9) 를 더한다 (앞 넷의 차례는 그대로 — ImGui 창의 번호). 위 막대의
   "모두" = 해상도 전부를 칸마다 (넓으면 3 열, 아니면 2 열 — 이름 · 게임과 같은 그리기 · 고른 노드 강조). 칸을 누르면 그 해상도 하나로 돌아간다
   (모두 보기에서는 끌기가 없다).

## 결과

- 시험: `unit_editor` "ui designer (UI-R6-04)" 둘 (이벤트 — ui hide · game · 없음, 빈 대상 · 모르는 op · 이벤트 없는 요소 거절 (문서 그대로) · 이미
  없음은 바꾸지 않음 / 바인딩 — 인자 더하기 · 고정 수 · 틀린 식 거절 · 버튼의 칸 아님 · disabled true · 빼기 (당겨짐 · 비면 args 빼기) / 입력 컨트롤 —
  var: 만 · 꼭 · change 는 signal 만 / progress — component max · value 꼭 / 대상 후보 14 · 테마 후보 eco.night · none) + `unit_client` "ui designer panel
  (UI-R6-04)" (rabbit_guard hud — 탭 · 크기 0 상자, feed 버튼 action → ui hide (후보 › 둘째) → theme (eco.night) → game start → 없음 → signal (정수 아닌 값
  거절 · 7), 글은 이벤트 없음, score 의 args/2 고정 5 · session → var 거절 · 빼기 당겨짐, energy value 빼기 꺼짐 · max 빼기, 모두 6 칸 → 넷째 칸 =
  1024 × 768, 저장).
- 남음 (UI-R6-04): 스타일 편집 (styles.json — 다른 문서 · 같은 되돌리기). 실제 창 확인은 사람 QA.
