#pragma once
// 트리거 폼 (v0.2 M4-T3, ADR-0052, docs/10-EDITOR.md 8장): "콘텐츠" 패널이 트리거를 JSON 대신 양식으로 고친다.
//
//   노드 목록 — 노드마다 접히는 머리 ("[이벤트] 타이머 · start"), 그 안에 id 와 표(TriggerSchema)가 정한 키의 위젯
//               (수 · 정수 · 켜기 · 태그 식 · 비교 · 좌표 · 필드 · Prefab · 태그 · 팀 · 결과 · 이벤트 이름). 선택 키는
//               "사용" 상자로 넣고 뺀다. 노드 더하기 (종류 고르기 — 필수 키는 기본값으로) · 지우기 (그 노드의 연결도).
//   연결 목록 — from → to · then/else (else 는 조건 노드에서만), 더하기 · 지우기.
// 폼은 원본 JSON 을 바로 고친다 — 검사 · 적용 (EditContent) 은 패널의 JSON 경로 그대로 (서버가 같은 V10 을 본다).
// 편집 정보(pos · note)는 건드리지 않고 남긴다. 노드 일 (틀 · 기본 노드 · 더하기 · 지우기 · 머리 줄 · 실행 표현) 은 UI 없는
// editor/services/TriggerNodes (ADR-0274 — GraphicsUI 콘텐츠 패널도 쓴다).

#include <string>
#include <string_view>
#include <vector>

#include "core/content/ContentDatabase.hpp"
#include "core/serialization/JsonVisitor.hpp"
#include "core/trigger/TriggerSchema.hpp"
#include "editor/services/TriggerNodes.hpp"

namespace sbx::editor {

struct TriggerFormState {
    int addType = 0; // 노드 더하기의 종류 (nodeTypes() 번호)
};

// trigger 를 고쳤으면 true. readOnly 면 보기만
bool drawTriggerForm(ecs::Json& trigger, TriggerFormState& state, const content::ContentDatabase& db, bool readOnly);

} // namespace sbx::editor
