#include <graphics-ui/core/game_runtime.hpp>

#include <algorithm>
#include <cmath>
#include <new>

namespace graphics_ui::core {

namespace {

bool isValidUtf8(std::string_view text) noexcept {
    const auto* bytes = reinterpret_cast<const unsigned char*>(text.data());
    const std::size_t n = text.size();
    std::size_t i = 0;
    while (i < n) {
        const unsigned char b0 = bytes[i];
        if (b0 <= 0x7Fu) {
            ++i;
            continue;
        }
        if (b0 >= 0xC2u && b0 <= 0xDFu) {
            if (i + 1 >= n || (bytes[i + 1] & 0xC0u) != 0x80u) return false;
            i += 2;
            continue;
        }
        if (b0 >= 0xE0u && b0 <= 0xEFu) {
            if (i + 2 >= n) return false;
            const unsigned char b1 = bytes[i + 1];
            const unsigned char b2 = bytes[i + 2];
            if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u) return false;
            if (b0 == 0xE0u && b1 < 0xA0u) return false;
            if (b0 == 0xEDu && b1 >= 0xA0u) return false;
            i += 3;
            continue;
        }
        if (b0 >= 0xF0u && b0 <= 0xF4u) {
            if (i + 3 >= n) return false;
            const unsigned char b1 = bytes[i + 1];
            const unsigned char b2 = bytes[i + 2];
            const unsigned char b3 = bytes[i + 3];
            if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u || (b3 & 0xC0u) != 0x80u) return false;
            if (b0 == 0xF0u && b1 < 0x90u) return false;
            if (b0 == 0xF4u && b1 > 0x8Fu) return false;
            i += 4;
            continue;
        }
        return false;
    }
    return true;
}

} // namespace

GameRuntimeHost::GameRuntimeHost(
    std::thread::id owner,
    GameRuntimeCapabilities capabilities,
    GameUiBudget budget) noexcept
    : owner_thread_(owner), capabilities_(std::move(capabilities)), budget_(budget) {
    for (const auto& t : capabilities_.allowed_tags) allowed_tags_.insert(t);
    for (const auto& a : capabilities_.allowed_assets) allowed_assets_.insert(a);
    for (const auto& e : capabilities_.allowed_events) allowed_events_.insert(e);
}

