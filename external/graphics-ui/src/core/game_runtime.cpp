#include <graphics-ui/core/game_runtime.hpp>
#include <graphics-ui/core/document_ir.hpp>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <limits>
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

bool containsForbiddenUriOrPath(std::string_view text) {
    if (text.empty()) return false;
    std::string lower;
    lower.reserve(text.size());
    for (unsigned char c : text) {
        lower.push_back(static_cast<char>(std::tolower(c)));
    }
    constexpr std::array<std::string_view, 8> kForbidden{{
        "http://", "https://", "ftp://", "file://", "ws://", "wss://", "..", "\\\\",
    }};
    for (const auto token : kForbidden) {
        if (lower.find(token) != std::string::npos) return true;
    }
    for (std::size_t i = 0; i + 2 < lower.size(); ++i) {
        if (std::isalpha(static_cast<unsigned char>(lower[i])) &&
            lower[i + 1] == ':' &&
            (lower[i + 2] == '\\' || lower[i + 2] == '/')) {
            return true;
        }
    }
    return false;
}

std::uint64_t estimateWidgetMemoryBytes(const HudWidgetSpec& w) noexcept {
    std::uint64_t bytes = sizeof(HudWidgetSpec);
    bytes += w.id.size() + w.tag.size() + w.text.size();
    if (w.asset_id) bytes += w.asset_id->size();
    if (w.focus_links.up) bytes += w.focus_links.up->size();
    if (w.focus_links.down) bytes += w.focus_links.down->size();
    if (w.focus_links.left) bytes += w.focus_links.left->size();
    if (w.focus_links.right) bytes += w.focus_links.right->size();
    return bytes;
}

std::uint64_t estimateRuleMemoryBytes(const HudResponsiveRule& r) noexcept {
    return static_cast<std::uint64_t>(sizeof(HudResponsiveRule) + r.widget_id.size());
}

std::uint64_t estimateCoreDocumentMemoryBytes(const Document& doc) noexcept {
    std::uint64_t bytes = sizeof(Document);
    for (const auto& n : doc.nodes) {
        bytes += sizeof(DocumentNode) + n.id.size() + n.text.size() +
                 n.text_field.size() + n.enabled_field.size() + n.command.size();
        for (const auto& cls : n.classes) bytes += cls.size();
    }
    bytes += static_cast<std::uint64_t>(doc.rules.size()) * sizeof(DocumentRule);
    return bytes;
}

std::string documentKindToHudTag(DocumentKind kind) {
    switch (kind) {
        case DocumentKind::text_block: return "TextBlock";
        case DocumentKind::button: return "Button";
        default: return "Panel";
    }
}

std::uint32_t gamepadKeyBit(GamepadKey key) noexcept {
    return 1u << static_cast<std::uint32_t>(key);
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
    for (const auto k : capabilities_.allowed_document_kinds) allowed_document_kinds_.insert(static_cast<int>(k));
    for (const auto& c : capabilities_.allowed_commands) allowed_commands_.insert(c);
}

