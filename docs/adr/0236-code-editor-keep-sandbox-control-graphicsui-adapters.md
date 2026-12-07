# ADR-0236. 코드 편집기 — Sandbox 컨트롤을 두고 GraphicsUI 조각을 어댑터로 (첫 어댑터: GXML · GCSS 구문 강조) (IDE-P6-01)

- 상태: **Accepted** · 날짜: 2026-12-02
- 관련: [ADR-0202](0202-sandbox-code-editor-control.md) (Sandbox CodeEditor — GUI-UP-04 대신), [ADR-0203](0203-content-panel-code-editor-line-syntax.md),
  [CODE_EDITOR_COMPARISON](../ide/CODE_EDITOR_COMPARISON.md), [UPSTREAM_REQUIREMENTS](../ide/UPSTREAM_REQUIREMENTS.md) IDE-UP-01

## 맥락

IDE-P6-01 은 Todo 였다 — "Sandbox CodeEditor ↔ GraphicsUI CodeEditorModel · TextDocument 비교 · 어댑터". 벤더한 GraphicsUI 에는
`CodeEditorModel` (TextDocument 위 캐럿 하나 · 옮기기 · 클립보드 · 되돌리기 · IME 조합 · 보이는 줄 배치), `TextDocument` (Piece Table ·
스냅샷 · 개정), `SyntaxHighlighter` (C++ · GXML · GCSS 증분), `LspClientSession` 이 있다. IDE 는 `.gxml` · `.gcss` 를 열지만 한 색이었다.

## 결정

1. **비교** — [CODE_EDITOR_COMPARISON](../ide/CODE_EDITOR_COMPARISON.md). CodeEditorModel 에는 구문 색 · 밑줄 · 중단점 · 접기 · 찾기 ·
   떠 있는 목록 · 설명 · 입력 칸이 없고, 다중 커서는 어느 쪽에도 없다.
2. **Sandbox 컨트롤을 둔다** — 지금 바꾸면 위 기능을 GraphicsUI 모델 위에 다시 만들어야 하고, 다중 커서도 생기지 않는다. GraphicsUI 에 바라는
   것은 UPSTREAM IDE-UP-01 에 구체적으로 (다중 커서 · 줄 장식 그리기 · 접기 · 떠 있는 것의 자리 · 찾기 칠하기).
3. **GraphicsUI 조각은 어댑터로** — 첫 어댑터 `editor/gui/GuiSyntaxHighlighter` (SandboxGuiKit): GraphicsUI `TextDocument` +
   `SyntaxHighlighter` 를 Sandbox 편집기의 `ICodeHighlighter` 로.
   - 버퍼 편집 번호가 바뀌면 칠할 때 한 번 맞춘다: 바뀐 첫 줄 (`firstChangedSince`) 부터 끝까지를 한 `applyEdit` 로 → 강조기 `applyEdit` (영향 줄만
     다시 훑는다). 기록 밖 · 다른 버퍼 · 언어 바꾸기면 처음부터. 이 문서의 되돌리기 이력은 쓰지 않는다 (편집기의 것).
   - 줄은 "\n" 으로 잇는다 (CRLF 문서도 줄 기준 바이트가 같게). 토큰 → CodeTokenKind (태그 · 키워드 · 전처리 = Keyword, 특성 · 속성 이름 = Name …).
4. **IDE** — `.gxml` · `.gcss` 를 이 어댑터로 칠한다 (`ideSupport().syntax` 켬, `IdeEditorPanel::configure` 의 gui 언어). SandboxScript · JSON
   은 Sandbox 강조기 그대로.
5. **이번에 하지 않는 것** — [계획]: CodeBuffer 의 저장소를 TextDocument 로 (큰 파일 측정 뒤), IME 조합 미리보기 (CodeEditorModel 의 조합 세션),
   C++ 파일 강조 (IDE 가 C++ 를 열 일이 생기면), Studio 의 GXML 편집, 끝 쪽 같은 줄을 빼는 좁은 맞추기.

## 결과

- 얻는 것: IDE 에서 Studio 화면 (GXML) · 스타일 (GCSS) 파일이 칠해진다. GraphicsUI 의 강조기를 고치지 않고 (벤더 그대로) 쓴다. 바꾸기 판단의
  근거가 문서로 남는다.
- 잃는 것: GXML · GCSS 문서는 GraphicsUI TextDocument 사본을 하나 더 든다 (편집 뒤 바뀐 줄부터 끝까지 다시 — 5,000 줄 Debug 13.8 ms).
- IDE-P6-01 Done.
- 시험:
  - `unit_client` "gui syntax adapter": 색 (태그 · 특성 · 글 · 주석) · 같은 번호는 다시 맞추지 않음 · 편집 뒤 일부 맞추기 · 40 번 편집 · 되돌리기 뒤 문서 =
    버퍼 · 다른 버퍼 · 언어 바꾸기 · CRLF · 토큰 사상, 큰 GXML 시간 (MESSAGE).
  - `unit_ide` "ide gxml · gcss": .gxml · .gcss 는 GuiSyntaxHighlighter, .ts 는 Sandbox 강조기, .md 는 없음. "ide file types": Gxml · Gcss 구문 색.
