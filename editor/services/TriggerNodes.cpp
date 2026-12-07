#include "editor/services/TriggerNodes.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <format>
#include <string>
#include <vector>

#if !defined(__cpp_lib_to_chars)
// libc++ (macOS) 는 부동소수 from_chars 가 없다 → C 로케일에 묶은 strtod_l (script/lang/Lexer.cpp 와 같다)
#include <cstdlib>
#include <locale.h>
#if defined(__APPLE__)
#include <xlocale.h>
#endif
#endif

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

// ---- 키 · 연결 (ADR-0277) ----

namespace {

constexpr std::array<std::string_view, 6> kOps{"<", "<=", ">", ">=", "==", "!="};
constexpr std::array<std::string_view, 3> kResults{"win", "lose", "draw"};

std::string trimmed(std::string_view s) {
    const usize a = s.find_first_not_of(" \t");
    if (a == std::string_view::npos) {
        return {};
    }
    const usize b = s.find_last_not_of(" \t");
    return std::string(s.substr(a, b - a + 1));
}

// "a, b , c" → ["a", "b", "c"] (빈 마디 빼기)
std::vector<std::string> splitNames(std::string_view s) {
    std::vector<std::string> out;
    usize start = 0;
    while (start <= s.size()) {
        const usize comma = s.find(',', start);
        std::string name = trimmed(s.substr(start, comma == std::string_view::npos ? std::string_view::npos : comma - start));
        if (!name.empty()) {
            out.push_back(std::move(name));
        }
        if (comma == std::string_view::npos) {
            break;
        }
        start = comma + 1;
    }
    return out;
}

std::string numberText(f64 v) {
    std::string s = std::format("{:.6f}", v);
    while (!s.empty() && s.back() == '0') {
        s.pop_back();
    }
    if (!s.empty() && s.back() == '.') {
        s.pop_back();
    }
    return s == "-0" ? std::string("0") : s;
}

Expected<f64> parseNumber(std::string_view text) {
    const std::string t = trimmed(text);
    f64 v = 0;
#if defined(__cpp_lib_to_chars)
    const auto [end, ec] = std::from_chars(t.data(), t.data() + t.size(), v);
    const bool parsed = ec == std::errc{} && end == t.data() + t.size();
#else
    static const locale_t cLocale = newlocale(LC_ALL_MASK, "C", locale_t{});
    char* end = nullptr;
    v = strtod_l(t.c_str(), &end, cLocale);
    const bool parsed = end == t.c_str() + t.size();
#endif
    if (t.empty() || !parsed || !std::isfinite(v)) {
        return makeError(ErrorCode::InvalidArgument, "수가 아니다");
    }
    return v;
}

ecs::Json* findNode(ecs::Json& trigger, std::string_view nodeId) {
    if (!trigger.is_object() || !trigger.contains("nodes") || !trigger["nodes"].is_array()) {
        return nullptr;
    }
    for (ecs::Json& n : trigger["nodes"]) {
        if (n.is_object() && n.value("id", "") == nodeId) {
            return &n;
        }
    }
    return nullptr;
}

} // namespace

std::string triggerParamText(const trigger::ParamSpec& p, const ecs::Json& v) {
    switch (p.type) {
    case trigger::ParamType::Number:
        return v.is_number() ? numberText(v.get<f64>()) : v.dump();
    case trigger::ParamType::Integer:
        return v.is_number_integer() ? std::to_string(v.get<i64>()) : v.dump();
    case trigger::ParamType::Bool:
        return v.is_boolean() ? (v.get<bool>() ? "true" : "false") : v.dump();
    case trigger::ParamType::Vec2:
        if (v.is_array() && v.size() == 2 && v[0].is_number() && v[1].is_number()) {
            return std::format("{}, {}", numberText(v[0].get<f64>()), numberText(v[1].get<f64>()));
        }
        return v.dump();
    case trigger::ParamType::Tags: {
        if (!v.is_object()) {
            return v.dump();
        }
        std::string out;
        for (const char* key : {"all", "any", "none"}) {
            if (!v.contains(key) || !v[key].is_array() || (v[key].empty() && std::string_view(key) != "all")) {
                continue;
            }
            std::string names;
            for (const ecs::Json& t : v[key]) {
                names += (names.empty() ? "" : ", ") + (t.is_string() ? t.get<std::string>() : t.dump());
            }
            out += std::format("{}{}: {}", out.empty() ? "" : "; ", key, names);
        }
        return out;
    }
    case trigger::ParamType::Op:
    case trigger::ParamType::Field:
    case trigger::ParamType::Prefab:
    case trigger::ParamType::Tag:
    case trigger::ParamType::Team:
    case trigger::ParamType::Result:
    case trigger::ParamType::EventName:
        return v.is_string() ? v.get<std::string>() : v.dump();
    }
    return v.dump();
}

