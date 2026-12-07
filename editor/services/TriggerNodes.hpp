#pragma once
// 트리거 노드 일 (UI 없음 — ADR-0274): ImGui 트리거 폼 (editor/ui/TriggerForm — ADR-0052) 과 GraphicsUI 콘텐츠 패널 (editor/gui/ContentPanel)
// 이 같이 쓴다. 원본 JSON 을 바로 고친다 — 검사 · 적용은 콘텐츠 경로 (EditContent) 그대로. 편집 정보 (pos · note) 는 건드리지 않는다.

#include <string>
#include <string_view>
#include <vector>

#include "core/content/ContentDatabase.hpp"
#include "core/serialization/JsonVisitor.hpp"
#include "core/trigger/TriggerSchema.hpp"
#include "foundation/types/Error.hpp"

namespace sbx::editor {

// "이벤트" · "조건" · "효과"
[[nodiscard]] std::string_view triggerCategoryLabel(trigger::NodeCategory c);
// "새 항목" 틀 — 게임 시작 → 이벤트 내기
[[nodiscard]] ecs::Json triggerTemplate(const std::string& id);
// 키 하나의 기본값 (db 가 있으면 Prefab · 태그는 콘텐츠의 첫 것). pack = 이벤트 이름 접두사
[[nodiscard]] ecs::Json defaultTriggerParam(const trigger::ParamSpec& p, const content::ContentDatabase* db, std::string_view pack);
// 표의 필수 키를 기본값으로 채운 노드
[[nodiscard]] ecs::Json defaultTriggerNode(const trigger::NodeTypeSpec& spec, std::string id,
                                           const content::ContentDatabase* db, std::string_view pack);
// 트리거 안에서 겹치지 않는 노드 id ("timer", "timer_2", …)
[[nodiscard]] std::string freeNodeId(const ecs::Json& trigger, std::string_view base);
// 그 종류의 노드를 기본값으로 더한다 (id = 종류 끝 이름 — freeNodeId). 노드가 이미 kMaxTriggerNodes 면 · nodes 가 배열이 아니면 오류.
// 돌려주는 것 = 새 노드 id. pack 은 트리거 id 의 접두사
[[nodiscard]] Expected<std::string> addTriggerNode(ecs::Json& trigger, const trigger::NodeTypeSpec& spec,
                                                   const content::ContentDatabase* db);
// 노드와 그 노드를 잇는 연결을 지운다. 없으면 false
bool removeTriggerNode(ecs::Json& trigger, std::string_view nodeId);
// 노드 머리 한 줄 ("[이벤트] 타이머 · start", 모르는 종류면 "[?] type · id")
[[nodiscard]] std::string describeTriggerNode(const ecs::Json& node);
// 실행 표현 한 줄씩 ("0  조건 #0 개체 수 — 거짓이면 3", "1  효과 #0 score.add", "2  건너뛰기 → 5")
[[nodiscard]] std::vector<std::string> describeProgram(const content::TriggerDef& t);

// ---- 키 · 연결 (ADR-0277 — GraphicsUI 콘텐츠 패널의 키 줄 · 연결 메뉴, ImGui 폼과 같은 규칙) ----

// 키 값의 한 줄 글 (편집 칸) — 수는 짧게 ("1.5"), Vec2 "x, y", Tags "all: a, b; any: c" (빈 any · none 은 뺀다), 문자열은 그대로
[[nodiscard]] std::string triggerParamText(const trigger::ParamSpec& p, const ecs::Json& value);
// 편집 줄 안내 ("수 · 범위 0 ~ 3600", "태그 식 — …")
[[nodiscard]] std::string triggerParamHint(const trigger::ParamSpec& p);
// 한 줄 글 → 값. 수는 범위로 자르고 정수는 반올림 (ImGui 폼과 같다), Bool = true · false, Op · Result 는 그 낱말만, Tags 는 ':' 가
// 없으면 all 목록, Prefab · 태그는 db 가 있으면 있는 것만, Field · EventName 은 비면 안 된다. 틀리면 오류
[[nodiscard]] Expected<ecs::Json> parseTriggerParam(const trigger::ParamSpec& p, std::string_view text,
                                                    const content::ContentDatabase* db);
// 노드의 키 하나를 쓴다 (노드가 없으면 오류)
[[nodiscard]] Expected<void> setTriggerParam(ecs::Json& trigger, std::string_view nodeId, std::string_view key, ecs::Json value);
// 선택 키를 뺀다 — 필수 키 · 없는 키 · 없는 노드면 false
bool unsetTriggerParam(ecs::Json& trigger, std::string_view nodeId, const trigger::ParamSpec& p);
// 연결 한 줄 ("a → b", else 갈래면 "a → b  (else)")
[[nodiscard]] std::string describeTriggerLink(const ecs::Json& link);
// 연결을 더한다 ({"from", "to"} + else 면 "port": "else"). 없는 노드 · 자기 자신 · 조건이 아닌 노드의 else · 이미 있는 연결은 오류
[[nodiscard]] Expected<void> addTriggerLink(ecs::Json& trigger, std::string_view from, std::string_view to, bool otherwise);
// links[index] 를 지운다 (없으면 false)
bool removeTriggerLink(ecs::Json& trigger, usize index);

} // namespace sbx::editor
