# ADR-0205. 작업 공간 스크립트 완성 — 편집기 안의 떠 있는 목록 (CodePopup), ImGui 와 같은 ScriptAssist 세션 (UI-R5-02)

- 상태: **Accepted** · 날짜: 2026-11-29
- 관련: [ADR-0204](0204-workspace-script-live-diagnostics.md) (실시간 진단 — 같은 요청 · 답 길), [ADR-0202](0202-sandbox-code-editor-control.md)
  (CodeEditor), [ADR-0130](0130-script-editor-widget-imgui-input-assist-service.md) (ImGui 편집기 · ScriptAssist), UPSTREAM_REQUIREMENTS GUI-UP-03

## 맥락

R5-02 의 다음은 완성이다. ImGui 편집기는 '.' · Ctrl+Space 에 `ScriptAssist::openCompletion` (작업 공간 · 커서) 으로 묻고, 글 · 커서가
바뀌면 `refreshCompletion` 으로 다시 거르고 (접두가 처음보다 짧아지면 다시 묻는다), ↑↓ · Enter/Tab · Esc 로 고르고 넣는다
(`acceptCompletion` — 스니펫 들여쓰기 포함). 후보를 보일 떠 있는 칸은 GraphicsUI 의 팝업 (GUI-UP-03) 이 아직 없다.

## 결정

1. **목록은 편집기가 그린다.** `CodeEditor` 에 범용 `CodePopup` (붙는 글자 자리 · 이름 · 서명 · 고른 줄) — 그 줄 아래 (칸 아래가
   모자라면 위), 편집기 컴포넌트 안에서 (자르기는 편집기의 것), 한 번에 8 줄 · 고른 것이 보이게. 열린 동안 키는 `PopupKeys` 가 먼저,
   줄을 누르면 `PopupPick`. 편집기는 완성을 모른다 — 소비자가 채운다. 팝업 컨트롤이 업스트림에 오면 그것으로 바꿀 수 있다.
2. **세션은 패널이.** `ContentPanel` 의 `ScriptAssist` (진단과 같은 것) — 편집기가 '.' 를 확정 글자로 받으면 (`CodeEditor::lastTyped`)
   또는 Ctrl+Space (편집기의 KeyHook) 면 묻기를 표시하고, 앱이 같은 frame 에 `runGuiScriptAnalysis` 안에서 `scriptCompletionDue` →
   `scriptWorkspace` → `openScriptCompletion` (커서는 패널이 — 편집기 자리 ↔ 글 바이트). 글을 고치거나 frame 마다 커서로
   `refreshCompletion`, 편집기가 포커스를 잃거나 다른 글이면 닫는다. 넣기는 `acceptCompletion` 의 바꾸기를 `CodeEditor::replace` (한
   되돌리기 단계 · Changed → 보낼 글) 로.
3. 보기만 역할 · 스크립트가 아닌 항목은 묻지 않는다.

## 결과

- 시험: 편집기 (목록 자리 — 글자 아래 · 칸 끝이면 위, 열린 동안 ↑↓ · Enter 는 목록이 먼저, 글자는 편집기로, 줄 누르기 · 고른 것이
  보이게, 바깥 편집 한 단계, lastTyped), 콘텐츠 패널 + 앱 함수 (ContentLoader 로 읽은 팩 · FakeHost — "ctx." 에 read · write, "re" 로
  거르기, ↓↑ · Enter 로 넣기 = 보낼 글, Ctrl+Space 이름 완성 "cou" → 줄을 눌러 "counter", Esc 는 목록만, 이름 밖 글자면 닫힘).
- UI-R5-02 는 Partial (진단 · 완성 ✅). 남은 것: 서명 도움 · hover (같은 떠 있는 칸으로 할 수 있다), 정의로 가기 · 포맷.
