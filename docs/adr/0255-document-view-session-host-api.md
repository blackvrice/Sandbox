# ADR-0255. GXML 화면 호스트 (uihost::DocumentView) 를 DocumentSession 1.0.0 의 호스트 API 로 — 포커스 · Tab · 캐럿 · 클립보드 · 휠

- 상태: **Accepted** · 날짜: 2026-12-03
- 관련: [ADR-0175](0175-studio-gui-location-gxml-adoption.md) (결정 5 — GXML 화면의 호스트, 어림 셋을 이 ADR 이 바꾼다),
  [ADR-0253](0253-graphics-ui-core-1-0-0-revendor.md) (GraphicsUI 1.0.0), [UPSTREAM_REQUIREMENTS](../graphics-ui-refactor/UPSTREAM_REQUIREMENTS.md)
  GUI-UP-14 · 15

## 맥락

ADR-0175 결정 5 의 DocumentView 는 DocumentSession 의 공개 API 가 pointer · key · editText · find · render 뿐이라 셋을 어림했다 — 포커스
(누른 대상이 TextBox 면 그것), IME 자리 (TextBox 상자의 왼쪽), Tab · 휠은 보내지 않음. 클립보드는 Core 의 편집 콜백이 비워 GXML 글자 칸의
복사 · 붙여넣기가 되지 않았다. GraphicsUI 1.0.0 (ADR-0253) 이 GUI-UP-14 를 채웠다: `focus · focusedId · setFocus · moveFocus`, `selection`,
IME 조합, `DocumentHost::read/write_clipboard`, `scroll · scrollOffset`, `mount · unmount` (호스트 트리에).

## 결정

1. **포커스는 Core 에 묻는다** — 누르기 · 키 · Tab · frame 뒤에 `focusedId()`. 문서의 TextBox 일 때만 글자 대상 (`focusedTextId`).
2. **Tab · Shift+Tab** — 세션의 key 가 처리하지 않은 Tab 이면 `moveFocus(forward · backward)` (UiHost 와 같은 호스트 몫).
3. **IME 자리 = 캐럿** — `selection(id).caret` (UTF-8 바이트) 까지의 글자 너비를 그 TextBox 가 그린 `DrawText` (DisplayList — Core 가 패딩 ·
   글꼴 크기를 적용한 자리 · 글자) 에서 잰다. 글꼴은 `create(…, const ITextMeasure*)` — 없으면 `ApproxTextMeasure`. 글자가 없으면 상자 왼쪽.
4. **클립보드** — 화면의 Setup 이 콜백을 주지 않았으면 뷰가 `DocumentHost::read/write_clipboard` 를 채워 `setClipboard` (창의 것) 로 잇는다.
   Studio 설정 화면은 창의 클립보드를 준다 (홈 · 작업 공간과 같은 것).
5. **휠** — `scroll(마지막 포인터 자리, -dx · kWheelStep, -dy · kWheelStep)` (휠 y 양수 = 위 → 오프셋 감소). 오프셋은 Core 가 클램프 · 보관한다.
   1.0.0 의 `render` 는 그 오프셋을 배치 · 그리기에 반영하지 않는다 (시험으로 확인 — 상자 y 그대로) → upstream **GUI-UP-15**. 스크롤이
   필요한 화면은 아직 C++ (MIGRATION_GUIDE).
6. **호스트 트리 마운트 (`DocumentSession::mount`) 는 쓰지 않는다.** 혼합 트리의 배치 · 그리기 · hit-test 를 누가 하나가 업스트림에서 계획
   (P14-03 · 04 — 네이티브 혼합 호스트) 이라, 문서는 지금처럼 자기 트리로 돌고 C++ 화면과는 화면 단위로 나뉜다 (ADR-0177 의 패널별 호스트와
   같은 모양). IME 조합 미리보기 (`beginComposition` …) 는 PlatformEvent 에 조합 이벤트가 없어 (S-04) 쓰지 않는다.

## 결과

- 얻는 것: GXML 글자 칸에서 Tab 순회 · 복사 · 잘라내기 · 붙여넣기 · 정확한 IME 후보 창 자리가 된다. 포커스를 추측하지 않는다 (단추 ·
  Tab 으로 옮긴 포커스도 맞다). 시험 (test_document_view — Tab · 캐럿 · 클립보드 · 휠 4 건 추가).
- 잃는 것: 휠은 오프셋만 움직인다 (GUI-UP-15 까지 그리기 변화 없음). 캐럿 너비는 뷰가 받은 글꼴로 잰다 — 렌더러 글꼴과 다르면 어긋난다
  (지금 Studio 는 측정기를 넘기지 않아 어림 — 렌더 어댑터의 글꼴 측정을 넘기는 일은 SdkRenderer 전환 (GUI-UP-01) 때).
- ADR-0175 결정 5 의 "어림 · 휠 없음" 은 이 ADR 로 대체된다 (0175 의 나머지 결정은 그대로).