Result<std::unique_ptr<GameRuntimeHost>> GameRuntimeHost::create(
    GameRuntimeCapabilities capabilities,
    GameUiBudget budget) {
    // Data-only 계약: 네이티브 코드·파일시스템·네트워크 요청은 생성 단계에서 명시적으로 거부한다.
    if (capabilities.request_native_code || capabilities.request_filesystem || capabilities.request_network) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    if (budget.max_nodes == 0 || budget.max_event_queue == 0 || budget.max_events_per_frame == 0 ||
        !std::isfinite(budget.max_cpu_budget_us) || budget.max_cpu_budget_us <= 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    std::unique_ptr<GameRuntimeHost> host(
        new (std::nothrow) GameRuntimeHost(std::this_thread::get_id(), std::move(capabilities), budget));
    if (!host) return std::unexpected(ErrorCode::out_of_memory);
    return host;
}

Result<void> GameRuntimeHost::checkOwner() const noexcept {
    if (std::this_thread::get_id() != owner_thread_) return std::unexpected(ErrorCode::wrong_thread);
    return {};
}

Result<std::uint64_t> GameRuntimeHost::mountDocument(HudDocumentSpec doc) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (doc.requests_native_code || doc.requests_filesystem || doc.requests_network) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    if (doc.widgets.size() > budget_.max_nodes) {
        return std::unexpected(ErrorCode::limit_exceeded);
    }

    std::uint64_t total_tex_bytes = 0;
    std::unordered_set<std::string> seen_ids;
    for (const auto& w : doc.widgets) {
        if (w.id.empty() || w.tag.empty() || !isValidUtf8(w.id) || !isValidUtf8(w.tag) || !isValidUtf8(w.text)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (!seen_ids.insert(w.id).second) return std::unexpected(ErrorCode::invalid_argument);
        if (!allowed_tags_.contains(w.tag)) return std::unexpected(ErrorCode::evaluation_failed);
        if (w.asset_id && !allowed_assets_.contains(*w.asset_id)) {
            return std::unexpected(ErrorCode::evaluation_failed);
        }
        if (!std::isfinite(w.width) || !std::isfinite(w.height) || w.width <= 0.0 || w.height <= 0.0 ||
            !std::isfinite(w.offset_x) || !std::isfinite(w.offset_y) || !std::isfinite(w.progress_ratio)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (total_tex_bytes > budget_.max_texture_bytes ||
            w.texture_bytes > budget_.max_texture_bytes - total_tex_bytes) {
            return std::unexpected(ErrorCode::limit_exceeded);
        }
        total_tex_bytes += w.texture_bytes;
    }

    // 모든 검증 통과 시에만 원자적으로 교체
    mounted_widgets_ = std::move(doc.widgets);
    used_texture_bytes_ = total_tex_bytes;
    ++mount_revision_;

    if (focused_id_) {
        const bool still_exists = std::any_of(mounted_widgets_.begin(), mounted_widgets_.end(), [&](const HudWidgetSpec& w) {
            return w.id == *focused_id_ && w.focusable;
        });
        if (!still_exists) focused_id_.reset();
    }
    if (input_owner_ == GameInputOwner::gui_overlay && !focused_id_) {
        for (const auto& w : mounted_widgets_) {
            if (w.focusable) {
                focused_id_ = w.id;
                break;
            }
        }
    }
    return mount_revision_;
}

Result<std::vector<ResolvedHudWidget>> GameRuntimeHost::resolveLayout(const HudViewportSpec& viewport) const {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (!std::isfinite(viewport.width) || !std::isfinite(viewport.height) ||
        viewport.width <= 0.0 || viewport.height <= 0.0 ||
        viewport.reference_width <= 0.0 || viewport.reference_height <= 0.0 ||
        viewport.safe_left < 0.0 || viewport.safe_right < 0.0 ||
        viewport.safe_top < 0.0 || viewport.safe_bottom < 0.0 ||
        viewport.safe_left + viewport.safe_right >= viewport.width ||
        viewport.safe_top + viewport.safe_bottom >= viewport.height) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    const double scale = std::min(viewport.width / viewport.reference_width, viewport.height / viewport.reference_height);
    const double safe_x = viewport.safe_left;
    const double safe_y = viewport.safe_top;
    const double safe_w = viewport.width - viewport.safe_left - viewport.safe_right;
    const double safe_h = viewport.height - viewport.safe_top - viewport.safe_bottom;

    std::vector<ResolvedHudWidget> out;
    out.reserve(mounted_widgets_.size());
    for (const auto& w : mounted_widgets_) {
        const double sw = std::min(safe_w, w.width * scale);
        const double sh = std::min(safe_h, w.height * scale);
        const double ox = w.offset_x * scale;
        const double oy = w.offset_y * scale;

        double x = safe_x + ox;
        double y = safe_y + oy;
        switch (w.anchor) {
            case HudAnchor::top_left:
                x = safe_x + ox;
                y = safe_y + oy;
                break;
            case HudAnchor::top_center:
                x = safe_x + (safe_w - sw) * 0.5 + ox;
                y = safe_y + oy;
                break;
            case HudAnchor::top_right:
                x = safe_x + safe_w - sw - ox;
                y = safe_y + oy;
                break;
            case HudAnchor::center_left:
                x = safe_x + ox;
                y = safe_y + (safe_h - sh) * 0.5 + oy;
                break;
            case HudAnchor::center:
                x = safe_x + (safe_w - sw) * 0.5 + ox;
                y = safe_y + (safe_h - sh) * 0.5 + oy;
                break;
            case HudAnchor::center_right:
                x = safe_x + safe_w - sw - ox;
                y = safe_y + (safe_h - sh) * 0.5 + oy;
                break;
            case HudAnchor::bottom_left:
                x = safe_x + ox;
                y = safe_y + safe_h - sh - oy;
                break;
            case HudAnchor::bottom_center:
                x = safe_x + (safe_w - sw) * 0.5 + ox;
                y = safe_y + safe_h - sh - oy;
                break;
            case HudAnchor::bottom_right:
                x = safe_x + safe_w - sw - ox;
                y = safe_y + safe_h - sh - oy;
                break;
        }

        // Safe Area 내부로 경계 클램프
        x = std::clamp(x, safe_x, safe_x + safe_w - sw);
        y = std::clamp(y, safe_y, safe_y + safe_h - sh);

        out.push_back(ResolvedHudWidget{
            w.id,
            w.tag,
            w.text,
            LayoutRect{x, y, sw, sh},
            w.focusable,
            w.interactive,
            focused_id_.has_value() && *focused_id_ == w.id && input_owner_ == GameInputOwner::gui_overlay,
            std::clamp(w.progress_ratio, 0.0, 1.0),
        });
    }
    return out;
}

std::optional<std::string> GameRuntimeHost::hitTestInteractive(
    const std::vector<ResolvedHudWidget>& layout,
    double x,
    double y) const noexcept {
    // 최상위(뒤쪽) 인터랙티브 위젯부터 히트 테스트; 빈 공간은 nullopt 반환(no hidden capture)
    for (auto it = layout.rbegin(); it != layout.rend(); ++it) {
        if (!it->interactive) continue;
        if (x >= it->bounds.x && x <= it->bounds.x + it->bounds.width &&
            y >= it->bounds.y && y <= it->bounds.y + it->bounds.height) {
            return it->id;
        }
    }
    return std::nullopt;
}

Result<void> GameRuntimeHost::enqueueEvent(std::string_view event_name, std::string_view payload) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (event_name.empty() || !isValidUtf8(event_name) || !isValidUtf8(payload)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!allowed_events_.contains(std::string(event_name))) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    if (event_queue_.size() >= budget_.max_event_queue) {
        return std::unexpected(ErrorCode::queue_full);
    }
    event_queue_.push_back(GameHostEvent{std::string(event_name), std::string(payload)});
    return {};
}

Result<std::vector<GameHostEvent>> GameRuntimeHost::pumpFrameEvents() {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    const std::size_t count = std::min(event_queue_.size(), budget_.max_events_per_frame);
    std::vector<GameHostEvent> out(event_queue_.begin(), event_queue_.begin() + static_cast<std::ptrdiff_t>(count));
    event_queue_.erase(event_queue_.begin(), event_queue_.begin() + static_cast<std::ptrdiff_t>(count));
    return out;
}

Result<void> GameRuntimeHost::setInputOwner(GameInputOwner owner) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    input_owner_ = owner;
    if (owner == GameInputOwner::game_world) {
        focused_id_.reset();
    } else if (!focused_id_) {
        for (const auto& w : mounted_widgets_) {
            if (w.focusable) {
                focused_id_ = w.id;
                break;
            }
        }
    }
    return {};
}

