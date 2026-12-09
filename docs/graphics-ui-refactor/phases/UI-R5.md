# UI-R5 — Script IDE [진행 — R5-01 완료]

> 작업: [TASK_REGISTRY](../TASK_REGISTRY.md) UI-R5-01 ~ 05. 선행: GUI-UP-04 (코드 편집 컨트롤), UI-R1-08 (IME).

- 지금의 기능 (27-SCRIPT-IDE — 탭 · 구문 색 · 완성 · 서명 · hover · 정의 · 진단 · 포맷 · 검색 · 디버거 · 중단점 · 감시) 을 보존한다.
- **언어 서비스는 분리한 채로**: GenesyraScript 의 `script/tools/LanguageService` 와 GraphicsUI 의 GXML 언어 서비스는 서로 모른다.
- 범용 코드 편집 컨트롤은 GraphicsUI 개선 (GUI-UP-04) — 단일행 TextInput 으로 대신하지 않는다. upstream 이 늦으면 Genesyra Custom
  Control (TextInput 의 그래핌 편집 엔진 위) 을 ADR 로 결정한다.
- **R5-01 일부 (2026-11-29, ADR-0202)** — 업스트림 대신 Genesyra Custom Control: `editor/gui/CodeBuffer` (줄 버퍼 · 그래핌 · 되돌리기) · `editor/gui/CodeEditor` (가상 그리기 · 줄 번호 · 진단 밑줄 · 구문 색 구간 · 글자 대상 · 키 · 끌기). 10 만 줄 frame 0.037 ms (벤치 `gui.code_editor`). 구문 색 · 콘텐츠 패널 연결 (2026-11-29, ADR-0203 — 줄 단위 훑기, 바뀐 줄 뒤만). 접기 (2026-11-30, ADR-0210 — 들여쓰기 기준 · 행) → **R5-01 완료**.
- **R5-02 일부 (2026-11-29, ADR-0204)** — 실시간 진단: 패널이 ScriptAssist 로 때를 잡고 앱이 같은 검사기 (scriptWorkspace · analyzeScript) 로 답 — 밑줄 · "실시간 진단" 줄 · 누르면 그 자리. 완성 (2026-11-29, ADR-0205 — 편집기 안의 떠 있는 목록, ImGui 와 같은 ScriptAssist 세션), hover · 서명 (ADR-0206 — 편집기 안의 떠 있는 설명), 색인 F12 · Shift+F12 · Ctrl+. (ADR-0207), drafts · F2 이름 바꾸기 (ADR-0208 — 떠 있는 입력 칸). **포맷 (2026-12-07 — R5-02 완료)**: Shift+Alt+F 가 IDE 와 같은 서식기 (script::formatSource — ADR-0234, script/tools — ADR-0268) 로 — 바뀐 줄 구역만 한 되돌리기 단계.
- **R5-04 일부 (2026-11-30, ADR-0209)** — 편집기 안의 찾기 줄 (Ctrl+F · Ctrl+H · 증분 · 다음 / 이전 · 대소문자), 모두 바꾸기는 한 되돌리기 단계. 여러 파일 찾기 (2026-11-30, ADR-0213 — Ctrl+Shift+F · 작업 공간 · drafts) → **R5-04 완료**.
- **R5-03 일부 (2026-11-30, ADR-0211)** — 작업 공간 "디버거" 패널 (ImGui 와 같은 ScriptDebugService), 콘텐츠 편집기 줄 번호 칸의 중단점 · 멈춘 줄, 편집기에서 보기. 손 중단점 · logpoint 줄 (2026-11-30, ADR-0212) → **R5-03 완료**.
- 완료 조건: 기존 unit_script · unit_editor 의 IDE 시험이 새 편집기로 통과, 대용량 문서 (10 만 줄) · 한국어 IME 실기 (QA Q-06).
