# ADR-0273. GraphicsUI 인스펙터의 값 칸 끌기 · Prefab 고르기 메뉴

- 상태: **Accepted** · 날짜: 2026-12-07
- 관련: [ADR-0180](0180-workspace-inspector-form-rows.md) (인스펙터 패널), [ADR-0271](0271-studio-project-explorer-panel.md) (패널 메뉴
  `PanelContext::menu`), [TASK_REGISTRY](../graphics-ui-refactor/TASK_REGISTRY.md) UI-R3-03

## 맥락

GraphicsUI 인스펙터 (`editor/gui/InspectorPanel`) 는 모든 필드를 글자로 고쳤다 — 수는 값 칸에 쳐서 적용, PrefabRef 도 id 를 쳤다. ImGui 인스펙터는
수에 `DragScalar` / `SliderScalar`, PrefabRef 에 콤보를 쓴다. 팝업이 없어서 미뤘는데 (GUI-UP-03), 이제 작업 공간에 패널 메뉴 (ADR-0271) 와
포인터 쥐기 (ADR-0272) 가 있다.

## 결정

1. **값 칸 끌기** — Int · Number 필드 줄의 값 칸 (줄 너비 0.42 오른쪽) 을 누르면 포인터를 쥐고, `kDragThreshold` (3 UI 단위) 넘게 움직이면 끌기.
   값은 `InspectorPanel::dragValue(field, dx, fraction)`:
   - 범위가 있고 폭이 1000 이하이거나 안내가 Percent 면 **슬라이더** — 값 칸 안의 자리 (0 ~ 1) → 범위 안의 값 (정수는 반올림).
   - 아니면 **끌기** — 누른 값에 dx × (정수 1 · 실수 0.05 · 각도 1°) — ImGui 창의 `DragScalar` 속도와 같다.
   끄는 동안은 값 칸에 미리 보기 (강조 바탕) 만, **놓을 때 한 번** 보낸다 (되돌리기 한 칸). 보낼 때는 글자 적용과 같은 `submit` —
   `DataForm::setFormField` 로 범위 · 반올림 · 검사 → 의도 SetField. Esc · 포인터 취소 = 그만 (보내지 않음). 움직이지 않고 놓으면 누르기 (줄 고르기).
2. **Prefab 고르기** — PrefabRef 필드에서 두 번 누르기 · Enter = 패널 메뉴 (`PanelContext::menu`) 에 Prefab id 목록 (ImGui 콤보와 같은 원천 — 보기의
   카탈로그). 지금 값은 "● " 표시 · 꺼진 항목, `kPickLimit` (40) 개까지 — 그 밖은 끝에 안내 줄 (값 칸에 id 를 친다). 고르면 같은 `submit`.
3. 개체 참조 (EntityRef) 는 ImGui 창도 읽기만이라 그대로 둔다 — 장면에서 고르는 일은 ImGui 와 같이 없다.

## 결과

- UI-R3-03 Done — 인스펙터가 ImGui 창과 같은 편집 방식 (글자 · 끌기 · 슬라이더 · 콤보) 을 갖는다.
- `unit_client_dock` "inspector panel (UI-R3-03, ADR-0273)" — 슬라이더 끌기 (core.movement maxSpeed 0 ~ 64), Esc 그만, Prefab 메뉴 고르기.
- 키보드로 수를 조금씩 바꾸는 일 (←→) 은 하지 않았다 — 값 칸 글자가 있다.
