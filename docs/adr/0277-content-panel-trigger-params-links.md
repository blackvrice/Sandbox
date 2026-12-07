# ADR-0277. GraphicsUI 콘텐츠 패널의 트리거 키 · 연결 양식

- 상태: **Accepted** · 날짜: 2026-12-07
- 관련: [ADR-0274](0274-trigger-node-service-content-panel.md) (트리거 노드 서비스 · 노드 메뉴), [ADR-0052](0052-trigger-editor-form-overlay-kind-protocol-11.md) (ImGui 트리거 폼),
  [ADR-0182](0182-workspace-content-panel-prefab-form.md) (콘텐츠 패널), [TASK_REGISTRY](../graphics-ui-refactor/TASK_REGISTRY.md) UI-R3-05

## 맥락

ADR-0274 로 GraphicsUI 콘텐츠 패널의 트리거 항목에 노드 더하기 · 지우기 메뉴가 들어왔다. 노드의 키 (타이머 초 · 비교 · 태그 식 …) 와
연결 (then · else) 은 아직 편집기 JSON 으로만 고칠 수 있었다. ImGui 트리거 폼 (ADR-0052) 은 노드마다 키 양식과 연결 목록을 보인다.

## 결정

1. **서비스** (`editor/services/TriggerNodes` — UI 없음, ImGui · GraphicsUI 가 같이 쓴다):
   - `triggerParamText`: 값 → 한 줄 글. 수는 짧게, Vec2 는 `"x, y"`, Tags 는 `"all: a, b; any: c"` (빈 any · none 은 뺀다).
   - `triggerParamHint`: 편집 줄 안내 (범위 · 꼴).
   - `parseTriggerParam`: 글 → 값. ImGui 폼과 같은 규칙이다.
     - 수는 범위로 자르고, 정수는 반올림한다.
     - Bool 은 `true` · `false`, Op · Result 는 그 낱말만 받는다.
     - Tags 는 `:` 가 없으면 all 목록이다.
     - Prefab · 태그는 db 가 있으면 있는 것만 받는다.
     - Field · EventName 은 비면 안 된다.
   - `setTriggerParam`, `unsetTriggerParam`: 선택 키만 뺀다.
   - `describeTriggerLink`, `addTriggerLink`: 없는 노드 · 자기 자신 · 조건이 아닌 노드의 else · 같은 연결은 오류다.
   - `removeTriggerLink`.
2. **패널 줄** — 트리거 항목은 편집기 위 (내용 칸의 55 %) 에 다음 줄을 둔다.
   - 노드 머리: `▾ [이벤트] 타이머 · timer`. 누르거나 Enter 를 치면 접힌다.
   - 그 종류의 키 줄: 이름 | 값. 쓰지 않은 선택 키는 `(쓰지 않음)` 으로 보인다.
   - 연결 머리 (`kLinksRow`) 와 연결 줄 (`a → b  (else)`).
   - 키 줄을 고르면 편집 줄이 그 키를 다룬다.
     - 값 칸 + [바꾸기] (Enter): `parseTriggerParam` 후 `setTriggerParam`. 틀리면 안내 줄이 오류다.
     - [키 빼기]: 선택 키이고 쓴 것일 때만 켜진다.
     - Bool 은 Space.
   - 고친 것은 JSON 글이다 (편집기가 따라간다). 검사 · 적용은 단추 그대로다.
3. **메뉴** — 메뉴는 두 단이다. 종류 전부를 한 메뉴에 두면 720 높이 창보다 길다.
   - [노드 · 연결 더하기 ▾] = 범주 ▸ (이벤트 · 조건 · 효과 — 다음 메뉴가 그 범주의 종류) · 구분선 · 연결 더하기 ▸.
   - 연결 더하기 ▸ 는 시작 노드 메뉴, 그다음 끝 노드 메뉴로 이어진다. 시작 노드가 조건이면 끝 노드마다 else 갈래도 있다.
   - [노드 · 연결 지우기 ▾] = 노드 (연결도) · 구분선 · 연결 줄. 메뉴를 연 뒤 글이 바뀌었으면 그 자리의 연결이 같을 때만 지운다.
   - 패널 메뉴의 "다음 메뉴" 는 작업 공간의 다음 `takeIntent` 가 연다 (UI-R3-01 의 방식).

## 결과

- UI-R3-05 Done. ImGui 트리거 폼의 노드 · 키 · 연결을 GraphicsUI 에서 고칠 수 있다.
- 노드 그래프 캔버스 (FEATURE_MATRIX 13) 는 GUI-UP-06 (노드 그래프 컨트롤) 뒤의 후속으로 남는다.
- 시험:
  - `unit_editor` "trigger params (ADR-0277)": 글 ↔ 값 · 자르기 · 반올림 · Tags 식 · db 검사 · 키 쓰기 / 빼기 · 연결.
  - `unit_client_dock` "content panel (UI-R3-05, ADR-0274 · 0277)": 줄 다섯 · 값 바꾸기 · 비면 오류 · 필수 키 빼기 꺼짐 · 접기 ·
    두 단 메뉴 · 연결 더하기 / 같은 연결 오류 / 지우기.
