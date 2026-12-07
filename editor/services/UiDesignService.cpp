#include "editor/services/UiDesignService.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <map>

#include "core/asset/AssetDatabase.hpp"
#include "core/asset/AssetRefs.hpp"
#include "foundation/io/FileIo.hpp"

namespace sbx::editor::services {

namespace fs = std::filesystem;
using Json = nlohmann::ordered_json;

bool uiKindHasChildren(std::string_view kind) noexcept {
    return kind == "panel" || kind == "scroll" || kind == "list" || kind == "tabs";
}

namespace {

// 노드의 자식 — children (panel · scroll · tabs), list 는 항목 틀 item 하나가 자식 0 (UiNode 의 children 과 같은 차례)
usize childCount(const Json& n) {
    if (const auto c = n.find("children"); c != n.end() && c->is_array()) {
        return c->size();
    }
    const auto item = n.find("item");
    return item != n.end() && item->is_object() ? 1 : 0;
}
template <class J>
J* childAt(J& n, usize i) {
    if (const auto c = n.find("children"); c != n.end() && c->is_array()) {
        return i < c->size() ? &(*c)[i] : nullptr;
    }
    const auto item = n.find("item");
    return i == 0 && item != n.end() && item->is_object() ? &*item : nullptr;
}

// path 의 노드 (없으면 nullptr). root = j["root"]
Json* nodeAt(Json& doc, const UiNodePath& path) {
    if (!doc.is_object() || !doc.contains("root")) {
        return nullptr;
    }
    Json* n = &doc["root"];
    for (const u32 i : path) {
        if (!n->is_object()) {
            return nullptr;
        }
        n = childAt(*n, i);
        if (n == nullptr) {
            return nullptr;
        }
    }
    return n->is_object() ? n : nullptr;
}

std::string describe(const UiNodePath& path) {
    std::string s = "root";
    for (const u32 i : path) {
        s += std::format("/{}", i);
    }
    return s;
}

void collectIds(const Json& n, std::vector<std::string>& out) {
    if (!n.is_object()) {
        return;
    }
    if (const auto id = n.find("id"); id != n.end() && id->is_string()) {
        out.push_back(id->get<std::string>());
    }
    for (usize i = 0; i < childCount(n); ++i) {
        collectIds(*childAt(n, i), out);
    }
}

// 요소 라이브러리의 기본 노드 — 검사 (U1 ~ U8) 를 통과하는 가장 작은 모양
Json defaultNode(std::string_view kind, const std::string& id) {
    Json n = Json::object();
    n["kind"] = std::string(kind);
    n["id"] = id;
    if (kind == "panel" || kind == "scroll") {
        n["size"] = {160, 80};
        n["stack"] = "column";
        n["children"] = Json::array();
    } else if (kind == "text") {
        n["text"] = "글자";
    } else if (kind == "image") {
        n["material"] = "ui/image"; // 팩 presentation/materials.json 의 이름으로 바꾼다 (없으면 색 사각형)
        n["size"] = {32, 32};
    } else if (kind == "button") {
        n["text"] = "버튼";
    } else if (kind == "progress") {
        n["value"] = 0.5;
        n["size"] = {120, 12};
    } else if (kind == "list") {
        n["items"] = Json{{"bind", std::format("var:{}", id)}};
        n["item"] = Json{{"kind", "text"}, {"text", "항목"}};
    } else if (kind == "checkbox" || kind == "toggle" || kind == "slider" || kind == "textinput" ||
               kind == "dropdown" || kind == "tabs") {
        n["value"] = Json{{"bind", std::format("var:{}", id)}};
        if (kind == "checkbox" || kind == "toggle") {
            n["text"] = "켜기";
        } else if (kind == "slider") {
            n["max"] = 1;
        } else if (kind == "dropdown") {
            n["options"] = {"하나", "둘"};
        } else if (kind == "tabs") {
            n["labels"] = {"첫째", "둘째"};
            n["children"] = Json::array({Json{{"kind", "panel"}, {"children", Json::array()}},
                                         Json{{"kind", "panel"}, {"children", Json::array()}}});
        }
    }
    return n;
}

std::string trimmed(std::string_view v) {
    const auto b = v.find_first_not_of(" \t");
    if (b == std::string_view::npos) {
        return {};
    }
    const auto e = v.find_last_not_of(" \t");
    return std::string(v.substr(b, e - b + 1));
}

bool isInputControl(std::string_view kind) noexcept {
    return kind == "checkbox" || kind == "toggle" || kind == "slider" || kind == "textinput" || kind == "dropdown" ||
           kind == "tabs";
}

// "args/<i>" 의 i (0 ~ 9 — 아니면 nullopt)
std::optional<usize> argIndex(std::string_view slot) {
    if (!slot.starts_with("args/") || slot.size() != 6) {
        return std::nullopt;
    }
    const char c = slot[5];
    return c >= '0' && c <= '9' ? std::optional<usize>(static_cast<usize>(c - '0')) : std::nullopt;
}

// 값 칸의 JSON (없으면 nullptr)
const Json* slotValue(const Json& node, std::string_view slot) {
    if (const auto i = argIndex(slot)) {
        const auto a = node.find("args");
        return a != node.end() && a->is_array() && *i < a->size() ? &(*a)[*i] : nullptr;
    }
    const auto it = node.find(std::string(slot));
    return it != node.end() ? &*it : nullptr;
}

constexpr std::array<std::string_view, 4> kBindPrefix{"", "var:", "session:", "component:"};

} // namespace

std::string_view uiEventName(std::string_view kind) noexcept {
    if (kind == "button") {
        return "click";
    }
    return isInputControl(kind) ? "change" : std::string_view();
}

UiEventSpec uiEventOf(const Json& node) {
    UiEventSpec e;
    if (!node.is_object()) {
        return e;
    }
    const std::string_view name = uiEventName(node.value("kind", std::string()));
    const auto on = node.find("on");
    if (name.empty() || on == node.end() || !on->is_object()) {
        return e;
    }
    const auto ev = on->find(std::string(name));
    if (ev == on->end() || !ev->is_object()) {
        return e;
    }
    const Json& v = *ev;
    const auto str = [&v](const char* k) {
        return v.contains(k) && v[k].is_string() ? v[k].get<std::string>() : std::string();
    };
    if (v.contains("signal")) {
        e.kind = UiEventSpec::Kind::Signal;
        e.target = str("signal");
        if (v.contains("value") && v["value"].is_number_integer()) {
            e.value = v["value"].get<i32>();
        }
    } else if (v.contains("action")) {
        e.kind = UiEventSpec::Kind::Action;
        e.target = str("action");
    } else if (v.contains("ui")) {
        e.kind = UiEventSpec::Kind::Ui;
        e.op = str("ui");
        e.target = str("target");
    } else if (v.contains("game")) {
        e.kind = UiEventSpec::Kind::Game;
        e.op = str("game");
    }
    return e;
}

std::vector<UiBindingSlot> uiBindingSlots(const Json& node) {
    std::vector<UiBindingSlot> out;
    if (!node.is_object()) {
        return out;
    }
    const std::string kind = node.value("kind", std::string());
    const auto add = [&](std::string key, bool required, bool bindOnly, bool varOnly) {
        UiBindingSlot s;
        s.key = std::move(key);
        s.required = required;
        s.bindOnly = bindOnly;
        s.varOnly = varOnly;
        if (const Json* v = slotValue(node, s.key)) {
            s.present = true;
            s.current = v->dump();
        }
        out.push_back(std::move(s));
    };
    if (kind == "text" || kind == "button") {
        // 글자의 "{0}" ~ "{9}" 인자 — 있는 것 + 끝 다음 칸 하나 (8 개까지 — 검사 U1)
        const auto a = node.find("args");
        const usize n = a != node.end() && a->is_array() ? std::min<usize>(a->size(), 8) : 0;
        for (usize i = 0; i < n + (n < 8 ? 1 : 0); ++i) {
            add(std::format("args/{}", i), false, false, false);
        }
    }
    if (kind == "progress") {
        add("value", true, false, false);
        add("max", false, false, false);
    } else if (kind == "list") {
        add("items", true, true, false);
    } else if (isInputControl(kind)) {
        add("value", true, true, true);
    }
    if (kind == "button" || isInputControl(kind)) {
        add("disabled", false, false, false);
    }
    return out;
}

UiBindingSpec uiBindingOf(const Json& node, std::string_view slot) {
    UiBindingSpec b;
    const Json* v = node.is_object() ? slotValue(node, slot) : nullptr;
    if (v == nullptr) {
        return b;
    }
    if (v->is_boolean()) {
        b.text = v->get<bool>() ? "true" : "false";
    } else if (v->is_number()) {
        b.text = std::format("{}", v->get<f64>());
    } else if (v->is_object() && v->contains("bind") && (*v)["bind"].is_string()) {
        const std::string bind = (*v)["bind"].get<std::string>();
        for (usize i = 1; i < kBindPrefix.size(); ++i) {
            if (bind.starts_with(kBindPrefix[i])) {
                b.source = static_cast<UiBindSource>(i);
                b.text = bind.substr(kBindPrefix[i].size());
                return b;
            }
        }
        b.source = UiBindSource::Var; // 모르는 접두 — 식 그대로 (검사 U4 가 알린다)
        b.text = bind;
    }
    return b;
}

UiDesignService::UiDesignService(DocumentService& documents) : m_docs(documents) {}

std::vector<fs::path> uiDocumentFiles(const fs::path& projectDir) {
    std::vector<fs::path> out;
    std::error_code ec;
    const fs::path content = projectDir / "content";
    if (!fs::is_directory(content, ec)) {
        return out;
    }
    for (fs::directory_iterator pack(content, ec), end; !ec && pack != end; pack.increment(ec)) {
        const fs::path ui = pack->path() / "presentation" / "ui";
        if (!fs::is_directory(ui, ec)) {
            continue;
        }
        for (fs::directory_iterator it(ui, ec), e; !ec && it != e; it.increment(ec)) {
            const fs::path& p = it->path();
            if (it->is_regular_file(ec) && p.extension() == ".json" && p.filename() != "styles.json") {
                out.push_back(p);
            }
        }
    }
    std::ranges::sort(out);
    return out;
}

UiPreviewFit fitPreview(f32 canvasW, f32 canvasH, i32 width, i32 height) {
    UiPreviewFit f;
    if (width <= 0 || height <= 0 || canvasW <= 0 || canvasH <= 0) {
        return f;
    }
    f.zoom = std::min(1.0f, std::min(canvasW / static_cast<f32>(width), canvasH / static_cast<f32>(height)));
    f.x = (canvasW - static_cast<f32>(width) * f.zoom) * 0.5f;
    f.y = (canvasH - static_cast<f32>(height) * f.zoom) * 0.5f;
    return f;
}

std::optional<UiNodePath> pickNode(const std::vector<UiDesignRect>& rects, f32 x, f32 y) {
    std::optional<UiNodePath> best;
    u32 bestDepth = 0;
    for (const UiDesignRect& r : rects) {
        const bool inside = x >= static_cast<f32>(r.rect.x) && y >= static_cast<f32>(r.rect.y) &&
                            x < static_cast<f32>(r.rect.x + r.rect.w) && y < static_cast<f32>(r.rect.y + r.rect.h);
        if (inside && (!best || r.depth >= bestDepth)) {
            best = r.path;
            bestDepth = r.depth;
        }
    }
    return best;
}

std::array<f32, 4> dragOffset(const std::array<f32, 4>& offset, f32 dx, f32 dy, f32 scale) {
    // 배치는 오프셋에 배율을 곱한다 — 화면에서 끈 거리를 배율로 나눠 문서 값으로
    const f32 s = scale > 0 ? scale : 1;
    const f32 ox = std::round(dx / s);
    const f32 oy = std::round(dy / s);
    return {offset[0] + ox, offset[1] + oy, offset[2] + ox, offset[3] + oy};
}

Expected<void> UiDesignService::open(const fs::path& file) {
    auto id = m_docs.open(file);
    if (!id) {
        return std::unexpected(id.error());
    }
    m_doc = *id;
    m_fresh = false;
    // 스타일 — 문서 옆 styles.json 을 같은 DocumentService 로 (팩 id = 문서 id 에서 ".<파일 이름>" 을 뗀 것). 없으면 기본 색
    m_stylesDoc.reset();
    m_pack.clear();
    m_stylesFresh = false;
    m_styles.clear();
    m_themes.clear();
    m_styleIssues.clear();
    const ui::UiParseResult parsed = ui::parseUiDocument(stem(), m_docs.text(*m_doc), ui::UiCheckContext{});
    const std::string tail = "." + stem();
    if (parsed.document && parsed.document->id.ends_with(tail)) {
        m_pack = parsed.document->id.substr(0, parsed.document->id.size() - tail.size());
    }
    std::error_code ec;
    if (const fs::path styles = file.parent_path() / "styles.json"; fs::is_regular_file(styles, ec)) {
        if (auto sid = m_docs.open(styles)) {
            m_stylesDoc = *sid;
        }
    }
    return {};
}

std::string UiDesignService::stem() const {
    return m_doc ? m_docs.path(*m_doc).stem().string() : std::string();
}

Expected<Json> UiDesignService::current() const {
    if (!m_doc || !m_docs.isOpen(*m_doc)) {
        return makeError(ErrorCode::InvalidArgument, "열린 UI 문서가 없다");
    }
    Json j = Json::parse(m_docs.text(*m_doc), nullptr, false);
    if (j.is_discarded() || !j.is_object()) {
        return makeError(ErrorCode::ParseError, "UI 문서가 JSON 객체가 아니다 — 글로 고친 뒤 다시",
                         m_docs.path(*m_doc).string());
    }
    return j;
}

void UiDesignService::refresh() {
    if (!m_doc || !m_docs.isOpen(*m_doc)) {
        m_nodes.clear();
        m_issues.clear();
        m_parseError = "열린 UI 문서가 없다";
        m_fresh = false;
        return;
    }
    const std::string& text = m_docs.text(*m_doc);
    if (m_fresh && text == m_seen) {
        return;
    }
    m_seen = text;
    m_fresh = true;
    m_nodes.clear();
    m_issues.clear();
    m_parseError.clear();
    const Json j = Json::parse(text, nullptr, false);
    if (j.is_discarded() || !j.is_object() || !j.contains("root")) {
        m_parseError = "JSON 객체가 아니거나 root 가 없다";
        return;
    }
    // 앞 순서 — 부모 먼저, 자식은 문서 차례
    const auto walk = [&](auto&& self, const Json& n, UiNodePath path) -> void {
        if (!n.is_object()) {
            return;
        }
        UiDesignNode d;
        d.path = path;
        d.depth = static_cast<u32>(path.size());
        d.kind = n.value("kind", std::string("?"));
        d.id = n.contains("id") && n["id"].is_string() ? n["id"].get<std::string>() : std::string();
        d.label = d.kind;
        if (!d.id.empty()) {
            d.label += " #" + d.id;
        }
        if (n.contains("text") && n["text"].is_string()) {
            d.label += " '" + n["text"].get<std::string>() + "'";
        }
        m_nodes.push_back(std::move(d));
        for (usize i = 0; i < childCount(n); ++i) {
            UiNodePath child = path;
            child.push_back(static_cast<u32>(i));
            self(self, *childAt(n, i), std::move(child));
        }
    };
    walk(walk, j["root"], {});
    m_issues = ui::parseUiDocument(stem(), text, ui::UiCheckContext{}).issues;
}

const std::vector<UiDesignNode>& UiDesignService::nodes() {
    refresh();
    return m_nodes;
}

const std::vector<ui::UiIssue>& UiDesignService::issues() {
    refresh();
    return m_issues;
}

const std::string& UiDesignService::parseError() {
    refresh();
    return m_parseError;
}

std::optional<Json> UiDesignService::node(const UiNodePath& path) {
    auto j = current();
    if (!j) {
        return std::nullopt;
    }
    const Json* n = nodeAt(*j, path);
    return n != nullptr ? std::optional<Json>(*n) : std::nullopt;
}

Expected<void> UiDesignService::commit(const Json& root, std::string label) {
    return m_docs.setText(*m_doc, root.dump(2) + "\n", std::move(label));
}

Expected<void> UiDesignService::setProperty(const UiNodePath& path, std::string_view key, Json value) {
    auto j = current();
    if (!j) {
        return std::unexpected(j.error());
    }
    Json* n = nodeAt(*j, path);
    if (n == nullptr) {
        return makeError(ErrorCode::NotFound, std::format("노드 {} 가 없다", describe(path)));
    }
    if (key == "children") {
        return makeError(ErrorCode::InvalidArgument, "children 은 addChild · remove · move 로 바꾼다");
    }
    (*n)[std::string(key)] = std::move(value);
    return commit(*j, std::format("UI {} · {}", describe(path), key));
}

Expected<void> UiDesignService::removeProperty(const UiNodePath& path, std::string_view key) {
    auto j = current();
    if (!j) {
        return std::unexpected(j.error());
    }
    Json* n = nodeAt(*j, path);
    if (n == nullptr) {
        return makeError(ErrorCode::NotFound, std::format("노드 {} 가 없다", describe(path)));
    }
    if (key == "kind" || key == "children") {
        return makeError(ErrorCode::InvalidArgument, std::format("'{}' 는 뺄 수 없다", key));
    }
    if (n->erase(std::string(key)) == 0) {
        return {}; // 없던 키 — 바꿀 것이 없다 (되돌리기 칸도 없다)
    }
    return commit(*j, std::format("UI {} · {} 빼기", describe(path), key));
}

Expected<void> UiDesignService::setNode(const UiNodePath& path, Json value) {
    if (!value.is_object() || !value.contains("kind") || !value["kind"].is_string()) {
        return makeError(ErrorCode::InvalidArgument, "노드는 {\"kind\": …} 객체");
    }
    auto j = current();
    if (!j) {
        return std::unexpected(j.error());
    }
    Json* n = nodeAt(*j, path);
    if (n == nullptr) {
        return makeError(ErrorCode::NotFound, std::format("노드 {} 가 없다", describe(path)));
    }
    for (const char* key : {"children", "item"}) {
        if (!value.contains(key) && n->contains(key)) {
            value[key] = (*n)[key];
        }
    }
    *n = std::move(value);
    return commit(*j, std::format("UI {} 고치기", describe(path)));
}

Expected<UiNodePath> UiDesignService::addChild(const UiNodePath& parent, std::string_view kind) {
    if (std::ranges::find(kUiLibrary, kind) == kUiLibrary.end()) {
        return makeError(ErrorCode::InvalidArgument, std::format("요소 라이브러리에 '{}' 가 없다", kind));
    }
    auto j = current();
    if (!j) {
        return std::unexpected(j.error());
    }
    Json* p = nodeAt(*j, parent);
    if (p == nullptr) {
        return makeError(ErrorCode::NotFound, std::format("노드 {} 가 없다", describe(parent)));
    }
    const std::string parentKind = p->value("kind", std::string());
    if (!uiKindHasChildren(parentKind) || parentKind == "list" || parentKind == "tabs") {
        // list 는 항목 틀 하나 · tabs 는 labels 와 하나씩 — 자식 수를 디자이너가 맞춘다 (options 와 함께)
        return makeError(ErrorCode::InvalidArgument,
                         std::format("'{}' 에는 자식을 더하지 않는다 (panel · scroll 만)", parentKind));
    }
    std::vector<std::string> ids;
    collectIds((*j)["root"], ids);
    std::string id;
    for (u32 i = 1;; ++i) {
        id = std::format("{}{}", kind, i);
        if (std::ranges::find(ids, id) == ids.end()) {
            break;
        }
    }
    if (!p->contains("children") || !(*p)["children"].is_array()) {
        (*p)["children"] = Json::array();
    }
    (*p)["children"].push_back(defaultNode(kind, id));
    UiNodePath made = parent;
    made.push_back(static_cast<u32>((*p)["children"].size() - 1));
    if (auto r = commit(*j, std::format("UI {} 더하기 ({})", kind, id)); !r) {
        return std::unexpected(r.error());
    }
    return made;
}

Expected<void> UiDesignService::remove(const UiNodePath& path) {
    if (path.empty()) {
        return makeError(ErrorCode::InvalidArgument, "root 는 지울 수 없다");
    }
    auto j = current();
    if (!j) {
        return std::unexpected(j.error());
    }
    const UiNodePath parentPath(path.begin(), path.end() - 1);
    Json* p = nodeAt(*j, parentPath);
    if (p == nullptr || nodeAt(*j, path) == nullptr) {
        return makeError(ErrorCode::NotFound, std::format("노드 {} 가 없다", describe(path)));
    }
    if (!p->contains("children") || !(*p)["children"].is_array()) {
        return makeError(ErrorCode::InvalidArgument, "list 의 항목 틀은 지우거나 옮기지 않는다 — 속성을 고친다");
    }
    (*p)["children"].erase((*p)["children"].begin() + path.back());
    return commit(*j, std::format("UI {} 지우기", describe(path)));
}

Expected<UiNodePath> UiDesignService::move(const UiNodePath& path, i32 delta) {
    if (path.empty()) {
        return makeError(ErrorCode::InvalidArgument, "root 는 옮길 수 없다");
    }
    auto j = current();
    if (!j) {
        return std::unexpected(j.error());
    }
    const UiNodePath parentPath(path.begin(), path.end() - 1);
    Json* p = nodeAt(*j, parentPath);
    if (p == nullptr || nodeAt(*j, path) == nullptr) {
        return makeError(ErrorCode::NotFound, std::format("노드 {} 가 없다", describe(path)));
    }
    if (!p->contains("children") || !(*p)["children"].is_array()) {
        return makeError(ErrorCode::InvalidArgument, "list 의 항목 틀은 지우거나 옮기지 않는다 — 속성을 고친다");
    }
    Json& kids = (*p)["children"];
    const i64 from = path.back();
    const i64 to = std::clamp<i64>(from + delta, 0, static_cast<i64>(kids.size()) - 1);
    UiNodePath moved = path;
    moved.back() = static_cast<u32>(to);
    if (to == from) {
        return moved;
    }
    Json item = kids[static_cast<usize>(from)];
    kids.erase(kids.begin() + from);
    kids.insert(kids.begin() + to, std::move(item));
    if (auto r = commit(*j, std::format("UI {} 옮기기", describe(path))); !r) {
        return std::unexpected(r.error());
    }
    return moved;
}

Expected<void> UiDesignService::setPlacement(const UiNodePath& path, std::array<f32, 2> anchorMin,
                                             std::array<f32, 2> anchorMax, std::array<f32, 4> offset) {
    auto j = current();
    if (!j) {
        return std::unexpected(j.error());
    }
    Json* n = nodeAt(*j, path);
    if (n == nullptr) {
        return makeError(ErrorCode::NotFound, std::format("노드 {} 가 없다", describe(path)));
    }
    (*n)["anchor"] = Json{{"min", {anchorMin[0], anchorMin[1]}}, {"max", {anchorMax[0], anchorMax[1]}}};
    (*n)["offset"] = {offset[0], offset[1], offset[2], offset[3]};
    return commit(*j, std::format("UI {} 자리", describe(path)));
}

Expected<void> UiDesignService::setEvent(const UiNodePath& path, const UiEventSpec& event) {
    auto j = current();
    if (!j) {
        return std::unexpected(j.error());
    }
    Json* n = nodeAt(*j, path);
    if (n == nullptr) {
        return makeError(ErrorCode::NotFound, std::format("노드 {} 가 없다", describe(path)));
    }
    const std::string kind = n->value("kind", std::string());
    const std::string_view name = uiEventName(kind);
    if (name.empty()) {
        return makeError(ErrorCode::InvalidArgument, std::format("'{}' 에는 이벤트가 없다 (button · 입력 컨트롤만)", kind));
    }
    using K = UiEventSpec::Kind;
    if (event.kind == K::None) {
        if (n->erase("on") == 0) {
            return {};
        }
        return commit(*j, std::format("UI {} · 이벤트 빼기", describe(path)));
    }
    const std::string target = trimmed(event.target);
    if (name == "change" && (event.kind != K::Signal || event.value)) {
        return makeError(ErrorCode::InvalidArgument, "바뀜 (change) 은 signal 만 — 값은 컨트롤이 정한다");
    }
    if (event.kind != K::Game && target.empty()) {
        return makeError(ErrorCode::InvalidArgument, "대상이 비었다 — 신호 · 행동 id 또는 \"<문서>.<노드>\"");
    }
    Json e = Json::object();
    switch (event.kind) {
    case K::Signal:
        e["signal"] = target;
        if (event.value) {
            e["value"] = *event.value;
        }
        break;
    case K::Action: e["action"] = target; break;
    case K::Ui:
        if (std::ranges::find(kUiEventOps, std::string_view(event.op)) == kUiEventOps.end()) {
            return makeError(ErrorCode::InvalidArgument, std::format("'{}' — show · hide · toggle · theme", event.op));
        }
        e["ui"] = event.op;
        e["target"] = target;
        break;
    case K::Game:
        if (std::ranges::find(kUiGameOps, std::string_view(event.op)) == kUiGameOps.end()) {
            return makeError(ErrorCode::InvalidArgument, std::format("'{}' — start · restart · abort", event.op));
        }
        e["game"] = event.op;
        break;
    case K::None: break;
    }
    Json on = Json::object();
    on[std::string(name)] = std::move(e);
    (*n)["on"] = std::move(on);
    return commit(*j, std::format("UI {} · 이벤트", describe(path)));
}

Expected<void> UiDesignService::setBinding(const UiNodePath& path, std::string_view slot, const UiBindingSpec& binding) {
    auto j = current();
    if (!j) {
        return std::unexpected(j.error());
    }
    Json* n = nodeAt(*j, path);
    if (n == nullptr) {
        return makeError(ErrorCode::NotFound, std::format("노드 {} 가 없다", describe(path)));
    }
    const std::vector<UiBindingSlot> slots = uiBindingSlots(*n);
    const auto s = std::ranges::find(slots, slot, &UiBindingSlot::key);
    if (s == slots.end()) {
        return makeError(ErrorCode::InvalidArgument, std::format("'{}' 는 이 요소의 값 칸이 아니다", slot));
    }
    const std::string text = trimmed(binding.text);
    Json v;
    if (binding.source == UiBindSource::Fixed) {
        if (s->bindOnly) {
            return makeError(ErrorCode::InvalidArgument, std::format("{} 는 바인딩만 받는다 (고정 수 아님)", slot));
        }
        if (slot == "disabled" && (text == "true" || text == "false")) {
            v = text == "true";
        } else {
            v = Json::parse(text, nullptr, false);
            if (v.is_discarded() || !v.is_number()) {
                return makeError(ErrorCode::InvalidArgument, std::format("'{}' — 수 (고정 값)", text));
            }
        }
    } else {
        if (s->varOnly && binding.source != UiBindSource::Var) {
            return makeError(ErrorCode::InvalidArgument, "입력 컨트롤의 value 는 var:<키> 만 (컨트롤이 쓴다)");
        }
        const std::string bind = std::string(kBindPrefix[static_cast<usize>(binding.source)]) + text;
        if (const auto why = ui::checkBinding(bind, nullptr)) {
            return makeError(ErrorCode::InvalidArgument, *why);
        }
        v = Json{{"bind", bind}};
    }
    if (const auto i = argIndex(slot)) {
        if (!n->contains("args") || !(*n)["args"].is_array()) {
            (*n)["args"] = Json::array();
        }
        Json& args = (*n)["args"];
        if (*i == args.size()) {
            args.push_back(std::move(v));
        } else {
            args[*i] = std::move(v);
        }
    } else {
        (*n)[std::string(slot)] = std::move(v);
    }
    return commit(*j, std::format("UI {} · {} 값", describe(path), slot));
}

Expected<void> UiDesignService::removeBinding(const UiNodePath& path, std::string_view slot) {
    auto j = current();
    if (!j) {
        return std::unexpected(j.error());
    }
    Json* n = nodeAt(*j, path);
    if (n == nullptr) {
        return makeError(ErrorCode::NotFound, std::format("노드 {} 가 없다", describe(path)));
    }
    const std::vector<UiBindingSlot> slots = uiBindingSlots(*n);
    const auto s = std::ranges::find(slots, slot, &UiBindingSlot::key);
    if (s == slots.end()) {
        return makeError(ErrorCode::InvalidArgument, std::format("'{}' 는 이 요소의 값 칸이 아니다", slot));
    }
    if (s->required) {
        return makeError(ErrorCode::InvalidArgument, std::format("{} 는 빼지 않는다 (요소에 필요하다)", slot));
    }
    if (!s->present) {
        return {};
    }
    if (const auto i = argIndex(slot)) {
        Json& args = (*n)["args"];
        args.erase(args.begin() + static_cast<std::ptrdiff_t>(*i));
        if (args.empty()) {
            n->erase("args");
        }
    } else {
        n->erase(std::string(slot));
    }
    return commit(*j, std::format("UI {} · {} 빼기", describe(path), slot));
}

std::vector<std::string> UiDesignService::targetCandidates() {
    std::vector<std::string> out;
    const auto j = current();
    if (!j || !j->contains("id") || !(*j)["id"].is_string() || !j->contains("root")) {
        return out;
    }
    const std::string doc = (*j)["id"].get<std::string>();
    std::vector<std::string> ids;
    collectIds((*j)["root"], ids);
    for (const std::string& id : ids) {
        out.push_back(doc + "." + id);
    }
    return out;
}

std::vector<std::string> UiDesignService::themeCandidates() {
    refreshStyles();
    std::vector<std::string> out = m_themes;
    out.emplace_back(ui::kNoTheme);
    return out;
}

std::vector<UiDesignRect> UiDesignService::layout(i32 width, i32 height, f32 scale) {
    std::vector<UiDesignRect> out;
    if (!m_doc || !m_docs.isOpen(*m_doc)) {
        return out;
    }
    const ui::UiParseResult parsed = ui::parseUiDocument(stem(), m_docs.text(*m_doc), ui::UiCheckContext{});
    if (!parsed.document) {
        return out;
    }
    // 노드 주소 → 경로 (배치 결과는 문서의 노드를 가리킨다)
    std::map<const ui::UiNode*, UiNodePath> paths;
    const auto walk = [&](auto&& self, const ui::UiNode& n, UiNodePath path) -> void {
        paths[&n] = path;
        for (u32 i = 0; i < n.children.size(); ++i) {
            UiNodePath child = path;
            child.push_back(i);
            self(self, n.children[i], std::move(child));
        }
    };
    walk(walk, parsed.document->root, {});
    ui::UiLayoutOptions options;
    options.width = width;
    options.height = height;
    options.scale = scale;
    const ui::FixedTextMeasure measure;
    for (const ui::UiLayoutNode& l : ui::layoutDocument(*parsed.document, options, measure)) {
        if (const auto it = paths.find(l.node); it != paths.end()) {
            out.push_back({it->second, l.rect, l.depth});
        }
    }
    return out;
}

void UiDesignService::drawPreview(i32 width, i32 height, f32 scale, ui::IUiRenderer& renderer) {
    if (!m_doc || !m_docs.isOpen(*m_doc)) {
        return;
    }
    const ui::UiParseResult parsed = ui::parseUiDocument(stem(), m_docs.text(*m_doc), ui::UiCheckContext{});
    if (!parsed.document) {
        return;
    }
    // layout() 과 같은 배치 (고른 사각형 · 누른 자리와 그림이 맞게) — 스타일은 글꼴 크기 · 여백에도 들어간다
    ui::UiLayoutOptions options;
    options.width = width;
    options.height = height;
    options.scale = scale;
    const ui::FixedTextMeasure measure;
    const std::vector<ui::UiLayoutNode> nodes = ui::layoutDocument(*parsed.document, options, measure);
    ui::UiDrawOptions draw;
    draw.styles = &styles();
    draw.scale = scale;
    ui::drawLayout(nodes, draw, renderer);
}

Expected<void> UiDesignService::save(bool force) {
    if (!m_doc) {
        return makeError(ErrorCode::InvalidArgument, "열린 UI 문서가 없다");
    }
    const ui::UiParseResult parsed = ui::parseUiDocument(stem(), m_docs.text(*m_doc), ui::UiCheckContext{});
    for (const ui::UiIssue& i : parsed.issues) {
        if (i.severity == ui::UiIssue::Severity::Error) {
            return makeError(
                ErrorCode::ValidationFailed,
                std::format("UI 문서에 오류가 있어 저장하지 않았다 — {} {}: {}", i.rule, i.pointer, i.message),
                m_docs.path(*m_doc).string());
        }
    }
    // 고친 스타일 문서도 — 둘 다 검사를 통과해야 쓴다 (하나만 써서 서로 어긋나지 않게)
    const bool stylesDirty = m_stylesDoc && m_docs.isOpen(*m_stylesDoc) && m_docs.dirty(*m_stylesDoc);
    if (stylesDirty) {
        for (const ui::UiIssue& i : styleIssues()) {
            if (i.severity == ui::UiIssue::Severity::Error) {
                return makeError(
                    ErrorCode::ValidationFailed,
                    std::format("styles.json 에 오류가 있어 저장하지 않았다 — {} {}: {}", i.rule, i.pointer, i.message),
                    m_docs.path(*m_stylesDoc).string());
            }
        }
    }
    if (auto r = m_docs.save(*m_doc, force); !r) {
        return r;
    }
    return stylesDirty ? m_docs.save(*m_stylesDoc, force) : Expected<void>{};
}

void UiDesignService::refreshStyles() {
    if (!m_stylesDoc || !m_docs.isOpen(*m_stylesDoc)) {
        if (m_stylesFresh) {
            m_styles.clear();
            m_themes.clear();
            m_styleIssues.clear();
            m_styleNames.clear();
            m_stylesFresh = false;
        }
        return;
    }
    const std::string& text = m_docs.text(*m_stylesDoc);
    if (m_stylesFresh && text == m_stylesSeen) {
        return;
    }
    m_stylesSeen = text;
    m_stylesFresh = true;
    ui::UiStylesResult r = ui::parseUiStyles(text, m_pack);
    m_styles = std::move(r.styles); // 틀린 칸이 있는 스타일은 빠진다 — 나머지는 그린다
    m_themes.clear();
    for (const auto& entry : r.themes) {
        m_themes.push_back(entry.first);
    }
    m_styleIssues = std::move(r.issues);
    m_styleNames.clear();
    const Json j = Json::parse(text, nullptr, false);
    if (!j.is_discarded() && j.is_object() && j.contains("styles") && j["styles"].is_object()) {
        for (const auto& entry : j["styles"].items()) {
            m_styleNames.push_back(entry.key());
        }
    }
}

const ui::UiStyleTable& UiDesignService::styles() {
    refreshStyles();
    return m_styles;
}

const std::vector<ui::UiIssue>& UiDesignService::styleIssues() {
    refreshStyles();
    return m_styleIssues;
}

Expected<Json> UiDesignService::currentStyles() const {
    if (!m_stylesDoc || !m_docs.isOpen(*m_stylesDoc)) {
        return makeError(ErrorCode::NotFound, "styles.json 이 없다 — 새 스타일을 더하면 만든다");
    }
    Json j = Json::parse(m_docs.text(*m_stylesDoc), nullptr, false);
    if (j.is_discarded() || !j.is_object() || !j.contains("styles") || !j["styles"].is_object()) {
        return makeError(ErrorCode::ParseError, "styles.json 이 {\"styles\": {…}} 가 아니다 — 글로 고친 뒤 다시",
                         m_docs.path(*m_stylesDoc).string());
    }
    return j;
}

Expected<void> UiDesignService::commitStyles(const Json& root, std::string label) {
    return m_docs.setText(*m_stylesDoc, root.dump(2) + "\n", std::move(label));
}

const std::vector<std::string>& UiDesignService::styleNames() {
    refreshStyles();
    return m_styleNames;
}

std::optional<Json> UiDesignService::style(std::string_view name) {
    const auto j = currentStyles();
    if (!j) {
        return std::nullopt;
    }
    const auto it = (*j)["styles"].find(std::string(name));
    return it != (*j)["styles"].end() ? std::optional<Json>(*it) : std::nullopt;
}

Expected<std::string> UiDesignService::addStyle(std::string_view name) {
    if (!m_doc || m_pack.empty()) {
        return makeError(ErrorCode::InvalidArgument, "열린 UI 문서가 없거나 문서 id 에서 팩을 알 수 없다");
    }
    const std::string trimmedName = trimmed(name);
    const std::string full = trimmedName.starts_with(m_pack + ".") ? trimmedName : m_pack + "." + trimmedName;
    if (trimmedName.empty() || !ui::isUiKey(full)) {
        return makeError(ErrorCode::InvalidArgument, std::format("스타일 이름 '{}' — \"{}.<이름>\" (a-z 0-9 _ -)", full, m_pack));
    }
    if (!m_stylesDoc) {
        // 팩에 스타일 표가 없다 — 빈 표를 만들고 연다 (파일 하나 — 되돌리기는 그 뒤의 편집부터)
        const fs::path file = m_docs.path(*m_doc).parent_path() / "styles.json";
        if (auto w = io::writeFileAtomic(file, "{\n  \"styles\": {}\n}\n"); !w) {
            return std::unexpected(w.error());
        }
        auto sid = m_docs.open(file);
        if (!sid) {
            return std::unexpected(sid.error());
        }
        m_stylesDoc = *sid;
    }
    auto j = currentStyles();
    if (!j) {
        return std::unexpected(j.error());
    }
    if ((*j)["styles"].contains(full)) {
        return makeError(ErrorCode::InvalidArgument, std::format("스타일 '{}' 이 이미 있다", full));
    }
    (*j)["styles"][full] = Json::object();
    if (auto r = commitStyles(*j, std::format("스타일 {} 더하기", full)); !r) {
        return std::unexpected(r.error());
    }
    return full;
}

Expected<void> UiDesignService::setStyleField(std::string_view name, std::string_view field, Json value) {
    if (std::ranges::find(kUiStyleFields, field) == kUiStyleFields.end()) {
        return makeError(ErrorCode::InvalidArgument, std::format("'{}' — color · border · fontSize · padding", field));
    }
    auto j = currentStyles();
    if (!j) {
        return std::unexpected(j.error());
    }
    const auto it = (*j)["styles"].find(std::string(name));
    if (it == (*j)["styles"].end() || !it->is_object()) {
        return makeError(ErrorCode::NotFound, std::format("스타일 '{}' 이 없다", name));
    }
    // 값의 모양 — 그 칸 하나만 가진 표를 styles.json 검사에 (같은 규칙 · 같은 메시지)
    Json probe = Json::object();
    probe["styles"][std::string(name)][std::string(field)] = value;
    const ui::UiStylesResult checked = ui::parseUiStyles(probe.dump(), m_pack);
    if (!checked.issues.empty()) {
        const ui::UiIssue& i = checked.issues.front();
        return makeError(ErrorCode::InvalidArgument, std::format("{} {}: {}", i.rule, i.pointer, i.message));
    }
    (*it)[std::string(field)] = std::move(value);
    return commitStyles(*j, std::format("스타일 {} · {}", name, field));
}

Expected<void> UiDesignService::removeStyleField(std::string_view name, std::string_view field) {
    auto j = currentStyles();
    if (!j) {
        return std::unexpected(j.error());
    }
    const auto it = (*j)["styles"].find(std::string(name));
    if (it == (*j)["styles"].end() || !it->is_object()) {
        return makeError(ErrorCode::NotFound, std::format("스타일 '{}' 이 없다", name));
    }
    if (it->erase(std::string(field)) == 0) {
        return {};
    }
    return commitStyles(*j, std::format("스타일 {} · {} 빼기", name, field));
}

Expected<void> dropAssetOnUiImage(UiDesignService& design, const std::filesystem::path& file, const UiNodePath& node,
                                  std::string_view assetId) {
    namespace fs = std::filesystem;
    const std::optional<nlohmann::ordered_json> n = design.node(node);
    if (!n || !n->is_object() || n->value("kind", std::string()) != "image") {
        return makeError(ErrorCode::InvalidArgument, "그림은 image 노드에 놓는다 — 계층에서 image 를 고른다");
    }
    // 문서 = <프로젝트>/content/<팩 폴더>/presentation/ui/<이름>.json
    const fs::path packDir = file.parent_path().parent_path().parent_path();
    const fs::path projectDir = packDir.parent_path().parent_path();
    const asset::AssetScan scan = asset::scanProjectAssets(projectDir);
    const asset::AssetEntry* e = scan.find(assetId);
    if (e == nullptr) {
        return makeError(ErrorCode::NotFound, std::format("에셋 id '{}' 가 프로젝트에 없다", assetId));
    }
    const std::string name = std::format("{}/{}", packDir.filename().string(), fs::path(e->path).stem().string());
    if (auto r = asset::ensureAssetMaterial(projectDir, packDir.filename().string(), assetId, name); !r) {
        return r;
    }
    return design.setProperty(node, "material", name);
}

} // namespace sbx::editor::services