std::string triggerParamHint(const trigger::ParamSpec& p) {
    switch (p.type) {
    case trigger::ParamType::Number:
        return std::format("수 · 범위 {} ~ {}", numberText(p.min), numberText(p.max));
    case trigger::ParamType::Integer:
        return std::format("정수 · 범위 {} ~ {}", numberText(p.min), numberText(p.max));
    case trigger::ParamType::Bool:
        return "true · false (Space · 두 번 누르기)";
    case trigger::ParamType::Tags:
        return "태그 식 — \"all: a, b; any: c; none: d\" (all 만이면 \"a, b\")";
    case trigger::ParamType::Op:
        return "비교 — < <= > >= == !=";
    case trigger::ParamType::Vec2:
        return "좌표 — \"x, y\"";
    case trigger::ParamType::Field:
        return "필드 — \"<컴포넌트>.<수치 필드>\"";
    case trigger::ParamType::Prefab:
        return "Prefab id";
    case trigger::ParamType::Tag:
        return "선언된 태그 이름";
    case trigger::ParamType::Team:
        return "팀 id (게임 모드의 것)";
    case trigger::ParamType::Result:
        return "결과 — win · lose · draw";
    case trigger::ParamType::EventName:
        return "이벤트 이름 — \"<팩>.<이름>\"";
    }
    return {};
}

Expected<ecs::Json> parseTriggerParam(const trigger::ParamSpec& p, std::string_view text, const content::ContentDatabase* db) {
    const std::string t = trimmed(text);
    switch (p.type) {
    case trigger::ParamType::Number: {
        auto v = parseNumber(t);
        if (!v) {
            return std::unexpected(v.error());
        }
        return ecs::Json(std::clamp(*v, p.min, p.max)); // ImGui 폼과 같이 범위로 자른다
    }
    case trigger::ParamType::Integer: {
        auto v = parseNumber(t);
        if (!v) {
            return std::unexpected(v.error());
        }
        return ecs::Json(static_cast<i64>(std::llround(std::clamp(*v, p.min, p.max))));
    }
    case trigger::ParamType::Bool:
        if (t == "true") {
            return ecs::Json(true);
        }
        if (t == "false") {
            return ecs::Json(false);
        }
        return makeError(ErrorCode::InvalidArgument, "true 또는 false");
    case trigger::ParamType::Vec2: {
        const usize comma = t.find(',');
        if (comma == std::string::npos) {
            return makeError(ErrorCode::InvalidArgument, "\"x, y\" 꼴");
        }
        auto x = parseNumber(std::string_view(t).substr(0, comma));
        auto y = parseNumber(std::string_view(t).substr(comma + 1));
        if (!x || !y) {
            return makeError(ErrorCode::InvalidArgument, "\"x, y\" — 둘 다 수");
        }
        return ecs::Json::array({*x, *y});
    }
    case trigger::ParamType::Tags: {
        ecs::Json out{{"all", ecs::Json::array()}};
        if (t.find(':') == std::string::npos) {
            for (std::string& n : splitNames(t)) {
                out["all"].push_back(std::move(n));
            }
            return out;
        }
        usize start = 0;
        while (start <= t.size()) {
            const usize semi = t.find(';', start);
            const std::string part = trimmed(std::string_view(t).substr(start, semi == std::string::npos ? std::string::npos : semi - start));
            if (!part.empty()) {
                const usize colon = part.find(':');
                const std::string key = colon == std::string::npos ? std::string() : trimmed(std::string_view(part).substr(0, colon));
                if (key != "all" && key != "any" && key != "none") {
                    return makeError(ErrorCode::InvalidArgument, std::format("'{}' — all · any · none 중 하나", key.empty() ? part : key));
                }
                ecs::Json list = ecs::Json::array();
                for (std::string& n : splitNames(std::string_view(part).substr(colon + 1))) {
                    list.push_back(std::move(n));
                }
                out[key] = std::move(list);
            }
            if (semi == std::string::npos) {
                break;
            }
            start = semi + 1;
        }
        return out;
    }
    case trigger::ParamType::Op:
        if (std::ranges::find(kOps, std::string_view(t)) == kOps.end()) {
            return makeError(ErrorCode::InvalidArgument, "< <= > >= == != 중 하나");
        }
        return ecs::Json(t);
    case trigger::ParamType::Result:
        if (std::ranges::find(kResults, std::string_view(t)) == kResults.end()) {
            return makeError(ErrorCode::InvalidArgument, "win · lose · draw 중 하나");
        }
        return ecs::Json(t);
    case trigger::ParamType::Prefab:
        if (db != nullptr && db->findPrefab(t) == nullptr) {
            return makeError(ErrorCode::NotFound, std::format("없는 Prefab '{}'", t));
        }
        return ecs::Json(t);
    case trigger::ParamType::Tag:
        if (db != nullptr && std::ranges::find(db->tags(), t) == db->tags().end()) {
            return makeError(ErrorCode::NotFound, std::format("선언되지 않은 태그 '{}'", t));
        }
        return ecs::Json(t);
    case trigger::ParamType::Field:
    case trigger::ParamType::EventName:
        if (t.empty()) {
            return makeError(ErrorCode::InvalidArgument, "비어 있다");
        }
        return ecs::Json(t);
    case trigger::ParamType::Team:
        return ecs::Json(t);
    }
    return makeError(ErrorCode::InvalidArgument, "모르는 키 종류");
}

