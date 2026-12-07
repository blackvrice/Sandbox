# ADR-0206. 작업 공간 스크립트 hover · 서명 안내 — 편집기 안의 떠 있는 설명 (CodeTip), 같은 script::hover (UI-R5-02)

- 상태: **Accepted** · 날짜: 2026-11-29
- 관련: [ADR-0205](0205-workspace-script-completion-inline-popup.md) (완성 — 같은 요청 · 답 길), [ADR-0204](0204-workspace-script-live-diagnostics.md)
  (진단), [ADR-0130](0130-script-editor-widget-imgui-input-assist-service.md) (ImGui 편집기의 hover)

## 맥락

ImGui 편집기는 마우스를 0.35 초 멈추면 그 자리의 진단과 `script::hover` (서명 · 설명) 를 툴팁으로 보인다 (ScriptAssist 가 (편집 번호,
자리) 로 기억). 언어 서비스에는 따로 "서명 도움" 이 없다 — 서명은 hover 제목이다. 작업 공간 편집기에는 둘 다 없었다.

## 결정

1. **떠 있는 설명은 편집기가.** `CodeEditor` 에 `CodeTip` (붙는 자리 · 위/아래 · 줄마다 색 갈래 Text · Muted · Error · Warning) — 최대
   480 폭으로 낱말 단위로 감고, 자리가 모자라면 반대쪽. `hoverPos()` = 마우스가 멈춘 글자 자리 (글 위일 때만 — 줄 끝 너머 · 줄 번호 칸 ·
   문서 끝 아래 · 편집기 밖이면 없음). 업스트림 툴팁이 오면 바꿀 수 있다.
2. **hover (ImGui 와 같다).** 패널은 hoverPos 가 같은 자리로 0.35 초 (앱이 준 시계) 이어지면 진단 (`markAt` — 옛 진단이면 빼고) + 기억한
   hover (`cachedHover`) 를 보이고, 기억이 없으면 앱에 묻는다 (`scriptHoverDue` → `scriptWorkspace` · `script::hover` →
   `setScriptHover` → `storeHover`). 앱은 작업 공간이 없어도 nullopt 로 답한다 (같은 자리를 frame 마다 묻지 않게). 완성 목록이 열린
   동안은 없다.
3. **서명 안내 (새 — ImGui 에는 없음).** '(' 를 치면 (확정 글자 묶음의 마지막 글자) 바로 앞이 이름이면 그 이름의 hover 를 같은 길로
   묻고 그 줄 위에 보인다. 치는 중인 호출은 닫히지 않았으므로 캐럿에 ')' 를 넣은 글로 묻는다 (편집기 글은 그대로). ')' · Esc · 다른 줄 ·
   '(' 앞으로 가기 · 포커스 잃음 · 답이 없음이면 닫는다. 서명이 열린 동안은 hover 보다 앞.

## 결과

- 시험: 편집기 (hoverPos 의 글 위 규칙, 감기 · 최대 폭, 위 / 아래 자리 바꿈), 콘텐츠 패널 + 앱 함수 (ContentLoader 로 읽은 팩 —
  `counter` 위에 0.35 초 전엔 없음 · 뒤엔 "const counter: number", 마우스가 옮기면 닫힘, "ctx.read(" 에 read 의 서명이 그 줄 위 · 인자를
  치는 동안 그대로 · ')' · Esc · 다른 줄이면 닫힘 · 이름이 아닌 것 뒤의 '(' 는 없음).
- UI-R5-02 의 남은 것: 정의로 가기 · 포맷 (ImGui 쪽은 F12 · Shift+F12 · F2 · Ctrl+. — ScriptAssist 밖의 색인).
