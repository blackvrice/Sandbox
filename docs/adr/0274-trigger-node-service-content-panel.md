# ADR-0274. 트리거 노드 일을 Editor Services 로 — GraphicsUI 콘텐츠 패널의 노드 지우기 · 더하기 메뉴

- 상태: **Accepted** · 날짜: 2026-12-07
- 관련: [ADR-0052](0052-trigger-editor-form-overlay-kind-protocol-11.md) (ImGui 트리거 폼), [ADR-0182](0182-workspace-content-panel-prefab-form.md) (작업 공간 콘텐츠 패널),
  [ADR-0271](0271-studio-project-explorer-panel.md) (패널 메뉴), [TASK_REGISTRY](../graphics-ui-refactor/TASK_REGISTRY.md) UI-R3-05

## 맥락

GraphicsUI 콘텐츠 패널은 트리거를 JSON 글 (코드 편집 컨트롤) 로만 고쳤다. 노드를 더하려면 그 종류의 필수 키를 손으로 써야 했다 (ImGui 폼은
종류를 고르면 기본값으로 채운다). 노드 일 (틀 · 기본 노드 · 겹치지 않는 id · 연결까지 지우기 · 머리 줄 · 실행 표현) 은 ImGui 파일
`editor/ui/TriggerForm` 안에 있어서 `editor/gui` (Editor Services · uihost 만 — ADR-0175) 가 쓸 수 없었다.

## 결정

1. 노드 일을 UI 없는 **`editor/services/TriggerNodes`** (SandboxEditorServices) 로 옮긴다 — `triggerTemplate` · `defaultTriggerParam` ·
   `defaultTriggerNode` · `freeNodeId` · `removeTriggerNode` · `describeTriggerNode` · `describeProgram` · `triggerCategoryLabel`, 새
   `addTriggerNode` (종류 끝 이름 id · 트리거 id 의 팩 · `kMaxTriggerNodes` 상한 · nodes 가 배열이 아니면 오류). 이름 · 뜻은 그대로라
   ImGui 폼 · 캔버스 · 시험은 `TriggerForm.hpp` 가 다시 내보내는 것을 그대로 쓴다.
2. 콘텐츠 패널의 **트리거 모드** (`ContentPanel::triggerMode` — 트리거 항목을 편집기로 고칠 때): 아래 줄의 [컴포넌트 빼기] · [더하기] 가
   **[노드 지우기 ▾] · [노드 더하기 ▾]** 패널 메뉴가 된다 (이름 칸은 숨는다).
   - 지우기 — 노드마다 머리 줄 (`describeTriggerNode`), 고르면 `removeTriggerNode` (그 노드의 연결도).
   - 더하기 — 범주 (이벤트 · 조건 · 효과) 마다 꺼진 머리 줄과 구분선, 종류 "라벨 (type)", 고르면 `addTriggerNode` — Prefab · 태그 기본값은
     보기의 `ContentView::content` (빌린 콘텐츠 DB — 앱의 `makeGuiContentView`).
   - 둘 다 고친 JSON 을 `m_text` 로 (dump(2) — ImGui 폼과 같은 모양) — 편집기 글도 따라가고, 검사 · 적용은 기존 단추 (EditContent). JSON 이
     깨져 있으면 메뉴 대신 오류 줄. 보기만 역할이면 꺼진다.
3. 노드 안의 키 · 연결은 편집기 글로 고친다 (JSON — 구문 색 · 되돌리기). 그래프 (캔버스) 는 GUI-UP-06 / Sandbox Custom Control 뒤.

## 결과

- UI-R3-05 의 트리거 폼 중 구조 편집 (노드 더하기 · 지우기) 이 GraphicsUI 에 생겼다. 남은 것: 노드별 키 양식 · 연결 양식, 트리거 그래프.
- `unit_editor` "trigger nodes (ADR-0274)", `unit_client_dock` "content panel (UI-R3-05, ADR-0274)".
