#include "editor/services/TriggerNodes.hpp"

#include <algorithm>
#include <array>
#include <format>

namespace sbx::editor {

std::string_view triggerCategoryLabel(trigger::NodeCategory c) {
    switch (c) {
    case trigger::NodeCategory::Event:
        return "이벤트";
    case trigger::NodeCategory::Condition:
        return "조건";
    case trigger::NodeCategory::Effect:
        return "효과";
    }
    return "?";
}

ecs::Json defaultTriggerParam(const trigger::ParamSpec& p, const content::ContentDatabase* db, std::string_view pack) {
    switch (p.type) {
    case trigger::ParamType::Number:
        return std::clamp(1.0, p.min, p.max); // 초 · 확률 · 값 — 1 (타이머는 1 틱 이상이어야 한다)
    case trigger::ParamType::Integer:
        return static_cast<i64>(std::clamp(1.0, p.min, p.max));
    case trigger::ParamType::Bool:
        return false;
    case trigger::ParamType::Tags:
        return ecs::Json{{"all", ecs::Json::array()}};
    case trigger::ParamType::Op:
        return ">=";
    case trigger::ParamType::Vec2:
        return p.key == "max" ? ecs::Json::array({4, 4}) : ecs::Json::array({0, 0});
    case trigger::ParamType::Field:
        return "life.energy.value";
    case trigger::ParamType::Prefab:
        return db != nullptr && !db->prefabs().empty() ? db->prefabs().front().id : std::string();
    case trigger::ParamType::Tag:
        return db != nullptr && !db->tags().empty() ? db->tags().front() : std::string();
    case trigger::ParamType::Team:
        return "";
    case trigger::ParamType::Result:
        return "win";
    case trigger::ParamType::EventName:
        return std::format("{}.event", pack.empty() ? "pack" : pack);
    }
    return nullptr;
}

ecs::Json triggerTemplate(const std::string& id) {
    const std::string pack = id.substr(0, id.find('.'));
    return ecs::Json{
        {"id", id},
        {"nodes", ecs::Json::array({ecs::Json{{"id", "start"}, {"type", "event.game_start"}},
                                    ecs::Json{{"id", "say"}, {"type", "effect.event"}, {"name", pack + ".started"}}})},
        {"links", ecs::Json::array({ecs::Json{{"from", "start"}, {"to", "say"}}})}};
}

ecs::Json defaultTriggerNode(const trigger::NodeTypeSpec& spec, std::string id, const content::ContentDatabase* db,
                             std::string_view pack) {
    ecs::Json n{{"id", std::move(id)}, {"type", std::string(spec.type)}};
    for (const trigger::ParamSpec& p : spec.params) {
        if (p.required) {
            n[std::string(p.key)] = defaultTriggerParam(p, db, pack);
        }
    }
    return n;
}

std::string freeNodeId(const ecs::Json& trigger, std::string_view base) {
    const auto taken = [&](const std::string& id) {
        if (!trigger.contains("nodes") || !trigger["nodes"].is_array()) {
            return false;
        }
        return std::any_of(trigger["nodes"].begin(), trigger["nodes"].end(),
                           [&](const ecs::Json& n) { return n.is_object() && n.value("id", "") == id; });
    };
    std::string id(base);
    for (int i = 2; taken(id); ++i) {
        id = std::format("{}_{}", base, i);
    }
    return id;
}

Expected<std::string> addTriggerNode(ecs::Json& trigger, const trigger::NodeTypeSpec& spec, const content::ContentDatabase* db) {
    if (!trigger.is_object()) {
        return makeError(ErrorCode::InvalidArgument, "트리거가 JSON 객체가 아니다 — 글로 고친 뒤 다시");
    }
    if (!trigger.contains("nodes")) {
        trigger["nodes"] = ecs::Json::array();
    }
    ecs::Json& nodes = trigger["nodes"];
    if (!nodes.is_array()) {
        return makeError(ErrorCode::InvalidArgument, "nodes 가 배열이 아니다 — 글로 고친 뒤 다시");
    }
    if (nodes.size() >= content::kMaxTriggerNodes) {
        return makeError(ErrorCode::InvalidArgument, std::format("노드는 {} 개까지", content::kMaxTriggerNodes));
    }
    const std::string id = trigger.value("id", "");
    const std::string_view base = spec.type.substr(spec.type.rfind('.') + 1);
    std::string nodeId = freeNodeId(trigger, base);
    nodes.push_back(defaultTriggerNode(spec, nodeId, db, std::string_view(id).substr(0, id.find('.'))));
    return nodeId;
}

bool removeTriggerNode(ecs::Json& trigger, std::string_view nodeId) {
    if (!trigger.contains("nodes") || !trigger["nodes"].is_array()) {
        return false;
    }
    ecs::Json& nodes = trigger["nodes"];
    const auto it = std::find_if(nodes.begin(), nodes.end(),
                                 [&](const ecs::Json& n) { return n.is_object() && n.value("id", "") == nodeId; });
    if (it == nodes.end()) {
        return false;
    }
    nodes.erase(it);
    if (trigger.contains("links") && trigger["links"].is_array()) {
        ecs::Json kept = ecs::Json::array();
        for (const ecs::Json& l : trigger["links"]) {
            if (!l.is_object() || (l.value("from", "") != nodeId && l.value("to", "") != nodeId)) {
                kept.push_back(l);
            }
        }
        trigger["links"] = std::move(kept);
    }
    return true;
}

std::string describeTriggerNode(const ecs::Json& node) {
    const std::string type = node.is_object() ? node.value("type", "") : std::string();
    const std::string id = node.is_object() ? node.value("id", "") : std::string();
    const trigger::NodeTypeSpec* spec = trigger::findNodeType(type);
    if (spec == nullptr) {
        return std::format("[?] {} · {}", type, id);
    }
    return std::format("[{}] {} · {}", triggerCategoryLabel(spec->category), spec->label, id);
}

std::vector<std::string> describeProgram(const content::TriggerDef& t) {
    static constexpr std::array<const char*, 6> kCond{"개체 수", "점수", "경과 시간", "대상 필드", "대상 태그", "확률"};
    static constexpr std::array<const char*, 8> kEffect{"field.add", "field.set",  "destroy", "spawn",
                                                        "tag.add",   "tag.remove", "event",   "score.add"};
    std::vector<std::string> out;
    for (usize i = 0; i < t.program.size(); ++i) {
        const content::TriggerStep& s = t.program[i];
        switch (s.op) {
        case content::TriggerStep::Op::Cond:
            out.push_back(std::format("{:>2}  조건 #{} {} — 거짓이면 {}", i, s.index,
                                      kCond.at(static_cast<usize>(t.conditions.at(s.index).kind)), s.jump));
            break;
        case content::TriggerStep::Op::Effect: {
            const content::TriggerEffect& x = t.effects.at(s.index);
            out.push_back(std::format(
                "{:>2}  효과 #{} {}", i, s.index,
                x.kind == content::TriggerEffectKind::GameEnd ? "game.end" : kEffect.at(static_cast<usize>(x.fx.op))));
            break;
        }
        case content::TriggerStep::Op::Jump:
            out.push_back(std::format("{:>2}  건너뛰기 → {}", i, s.jump));
            break;
        }
    }
    return out;
}

} // namespace sbx::editor
