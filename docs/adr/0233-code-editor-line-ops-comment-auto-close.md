# ADR-0233. 코드 편집기 줄 옮기기 · 한 벌 더 · 줄 주석 · 괄호 · 따옴표 자동 닫기 — CodeBuffer 의 한 되돌리기 단계, 언어마다 CodeEditing (IDE-P5-04)

- 상태: **Accepted** · 날짜: 2026-12-01
- 관련: [ADR-0202](0202-sandbox-code-editor-control.md) (CodeEditor · CodeBuffer), [ADR-0210](0210-code-editor-indent-folding-rows.md) (접기),
  [ADR-0206](0206-workspace-script-hover-signature-tip.md) (서명 안내), [ADR-0228](0228-ide-settings-screen-property-grid.md) (설정 화면), [docs/ide](../ide/README.md)

## 맥락

IDE-P5-04 는 Todo 였다 — 분할 편집 · 다중 커서 · 줄 이동 · 주석 토글 · 괄호 자동 완성. 다중 커서 · 분할 편집은 GraphicsUI CodeEditorModel
(IDE-P6) 를 기다린다. 나머지 셋은 Sandbox 코드 편집 컨트롤 (CodeEditor · CodeBuffer — GUI-UP-04 대신) 만으로 된다. 지금은
- Alt+↑↓ 가 보통 위아래 옮기기다 (줄을 옮기려면 잘라 붙여야 한다),
- 줄을 주석으로 막으려면 줄마다 "//" 를 친다,
- 여는 괄호 · 따옴표를 쳐도 닫는 글자는 손으로 친다.

## 결정

1. **편집은 CodeBuffer 에 — 모두 한 되돌리기 단계** (걸친 줄 구역 하나를 바꾼 글로 — `indent` · `replaceRanges` 와 같은 길).
   - `moveLines(down)` — 고른 줄 (indent 와 같은 규칙: 여러 줄의 끝이 줄 처음이면 그 줄은 빼고) 을 위 · 아래 줄과 바꾼다. 선택도 같이.
     끝이면 false.
   - `duplicateLines(down)` — 고른 줄을 그 아래에 한 벌 더. down 이면 선택이 새 줄로.
   - `toggleLineComment(token)` — 글이 있는 줄이 모두 token 으로 (들여쓰기 뒤) 시작하면 token 과 뒤 빈칸 하나를 빼고, 아니면 가장 얕은
     들여쓰기 자리에 "token " 을 넣는다. 빈 줄은 건너뛴다 (모두 비면 넣는다). 선택은 글을 따라간다.
   - `insertPair(open, close)` (선택이 없으면 캐럿은 사이, 있으면 감싼다) · `erasePair()` · `newline(blockPairs)` (괄호 사이 Enter =
     가운데 줄을 한 칸 더 들이고 닫는 글자는 그 아래).
2. **언어마다 `CodeEditing`** (CodeEditor — 비면 끈다): `lineComment` · `pairs` (ASCII 두 글자씩). `codeEditingFor(SyntaxLanguage)` —
   SandboxScript = `//` · `()[]{}""''```, JSON = `[]{}""` (주석 없음). 구문이 없는 글 (Markdown · 텍스트) 은 없음. 줄 옮기기 · 한 벌 더는
   언어와 상관없이 늘 된다.
3. **키** (CodeEditor — 보기만이면 하지 않는다): Alt+↑↓ = 줄 옮기기, Shift+Alt+↑↓ = 한 벌 더 (VS Code 와 같다 — 앞에는 보통 위아래였다),
   Ctrl+/ (macOS Cmd+/) = 줄 주석. 줄 주석이 없는 언어의 Ctrl+/ 는 화면의 것 (KeyHook).
4. **짝 규칙** (확정 글자 — 한 묶음이 ASCII 면 글자마다. 한글 IME 묶음은 그대로 넣는다):
   - 여는 글자는 뒤가 줄 끝 · 빈칸 · `;:,.=)]}>` 일 때만 닫는 글자까지 넣는다 (낱말 앞에서는 닫지 않는다). 따옴표는 낱말 바로 뒤
     (`it's`) · 같은 따옴표 뒤에서도 닫지 않는다. 선택이 있으면 감싼다.
   - **자동으로 닫은 글자만** 덮어 치고 (그 앞에서 같은 글자를 치면 넘어간다), 그 사이 Backspace 는 둘 다 지운다. 기억은 닫는 글자
     자리 목록 + 편집 번호 — 짝 규칙을 거친 치기는 자리를 밀고 당기며, 다른 편집 (붙여넣기 · 되돌리기 · 바깥 assign · 문서 바꾸기) 이면
     편집 번호가 달라 버린다.
   - 서명 안내 (ADR-0206) 는 치는 중인 호출에 ')' 를 넣어 묻는다 — 캐럿 뒤에 이미 ')' 가 있으면 넣지 않는다.
5. **접힘** — 옮길 줄 · 이웃 줄을 숨긴 (또는 거기서 시작하는) 접힘은 펴고 옮긴다. 접은 줄째 옮기기는 [계획].
6. **설정** — IDE 설정 `autoClose` (ide.json, 기본 켜짐, 설정 화면 "편집기" 묶음) 가 짝만 끈다. Studio 콘텐츠 패널도 같은
   `codeEditingFor` (설정 칸은 [계획]).
7. **이번에 하지 않는 것** — [계획]: 다중 커서 · 분할 편집 (IDE-P6 — GraphicsUI CodeEditorModel), 블록 주석 (`/* */`) 토글, 접은 줄째
   옮기기, 언어 서비스가 아는 문자열 · 주석 안에서는 닫지 않기 (지금은 글자 규칙만).

## 결과

- 얻는 것: 줄을 옮기고 복제하고 주석으로 막는 것이 키 하나 · 한 되돌리기 단계다. 괄호 · 따옴표는 닫는 글자까지 넣고, 이어 치면 넘어간다.
- 잃는 것: Alt+↑↓ 의 보통 위아래 옮기기 (↑↓ 그대로 된다). 짝 규칙은 글자만 본다 — 문자열 안 `(` 도 닫는다 (뒤가 비었으면).
- IDE-P5-04 Partial (다중 커서 · 분할 편집은 IDE-P6).
- 시험:
  - `unit_client` "code buffer lines · pairs": 줄 옮기기 (선택 · 끝 · 여러 줄 · 마지막 줄 너머) · 한 벌 더 · 줄 주석 (얕은 들여쓰기 · 빈 줄 ·
    빼기 · 섞임 · 빈칸 없는 주석 · 빈 문서) · 짝 넣기 · 감싸기 (한 줄 · 여러 줄 · 뒤로 고른 것) · 짝 지우기 · 블록 Enter · 되돌리기.
  - `unit_client` "code editor lines · pairs": 키 (Alt · Shift+Alt · Ctrl+/ — 없으면 화면으로) · 짝 닫기 · 덮어 치기 · 자동이 아닌 글자는
    넣기 · 한 묶음 · Backspace 짝 · 따옴표 규칙 · 감싸기 · 블록 Enter · JSON · 끄기 · 보기만 · 접힘 펴고 옮기기.
  - `unit_ide` "ide editing help": 스크립트 · JSON · 글의 CodeEditing, Ctrl+/ · Alt+↓ · 짝 (한 되돌리기 단계), 설정 autoClose 끄기 · ide.json.
  - `unit_ide` "ide language": '(' 를 치면 ')' 까지 · 서명 안내는 그대로 · ')' 덮어 치기.
