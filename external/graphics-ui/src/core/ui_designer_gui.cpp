#include <graphics-ui/core/ui_designer_gui.hpp>

#include <algorithm>
#include <cmath>
#include <sstream>

namespace graphics_ui::core {

namespace {

std::string formatPx(double v) {
    const long long rounded = static_cast<long long>(std::llround(v));
    return std::to_string(rounded);
}

double parseDoubleOr(const std::unordered_map<std::string, std::string>& attrs, std::string_view key, double fallback) {
    const auto it = attrs.find(std::string(key));
    if (it == attrs.end()) return fallback;
    try {
        return std::stod(it->second);
    } catch (...) {
        return fallback;
    }
}

void pushBorder(std::vector<DrawCommand>& cmds, LayoutRect r, double thickness, RenderColor color) {
    if (r.width <= 0.0 || r.height <= 0.0 || thickness <= 0.0) return;
    cmds.push_back(FillRect{LayoutRect{r.x, r.y, r.width, thickness}, color});
    cmds.push_back(FillRect{LayoutRect{r.x, r.y + std::max(0.0, r.height - thickness), r.width, thickness}, color});
    cmds.push_back(FillRect{LayoutRect{r.x, r.y, thickness, r.height}, color});
    cmds.push_back(FillRect{LayoutRect{r.x + std::max(0.0, r.width - thickness), r.y, thickness, r.height}, color});
}

} // namespace

UiDesignerWorkspace::UiDesignerWorkspace(
    std::unique_ptr<DesignerEngine> engine,
    std::unique_ptr<UiControlHost> preview_host,
    std::shared_ptr<ThemeManager> theme_manager,
    std::shared_ptr<ControlTemplateRegistry> templates)
    : engine_(std::move(engine)),
      preview_host_(std::move(preview_host)),
      theme_manager_(std::move(theme_manager)),
      templates_(std::move(templates)) {
    initDefaultToolbox();
}

void UiDesignerWorkspace::initDefaultToolbox() {
    toolbox_ = {
        {"Panel", "Panel", "Layout", 200.0, 120.0},
        {"StackPanel", "StackPanel", "Layout", 220.0, 140.0},
        {"Grid", "Grid", "Layout", 240.0, 160.0},
        {"Button", "Button", "Basic", 112.0, 36.0},
        {"Label", "Label", "Basic", 120.0, 28.0},
        {"TextBox", "TextBox", "Input", 180.0, 32.0},
        {"CheckBox", "CheckBox", "Input", 120.0, 28.0},
        {"RadioButton", "RadioButton", "Input", 120.0, 28.0},
        {"Slider", "Slider", "Input", 160.0, 28.0},
        {"ComboBox", "ComboBox", "Input", 160.0, 32.0},
        {"ProgressBar", "ProgressBar", "Feedback", 180.0, 20.0},
        {"TabControl", "TabControl", "Navigation", 260.0, 160.0},
        {"DataGrid", "DataGrid", "Data", 280.0, 160.0},
        {"TreeView", "TreeView", "Data", 200.0, 160.0},
        {"CodeEditor", "CodeEditor", "Specialized", 300.0, 180.0},
    };
}

Result<std::unique_ptr<UiDesignerWorkspace>> UiDesignerWorkspace::create(
    std::shared_ptr<ThemeManager> theme_manager,
    std::shared_ptr<ControlTemplateRegistry> templates) {
    if (!theme_manager || !templates) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    auto eng = DesignerEngine::create();
    if (!eng) return std::unexpected(eng.error());
    auto host = UiControlHost::create(theme_manager, templates);
    if (!host) return std::unexpected(host.error());
    return std::unique_ptr<UiDesignerWorkspace>(
        new UiDesignerWorkspace(std::move(*eng), std::move(*host), std::move(theme_manager), std::move(templates)));
}

double UiDesignerWorkspace::snapValue(double v) const noexcept {
    if (!snap_.enabled || snap_.grid_size_px <= 0.0) return v;
    return std::round(v / snap_.grid_size_px) * snap_.grid_size_px;
}

Result<void> UiDesignerWorkspace::syncPreviewFromEngine() {
    auto parsed = parseGxmlGcssRuntime(engine_->gxmlSource(), engine_->gcssSource());
    if (!parsed) return std::unexpected(parsed.error());

    // 새 프리뷰 호스트에 마운트 후 성공 시 원자적으로 교체(중복 ID 방지 및 롤백 보존).
    auto next_host = UiControlHost::create(theme_manager_, templates_);
    if (!next_host) return std::unexpected(next_host.error());
    static const std::unordered_map<std::string, bool> kEmptyBools;
    static const std::unordered_map<std::string, std::vector<std::string>> kEmptyLists;
    (*next_host)->setActiveStylePackage(*parsed);
    auto mounted = (*next_host)->mountGxmlPackage(*parsed, kEmptyBools, kEmptyLists);
    if (!mounted) return std::unexpected(mounted.error());
    preview_host_ = std::move(*next_host);

    active_package_ = std::move(*parsed);

    // 노드별 Design Surface 배치 좌표 동기화.
    design_rects_.clear();
    double auto_y = 16.0;
    for (const auto& n : active_package_.nodes) {
        if (n.id.empty()) continue;
        const double x = parseDoubleOr(n.attributes, "x", 16.0);
        const double y = parseDoubleOr(n.attributes, "y", auto_y);
        const double w = parseDoubleOr(n.attributes, "width", n.tag == "Window" ? 520.0 : 128.0);
        const double h = parseDoubleOr(n.attributes, "height", n.tag == "Window" ? 320.0 : 36.0);
        design_rects_[n.id] = LayoutRect{x, y, w, h};
        if (n.tag != "Window") auto_y += 44.0;
    }
    return {};
}

Result<std::uint64_t> UiDesignerWorkspace::loadDocument(std::string_view gxml_source, std::string_view gcss_source) {
    // 먼저 GXML/GCSS 문법 유효성을 검증한 뒤 엔진에 로드(실패 시 기존 상태 보존).
    auto parsed = parseGxmlGcssRuntime(gxml_source, gcss_source);
    if (!parsed) return std::unexpected(parsed.error());

    auto rev = engine_->loadDocument(gxml_source, gcss_source);
    if (!rev) return std::unexpected(rev.error());

    if (auto sync = syncPreviewFromEngine(); !sync) {
        return std::unexpected(sync.error());
    }
    return *rev;
}

DesignerSourceSyncResult UiDesignerWorkspace::syncFromSourceEdit(
    std::string_view candidate_gxml,
    std::string_view candidate_gcss) {
    DesignerSourceSyncResult res{};
    res.diagnostics = analyzeGxmlGcssWithDiagnostics("design.gxml", candidate_gxml, "design.gcss", candidate_gcss);

    // 문법 오류가 있거나 런타임 파서가 거부하면 마지막 정상 문서·프리뷰·리비전을 100% 보존한다.
    if (res.diagnostics.hasErrors() || !parseGxmlGcssRuntime(candidate_gxml, candidate_gcss)) {
        res.synced = false;
        res.preserved_last_good = true;
        res.active_revision = engine_->revision();
        return res;
    }

    // 유효한 소스 변경을 단일 트랜잭션 패치로 적용하여 Undo/Redo 이력 및 사용자 주석을 보존한다.
    std::vector<DesignerTextPatch> patches;
    if (candidate_gxml != engine_->gxmlSource()) {
        patches.push_back(DesignerTextPatch{
            DesignerSourceKind::gxml, 0, engine_->gxmlSource().size(), std::string(candidate_gxml)});
    }
    if (candidate_gcss != engine_->gcssSource()) {
        patches.push_back(DesignerTextPatch{
            DesignerSourceKind::gcss, 0, engine_->gcssSource().size(), std::string(candidate_gcss)});
    }
    if (!patches.empty()) {
        auto tx = engine_->applyPatches(
            engine_->revision(),
            std::move(patches),
            [](std::string_view gxml, std::string_view gcss) {
                return static_cast<bool>(parseGxmlGcssRuntime(gxml, gcss));
            });
        if (!tx || !syncPreviewFromEngine()) {
            res.synced = false;
            res.preserved_last_good = true;
            res.active_revision = engine_->revision();
            return res;
        }
    }

    res.synced = true;
    res.preserved_last_good = false;
    res.active_revision = engine_->revision();
    return res;
}

Result<std::uint64_t> UiDesignerWorkspace::dropToolboxItem(
    std::string_view parent_id,
    std::string_view tag,
    std::string_view new_id,
    double drop_x,
    double drop_y) {
    if (parent_id.empty() || tag.empty() || new_id.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (engine_->findNode(new_id) != nullptr) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const DesignerNodeSpan* parent = engine_->findNode(parent_id);
    if (!parent) return std::unexpected(ErrorCode::stale_handle);

    double def_w = 120.0;
    double def_h = 36.0;
    for (const auto& item : toolbox_) {
        if (item.tag == tag) {
            def_w = item.default_width;
            def_h = item.default_height;
            break;
        }
    }

    const double sx = snapValue(drop_x);
    const double sy = snapValue(drop_y);

    // 부모의 닫는 태그 직전에 자식 컨트롤 태그 삽입.
    const std::string& src = engine_->gxmlSource();
    const std::string close_tag = "</" + parent->tag + ">";
    std::size_t insert_pos = std::string::npos;
    if (parent->end_byte >= close_tag.size() && parent->end_byte <= src.size()) {
        const std::size_t cand = parent->end_byte - close_tag.size();
        if (src.compare(cand, close_tag.size(), close_tag) == 0) {
            insert_pos = cand;
        }
    }
    if (insert_pos == std::string::npos) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }

    std::ostringstream snippet;
    snippet << "<" << tag
            << " id=\"" << new_id << "\""
            << " label=\"" << new_id << "\""
            << " x=\"" << formatPx(sx) << "\""
            << " y=\"" << formatPx(sy) << "\""
            << " width=\"" << formatPx(def_w) << "\""
            << " height=\"" << formatPx(def_h) << "\"/>";

    DesignerTextPatch patch{DesignerSourceKind::gxml, insert_pos, insert_pos, snippet.str()};
    auto tx = engine_->applyPatches(
        engine_->revision(),
        {std::move(patch)},
        [](std::string_view gxml, std::string_view gcss) {
            return static_cast<bool>(parseGxmlGcssRuntime(gxml, gcss));
        });
    if (!tx) return std::unexpected(tx.error());
    if (auto sync = syncPreviewFromEngine(); !sync) return std::unexpected(sync.error());
    (void)engine_->selectNodes({std::string(new_id)});
    return tx->new_revision;
}

Result<void> UiDesignerWorkspace::selectNode(std::string_view node_id, bool additive_multi_select) {
    std::vector<std::string> ids;
    if (additive_multi_select) {
        ids = engine_->selectedIds();
        if (std::find(ids.begin(), ids.end(), std::string(node_id)) == ids.end()) {
            ids.push_back(std::string(node_id));
        }
    } else {
        ids.push_back(std::string(node_id));
    }
    return engine_->selectNodes(std::move(ids));
}

Result<void> UiDesignerWorkspace::selectNodes(std::vector<std::string> node_ids) {
    return engine_->selectNodes(std::move(node_ids));
}

void UiDesignerWorkspace::clearSelection() noexcept {
    (void)engine_->selectNodes({});
}

Result<std::uint64_t> UiDesignerWorkspace::moveSelectedNodes(double delta_x, double delta_y) {
    const auto sel = engine_->selectedIds();
    if (sel.empty()) return std::unexpected(ErrorCode::invalid_argument);

    // 단일 Undo 트랜잭션으로 모든 선택 노드의 x/y 패치를 생성.
    std::vector<DesignerTextPatch> patches;
    const std::string& src = engine_->gxmlSource();

    for (const auto& id : sel) {
        const DesignerNodeSpan* span = engine_->findNode(id);
        if (!span) return std::unexpected(ErrorCode::stale_handle);
        const auto rect_it = design_rects_.find(id);
        const LayoutRect cur = (rect_it != design_rects_.end()) ? rect_it->second : LayoutRect{0, 0, 120, 36};
        const double nx = snapValue(cur.x + delta_x);
        const double ny = snapValue(cur.y + delta_y);

        // open tag 전체를 안전하게 재구성해 x, y를 갱신.
        if (span->open_tag_end_byte > src.size() || span->start_byte >= span->open_tag_end_byte) {
            return std::unexpected(ErrorCode::evaluation_failed);
        }
        std::string open_tag = src.substr(span->start_byte, span->open_tag_end_byte - span->start_byte);
        auto replaceOrInsertAttr = [&](std::string_view attr, std::string_view val) {
            const std::string key = " " + std::string(attr) + "=\"";
            const std::size_t pos = open_tag.find(key);
            if (pos != std::string::npos) {
                const std::size_t val_start = pos + key.size();
                const std::size_t val_end = open_tag.find('"', val_start);
                if (val_end != std::string::npos) {
                    open_tag.replace(val_start, val_end - val_start, val);
                    return;
                }
            }
            const bool self_close = open_tag.ends_with("/>");
            const std::size_t ins = self_close ? (open_tag.size() - 2) : (open_tag.size() - 1);
            open_tag.insert(ins, " " + std::string(attr) + "=\"" + std::string(val) + "\"");
        };
        replaceOrInsertAttr("x", formatPx(nx));
        replaceOrInsertAttr("y", formatPx(ny));
        patches.push_back(DesignerTextPatch{
            DesignerSourceKind::gxml, span->start_byte, span->open_tag_end_byte, std::move(open_tag)});
    }

    auto tx = engine_->applyPatches(
        engine_->revision(),
        std::move(patches),
        [](std::string_view gxml, std::string_view gcss) {
            return static_cast<bool>(parseGxmlGcssRuntime(gxml, gcss));
        });
    if (!tx) return std::unexpected(tx.error());
    if (auto sync = syncPreviewFromEngine(); !sync) return std::unexpected(sync.error());
    return tx->new_revision;
}

Result<std::uint64_t> UiDesignerWorkspace::resizeNode(std::string_view node_id, double new_width, double new_height) {
    const DesignerNodeSpan* span = engine_->findNode(node_id);
    if (!span) return std::unexpected(ErrorCode::stale_handle);
    const double sw = std::max(8.0, snapValue(new_width));
    const double sh = std::max(8.0, snapValue(new_height));

    const std::string& src = engine_->gxmlSource();
    std::string open_tag = src.substr(span->start_byte, span->open_tag_end_byte - span->start_byte);
    auto replaceOrInsertAttr = [&](std::string_view attr, std::string_view val) {
        const std::string key = " " + std::string(attr) + "=\"";
        const std::size_t pos = open_tag.find(key);
        if (pos != std::string::npos) {
            const std::size_t val_start = pos + key.size();
            const std::size_t val_end = open_tag.find('"', val_start);
            if (val_end != std::string::npos) {
                open_tag.replace(val_start, val_end - val_start, val);
                return;
            }
        }
        const bool self_close = open_tag.ends_with("/>");
        const std::size_t ins = self_close ? (open_tag.size() - 2) : (open_tag.size() - 1);
        open_tag.insert(ins, " " + std::string(attr) + "=\"" + std::string(val) + "\"");
    };
    replaceOrInsertAttr("width", formatPx(sw));
    replaceOrInsertAttr("height", formatPx(sh));

    auto tx = engine_->applyPatches(
        engine_->revision(),
        {DesignerTextPatch{DesignerSourceKind::gxml, span->start_byte, span->open_tag_end_byte, std::move(open_tag)}},
        [](std::string_view gxml, std::string_view gcss) {
            return static_cast<bool>(parseGxmlGcssRuntime(gxml, gcss));
        });
    if (!tx) return std::unexpected(tx.error());
    if (auto sync = syncPreviewFromEngine(); !sync) return std::unexpected(sync.error());
    return tx->new_revision;
}

Result<std::uint64_t> UiDesignerWorkspace::editProperty(
    std::string_view node_id,
    std::string_view property_name,
    std::string_view value) {
    auto tx = engine_->setAttribute(
        engine_->revision(),
        node_id,
        property_name,
        value,
        [](std::string_view gxml, std::string_view gcss) {
            return static_cast<bool>(parseGxmlGcssRuntime(gxml, gcss));
        });
    if (!tx) return std::unexpected(tx.error());
    if (auto sync = syncPreviewFromEngine(); !sync) return std::unexpected(sync.error());
    return tx->new_revision;
}

Result<std::uint64_t> UiDesignerWorkspace::editStyle(
    std::string_view selector,
    std::string_view property_name,
    std::string_view value) {
    auto tx = engine_->setStyleProperty(
        engine_->revision(),
        selector,
        property_name,
        value,
        [](std::string_view gxml, std::string_view gcss) {
            return static_cast<bool>(parseGxmlGcssRuntime(gxml, gcss));
        });
    if (!tx) return std::unexpected(tx.error());
    if (auto sync = syncPreviewFromEngine(); !sync) return std::unexpected(sync.error());
    return tx->new_revision;
}

Result<std::uint64_t> UiDesignerWorkspace::bindEvent(
    std::string_view node_id,
    std::string_view event_name,
    std::string_view handler_name) {
    if (event_name.empty() || handler_name.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    return editProperty(node_id, event_name, handler_name);
}

Result<std::uint64_t> UiDesignerWorkspace::bindData(
    std::string_view node_id,
    std::string_view property_name,
    std::string_view binding_expr) {
    if (property_name.empty() || binding_expr.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    return editProperty(node_id, property_name, binding_expr);
}

Result<std::uint64_t> UiDesignerWorkspace::editControlTemplate(
    std::string_view target_control,
    std::string_view template_body_gxml) {
    if (target_control.empty() || template_body_gxml.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const std::string& src = engine_->gxmlSource();
    const std::string tpl_block =
        "<ControlTemplate target=\"" + std::string(target_control) + "\">" +
        std::string(template_body_gxml) + "</ControlTemplate>";
    // 문서 끝(루트 닫는 태그 앞 또는 끝)에 추가.
    const std::size_t close_pos = src.rfind("</");
    const std::size_t ins_pos = (close_pos == std::string::npos) ? src.size() : close_pos;
    auto tx = engine_->applyPatches(
        engine_->revision(),
        {DesignerTextPatch{DesignerSourceKind::gxml, ins_pos, ins_pos, tpl_block}},
        [](std::string_view gxml, std::string_view gcss) {
            return static_cast<bool>(parseGxmlGcssRuntime(gxml, gcss));
        });
    if (!tx) return std::unexpected(tx.error());
    if (auto sync = syncPreviewFromEngine(); !sync) return std::unexpected(sync.error());
    return tx->new_revision;
}

Result<std::uint64_t> UiDesignerWorkspace::undo() {
    auto rev = engine_->undo(engine_->revision());
    if (!rev) return std::unexpected(rev.error());
    if (auto sync = syncPreviewFromEngine(); !sync) return std::unexpected(sync.error());
    return *rev;
}

Result<std::uint64_t> UiDesignerWorkspace::redo() {
    auto rev = engine_->redo(engine_->revision());
    if (!rev) return std::unexpected(rev.error());
    if (auto sync = syncPreviewFromEngine(); !sync) return std::unexpected(sync.error());
    return *rev;
}

bool UiDesignerWorkspace::canUndo() const noexcept { return engine_->canUndo(); }
bool UiDesignerWorkspace::canRedo() const noexcept { return engine_->canRedo(); }
std::uint64_t UiDesignerWorkspace::revision() const noexcept { return engine_->revision(); }
const std::string& UiDesignerWorkspace::gxmlSource() const noexcept { return engine_->gxmlSource(); }
const std::string& UiDesignerWorkspace::gcssSource() const noexcept { return engine_->gcssSource(); }

std::optional<LayoutRect> UiDesignerWorkspace::surfaceNodeBounds(std::string_view node_id) const {
    const auto it = design_rects_.find(std::string(node_id));
    if (it == design_rects_.end()) return std::nullopt;
    return it->second;
}

DesignerInspectorSnapshot UiDesignerWorkspace::inspectorSnapshot() const {
    DesignerInspectorSnapshot snap{};
    snap.selected_ids = engine_->selectedIds();
    if (!snap.selected_ids.empty()) {
        snap.primary_selected_id = snap.selected_ids.front();
    }

    auto isSelected = [&](std::string_view id) {
        return std::find(snap.selected_ids.begin(), snap.selected_ids.end(), std::string(id)) != snap.selected_ids.end();
    };

    // 1) Hierarchy Inspector.
    for (std::size_t i = 0; i < active_package_.nodes.size(); ++i) {
        const auto& n = active_package_.nodes[i];
        std::uint32_t depth = 0;
        std::optional<std::uint32_t> cur = n.parent_index;
        while (cur && *cur < active_package_.nodes.size() && depth < 64) {
            ++depth;
            cur = active_package_.nodes[*cur].parent_index;
        }
        std::string pid;
        if (n.parent_index && *n.parent_index < active_package_.nodes.size()) {
            pid = active_package_.nodes[*n.parent_index].id;
        }
        snap.hierarchy.push_back(DesignerHierarchyNode{n.id, n.tag, std::move(pid), depth, isSelected(n.id)});

        // 2) Property / Event / Binding Inspector (primary selected node 기준).
        if (!snap.primary_selected_id.empty() && n.id == snap.primary_selected_id) {
            for (const auto& [k, v] : n.attributes) {
                snap.properties[k] = v;
                if (k.starts_with("on") || k == "command") {
                    snap.event_bindings[k] = v;
                }
                if (v.find("{Binding") != std::string::npos || v.find("{TemplateBinding") != std::string::npos) {
                    snap.data_bindings[k] = v;
                }
            }
        }
    }

    // 3) Style & Resource Inspector.
    for (const auto& r : active_package_.rules) {
        for (const auto& [vk, vv] : r.custom_properties) {
            snap.resource_tokens[vk] = vv;
        }
        if (!snap.primary_selected_id.empty() && (r.id == snap.primary_selected_id || !r.tag.empty())) {
            if (r.background) {
                snap.style_properties["background"] =
                    "rgb(" + std::to_string(r.background->red) + "," +
                    std::to_string(r.background->green) + "," +
                    std::to_string(r.background->blue) + ")";
            }
            if (r.color) {
                snap.style_properties["color"] =
                    "rgb(" + std::to_string(r.color->red) + "," +
                    std::to_string(r.color->green) + "," +
                    std::to_string(r.color->blue) + ")";
            }
        }
    }

    const auto diag = analyzeGxmlGcssWithDiagnostics("design.gxml", engine_->gxmlSource(), "design.gcss", engine_->gcssSource());
    snap.diagnostic_error_count = diag.errorCount();
    return snap;
}

Result<DisplayList> UiDesignerWorkspace::renderDesignerGui(LayoutSize viewport, FontId font) {
    if (viewport.width <= 0.0 || viewport.height <= 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    const ThemeProfile theme = theme_manager_->activeTheme();
    std::vector<DrawCommand> cmds;
    cmds.reserve(128);

    // 배경.
    cmds.push_back(FillRect{LayoutRect{0, 0, viewport.width, viewport.height}, theme.colors.background});

    // 상단 Toolbar (높이 36px).
    constexpr double kToolbarH = 36.0;
    cmds.push_back(FillRect{LayoutRect{0, 0, viewport.width, kToolbarH}, theme.colors.surface_elevated});
    cmds.push_back(DrawText{LayoutRect{12, 8, viewport.width - 24, 20}, font, 14.0,
                            "GraphicsUI Designer | " + std::to_string(active_package_.nodes.size()) + " nodes", theme.colors.text_primary});

    const double body_y = kToolbarH;
    const double body_h = std::max(1.0, viewport.height - kToolbarH);
    const double left_w = std::min(180.0, viewport.width * 0.2);
    const double right_w = std::min(220.0, viewport.width * 0.25);
    const double center_x = left_w;
    const double center_w = std::max(1.0, viewport.width - left_w - right_w);

    // 좌측 Toolbox 패널.
    cmds.push_back(FillRect{LayoutRect{0, body_y, left_w, body_h}, theme.colors.surface});
    pushBorder(cmds, LayoutRect{0, body_y, left_w, body_h}, 1.0, theme.colors.border);
    cmds.push_back(DrawText{LayoutRect{8, body_y + 6, left_w - 16, 18}, font, 13.0, "Toolbox", theme.colors.accent});
    for (std::size_t i = 0; i < toolbox_.size() && body_y + 28.0 + static_cast<double>(i) * 24.0 < viewport.height - 20.0; ++i) {
        const LayoutRect item_r{8, body_y + 28.0 + static_cast<double>(i) * 24.0, left_w - 16, 20};
        cmds.push_back(FillRect{item_r, theme.colors.surface_elevated});
        cmds.push_back(DrawText{LayoutRect{item_r.x + 6, item_r.y + 2, item_r.width - 12, 16}, font, 12.0,
                                toolbox_[i].display_name, theme.colors.text_primary});
    }

    // 중앙 영역: Design Surface + (Split View 시 코드 패널).
    const bool show_design = (view_mode_ != DesignerViewMode::code_only);
    const bool show_code = (view_mode_ != DesignerViewMode::design_only);
    const double surface_h = (show_design && show_code && view_mode_ == DesignerViewMode::split_horizontal)
        ? body_h * 0.65
        : (show_design ? body_h : 0.0);

    if (show_design && surface_h > 4.0) {
        const LayoutRect surf_rect{center_x, body_y, center_w, surface_h};
        cmds.push_back(FillRect{surf_rect, theme.colors.background});
        pushBorder(cmds, surf_rect, 1.0, theme.colors.border);

        // 실제 UiControlHost 레이아웃·렌더 동기화 및 Design Surface 노드 시각화.
        (void)preview_host_->layout(LayoutSize{center_w, surface_h});
        const auto sel_ids = engine_->selectedIds();
        for (const auto& n : active_package_.nodes) {
            const auto it = design_rects_.find(n.id);
            if (it == design_rects_.end()) continue;
            const LayoutRect r{center_x + it->second.x, body_y + it->second.y, it->second.width, it->second.height};
            const RenderColor fill = (n.tag == "Window") ? theme.colors.surface : theme.colors.surface_elevated;
            cmds.push_back(FillRect{r, fill});
            pushBorder(cmds, r, 1.0, theme.colors.border);
            const auto lbl_it = n.attributes.find("label");
            const std::string text = (lbl_it != n.attributes.end()) ? lbl_it->second : n.id;
            cmds.push_back(DrawText{LayoutRect{r.x + 6, r.y + 6, std::max(1.0, r.width - 12), std::max(1.0, r.height - 12)},
                                    font, 12.0, text, theme.colors.text_primary});

            // 선택 바운딩 박스 + 4코너 리사이즈 핸들.
            if (std::find(sel_ids.begin(), sel_ids.end(), n.id) != sel_ids.end()) {
                pushBorder(cmds, LayoutRect{r.x - 2, r.y - 2, r.width + 4, r.height + 4}, 2.0, theme.colors.accent);
                cmds.push_back(FillRect{LayoutRect{r.x - 4, r.y - 4, 6, 6}, theme.colors.focus_ring});
                cmds.push_back(FillRect{LayoutRect{r.x + r.width - 2, r.y - 4, 6, 6}, theme.colors.focus_ring});
                cmds.push_back(FillRect{LayoutRect{r.x - 4, r.y + r.height - 2, 6, 6}, theme.colors.focus_ring});
                cmds.push_back(FillRect{LayoutRect{r.x + r.width - 2, r.y + r.height - 2, 6, 6}, theme.colors.focus_ring});
            }
        }
    }

    if (show_code) {
        const LayoutRect code_r{center_x, body_y + surface_h, center_w, std::max(1.0, body_h - surface_h)};
        cmds.push_back(FillRect{code_r, theme.colors.surface});
        pushBorder(cmds, code_r, 1.0, theme.colors.border);
        cmds.push_back(DrawText{LayoutRect{code_r.x + 8, code_r.y + 6, std::max(1.0, code_r.width - 16), 18},
                                font, 12.0, "GXML/GCSS Split View", theme.colors.accent});
    }

    // 우측 Inspector 패널 (Hierarchy + Property/Style/Event/Binding 요약).
    const LayoutRect insp_r{center_x + center_w, body_y, right_w, body_h};
    cmds.push_back(FillRect{insp_r, theme.colors.surface});
    pushBorder(cmds, insp_r, 1.0, theme.colors.border);
    const auto snap = inspectorSnapshot();
    cmds.push_back(DrawText{LayoutRect{insp_r.x + 8, insp_r.y + 6, right_w - 16, 18}, font, 13.0,
                            "Inspector (" + std::to_string(snap.hierarchy.size()) + " nodes)", theme.colors.accent});

    // Core 표준 ComponentTree + measureLayout + arrangeLayout + buildDisplayList 파이프라인으로 DisplayList 생성.
    auto tree_res = ComponentTree::create();
    if (!tree_res) return std::unexpected(tree_res.error());
    ComponentSpec root_spec{};
    root_spec.type = ComponentType{1};
    root_spec.key = ComponentKey{1};
    root_spec.visible = true;
    const ComponentSpec specs[] = {root_spec};
    if (auto c = (*tree_res)->commit(specs); !c) return std::unexpected(c.error());
    auto snap_res = (*tree_res)->snapshot();
    if (!snap_res || snap_res->components.empty()) return std::unexpected(ErrorCode::evaluation_failed);
    const ComponentHandle root_handle = snap_res->components[0].handle;

    LayoutNode ln{};
    ln.component = root_handle;
    ln.style.preferred_width = viewport.width;
    ln.style.preferred_height = viewport.height;
    const LayoutNode lnodes[] = {ln};
    auto measured = measureLayout(*snap_res, lnodes);
    if (!measured) return std::unexpected(measured.error());
    auto arranged = arrangeLayout(*measured);
    if (!arranged) return std::unexpected(arranged.error());
    const RenderNode rnodes[] = {RenderNode{root_handle, true, cmds, {}}};
    return buildDisplayList(*arranged, rnodes);
}

} // namespace graphics_ui::core
