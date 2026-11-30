# ADR-0211. 작업 공간 "디버거" 패널 — ImGui 창과 같은 ScriptDebugService 를 빌려 쓰고, 콘텐츠 편집기의 줄 번호 칸이 중단점 (UI-R5-03)

- 상태: **Accepted** · 날짜: 2026-11-30
- 관련: [ADR-0134](0134-studio-script-debugger-window.md) (ImGui 디버거 · 서비스 · 편집기 줄 번호 칸), [ADR-0210](0210-code-editor-indent-folding-rows.md)
  (줄 번호 칸 — 오른쪽 끝은 접기), [ADR-0175](0175-studio-gui-location-gxml-adoption.md)

## 맥락

UI-R5-03 (디버거 — 중단점 · 단계 · 변수) 는 코드 편집 컨트롤 (R5-01) 뒤에 있었다. ImGui 의 "스크립트 디버거" 창은 Editor Services 의
`ScriptDebugService` (기록 열기 · 중단점 — 세션 사이에 남는다 · 처음부터 · 멈춘 자리) 와 `ScriptDebugSession` (디버그 스레드 · 스냅숏 ·
resume · evaluate) 위의 UI 이고, 앱이 서비스를 하나 가진다 (`Application::m_scriptDebug`). 콘텐츠 창의 스크립트 편집기는 줄 번호 칸으로
중단점을 놓고 멈춘 줄을 칠한다.

## 결정

1. **같은 서비스.** 작업 공간 패널도 앱의 그 서비스를 빌린다 (`DebuggerPanel::setDebugger` · `ContentPanel::setDebugger` — 작업 공간을 만들
   때 앱이). 두 UI 가 같은 중단점 · 세션을 본다. 서비스는 Editor Services 라 editor/gui 가 직접 부른다 — 의도 · 모델 길을 따로 두지 않는다
   (ImGui 창도 서비스를 직접 부른다).
2. **패널** (`editor/gui/DebuggerPanel`, 작업 공간 id 20 "디버거" — 출력 그룹의 알림 뒤): 기록 ‹ › · 열기 · 다시 찾기, 틱 칸 · 시작 · 계속 ·
   한 줄 · 들어가기 · 나가기 · 그만 · 처음부터 · 편집기에서 보기 (상태마다 켜짐 — ImGui 와 같은 규칙), 가상 목록 (멈춘 자리 · 호출 스택 —
   누르면 그 프레임 · 지역 · 감시 — 안쪽이 아닌 프레임은 디버그 스레드에 묻는다 (멈춤 · 프레임 · 식 수가 바뀔 때만) · 중단점 (sites 0 이면
   "그 줄에 코드 없음") · logpoint 글 · 재생 결과), 감시 칸 · 더하기 · 빼기 (고른 감시 · 중단점 — Delete 도). 보이는 동안 layout 마다
   `service.update()`.
3. **편집기.** `CodeEditor::setBreakpointToggle` — 줄 번호 칸 왼쪽 끝 (16 px — 점 자리) 을 누르면 소비자에게. 콘텐츠 패널은 디버거가 있을
   때만 걸어 그 스크립트 (`scriptOverlayPath` → 팩 · 파일) 의 그 줄 (1 부터) 을 `toggleBreakpoint`, layout 마다 `breakpointLines` · `pausedAt`
   로 칠한다. 디버거가 없으면 그 칸은 보통처럼 줄 고르기.
4. **편집기에서 보기.** 작업 공간이 패널의 콜백으로 `ContentPanel::showScriptLine(id, 줄)` (종류도 스크립트로 · 고친 글은 drafts) 을 부르고
   콘텐츠 탭을 앞으로.
5. **[계획]** logpoint 글 · 손으로 놓는 중단점 (팩 · 파일 · 줄 칸) — ImGui 창에는 있다. 지금은 편집기 줄 번호 칸으로만 놓는다.

## 결과

- 시험: 패널 (서비스 시험과 같은 방법으로 만든 기록 — 디버거 없음 안내, 기록 찾기, 열기 전 중단점, 감시 칸 Enter, 열기 · 준비 상태 줄, 시작
  → 멈춘 자리 · 호출 스택 · 지역, 안쪽 프레임에서 감시 실패 → onTick 프레임을 누르면 값, 편집기에서 보기 콜백, 계속 → 새 멈춤에 안쪽 프레임,
  중단점 고르고 빼기 → 끝 · 해시 일치, 처음부터 · 감시 유지, Delete 로 감시 빼기, 틱 칸 오류), 콘텐츠 패널 (디버거 탭 자리, showScriptLine
  으로 종류 바꿔 그 줄, 줄 번호 칸 왼쪽 끝 = 중단점 놓기 · 지우기 · 칠하기, 다른 스크립트 열기, 디버거를 빼면 줄 고르기). 작업 공간 탭 수
  19 → 20.
- UI-R5-03 은 Partial (logpoint · 손 중단점 입력은 [계획]).