Expected<void> setTriggerParam(ecs::Json& trigger, std::string_view nodeId, std::string_view key, ecs::Json value) {
    ecs::Json* n = findNode(trigger, nodeId);
    if (n == nullptr) {
        return makeError(ErrorCode::NotFound, std::format("노드 '{}' 가 없다", nodeId));
    }
    (*n)[std::string(key)] = std::move(value);
    return {};
}

bool unsetTriggerParam(ecs::Json& trigger, std::string_view nodeId, const trigger::ParamSpec& p) {
    ecs::Json* n = findNode(trigger, nodeId);
    if (n == nullptr || p.required || !n->contains(std::string(p.key))) {
        return false;
    }
    n->erase(std::string(p.key));
    return true;
}

std::string describeTriggerLink(const ecs::Json& link) {
    if (!link.is_object()) {
        return link.dump();
    }
    const bool otherwise = link.value("port", "then") == "else";
    return std::format("{} → {}{}", link.value("from", "?"), link.value("to", "?"), otherwise ? "  (else)" : "");
}

Expected<void> addTriggerLink(ecs::Json& trigger, std::string_view from, std::string_view to, bool otherwise) {
    const ecs::Json* a = findNode(trigger, from);
    if (a == nullptr || findNode(trigger, to) == nullptr) {
        return makeError(ErrorCode::NotFound, "없는 노드");
    }
    if (from == to) {
        return makeError(ErrorCode::InvalidArgument, "자기 자신으로는 잇지 않는다");
    }
    if (otherwise) {
        const trigger::NodeTypeSpec* spec = trigger::findNodeType(a->value("type", ""));
        if (spec == nullptr || spec->category != trigger::NodeCategory::Condition) {
            return makeError(ErrorCode::InvalidArgument, "else 는 조건 노드에서만");
        }
    }
    if (!trigger.contains("links") || !trigger["links"].is_array()) {
        trigger["links"] = ecs::Json::array();
    }
    for (const ecs::Json& l : trigger["links"]) {
        if (l.is_object() && l.value("from", "") == from && l.value("to", "") == to &&
            (l.value("port", "then") == "else") == otherwise) {
            return makeError(ErrorCode::AlreadyExists, "이미 있는 연결");
        }
    }
    ecs::Json l{{"from", std::string(from)}, {"to", std::string(to)}};
    if (otherwise) {
        l["port"] = "else";
    }
    trigger["links"].push_back(std::move(l));
    return {};
}

bool removeTriggerLink(ecs::Json& trigger, usize index) {
    if (!trigger.is_object() || !trigger.contains("links") || !trigger["links"].is_array() || index >= trigger["links"].size()) {
        return false;
    }
    trigger["links"].erase(index);
    return true;
}

} // namespace sbx::editor
