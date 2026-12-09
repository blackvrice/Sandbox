#include "apps/client/ui/KeysPanel.hpp"

#include <algorithm>
#include <format>
#include <span>

#include "foundation/io/FileIo.hpp"
#include "foundation/log/Log.hpp"

namespace sbx::client {
namespace {

constexpr std::string_view kPlay = "play.";

std::string keysOf(std::span<const platform::Binding> bindings) {
    std::string out;
    for (const platform::Binding& b : bindings) {
        out += (out.empty() ? "" : " / ") + platform::bindingName(b);
    }
    return out;
}

} // namespace

void KeyBindingEditor::rebind(std::string_view action, const platform::Binding& binding) {
    m_current.set(action, {binding});
    m_dirty = true;
}

void KeyBindingEditor::reset(std::string_view action) {
    if (const auto id = m_defaults.find(action)) {
        const auto b = m_defaults.bindings(*id);
        m_current.set(action, {b.begin(), b.end()});
    } else {
        (void)m_current.remove(action); // play.* — 덮어쓰기를 빼면 팩 기본이 쓰인다
    }
    m_dirty = true;
}

void KeyBindingEditor::resetAll() {
    m_current = m_defaults;
    m_dirty = true;
}

KeysView buildKeysView(const KeyBindingEditor& editor, const platform::ActionMap& play) {
    KeysView v;
    v.dirty = editor.dirty();
    const platform::ActionMap& cur = editor.current();
    // 겹침은 엔진 키와 게임 키를 함께 — 게임 키는 지금 쓰는 값 (팩 기본 + 덮어쓰기)
    platform::ActionMap all = cur;
    for (platform::ActionId id = 0; id < cur.size(); ++id) {
        const std::string_view name = cur.name(id);
        if (name.starts_with(kPlay)) {
            continue;
        }
        const auto def = editor.defaults().find(name);
        const bool changed = !def || !std::ranges::equal(editor.defaults().bindings(*def), cur.bindings(id));
        v.rows.push_back({std::string(name), keysOf(cur.bindings(id)), false, changed});
    }
    for (platform::ActionId id = 0; id < play.size(); ++id) {
        const std::string name(play.name(id));
        v.rows.push_back({name, keysOf(play.bindings(id)), true, cur.find(name).has_value()});
        const auto b = play.bindings(id);
        all.set(name, {b.begin(), b.end()});
    }
    for (const platform::ActionConflict& c : all.conflicts()) {
        v.conflicts.push_back(std::format("{} — {} · {}", platform::bindingName(c.binding), c.first, c.second));
    }
    return v;
}

// 키 다시 묶기 (v0.7 M4-T3): 마우스 버튼은 포인터가 UI 위가 아닐 때만 (패널의 단추를 누른 것을 바인딩으로 잡지 않게)
bool KeyRebinder::capture(const platform::InputState& raw, bool pointerBlocked) {
    if (!capturing()) {
        return false;
    }
    std::optional<platform::Binding> b = platform::captureBinding(raw);
    if (!b) {
        return false;
    }
    if (b->kind == platform::Binding::Kind::Mouse && pointerBlocked) {
        return false;
    }
    if (b->kind == platform::Binding::Kind::Key && b->key == platform::Key::Escape && b->mods.none()) {
        m_panel.status = std::format("{} — 바꾸지 않았다", m_panel.capturing);
        m_panel.capturing.clear();
        return false;
    }
    m_keys.rebind(m_panel.capturing, *b);
    m_panel.status = std::format("{} = {}", m_panel.capturing, platform::bindingName(*b));
    m_panel.capturing.clear();
    return true;
}

bool KeyRebinder::apply(const KeysPanelRequest& r) {
    using Kind = KeysPanelRequest::Kind;
    switch (r.kind) {
    case Kind::Capture:
        m_panel.capturing = r.action; // 다음 프레임부터 잡는다 (단추를 누른 이 프레임의 입력은 아니다)
        return false;
    case Kind::Cancel:
        m_panel.capturing.clear();
        return false;
    case Kind::Reset:
        m_keys.reset(r.action);
        m_panel.status = std::format("{} — 기본값", r.action);
        return true;
    case Kind::ResetAll:
        m_keys.resetAll();
        m_panel.status = "모두 기본값 (저장하면 input.json 의 덮어쓰기가 빈다)";
        return true;
    case Kind::Save: {
        if (m_saveFile.empty()) {
            m_panel.status = "안전 모드 — 저장하지 않는다";
            return false;
        }
        std::error_code ec;
        std::filesystem::create_directories(m_saveFile.parent_path(), ec);
        if (auto w = io::writeFileAtomic(m_saveFile, m_keys.overrides().toJson()); !w) {
            m_panel.status = std::format("저장 실패 — {}", w.error().describe());
            log::warn("client", "키 설정 저장 실패: {}", w.error().describe());
            return false;
        }
        m_keys.markSaved();
        m_panel.status = std::format("저장했다 — {}", m_saveFile.generic_string());
        log::info("client", "키 설정 저장: {} (기본과 다른 액션 {} 개)", m_saveFile.generic_string(),
                  m_keys.overrides().size());
        return false;
    }
    }
    return false;
}

} // namespace sbx::client
