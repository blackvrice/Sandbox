#include <graphics-ui/core/custom_dialog_host.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace graphics_ui::core {
namespace {

constexpr KeyCode kEnterKey = 13;
constexpr KeyCode kEscapeKey = 27;

bool isFileKind(UnifiedDialogKind k) noexcept {
    return k == UnifiedDialogKind::open_file ||
           k == UnifiedDialogKind::open_multiple_files ||
           k == UnifiedDialogKind::save_file ||
           k == UnifiedDialogKind::select_folder;
}

std::string kindLabel(UnifiedDialogKind k) {
    switch (k) {
    case UnifiedDialogKind::open_file: return "Open File";
    case UnifiedDialogKind::open_multiple_files: return "Open Multiple Files";
    case UnifiedDialogKind::save_file: return "Save File";
    case UnifiedDialogKind::select_folder: return "Select Folder";
    case UnifiedDialogKind::message: return "Message";
    case UnifiedDialogKind::confirmation: return "Confirmation";
    case UnifiedDialogKind::error: return "Error";
    case UnifiedDialogKind::color_picker: return "Color Picker";
    case UnifiedDialogKind::font_picker: return "Font Picker";
    case UnifiedDialogKind::input_text: return "Input";
    case UnifiedDialogKind::progress: return "Progress";
    case UnifiedDialogKind::settings: return "Settings";
    case UnifiedDialogKind::wizard: return "Wizard";
    case UnifiedDialogKind::custom_content: return "Custom Dialog";
    }
    return "Dialog";
}

void pushRectSafe(std::vector<DrawCommand>& out, LayoutRect r, RenderColor color) {
    if (!std::isfinite(r.x) || !std::isfinite(r.y) || !std::isfinite(r.width) || !std::isfinite(r.height)) return;
    if (r.width <= 0.0 || r.height <= 0.0) return;
    out.push_back(FillRect{r, color});
}

void pushTextSafe(
    std::vector<DrawCommand>& out,
    LayoutRect r,
    FontId font,
    double em_size,
    std::string text,
    RenderColor color) {
    if (text.empty() || r.width <= 0.0 || r.height <= 0.0 || em_size <= 0.0) return;
    out.push_back(DrawText{r, font, em_size, std::move(text), color});
}

void drawBorder(std::vector<DrawCommand>& out, LayoutRect b, RenderColor color, double t = 1.0) {
    pushRectSafe(out, LayoutRect{b.x, b.y, b.width, t}, color);
    pushRectSafe(out, LayoutRect{b.x, b.y + std::max(0.0, b.height - t), b.width, t}, color);
    pushRectSafe(out, LayoutRect{b.x, b.y, t, b.height}, color);
    pushRectSafe(out, LayoutRect{b.x + std::max(0.0, b.width - t), b.y, t, b.height}, color);
}

} // namespace

CustomDialogHost::CustomDialogHost(
    UiControlHost& ui_host,
    std::shared_ptr<ThemeManager> theme_manager)
    : ui_host_(ui_host), theme_manager_(std::move(theme_manager)) {}

CustomDialogHost::~CustomDialogHost() noexcept {
    if (active_) {
        finalizeAndClose(false);
    }
}

Result<ComponentHandle> CustomDialogHost::mountOverlayHostElement(
    std::string element_id,
    std::string parent_id,
    LayoutStyle layout_style) {
    host_element_id_ = std::move(element_id);
    UiElementSpec spec{};
    spec.id = host_element_id_;
    spec.parent_id = std::move(parent_id);
    spec.control_kind = UiControlKind::panel;
    spec.layout_style = layout_style;
    spec.focusable = false;
    auto h = ui_host_.createElement(std::move(spec));
    if (!h) return std::unexpected(h.error());

    ui_host_.setCustomDrawCallback(host_element_id_, [this](const UiCustomDrawContext& ctx, std::vector<DrawCommand>& out) {
        renderActiveDialog(ctx, out);
    });
    return *h;
}