Result<std::optional<std::string>> GameRuntimeHost::handleGamepadKey(GamepadKey key) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (input_owner_ != GameInputOwner::gui_overlay) {
        return std::optional<std::string>{std::nullopt};
    }

    if (key == GamepadKey::cancel) {
        input_owner_ = GameInputOwner::game_world;
        focused_id_.reset();
        return std::optional<std::string>{std::nullopt};
    }

    std::vector<std::string> focusables;
    for (const auto& w : mounted_widgets_) {
        if (w.focusable) focusables.push_back(w.id);
    }
    if (focusables.empty()) return std::optional<std::string>{std::nullopt};

    if (key == GamepadKey::confirm) {
        return focused_id_;
    }

    std::size_t idx = 0;
    if (focused_id_) {
        const auto it = std::find(focusables.begin(), focusables.end(), *focused_id_);
        if (it != focusables.end()) idx = static_cast<std::size_t>(it - focusables.begin());
    }
    if (key == GamepadKey::dpad_right || key == GamepadKey::dpad_down) {
        idx = (idx + 1u) % focusables.size();
    } else if (key == GamepadKey::dpad_left || key == GamepadKey::dpad_up) {
        idx = (idx + focusables.size() - 1u) % focusables.size();
    }
    focused_id_ = focusables[idx];
    return std::optional<std::string>{std::nullopt};
}

