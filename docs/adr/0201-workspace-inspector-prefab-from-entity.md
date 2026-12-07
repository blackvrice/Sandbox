# ADR-0201. 작업 공간 인스펙터의 "Prefab 으로 만들기" — 새 id 규칙은 Editor Services 로, 일은 같은 Editor::prefabFromEntity (UI-R3-03)

- 상태: **Accepted** · 날짜: 2026-11-29
- 관련: [ADR-0167](0167-studio-ux-creator-workflow-tasks.md) (Object → Prefab — ImGui 인스펙터),
  [ADR-0180](0180-workspace-inspector-form-rows.md) (작업 공간 인스펙터), [ADR-0175](0175-studio-gui-location-gxml-adoption.md) (editor/gui 는
  Editor Services · uihost 만)

## 맥락

UI-R3-03 의 남은 것 중 업스트림 (GUI-UP-03 콤보 · 팝업) 이 필요 없는 것은 "Prefab 으로 만들기" (고른 개체의 지금 값으로 새 Prefab · 그
개체를 잇기) 하나다. ImGui 인스펙터는 새 id 칸 (제안 `suggestPrefabId`) · 검사 `checkNewPrefabId` (꼴 · 읽은 팩 · 이미 있음) · [만들기] →
`Editor::prefabFromEntity` (한 되돌리기 단위) 다. 검사 함수는 `editor/PrefabFromEntity` (SandboxEditor — render · ImGui 를 링크) 에 있어
작업 공간 패널 (SandboxStudioGui — Editor Services · uihost 만) 이 부를 수 없다. 패널에서 규칙을 다시 쓰면 두 UI 의 안내 글 · 규칙이
갈라진다.

## 결정

1. **규칙은 서비스로.** `editor/services/PrefabIds` 의 `checkNewPrefabId(id, packLoaded, prefabExists)` — 꼴 · 팩 · 이미 있음과 그 글.
   원천은 부르는 쪽이 묻는 함수로 준다 (서비스는 DB 를 모른다). `editor::checkNewPrefabId(db, id)` (PrefabFromEntity) 는 DB 로 그것을 부른다
   — ImGui 창 · `Editor::prefabFromEntity` 는 그대로.
2. **보기.** `InspectorView` 에 `canMakePrefab` (역할 content · entities 와 콘텐츠 — ImGui 창과 같은 조건) · `suggestedPrefab`
   (`suggestPrefabId` — 바탕 Prefab 이 있으면 "<id>_variant") · `packs` (읽은 팩 id). 이미 있는 Prefab id 는 있던 `prefabs`.
3. **패널.** 맨 아래 줄 — 새 id 칸 · [만들기] (Enter 도). 개체가 바뀌면 칸을 제안으로 채우고, 사람이 손대지 않은 칸 (= 마지막 제안) 은
   새 제안을 따라간다 (만든 뒤 오버레이가 오면 바탕이 새 Prefab 이 되어 제안이 바뀐다). 칸에 포커스가 있으면 안내 줄은 검사 글 (없으면 할
   일). 검사에 걸리면 [만들기] 가 꺼진다.
4. **일.** 의도 `MakePrefab` (command = 새 id, entities = {패널이 본 개체}) → 앱이 `Editor::prefabFromEntity` (역할 · id 검사 · 오버레이
   Prefab + core.prefab 잇기, 한 되돌리기 단위) — ImGui 창과 같은 함수.

## 결과

- 시험: 패널 (제안 · 따라가기 · 쓴 칸은 그대로 · 다른 개체 · 검사 글 셋 · 역할 꺼짐 · 선택 없음 · 의도), app (로컬 서버 — 토끼에서
  `eco.rabbit_variant` 를 만들기 → 서버 오버레이에 Prefab · 토끼가 이어짐 · 제목 · 제안 `eco.rabbit_variant_variant`, Ctrl+Z 한 번에 둘 다
  되돌림). `unit_editor` prefab from entity 는 그대로 통과 (같은 글).
- UI-R3-03 의 남은 것: 콤보 · 슬라이더 끌기 · 개체 참조 고르기 (GUI-UP-03) — 상태는 Partial 그대로.