Result<std::future<UnifiedDialogResponse>> CustomDialogHost::openAsync(const UnifiedDialogRequest& request) {
    if (active_) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    previous_focus_id_ = ui_host_.focusedElementId();
    error_banner_.clear();
    wizard_step_ = 0;

    ActiveSession session{};
    session.request = request;
    session.input_text = request.initial_text;
    session.selected_color = request.initial_color;
    session.selected_font = request.initial_font;
    if (theme_manager_) {
        const ThemeProfile active_theme = theme_manager_->activeTheme();
        session.inherited_theme_id = active_theme.id;
        session.inherited_theme_revision = theme_manager_->revision();
    }

    if (isFileKind(request.kind)) {
        if (!request.file_spec.filters.empty()) {
            std::vector<std::string> exts;
            for (const auto& f : request.file_spec.filters) {
                for (const auto& pat : f.patterns) {
                    if (pat.size() >= 2 && pat[0] == '*' && pat[1] == '.') {
                        exts.push_back(pat.substr(1));
                    } else if (!pat.empty() && pat != "*" && pat != "*.*") {
                        exts.push_back(pat);
                    }
                }
            }
            file_browser_.setExtensionFilter(std::move(exts));
        } else {
            file_browser_.setExtensionFilter({});
        }
        if (!request.file_spec.initial_directory.empty()) {
            auto loaded = file_browser_.loadDirectoryFromFilesystem(request.file_spec.initial_directory);
            if (!loaded) {
                error_banner_ = "Cannot access directory: " + request.file_spec.initial_directory;
            }
        }
    }

    std::future<UnifiedDialogResponse> fut = session.promise.get_future();
    active_.emplace(std::move(session));

    // Modal이면 부모 입력을 차단하는 최상위 오버레이를 등록한다.
    UiOverlaySurfaceSpec ov{};
    ov.id = overlay_id_;
    ov.kind = UiControlKind::popup;
    ov.anchor = LayoutRect{120.0, 80.0, 10.0, 10.0};
    ov.preferred_size = LayoutSize{520.0, 340.0};
    ov.modal = (request.modality == DialogModality::modal);
    ov.dismiss_on_outside_click = !ov.modal;
    ov.dismiss_on_escape = true;
    ov.non_interactive = false;
    (void)ui_host_.openOverlay(std::move(ov));

    return fut;
}

std::optional<UnifiedDialogKind> CustomDialogHost::activeKind() const noexcept {
    if (!active_) return std::nullopt;
    return active_->request.kind;
}

DialogModality CustomDialogHost::activeModality() const noexcept {
    if (!active_) return DialogModality::modeless;
    return active_->request.modality;
}

std::uint64_t CustomDialogHost::ownerWindowToken() const noexcept {
    if (!active_) return 0;
    return active_->request.owner_window_token;
}

Result<std::size_t> CustomDialogHost::navigateDirectory(std::string_view directory_path) {
    auto res = file_browser_.loadDirectoryFromFilesystem(directory_path);
    if (!res) {
        error_banner_ = "Directory access failed: " + std::string(directory_path);
        return res;
    }
    error_banner_.clear();
    return res;
}

Result<void> CustomDialogHost::selectFileEntry(std::size_t visible_index, bool additive) {
    return file_browser_.selectIndex(visible_index, additive);
}

void CustomDialogHost::setInputText(std::string text) {
    if (active_) active_->input_text = std::move(text);
}

void CustomDialogHost::setSelectedColor(RenderColor color) noexcept {
    if (active_) active_->selected_color = color;
}

void CustomDialogHost::setSelectedFont(FontResource font) {
    if (active_) active_->selected_font = std::move(font);
}

void CustomDialogHost::setProgress(double ratio, std::string status_text) {
    if (!active_) return;
    active_->progress_ratio = std::clamp(ratio, 0.0, 1.0);
    active_->progress_status = std::move(status_text);
}