Result<std::unique_ptr<GameRuntimeHost>> GameRuntimeHost::create(
    GameRuntimeCapabilities capabilities,
    GameUiBudget budget) {
    // Data-only 계약: 네이티브 코드·파일시스템·네트워크 요청은 생성 단계에서 명시적으로 거부한다.
    if (capabilities.request_native_code || capabilities.request_filesystem || capabilities.request_network) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    if (budget.max_nodes == 0 || budget.max_event_queue == 0 || budget.max_events_per_frame == 0 ||
        budget.max_memory_bytes == 0 ||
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

Result<void> GameRuntimeHost::checkCpuBudget(double elapsed_us) const {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (!std::isfinite(elapsed_us) || elapsed_us < 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (elapsed_us > peak_cpu_us_) peak_cpu_us_ = elapsed_us;
    if (elapsed_us > budget_.max_cpu_budget_us) {
        ++rejected_budget_count_;
        return std::unexpected(ErrorCode::limit_exceeded);
    }
    return {};
}

GameRuntimeBudgetMetrics GameRuntimeHost::metrics() const noexcept {
    return GameRuntimeBudgetMetrics{
        mounted_widgets_.size(),
        used_texture_bytes_,
        estimated_memory_bytes_,
        event_queue_.size(),
        last_mount_cpu_us_,
        last_layout_cpu_us_,
        peak_cpu_us_,
        rejected_capability_count_,
        rejected_budget_count_,
    };
}

Result<std::uint64_t> GameRuntimeHost::mountDocument(HudDocumentSpec doc) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    const auto start = std::chrono::steady_clock::now();

    if (doc.requests_native_code || doc.requests_filesystem || doc.requests_network) {
        ++rejected_capability_count_;
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    if (doc.widgets.size() > budget_.max_nodes) {
        ++rejected_budget_count_;
        return std::unexpected(ErrorCode::limit_exceeded);
    }

    std::uint64_t total_tex_bytes = 0;
    std::uint64_t total_mem_bytes = 0;
    std::unordered_set<std::string> seen_ids;
    for (const auto& w : doc.widgets) {
        if (w.id.empty() || w.tag.empty() || !isValidUtf8(w.id) || !isValidUtf8(w.tag) || !isValidUtf8(w.text)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (!seen_ids.insert(w.id).second) return std::unexpected(ErrorCode::invalid_argument);
        if (!allowed_tags_.contains(w.tag)) {
            ++rejected_capability_count_;
            return std::unexpected(ErrorCode::evaluation_failed);
        }
        if (w.asset_id) {
            if (!isValidUtf8(*w.asset_id)) return std::unexpected(ErrorCode::invalid_argument);
            if (capabilities_.forbid_external_uri_schemes && containsForbiddenUriOrPath(*w.asset_id)) {
                ++rejected_capability_count_;
                return std::unexpected(ErrorCode::evaluation_failed);
            }
            if (!allowed_assets_.contains(*w.asset_id)) {
                ++rejected_capability_count_;
                return std::unexpected(ErrorCode::evaluation_failed);
            }
        }
        if (capabilities_.forbid_external_uri_schemes && containsForbiddenUriOrPath(w.text)) {
            ++rejected_capability_count_;
            return std::unexpected(ErrorCode::evaluation_failed);
        }
        if (!std::isfinite(w.width) || !std::isfinite(w.height) || w.width <= 0.0 || w.height <= 0.0 ||
            !std::isfinite(w.offset_x) || !std::isfinite(w.offset_y) || !std::isfinite(w.progress_ratio)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (total_tex_bytes > budget_.max_texture_bytes ||
            w.texture_bytes > budget_.max_texture_bytes - total_tex_bytes) {
            ++rejected_budget_count_;
            return std::unexpected(ErrorCode::limit_exceeded);
        }
        total_tex_bytes += w.texture_bytes;

        const std::uint64_t w_mem = estimateWidgetMemoryBytes(w);
        if (total_mem_bytes > budget_.max_memory_bytes ||
            w_mem > budget_.max_memory_bytes - total_mem_bytes) {
            ++rejected_budget_count_;
            return std::unexpected(ErrorCode::limit_exceeded);
        }
        total_mem_bytes += w_mem;
    }

    for (const auto& r : doc.responsive_rules) {
        if (r.widget_id.empty() || !isValidUtf8(r.widget_id)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if ((r.min_width && (!std::isfinite(*r.min_width) || *r.min_width < 0.0)) ||
            (r.max_width && (!std::isfinite(*r.max_width) || *r.max_width < 0.0)) ||
            (r.min_aspect && (!std::isfinite(*r.min_aspect) || *r.min_aspect <= 0.0)) ||
            (r.max_aspect && (!std::isfinite(*r.max_aspect) || *r.max_aspect <= 0.0)) ||
            (r.width && (!std::isfinite(*r.width) || *r.width <= 0.0)) ||
            (r.height && (!std::isfinite(*r.height) || *r.height <= 0.0)) ||
            (r.offset_x && !std::isfinite(*r.offset_x)) ||
            (r.offset_y && !std::isfinite(*r.offset_y))) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        const std::uint64_t r_mem = estimateRuleMemoryBytes(r);
        if (total_mem_bytes > budget_.max_memory_bytes ||
            r_mem > budget_.max_memory_bytes - total_mem_bytes) {
            ++rejected_budget_count_;
            return std::unexpected(ErrorCode::limit_exceeded);
        }
        total_mem_bytes += r_mem;
    }

    const double elapsed_us = std::chrono::duration<double, std::micro>(
        std::chrono::steady_clock::now() - start).count();
    last_mount_cpu_us_ = elapsed_us;
    if (const auto cpu_ok = checkCpuBudget(elapsed_us); !cpu_ok) {
        return std::unexpected(cpu_ok.error());
    }

    // 모든 검증 통과 시에만 원자적으로 교체
    mounted_widgets_ = std::move(doc.widgets);
    responsive_rules_ = std::move(doc.responsive_rules);
    mounted_core_doc_.reset();
    used_texture_bytes_ = total_tex_bytes;
    estimated_memory_bytes_ = total_mem_bytes;
    ++mount_revision_;

    if (focused_id_) {
        const bool still_exists = std::any_of(mounted_widgets_.begin(), mounted_widgets_.end(), [&](const HudWidgetSpec& w) {
            return w.id == *focused_id_ && w.focusable;
        });
        if (!still_exists) focused_id_.reset();
    }
    if (captured_widget_id_) {
        const bool cap_exists = std::any_of(mounted_widgets_.begin(), mounted_widgets_.end(), [&](const HudWidgetSpec& w) {
            return w.id == *captured_widget_id_ && w.interactive;
        });
        if (!cap_exists) captured_widget_id_.reset();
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

Result<std::uint64_t> GameRuntimeHost::mountCoreDocument(const Document& doc) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    const auto start = std::chrono::steady_clock::now();

    if (doc.nodes.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (doc.nodes.size() > budget_.max_nodes) {
        ++rejected_budget_count_;
        return std::unexpected(ErrorCode::limit_exceeded);
    }

    const std::uint64_t doc_mem = estimateCoreDocumentMemoryBytes(doc);
    if (doc_mem > budget_.max_memory_bytes) {
        ++rejected_budget_count_;
        return std::unexpected(ErrorCode::limit_exceeded);
    }

    std::unordered_set<std::string> seen_ids;
    std::vector<HudWidgetSpec> converted;
    converted.reserve(doc.nodes.size());

    for (std::size_t idx = 0; idx < doc.nodes.size(); ++idx) {
        const auto& node = doc.nodes[idx];
        if (!allowed_document_kinds_.contains(static_cast<int>(node.type))) {
            ++rejected_capability_count_;
            return std::unexpected(ErrorCode::evaluation_failed);
        }
        const std::string resolved_id = node.id.empty() ? ("ir-node-" + std::to_string(idx)) : node.id;
        if (!isValidUtf8(resolved_id) || !isValidUtf8(node.text) || !isValidUtf8(node.command)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (!seen_ids.insert(resolved_id).second) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (capabilities_.forbid_external_uri_schemes &&
            (containsForbiddenUriOrPath(node.text) || containsForbiddenUriOrPath(node.command))) {
            ++rejected_capability_count_;
            return std::unexpected(ErrorCode::evaluation_failed);
        }
        if (!node.command.empty() && !allowed_commands_.contains(node.command)) {
            ++rejected_capability_count_;
            return std::unexpected(ErrorCode::evaluation_failed);
        }
        const std::string tag = documentKindToHudTag(node.type);
        if (!allowed_tags_.contains(tag)) {
            ++rejected_capability_count_;
            return std::unexpected(ErrorCode::evaluation_failed);
        }

        const double w = (node.style.width && *node.style.width > 0.0) ? *node.style.width : 160.0;
        const double h = (node.style.height && *node.style.height > 0.0) ? *node.style.height : 32.0;
        const bool is_btn = (node.type == DocumentKind::button);
        converted.push_back(HudWidgetSpec{
            resolved_id,
            tag,
            node.text,
            std::nullopt,
            0u,
            HudAnchor::top_left,
            0.0,
            static_cast<double>(idx) * 36.0,
            w,
            h,
            is_btn && node.enabled,
            is_btn && node.enabled,
            1.0,
            {},
        });
    }

    const double elapsed_us = std::chrono::duration<double, std::micro>(
        std::chrono::steady_clock::now() - start).count();
    last_mount_cpu_us_ = elapsed_us;
    if (const auto cpu_ok = checkCpuBudget(elapsed_us); !cpu_ok) {
        return std::unexpected(cpu_ok.error());
    }

    mounted_widgets_ = std::move(converted);
    responsive_rules_.clear();
    mounted_core_doc_ = doc;
    used_texture_bytes_ = 0u;
    estimated_memory_bytes_ = doc_mem;
    ++mount_revision_;

    if (focused_id_) {
        const bool still_exists = std::any_of(mounted_widgets_.begin(), mounted_widgets_.end(), [&](const HudWidgetSpec& w) {
            return w.id == *focused_id_ && w.focusable;
        });
        if (!still_exists) focused_id_.reset();
    }
    captured_widget_id_.reset();
    return mount_revision_;
}

Result<std::uint64_t> GameRuntimeHost::mountDocumentIr(std::span<const std::byte> ir_bytes) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (ir_bytes.empty()) return std::unexpected(ErrorCode::invalid_argument);
    if (ir_bytes.size() > budget_.max_memory_bytes) {
        ++rejected_budget_count_;
        return std::unexpected(ErrorCode::limit_exceeded);
    }
    auto loaded = loadDocumentIr(ir_bytes);
    if (!loaded) return std::unexpected(loaded.error());

    // Data IR에 포함된 리소스 값도 외부 URI/경로 정책 검사
    if (capabilities_.forbid_external_uri_schemes) {
        for (const auto& res : loaded->resources) {
            if (const auto* str = std::get_if<std::string>(&res.value)) {
                if (containsForbiddenUriOrPath(*str)) {
                    ++rejected_capability_count_;
                    return std::unexpected(ErrorCode::evaluation_failed);
                }
            }
        }
    }
    for (const auto& cmd : loaded->commands) {
        if (!cmd.name.empty() && !allowed_commands_.contains(cmd.name)) {
            ++rejected_capability_count_;
            return std::unexpected(ErrorCode::evaluation_failed);
        }
    }
    return mountCoreDocument(loaded->document);
}

Result<std::vector<ResolvedHudWidget>> GameRuntimeHost::resolveLayout(const HudViewportSpec& viewport) const {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    const auto start = std::chrono::steady_clock::now();

    if (!std::isfinite(viewport.width) || !std::isfinite(viewport.height) ||
        viewport.width <= 0.0 || viewport.height <= 0.0 ||
        viewport.reference_width <= 0.0 || viewport.reference_height <= 0.0 ||
        viewport.safe_left < 0.0 || viewport.safe_right < 0.0 ||
        viewport.safe_top < 0.0 || viewport.safe_bottom < 0.0 ||
        viewport.safe_left + viewport.safe_right >= viewport.width ||
        viewport.safe_top + viewport.safe_bottom >= viewport.height) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    double scale = 1.0;
    switch (viewport.scale_mode) {
        case HudScaleMode::fit_min:
            scale = std::min(viewport.width / viewport.reference_width, viewport.height / viewport.reference_height);
            break;
        case HudScaleMode::fit_width:
            scale = viewport.width / viewport.reference_width;
            break;
        case HudScaleMode::fit_height:
            scale = viewport.height / viewport.reference_height;
            break;
        case HudScaleMode::pixel_exact:
            scale = 1.0;
            break;
    }

    const double aspect = viewport.width / viewport.height;
    const double safe_x = viewport.safe_left;
    const double safe_y = viewport.safe_top;
    const double safe_w = viewport.width - viewport.safe_left - viewport.safe_right;
    const double safe_h = viewport.height - viewport.safe_top - viewport.safe_bottom;

    std::vector<ResolvedHudWidget> out;
    out.reserve(mounted_widgets_.size());
    for (const auto& w : mounted_widgets_) {
        bool visible = true;
        HudAnchor anchor = w.anchor;
        double offset_x = w.offset_x;
        double offset_y = w.offset_y;
        double width = w.width;
        double height = w.height;

        for (const auto& rule : responsive_rules_) {
            if (rule.widget_id != w.id) continue;
            if (rule.min_width && viewport.width < *rule.min_width) continue;
            if (rule.max_width && viewport.width > *rule.max_width) continue;
            if (rule.min_aspect && aspect < *rule.min_aspect) continue;
            if (rule.max_aspect && aspect > *rule.max_aspect) continue;
            if (rule.visible) visible = *rule.visible;
            if (rule.anchor) anchor = *rule.anchor;
            if (rule.offset_x) offset_x = *rule.offset_x;
            if (rule.offset_y) offset_y = *rule.offset_y;
            if (rule.width) width = *rule.width;
            if (rule.height) height = *rule.height;
        }
        if (!visible) continue;

        const double sw = std::min(safe_w, width * scale);
        const double sh = std::min(safe_h, height * scale);
        const double ox = offset_x * scale;
        const double oy = offset_y * scale;

        double x = safe_x + ox;
        double y = safe_y + oy;
        switch (anchor) {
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

    const double elapsed_us = std::chrono::duration<double, std::micro>(
        std::chrono::steady_clock::now() - start).count();
    last_layout_cpu_us_ = elapsed_us;
    if (const auto cpu_ok = checkCpuBudget(elapsed_us); !cpu_ok) {
        return std::unexpected(cpu_ok.error());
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
        ++rejected_capability_count_;
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    if (event_queue_.size() >= budget_.max_event_queue) {
        ++rejected_budget_count_;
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
        captured_widget_id_.reset();
        pressed_gamepad_mask_ = 0u;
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

Result<void> GameRuntimeHost::closeOverlay() {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    input_owner_ = GameInputOwner::game_world;
    focused_id_.reset();
    captured_widget_id_.reset();
    pressed_gamepad_mask_ = 0u;
    return {};
}

Result<void> GameRuntimeHost::setPointerCapture(std::optional<std::string> widget_id) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (!widget_id) {
        captured_widget_id_.reset();
        return {};
    }
    if (input_owner_ != GameInputOwner::gui_overlay) {
        return std::unexpected(ErrorCode::closed);
    }
    const bool valid = std::any_of(mounted_widgets_.begin(), mounted_widgets_.end(), [&](const HudWidgetSpec& w) {
        return w.id == *widget_id && w.interactive;
    });
    if (!valid) return std::unexpected(ErrorCode::stale_handle);
    captured_widget_id_ = std::move(widget_id);
    last_input_source_ = GameInputSource::mouse_keyboard;
    return {};
}

Result<void> GameRuntimeHost::pressGamepadKey(GamepadKey key) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (input_owner_ == GameInputOwner::gui_overlay) {
        pressed_gamepad_mask_ |= gamepadKeyBit(key);
        last_input_source_ = GameInputSource::gamepad;
    }
    return {};
}

Result<void> GameRuntimeHost::releaseGamepadKey(GamepadKey key) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    pressed_gamepad_mask_ &= ~gamepadKeyBit(key);
    return {};
}

Result<std::optional<std::string>> GameRuntimeHost::navigateFocus(
    GamepadKey key,
    const std::vector<ResolvedHudWidget>* layout_hint,
    GameInputSource source) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (input_owner_ != GameInputOwner::gui_overlay) {
        return std::optional<std::string>{std::nullopt};
    }

    last_input_source_ = source;
    if (key == GamepadKey::cancel) {
        input_owner_ = GameInputOwner::game_world;
        focused_id_.reset();
        captured_widget_id_.reset();
        pressed_gamepad_mask_ = 0u;
        return std::optional<std::string>{std::nullopt};
    }

    std::vector<const HudWidgetSpec*> focusables;
    for (const auto& w : mounted_widgets_) {
        if (w.focusable) focusables.push_back(&w);
    }
    if (focusables.empty()) return std::optional<std::string>{std::nullopt};

    if (key == GamepadKey::confirm) {
        return focused_id_;
    }

    const HudWidgetSpec* current = nullptr;
    std::size_t idx = 0;
    if (focused_id_) {
        for (std::size_t i = 0; i < focusables.size(); ++i) {
            if (focusables[i]->id == *focused_id_) {
                current = focusables[i];
                idx = i;
                break;
            }
        }
    }

    // 1. 명시적 focus_links 우선 탐색
    if (current) {
        const std::optional<std::string>* explicit_target = nullptr;
        switch (key) {
            case GamepadKey::dpad_up: explicit_target = &current->focus_links.up; break;
            case GamepadKey::dpad_down: explicit_target = &current->focus_links.down; break;
            case GamepadKey::dpad_left: explicit_target = &current->focus_links.left; break;
            case GamepadKey::dpad_right: explicit_target = &current->focus_links.right; break;
            default: break;
        }
        if (explicit_target && explicit_target->has_value()) {
            const bool target_valid = std::any_of(focusables.begin(), focusables.end(), [&](const HudWidgetSpec* w) {
                return w->id == **explicit_target;
            });
            if (target_valid) {
                focused_id_ = **explicit_target;
                return std::optional<std::string>{std::nullopt};
            }
        }
    }

    // 2. 2D 배치 좌표 기반 공간 포커스 그래프 탐색 (layout_hint 제공 시)
    if (layout_hint && current) {
        const ResolvedHudWidget* cur_rect = nullptr;
        for (const auto& r : *layout_hint) {
            if (r.id == current->id) {
                cur_rect = &r;
                break;
            }
        }
        if (cur_rect) {
            const double cx = cur_rect->bounds.x + cur_rect->bounds.width * 0.5;
            const double cy = cur_rect->bounds.y + cur_rect->bounds.height * 0.5;
            std::optional<std::string> best_id;
            double best_score = std::numeric_limits<double>::infinity();

            for (const auto& cand : *layout_hint) {
                if (!cand.focusable || cand.id == current->id) continue;
                const double tx = cand.bounds.x + cand.bounds.width * 0.5;
                const double ty = cand.bounds.y + cand.bounds.height * 0.5;
                const double dx = tx - cx;
                const double dy = ty - cy;
                double primary = 0.0;
                double secondary = 0.0;
                bool in_dir = false;
                switch (key) {
                    case GamepadKey::dpad_right: in_dir = dx > 1e-3; primary = dx; secondary = std::abs(dy); break;
                    case GamepadKey::dpad_left:  in_dir = dx < -1e-3; primary = -dx; secondary = std::abs(dy); break;
                    case GamepadKey::dpad_down:  in_dir = dy > 1e-3; primary = dy; secondary = std::abs(dx); break;
                    case GamepadKey::dpad_up:    in_dir = dy < -1e-3; primary = -dy; secondary = std::abs(dx); break;
                    default: break;
                }
                if (!in_dir) continue;
                const double score = primary + 2.0 * secondary;
                if (score < best_score) {
                    best_score = score;
                    best_id = cand.id;
                }
            }
            if (best_id) {
                focused_id_ = std::move(best_id);
                return std::optional<std::string>{std::nullopt};
            }
        }
    }

    // 3. Fallback: 결정적 1D 순환 탐색
    if (key == GamepadKey::dpad_right || key == GamepadKey::dpad_down) {
        idx = (idx + 1u) % focusables.size();
    } else if (key == GamepadKey::dpad_left || key == GamepadKey::dpad_up) {
        idx = (idx + focusables.size() - 1u) % focusables.size();
    }
    focused_id_ = focusables[idx]->id;
    return std::optional<std::string>{std::nullopt};
}

Result<std::optional<std::string>> GameRuntimeHost::handleGamepadKey(
    GamepadKey key,
    const std::vector<ResolvedHudWidget>* layout_hint) {
    return navigateFocus(key, layout_hint, GameInputSource::gamepad);
}

Result<std::optional<std::string>> GameRuntimeHost::handleKeyboardNavigation(
    GamepadKey logical_key,
    const std::vector<ResolvedHudWidget>* layout_hint) {
    return navigateFocus(logical_key, layout_hint, GameInputSource::mouse_keyboard);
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