Result<std::vector<ResolvedWorldUiItem>> GameRuntimeHost::projectWorldUi(
    std::span<const WorldUiAnchorSpec> anchors,
    const WorldCameraMatrix& camera,
    const SceneDepthSampler& depth_sampler) const {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (!std::isfinite(camera.viewport_width) || !std::isfinite(camera.viewport_height) ||
        camera.viewport_width <= 0.0 || camera.viewport_height <= 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    const auto& m = camera.view_proj;
    std::vector<ResolvedWorldUiItem> out;
    out.reserve(anchors.size());
    for (const auto& a : anchors) {
        if (a.id.empty() || !isValidUtf8(a.id) || !isValidUtf8(a.label) ||
            !std::isfinite(a.width) || !std::isfinite(a.height) || a.width <= 0.0 || a.height <= 0.0) {
            return std::unexpected(ErrorCode::invalid_argument);
        }

        const double cx = m[0] * a.world_x + m[1] * a.world_y + m[2] * a.world_z + m[3];
        const double cy = m[4] * a.world_x + m[5] * a.world_y + m[6] * a.world_z + m[7];
        const double cz = m[8] * a.world_x + m[9] * a.world_y + m[10] * a.world_z + m[11];
        const double cw = m[12] * a.world_x + m[13] * a.world_y + m[14] * a.world_z + m[15];

        ResolvedWorldUiItem item;
        item.id = a.id;
        item.label = a.label;
        item.interactive = a.interactive;

        if (!std::isfinite(cw) || cw <= 1e-6) {
            item.visible = false;
            out.push_back(std::move(item));
            continue;
        }

        const double ndc_x = cx / cw;
        const double ndc_y = cy / cw;
        const double ndc_z = cz / cw;
        if (ndc_x < -1.0 || ndc_x > 1.0 || ndc_y < -1.0 || ndc_y > 1.0 || ndc_z < 0.0 || ndc_z > 1.0) {
            item.visible = false;
            out.push_back(std::move(item));
            continue;
        }

        const double sx = (ndc_x * 0.5 + 0.5) * camera.viewport_width;
        const double sy = (0.5 - ndc_y * 0.5) * camera.viewport_height;
        item.screen_bounds = LayoutRect{sx - a.width * 0.5, sy - a.height * 0.5, a.width, a.height};
        item.ndc_depth = ndc_z;
        item.visible = true;

        if (a.depth_test && depth_sampler) {
            if (const auto scene_depth = depth_sampler(sx, sy); scene_depth && std::isfinite(*scene_depth)) {
                if (*scene_depth < ndc_z - 1e-4) {
                    item.occluded = true;
                }
            }
        }
        out.push_back(std::move(item));
    }

    // 뒤에서 앞으로(먼 깊이 -> 가까운 깊이) 정렬해 페인터 순서 보장
    std::stable_sort(out.begin(), out.end(), [](const ResolvedWorldUiItem& a, const ResolvedWorldUiItem& b) {
        return a.ndc_depth > b.ndc_depth;
    });
    return out;
}

std::optional<std::string> GameRuntimeHost::hitTestWorldUi(
    const std::vector<ResolvedWorldUiItem>& items,
    double screen_x,
    double screen_y) const noexcept {
    std::optional<std::string> best_id;
    double best_depth = 2.0;
    for (const auto& item : items) {
        if (!item.visible || item.occluded || !item.interactive) continue;
        if (screen_x >= item.screen_bounds.x && screen_x <= item.screen_bounds.x + item.screen_bounds.width &&
            screen_y >= item.screen_bounds.y && screen_y <= item.screen_bounds.y + item.screen_bounds.height) {
            if (item.ndc_depth < best_depth) {
                best_depth = item.ndc_depth;
                best_id = item.id;
            }
        }
    }
    return best_id;
}

} // namespace graphics_ui::core
