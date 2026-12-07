#include "uihost/DocumentView.hpp"

#include <algorithm>
#include <chrono>
#include <utility>

#include "foundation/text/Utf8.hpp"
#include "uihost/InputRouting.hpp"

namespace sbx::uihost {

namespace {

using Clock = std::chrono::steady_clock; // UI 계측만 (시뮬레이션과 무관)

const ApproxTextMeasure kApprox;

bool inside(const gui::LayoutRect& outer, const gui::LayoutRect& inner) noexcept {
    return inner.x >= outer.x && inner.y >= outer.y && inner.x <= outer.x + outer.width && inner.y <= outer.y + outer.height;
}

} // namespace

Expected<std::unique_ptr<DocumentView>> DocumentView::create(gui::Document document, gui::DocumentSession::Setup setup,
                                                             const ITextMeasure* text) {
    std::unique_ptr<DocumentView> view(new DocumentView());
    view->m_text = text != nullptr ? text : &kApprox;
    for (const gui::DocumentNode& n : document.nodes) {
        if (n.type == gui::DocumentKind::text_box) {
            view->m_textBoxes.push_back(n.id);
        }
    }
    // 화면이 클립보드를 주지 않았으면 뷰의 것 (창 — setClipboard) 으로 잇는다. 세션은 뷰가 소유해 view 포인터가 세션보다 오래 산다
    DocumentView* self = view.get();
    gui::DocumentSession::Setup wrapped = [self, setup = std::move(setup)](gui::StateStore& store) -> gui::Result<gui::DocumentHost> {
        gui::DocumentHost host;
        if (setup) {
            auto made = setup(store);
            if (!made) {
                return made;
            }
            host = std::move(*made);
        }
        if (!host.read_clipboard) {
            host.read_clipboard = [self]() -> gui::Result<std::string> {
                if (!self->m_clipboard.read) {
                    return std::unexpected(gui::ErrorCode::closed); // 창이 클립보드를 주지 않았다
                }
                return self->m_clipboard.read();
            };
        }
        if (!host.write_clipboard) {
            host.write_clipboard = [self](std::string_view utf8) -> gui::Result<void> {
                if (!self->m_clipboard.write) {
                    return std::unexpected(gui::ErrorCode::closed);
                }
                self->m_clipboard.write(utf8);
                return {};
            };
        }
        return host;
    };
    auto session = gui::DocumentSession::create(std::move(document), std::move(wrapped));
    if (!session) {
        return std::unexpected(toError(session.error(), "DocumentSession::create"));
    }
    view->m_session = std::move(*session);
    return view;
}

void DocumentView::syncFocus() {
    const auto id = m_session->focusedId();
    if (!id || !*id || std::ranges::find(m_textBoxes, **id) == m_textBoxes.end()) {
        m_focusText.reset();
        return;
    }
    m_focusText = **id;
}

std::optional<gui::LayoutRect> DocumentView::boundsOf(std::string_view id) const {
    const auto h = m_session->find(id);
    if (!h || !*h) {
        return std::nullopt;
    }
    for (const gui::LayoutBox& b : m_session->layout().boxes()) {
        if (b.component == **h) {
            return b.bounds;
        }
    }
    return std::nullopt;
}

void DocumentView::feed(std::span<const platform::PlatformEvent> events) {
    m_stats.inputEvents = 0;
    std::string pending;
    const auto deliver = [&] {
        if (pending.empty()) {
            return;
        }
        if (m_focusText) {
            ++m_stats.inputEvents;
            const auto r = m_session->editText(*m_focusText, gui::TextEdit{gui::TextEditAction::replace_selection, pending, false, std::nullopt});
            if (!r) {
                ++m_stats.inputRejected; // 문서 검증기가 거절 · 포커스가 떠났다
            }
        }
        pending.clear();
    };
    for (const platform::PlatformEvent& e : events) {
        if (const auto* t = std::get_if<platform::TextInput>(&e)) {
            utf8::append(pending, t->codepoint);
            continue;
        }
        deliver();
        if (const auto* w = std::get_if<platform::MouseWheel>(&e)) {
            if (m_rendered) {
                ++m_stats.inputEvents;
                // 휠 y 양수 = 위로 → 오프셋은 줄어든다 (Core 의 오프셋은 아래 · 오른쪽이 양수)
                const auto r = m_session->scroll(m_pointer, -static_cast<double>(w->delta.x) * kWheelStep,
                                                 -static_cast<double>(w->delta.y) * kWheelStep);
                if (!r) {
                    ++m_stats.inputRejected;
                }
            }
            continue;
        }
        if (const auto* k = std::get_if<platform::KeyDown>(&e)) {
            m_mods = k->mods;
        } else if (const auto* u = std::get_if<platform::KeyUp>(&e)) {
            m_mods = u->mods;
        } else if (std::holds_alternative<platform::FocusLost>(e)) {
            m_mods = {};
            (void)m_session->pointer({gui::PointerAction::cancel, kMousePointer, 0.0, 0.0});
            continue;
        }
        auto in = translate(e, m_mods);
        if (!in) {
            continue;
        }
        ++m_stats.inputEvents;
        if (auto* p = std::get_if<gui::PointerEvent>(&*in)) {
            p->x /= static_cast<double>(m_scale);
            p->y /= static_cast<double>(m_scale);
            m_pointer = {p->x, p->y};
            if (!m_rendered) {
                continue; // 아직 배치가 없다 — 누를 자리가 없다
            }
            const auto r = m_session->pointer(*p);
            if (!r) {
                ++m_stats.inputRejected;
            } else if (p->action == gui::PointerAction::down) {
                syncFocus(); // 누른 곳이 포커스를 잡는 컨트롤이면 거기, 아니면 Core 가 정한 대로
            }
        } else if (const auto* key = std::get_if<gui::KeyEvent>(&*in)) {
            const auto r = m_session->key(*key);
            if (!r) {
                ++m_stats.inputRejected;
            } else if (!r->handled && key->action == gui::KeyAction::down && key->chord.key == 0x09) {
                // Tab · Shift+Tab — 아무도 처리하지 않으면 포커스 순회 (UiHost 와 같은 호스트 몫)
                const bool back = (static_cast<unsigned>(key->chord.modifiers) &
                                   static_cast<unsigned>(gui::KeyModifiers::shift)) != 0;
                (void)m_session->moveFocus(back ? gui::FocusDirection::backward : gui::FocusDirection::forward);
            }
            syncFocus();
        }
    }
    deliver();
}

Expected<const gui::DisplayList*> DocumentView::frame(gui::LayoutSize logical) {
    if (!(logical.width >= 0.0) || !(logical.height >= 0.0)) {
        return makeError(ErrorCode::InvalidArgument, "GXML 화면 크기가 음수 · NaN");
    }
    const double w = logical.width / m_scale;
    const double h = logical.height / m_scale;
    const auto t0 = Clock::now();
    if (auto r = m_session->render({{w, w}, {h, h}}); !r) {
        return std::unexpected(toError(r.error(), "DocumentSession::render"));
    }
    m_stats.layoutMs = std::chrono::duration<f64, std::milli>(Clock::now() - t0).count();
    m_stats.layoutMsTotal += m_stats.layoutMs;
    m_stats.layoutMsMax = std::max(m_stats.layoutMsMax, m_stats.layoutMs);
    m_rendered = true;
    ++m_stats.frames;
    m_stats.components = m_session->layout().boxes().size();
    m_stats.commands = m_session->display().commands().size();
    m_stats.treeRevision = m_session->layout().treeRevision();
    syncFocus(); // 다시 그린 문서 (Hot Reload · 노드 교체) 의 포커스
    return &m_session->display();
}

TextInputState DocumentView::textInput() const {
    TextInputState out;
    if (!m_focusText || !m_rendered) {
        return out;
    }
    out.active = true;
    const auto box = boundsOf(*m_focusText);
    if (!box) {
        return out;
    }
    // 글자의 시작 · 크기 = 그 TextBox 가 그린 DrawText (Core 가 패딩 · 글꼴 크기를 적용한 자리). 글자가 없으면 상자 왼쪽
    double x = box->x;
    double y = box->y;
    double height = box->height;
    const gui::DrawText* drawn = nullptr;
    for (const gui::RenderCommand& c : m_session->display().commands()) {
        if (const auto* t = std::get_if<gui::DrawText>(&c); t != nullptr && inside(*box, t->bounds)) {
            drawn = t;
            break;
        }
    }
    if (drawn != nullptr) {
        usize caret = drawn->utf8.size();
        if (const auto sel = m_session->selection(*m_focusText)) {
            caret = std::min<usize>(sel->caret, drawn->utf8.size());
        }
        const gui::LayoutSize line = m_text->measure(drawn->utf8, drawn->em_size);
        x = drawn->bounds.x + m_text->measure(std::string_view(drawn->utf8).substr(0, caret), drawn->em_size).width;
        // 줄 높이를 글자 상자 가운데에 — 후보 창이 글자 줄 바로 아래에 뜬다
        height = std::min(line.height > 0.0 ? line.height : drawn->bounds.height, drawn->bounds.height);
        y = drawn->bounds.y + (drawn->bounds.height - height) / 2.0;
    }
    const double s = m_scale;
    out.caret = gui::LayoutRect{x * s, y * s, 1.0, height * s};
    return out;
}

bool DocumentView::hitsUi(f32 x, f32 y) const noexcept {
    if (!m_rendered || m_session->layout().boxes().empty()) {
        return false;
    }
    const auto hit = m_session->layout().hitTest({static_cast<double>(x) / m_scale, static_cast<double>(y) / m_scale});
    return hit.has_value() && *hit != m_session->layout().boxes().front().component;
}

} // namespace sbx::uihost
