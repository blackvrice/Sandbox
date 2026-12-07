# ADR-0238. 코드 편집기 여러 커서 — CodeBuffer 의 더한 선택, 커서마다 편집은 한 되돌리기 단계 (IDE-P5-04)

- 상태: **Accepted** · 날짜: 2026-12-02
- 관련: [ADR-0202](0202-sandbox-code-editor-control.md) (CodeEditor · CodeBuffer), [ADR-0233](0233-code-editor-line-ops-comment-auto-close.md)
  (줄 단위 일 · 짝), [ADR-0236](0236-code-editor-keep-sandbox-control-graphicsui-adapters.md) (GraphicsUI CodeEditorModel 에도 여러 커서가 없다)

## 맥락

IDE-P5-04 의 남은 것 — 다중 커서 · 분할 편집. GraphicsUI CodeEditorModel 에도 선택은 하나다 (ADR-0236 비교). Sandbox 편집 컨트롤에 직접 더한다.

## 결정

1. **선택** — CodeBuffer 의 주 선택 (`selection()` — 마지막에 더한 것) + 더한 선택 (`extraSelections()`). `addSelection` (새 것이 주), 겹치거나 같은
   자리면 합친다 (`normalizeSelections`). `setSelection` · `moveTo` · `selectAll` · `setText` · `assign` 은 하나로.
2. **편집** — 치기 · 붙여넣기 · Enter (그 줄의 들여쓰기) · Tab (다음 탭 칸까지 빈칸) · Backspace · Delete (낱말 포함) 는 커서마다:
   선택마다 편집을 만들고 (겹치면 앞 것 끝으로 자른다), 걸친 줄 구역 하나를 새 글로 바꾼다 — **한 되돌리기 단계**. 되돌리기 기록 (Edit) 이 더한
   선택도 둔다 (되돌리면 · 다시 하면 커서들이 돌아온다). 커서마다 치기는 이어 치기로 합치지 않는다 (글자마다 한 단계 — [계획]).
3. **옮기기** — `forEachSelection(op)`: 더한 것을 하나씩 주 선택 자리에 놓고 같은 옮기기 (← → 낱말 · Home · End · ↑ ↓ — x 는 커서마다). PgUp · PgDn 은 하나로.
4. **하나로만 하는 것** — 줄 단위 일 (줄 옮기기 · 한 벌 더 · 줄 주석 · 내어쓰기), 짝 자동 닫기 · 짝 지우기 · 블록 Enter, 찾아 바꾸기 — 주 커서만 하고
   더한 것은 버린다 (되돌리면 돌아온다).
5. **키** (CodeEditor) — Alt+누르기 = 그 자리에 커서, Ctrl+Alt+↑↓ = 맨 위 · 맨 아래 커서의 위 · 아래 줄 같은 x 에, Ctrl+D = 빈 선택이면 낱말을
   고르고 아니면 다음 같은 글 (대소문자 구분 · 끝이면 처음부터 · 고른 곳은 건너뛴다), Ctrl+Shift+L = 모든 같은 글, Esc = 하나로 (하나면 화면의 것).
   복사 · 잘라내기 = 빈 것이 아닌 선택들을 문서 차례로 줄로 잇는다, 붙여넣기 = 줄 수가 커서 수와 같으면 하나씩 (`insertEach`).
6. **그리기** — 선택 · 캐럿을 모두 칠한다.
7. **분할 편집은 하지 않는다** — 한 문서를 두 보기 (캐럿 · 스크롤은 저마다) 로: CodeBuffer 가 글 · 선택 · 되돌리기를 함께 들고 있어 글과 보기를
   나누는 구조 바꿈이 필요하다 [계획]. IDE-P5-04 는 Partial (분할 편집만 남음).

## 결과

- 얻는 것: 같은 이름 여럿 고치기 (Ctrl+D) · 여러 줄 끝에 붙이기 (Ctrl+Alt+↓ · End) 가 한 되돌리기 단계로.
- 잃는 것: 커서마다 치기는 글자마다 한 되돌리기 단계. 줄 단위 일 · 짝은 주 커서만.
- 시험:
  - `unit_client` "code buffer multi-cursor": 더하기 · 같은 자리 합치기 · 치기 · 낱말 지우기 · 되돌리기 / 다시 하기 (커서도) · End · Enter · Tab ·
    줄 처음 Backspace (줄 잇기 — 편집이 겹치지 않음) · 줄 옮기기는 하나로 · moveTo 는 하나로 · Ctrl+D (낱말 · 다음 · 처음부터 · 모두 고름) ·
    Ctrl+Shift+L · 붙여넣기 나누기 · 줄 수가 다르면 모두에.
  - `unit_client` "code editor multi-cursor": Ctrl+Alt+↓ · 커서마다 치기 · End · 복사 · Esc (하나로 · 화면으로) · Ctrl+Z 한 단계씩 · Alt+누르기 ·
    Ctrl+D · 짝 자동 닫기는 하나일 때만.
