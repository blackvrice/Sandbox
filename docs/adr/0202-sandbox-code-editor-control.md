# ADR-0202. 여러 줄 코드 편집 컨트롤은 Sandbox Custom Control — CodeBuffer (줄 버퍼 · 그래핌 · 되돌리기) + CodeEditor (UI-R5-01)

- 상태: **Accepted** · 날짜: 2026-11-29
- 관련: [ADR-0175](0175-studio-gui-location-gxml-adoption.md) (editor/gui 는 Editor Services · uihost 만),
  [ADR-0130](0130-script-editor-widget-imgui-input-assist-service.md) (ImGui 스크립트 편집기 위젯), UPSTREAM_REQUIREMENTS GUI-UP-04

## 맥락

UI-R5 (Script IDE) 는 여러 줄 코드 편집 컨트롤에 막혀 있었다 (GUI-UP-04 — GraphicsUI 의 TextInput 은 단일행 · 실행 취소 32 단계).
계획 (phases/UI-R5.md) 은 "upstream 이 늦으면 Sandbox Custom Control (TextInput 의 그래핌 편집 엔진 위) 을 ADR 로" 다. 업스트림 일정은
없고, R5 의 나머지 넷 (언어 서비스 · 디버거 · 찾기 · IME) 이 이 컨트롤 뒤에 있다. 단일행 TextInput 으로 대신하는 것은 금지다.

## 결정

1. **Sandbox 에 만든다** (`editor/gui` — SandboxStudioGui). GraphicsUI 는 고치지 않는다 (벤더 코드). 업스트림 GUI-UP-04 가 오면 이 컨트롤을
   어댑터로 바꾸거나 걷어낸다 — 그때 새 ADR.
2. **두 겹.** `CodeBuffer` — 그리기 · 입력을 모르는 글: 줄 버퍼 (`std::vector<std::string>`, 줄 끝 글자 없이 · CRLF 문서는 기억해 그대로
   돌려준다), 자리 = {줄, 바이트} 이고 바이트는 늘 확장 그래핌 경계 (GraphicsUI `textBoundaries` — TextInput 과 같은 분절, ASCII 줄은 빠른
   길), 편집 = 범위 바꾸기 하나, 되돌리기 = 반대 바꾸기 (문서 사본 없음 — 큰 문서), 이어 치기 · 이어 지우기 합치기, 상한 1000 단계, Enter =
   들여쓰기 잇기, Tab / Shift+Tab = 빈칸 · 여러 줄 들여쓰기. `CodeEditor` — 컴포넌트 하나에 거는 입력 · 그리기 (TextField 와 같은 수명):
   보이는 줄만 그린다 (가상), 줄 번호 칸 (중단점 · 멈춘 줄), 선택 · 캐럿 줄 · 진단 밑줄 (`CodeMark`), 구문 색은 `ICodeHighlighter` 의
   구간 (언어는 소비자 것 — SandboxScript 연결은 R5-02), 글자 자리는 호스트의 글자 측정 (비례 글꼴도 — 위아래는 x 를 기억).
3. **입력.** 확정 글자 · IME 결과는 호스트의 글자 대상 (`UiHost::setTextTarget` — 한 묶음 = 한 단계, 앱 단축키를 막는다), 키는
   화살표 · 낱말 (Ctrl / Alt) · PgUp/PgDn · Home (빈칸 뒤 ↔ 처음) · End · Ctrl+Home/End · Shift 선택 · Backspace/Delete (낱말) · Enter ·
   Tab · Ctrl+A/C/X/V/Z/Y/Shift+Z (macOS Cmd 도), 누르기 · Shift+누르기 · 끌기 (포인터 잡기) · 줄 번호 칸 = 줄 고르기 · 휠. Esc · F 키 ·
   처리하지 않은 Ctrl 조합 · Ctrl+Enter/Tab 은 화면의 KeyHook (패널 단축키), 글자 키는 편집기가 먹는다. 보기만 (readOnly) 은 옮기기 ·
   복사만.
4. **아직 아닌 것** [계획]: 접기 · 여러 커서 · 찾기 / 바꾸기 · 완성 팝업 (R5-02 ~ 04), 탭 글자 넓히기, 구문 색의 디자인 토큰 (지금은
   테마 색에서), IME 조합 중 글자 (preedit) 표시 — 호스트가 확정 글자만 준다 (R1-08 과 같은 한계).

## 결과

- 시험 `tests/unit/client/test_gui_code_editor.cpp` (8 케이스): CRLF 왕복 · 여러 줄 바꾸기 · 되돌리기의 선택, 합치기 · 상한, 결합 문자 ·
  한글 · ZWJ 이모지 · 낱말, 들여쓰기, 10 만 줄 가운데 편집 · 되돌리기, 키 · 클립보드 · 화면 키, 누르기 · Shift · 끌기 · 줄 번호 칸 · 보기만,
  10 만 줄에서 보이는 줄만 (그린 줄 ≤ 보이는 줄 + 2, 구문 색 호출도) · Ctrl+End · PgUp · 휠.
- 벤치 `gui.code_editor` (RelWithDebInfo, 2026-11-29, 1080p, 창 · GPU 없이, 한 번 실행): 10 만 줄 — frame 0.037 ms, 글자 하나 치기
  0.042 ms, 가운데 줄 넣기 0.129 ms, 문서 읽기 (setText) 26.4 ms. 1 000 줄 — 0.043 · 0.035 · 0.032 · 0.171 ms.
- UI-R5-01 은 Partial (컨트롤 ✅, 접기 · 작업 공간 스크립트 패널 연결은 다음). R5-02 ~ 05 의 막힘은 GUI-UP-04 → R5-01 로 바뀐다.