void CustomDialogHost::setSettingValue(std::string key, std::string value) {
    if (!active_) return;
    for (auto& kv : active_->settings_kv) {
        if (kv.first == key) {
            kv.second = std::move(value);
            return;
        }
    }
    active_->settings_kv.emplace_back(std::move(key), std::move(value));
}

void CustomDialogHost::setWizardSteps(std::vector<std::string> steps) {
    if (steps.empty()) return;
    wizard_steps_ = std::move(steps);
    if (wizard_step_ >= wizard_steps_.size()) wizard_step_ = wizard_steps_.size() - 1u;
}

void CustomDialogHost::nextWizardStep() noexcept {
    if (!wizard_steps_.empty() && wizard_step_ + 1u < wizard_steps_.size()) {
        ++wizard_step_;
    }
}

void CustomDialogHost::prevWizardStep() noexcept {
    if (wizard_step_ > 0u) {
        --wizard_step_;
    }
}

void CustomDialogHost::setCustomContentTitle(std::string subtitle) {
    if (active_) active_->custom_subtitle = std::move(subtitle);
}

void CustomDialogHost::finalizeAndClose(bool accepted) {
    if (!active_) return;
    ActiveSession done = std::move(*active_);
    active_.reset();

    (void)ui_host_.closeOverlay(overlay_id_);
    if (!previous_focus_id_.empty()) {
        (void)ui_host_.setFocus(previous_focus_id_);
    }

    UnifiedDialogResponse resp{};
    resp.resolved_mode = DialogMode::custom_only;
    resp.is_headless_test_executor = false;
    resp.accepted = accepted;
    resp.cancelled = !accepted;
    resp.outcome = accepted ? DialogOutcome::accepted : DialogOutcome::cancelled;
    resp.inherited_theme_id = done.inherited_theme_id;
    resp.inherited_theme_revision = done.inherited_theme_revision;
    if (theme_manager_) {
        resp.inherited_theme_id = theme_manager_->activeTheme().id;
        resp.inherited_theme_revision = theme_manager_->revision();
    }
    if (accepted) {
        if (isFileKind(done.request.kind)) {
            if (done.request.kind == UnifiedDialogKind::select_folder && file_browser_.selectedPaths().empty()) {
                if (!file_browser_.currentDirectory().empty()) {
                    resp.paths.push_back(std::string(file_browser_.currentDirectory()));
                }
            } else {
                resp.paths = file_browser_.selectedPaths();
            }
        }
        resp.text_value = done.input_text;
        resp.color_value = done.selected_color;
        resp.font_value = done.selected_font;
    }
    done.promise.set_value(std::move(resp));
}

Result<void> CustomDialogHost::accept() {
    if (!active_) return std::unexpected(ErrorCode::invalid_argument);
    finalizeAndClose(true);
    return {};
}

Result<void> CustomDialogHost::cancel() {
    if (!active_) return std::unexpected(ErrorCode::invalid_argument);
    finalizeAndClose(false);
    return {};
}

Result<void> CustomDialogHost::handleKeyDown(KeyCode key) {
    if (!active_) return {};
    if (key == kEscapeKey) {
        return cancel();
    }
    if (key == kEnterKey) {
        return accept();
    }
    return {};
}

