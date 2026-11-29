# ADR-0204. 작업 공간 스크립트 편집의 실시간 진단 — 패널은 ScriptAssist 로 때를 잡고, 앱이 같은 검사기로 답한다 (UI-R5-02)

- 상태: **Accepted** · 날짜: 2026-11-29
- 관련: [ADR-0203](0203-content-panel-code-editor-line-syntax.md) (콘텐츠 패널의 코드 편집), [ADR-0130](0130-script-editor-widget-imgui-input-assist-service.md)
  (ImGui 편집기 · ScriptAssist), [ADR-0175](0175-studio-gui-location-gxml-adoption.md) (editor/gui 의 의존)

## 맥락

콘텐츠 패널은 스크립트를 코드 편집 컨트롤로 고치지만 (ADR-0203) 진단은 [검사] 단추를 눌러야 나왔다. ImGui 편집기는 입력이 300 ms
멈추면 검사기를 돌려 밑줄 · "실시간 진단" 줄을 보인다 (`ScriptAssist` — 편집 번호 · 때, `scriptWorkspace` — 콘텐츠 로더와 같은 입력,
`analyzeScript` — 진단 → 밑줄 범위). 작업 공간 쪽도 같은 결과여야 한다. 검사기의 입력 (팩 · 오버레이 · 의존 팩의 스크립트) 은 콘텐츠
DB 에서 오고, 콘텐츠 DB 는 앱 (IEditorHost) 의 것이다.

## 결정

1. **때는 패널이.** `ContentPanel` 이 `ScriptAssist` 를 하나 가진다 — 편집기가 고치면 `edited(now)`, 다른 글 (불러오기 · 받아들여짐 ·
   버리기 · 다른 항목) 이면 `reset()` (진단을 지우고 곧). 시계는 앱이 알려 준다 (`scriptAnalysisDue(now)` 의 now — 앱의 벽시계,
   시뮬레이션과 무관). 스크립트 항목을 편집기로 고칠 때만 묻는다.
2. **답은 앱이.** 앱은 콘텐츠 패널이 보이는 frame 마다 `runGuiScriptAnalysis` (apps/client/ui/GuiContentModel) — 패널이 물으면
   (`ScriptAnalysisRequest` = 편집 번호 · 스크립트 id · 글) `scriptWorkspace` · `analyzeScript` (ImGui 편집기와 같은 함수 · UI 스레드
   한 번) 로 `setScriptMarks(번호, 진단)`. 그사이 고쳤으면 (번호가 다르면) 버린다. 팩을 읽지 않은 스크립트면 작업 공간이 없어 진단 없음
   (ImGui 와 같다).
3. **보이기.** 진단 (글 바이트) → 편집기 밑줄 `CodeMark` (줄 · 바이트 — CRLF 글의 CR 을 가리키면 줄 끝), 문제 칸 끝에 "실시간 진단"
   머리 (입력이 멈추면 다시 / 문제 없음 / 오류 n · 경고 m) 와 진단마다 첫 줄 (오류색 · 경고색). 진단 줄을 누르면 그 자리로 캐럿 ·
   포커스. 고친 뒤 다시 검사할 때까지 밑줄은 옛 자리 (ImGui 와 같다).

## 결과

- 시험: 패널 (규칙 JSON 은 묻지 않음, 처음은 곧, 밑줄 자리 · 진단 줄 · 누르면 그 자리 · 포커스, 고치면 stale · 300 ms 뒤에야 · 늦은 답은
  버림 · 버리기면 곧 다시), 앱 함수 (팩 하나를 ContentLoader 로 읽은 FakeHost — 처음 문제 없음, 편집기로 끝에 틀린 줄을 쓰면 300 ms
  뒤 검사기가 그 줄에 오류 밑줄).
- UI-R5-02 는 Partial (진단 ✅). 남은 것: 완성 팝업 · 서명 · hover (팝업 — GUI-UP-03 또는 편집기 안의 떠 있는 칸), 정의로 가기 · 포맷.
