# ADR-0199. UI 디자이너 스타일 편집 — 문서 옆 styles.json 을 같은 DocumentService 로, 칸 하나씩, 저장은 둘 다 (UI-R6-04)

- 상태: **Accepted** · 날짜: 2026-11-29
- 관련: [ADR-0198](0198-ui-designer-events-bindings-aspect-ratios.md) (이벤트 · 바인딩 탭), [ADR-0197](0197-workspace-ui-designer-panel.md) (디자이너
  패널), [ADR-0079](0079-game-ui-runtime-declarative-documents-renderer-adapter.md) (styles.json · 테마)

## 맥락

UI-R6-04 의 남은 것은 스타일 편집이다. 스타일은 UI 문서가 아니라 팩의 `presentation/ui/styles.json` (`{"styles": {"<팩>.<이름>": {color ·
border · fontSize · padding}}, "themes"?}`) 에 있고, 노드는 `style` 키로 이름을 부른다. ADR-0197 은 이 파일을 열 때 한 번 읽어 미리보기에만 썼다
(고칠 수 없고, 다른 편집기가 고쳐도 다시 열 때까지 몰랐다).

## 결정

1. **같은 DocumentService.** `UiDesignService::open` 이 문서 옆 styles.json 을 DocumentService 로 연다 (있으면). 스타일 편집 = 그 문서 전체를 다시
   쓴 글 (`setText` — UI 문서와 같은 되돌리기 줄). 미리보기의 스타일 표 (`styles()`) 는 그 문서의 지금 글에서 (글이 바뀔 때만 다시 — 되돌리기 ·
   글 편집기의 편집도 본다; 틀린 칸이 있는 스타일만 빠진다).
2. **칸 하나씩.** `setStyleField` (kUiStyleFields — color · border · fontSize · padding) · `removeStyleField` · `addStyle` (빈 객체, "<이름>" 이면
   팩 접두를 붙인다 — 이미 있거나 이름이 틀리면 거절). 값의 모양은 **그 칸 하나만 가진 표를 `ui::parseUiStyles` 에** 넣어 본다 — 검사와 같은 규칙
   · 같은 메시지, 틀리면 문서를 바꾸지 않는다. 스타일 지우기 · 이름 바꾸기 · 테마 편집은 하지 않는다 (부르는 노드가 깨진다 — 글 편집기로).
3. **표가 없으면 만든다.** styles.json 이 없는 팩에서 `addStyle` 은 `{"styles": {}}` 를 원자적으로 쓰고 연다 (파일 만들기는 되돌리지 않는다 — 그
   뒤의 편집부터 되돌린다).
4. **저장은 둘 다.** `save` 는 UI 문서 검사와, 스타일 문서를 고쳤으면 그 검사 (parseUiStyles 오류) 를 먼저 모두 보고 하나라도 오류면 아무것도 쓰지
   않는다. 통과하면 UI 문서 · (고쳤으면) 스타일 문서를 쓴다.
5. **패널.** 오른쪽 탭에 "스타일": 스타일 목록 (● = 고른 노드의 것 — 노드를 고르면 그 줄로) · 노드에 쓰기 · 노드에서 빼기 (`style` 키) · ‹ 칸 › ·
   값 칸 (JSON — Enter = 적용) · 안내 둘 (스타일 JSON · 칸의 모양) · 적용 · 칸 빼기 · 새 이름 + 더하기. 스타일 JSON 은 스타일 모드일 때만 읽는다.

## 결과

- 시험: `unit_editor` "ui designer (UI-R6-04)" 스타일 둘 (rabbit_guard — 이름 · 팩 · 미리보기 표가 고친 글을 따름, 색 셋 · fontSize 0 · 모르는 칸 · 없는
  스타일 거절 (문서 그대로), 칸 빼기, 더하기 · 겹침 · 틀린 이름, 되돌리기 · 다시, 저장 (UI 문서 바이트 그대로 · themes 그대로), 스타일 문서 오류면 저장
  거절 / tictactoe (표 없음) — 편집 거절, 더하기가 styles.json 을 만든다 · 노드에 쓰기 · 검사 통과 · 저장) + `unit_client` "ui designer panel (UI-R6-04):
  style tab" (뿌리의 eco.bar · color 값, border 고치기 (Enter), fontSize 0 거절, padding 빼기, 노드에서 빼기 · eco.meter 쓰기, title 더하기, 저장 둘 다).
- UI-R6-04 완료 (이벤트 · 바인딩 · 화면 비율 — ADR-0198, 스타일 — 이 ADR). 실제 창 확인은 사람 QA.