void CustomDialogHost::renderActiveDialog(const UiCustomDrawContext& ctx, std::vector<DrawCommand>& out) const {
    const ThemeProfile& theme = *ctx.theme;
    const LayoutRect b = ctx.local_bounds;
    if (!active_) {
        pushRectSafe(out, b, theme.colors.background);
        return;
    }

    const auto& s = *active_;
    // Modal이면 반투명 Scrim으로 부모 영역을 어둡게 마스킹.
    if (s.request.modality == DialogModality::modal) {
        pushRectSafe(out, b, RenderColor{0, 0, 0, 148});
    }

    const double dw = std::min(std::max(320.0, b.width * 0.72), std::max(1.0, b.width - 24.0));
    const double dh = std::min(std::max(220.0, b.height * 0.72), std::max(1.0, b.height - 24.0));
    const double dx = std::max(8.0, (b.width - dw) * 0.5);
    const double dy = std::max(8.0, (b.height - dh) * 0.5);
    const LayoutRect card{dx, dy, dw, dh};

    pushRectSafe(out, card, theme.colors.surface_elevated);
    const RenderColor header_accent =
        (s.request.kind == UnifiedDialogKind::error)
            ? theme.colors.error
            : (s.request.kind == UnifiedDialogKind::confirmation ? theme.colors.warning : theme.colors.accent);
    pushRectSafe(out, LayoutRect{dx, dy, dw, 32.0}, header_accent);
    const std::string title = s.request.title.empty() ? kindLabel(s.request.kind) : s.request.title;
    pushTextSafe(out, LayoutRect{dx + 12.0, dy + 7.0, dw - 24.0, 20.0},
                 ctx.font, 13.0, title, theme.colors.on_primary);

    const double body_x = dx + 14.0;
    const double body_y = dy + 42.0;
    const double body_w = std::max(1.0, dw - 28.0);
    const double body_h = std::max(1.0, dh - 92.0);

    if (isFileKind(s.request.kind)) {
        // 경로 바.
        pushRectSafe(out, LayoutRect{body_x, body_y, body_w, 24.0}, theme.colors.surface);
        pushTextSafe(out, LayoutRect{body_x + 8.0, body_y + 4.0, body_w - 16.0, 16.0},
                     ctx.font, 11.0, std::string(file_browser_.currentDirectory()), theme.colors.text_primary);
        double list_y = body_y + 30.0;
        if (!error_banner_.empty()) {
            pushRectSafe(out, LayoutRect{body_x, list_y, body_w, 22.0}, theme.colors.error);
            pushTextSafe(out, LayoutRect{body_x + 8.0, list_y + 3.0, body_w - 16.0, 16.0},
                         ctx.font, 11.0, error_banner_, theme.colors.on_primary);
            list_y += 26.0;
        }
        const auto entries = file_browser_.visibleEntries();
        const double row_h = 20.0;
        const std::size_t max_rows = static_cast<std::size_t>(std::max(0.0, (body_y + body_h - list_y) / row_h));
        for (std::size_t i = 0; i < entries.size() && i < max_rows; ++i) {
            const double ry = list_y + static_cast<double>(i) * row_h;
            const bool selected = std::find(
                file_browser_.selectedPaths().begin(),
                file_browser_.selectedPaths().end(),
                entries[i].full_path) != file_browser_.selectedPaths().end();
            if (selected) {
                pushRectSafe(out, LayoutRect{body_x, ry, body_w, row_h}, theme.colors.accent);
            }
            const std::string line = std::string(entries[i].is_directory ? "[D] " : "[F] ") + entries[i].name;
            pushTextSafe(out, LayoutRect{body_x + 8.0, ry + 2.0, body_w - 16.0, row_h - 4.0},
                         ctx.font, 11.0, line, selected ? theme.colors.on_primary : theme.colors.text_primary);
        }
    } else if (s.request.kind == UnifiedDialogKind::color_picker) {
        pushRectSafe(out, LayoutRect{body_x, body_y, 84.0, 64.0}, s.selected_color);
        drawBorder(out, LayoutRect{body_x, body_y, 84.0, 64.0}, theme.colors.border);
        const std::string rgb = "RGBA(" + std::to_string(s.selected_color.red) + "," +
                                std::to_string(s.selected_color.green) + "," +
                                std::to_string(s.selected_color.blue) + "," +
                                std::to_string(s.selected_color.alpha) + ")";
        pushTextSafe(out, LayoutRect{body_x + 96.0, body_y + 12.0, std::max(1.0, body_w - 96.0), 22.0},
                     ctx.font, 12.5, rgb, theme.colors.text_primary);
    } else if (s.request.kind == UnifiedDialogKind::font_picker) {
        const std::string desc = s.selected_font.family + " " +
                                 std::to_string(static_cast<int>(std::llround(s.selected_font.size))) + "pt";
        pushTextSafe(out, LayoutRect{body_x, body_y + 8.0, body_w, 28.0},
                     ctx.font, std::clamp(s.selected_font.size, 10.0, 24.0), desc, theme.colors.text_primary);
    } else if (s.request.kind == UnifiedDialogKind::input_text) {
        pushTextSafe(out, LayoutRect{body_x, body_y, body_w, 20.0},
                     ctx.font, 11.5, s.request.message, theme.colors.text_secondary);
        pushRectSafe(out, LayoutRect{body_x, body_y + 26.0, body_w, 28.0}, theme.colors.surface);
        drawBorder(out, LayoutRect{body_x, body_y + 26.0, body_w, 28.0}, theme.colors.focus_ring);
        pushTextSafe(out, LayoutRect{body_x + 8.0, body_y + 32.0, body_w - 16.0, 18.0},
                     ctx.font, 12.0, s.input_text, theme.colors.text_primary);
    } else if (s.request.kind == UnifiedDialogKind::progress) {
        pushRectSafe(out, LayoutRect{body_x, body_y + 24.0, body_w, 16.0}, theme.colors.surface);
        pushRectSafe(out, LayoutRect{body_x, body_y + 24.0, body_w * s.progress_ratio, 16.0}, theme.colors.accent);
        const std::string pct = std::to_string(static_cast<int>(std::llround(s.progress_ratio * 100.0))) + "% " + s.progress_status;
        pushTextSafe(out, LayoutRect{body_x, body_y, body_w, 20.0}, ctx.font, 12.0, pct, theme.colors.text_primary);
    } else if (s.request.kind == UnifiedDialogKind::settings) {
        double ry = body_y;
        for (const auto& [k, v] : s.settings_kv) {
            pushTextSafe(out, LayoutRect{body_x, ry, body_w, 20.0},
                         ctx.font, 11.5, k + " = " + v, theme.colors.text_primary);
            ry += 22.0;
        }
    } else if (s.request.kind == UnifiedDialogKind::wizard) {
        const std::string step_title = wizard_steps_.empty()
            ? "Step"
            : ("Step " + std::to_string(wizard_step_ + 1u) + "/" + std::to_string(wizard_steps_.size()) + ": " +
               wizard_steps_[std::min(wizard_step_, wizard_steps_.size() - 1u)]);
        pushTextSafe(out, LayoutRect{body_x, body_y + 8.0, body_w, 24.0},
                     ctx.font, 13.0, step_title, theme.colors.accent);
    } else {
        const std::string body_txt = !s.custom_subtitle.empty() ? s.custom_subtitle : s.request.message;
        pushTextSafe(out, LayoutRect{body_x, body_y + 8.0, body_w, std::max(1.0, body_h - 16.0)},
                     ctx.font, 12.5, body_txt, theme.colors.text_primary);
    }

    // 하단 Accept / Cancel 버튼 바.
    const double btn_y = dy + dh - 38.0;
    pushRectSafe(out, LayoutRect{dx + dw - 188.0, btn_y, 84.0, 26.0}, theme.colors.surface_variant);
    pushTextSafe(out, LayoutRect{dx + dw - 176.0, btn_y + 5.0, 64.0, 16.0}, ctx.font, 11.5, "Cancel", theme.colors.text_primary);
    pushRectSafe(out, LayoutRect{dx + dw - 96.0, btn_y, 84.0, 26.0}, theme.colors.accent);
    pushTextSafe(out, LayoutRect{dx + dw - 84.0, btn_y + 5.0, 64.0, 16.0}, ctx.font, 11.5, "Accept", theme.colors.on_primary);

    drawBorder(out, card, theme.colors.focus_ring, 1.5);
}

} // namespace graphics_ui::core
