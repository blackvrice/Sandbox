#pragma once

#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/designer_engine.hpp>
#include <graphics-ui/core/gxml_advanced.hpp>
#include <graphics-ui/core/gxml_diagnostics.hpp>
#include <graphics-ui/core/render.hpp>
#include <graphics-ui/core/ui_control_runtime.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace graphics_ui::core {

// Designer GUI 편집기 레이아웃 뷰 모드다.
enum class DesignerViewMode : std::uint8_t {
    design_only = 0,
    code_only = 1,
    split_horizontal = 2,
    split_vertical = 3,
};

// Designer Toolbox에 등록된 드래그 가능 컨트롤 항목이다.
struct DesignerToolboxItem {
    std::string tag;
    std::string display_name;
    std::string category;
    double default_width{120.0};
    double default_height{36.0};
};

// Hierarchy Inspector 트리 노드다.
struct DesignerHierarchyNode {
    std::string id;
    std::string tag;
    std::string parent_id;
    std::uint32_t depth{0};
    bool selected{false};
};

// 6대 Inspector(Hierarchy/Property/Style/Resource/Event/Binding) 통합 스냅샷이다.
struct DesignerInspectorSnapshot {
    std::vector<DesignerHierarchyNode> hierarchy;
    std::string primary_selected_id;
    std::vector<std::string> selected_ids;
    std::unordered_map<std::string, std::string> properties;
    std::unordered_map<std::string, std::string> style_properties;
    std::unordered_map<std::string, std::string> resource_tokens;
    std::unordered_map<std::string, std::string> event_bindings;
    std::unordered_map<std::string, std::string> data_bindings;
    std::size_t diagnostic_error_count{0};
};

// Visual Design Surface의 그리드 스냅 설정이다.
struct DesignerSnapConfig {
    bool enabled{true};
    double grid_size_px{8.0};
};

// 코드 편집기 <-> 시각적 편집기 양방향 소스 동기화 결과다.
struct DesignerSourceSyncResult {
    bool synced{false};
    bool preserved_last_good{false};
    std::uint64_t active_revision{0};
    GxmlDiagnosticReport diagnostics;
};

// 실제 Graphics UI Designer GUI 편집기(Surface/Toolbox/6대 Inspector/Split View/Snap/Undo/Redo/GPU 렌더)다.
class UiDesignerWorkspace {
public:
    [[nodiscard]] static Result<std::unique_ptr<UiDesignerWorkspace>> create(
        std::shared_ptr<ThemeManager> theme_manager,
        std::shared_ptr<ControlTemplateRegistry> templates);

    UiDesignerWorkspace(const UiDesignerWorkspace&) = delete;
    UiDesignerWorkspace& operator=(const UiDesignerWorkspace&) = delete;
    ~UiDesignerWorkspace() = default;

    // GXML/GCSS 문서를 로드하고 실시간 Design Surface를 동기화한다.
    [[nodiscard]] Result<std::uint64_t> loadDocument(std::string_view gxml_source, std::string_view gcss_source = {});

    // 코드 편집기에서 수정된 GXML/GCSS를 양방향 동기화한다(문법 오류 시 마지막 정상 상태와 주석을 100% 보존).
    [[nodiscard]] DesignerSourceSyncResult syncFromSourceEdit(
        std::string_view candidate_gxml,
        std::string_view candidate_gcss);

    // 뷰 모드(Design/Code/Split) 및 그리드 스냅 설정을 제어한다.
    void setViewMode(DesignerViewMode mode) noexcept { view_mode_ = mode; }
    [[nodiscard]] DesignerViewMode viewMode() const noexcept { return view_mode_; }
    void setSnapConfig(DesignerSnapConfig cfg) noexcept { snap_ = cfg; }
    [[nodiscard]] DesignerSnapConfig snapConfig() const noexcept { return snap_; }
    [[nodiscard]] double snapValue(double v) const noexcept;

    // Toolbox 카탈로그를 반환한다.
    [[nodiscard]] const std::vector<DesignerToolboxItem>& toolbox() const noexcept { return toolbox_; }

    // Toolbox에서 컨트롤을 Design Surface의 지정 좌표로 Drag & Drop하여 추가한다(스냅 적용).
    [[nodiscard]] Result<std::uint64_t> dropToolboxItem(
        std::string_view parent_id,
        std::string_view tag,
        std::string_view new_id,
        double drop_x,
        double drop_y);

    // 단일 및 다중 선택(Multi-Selection)을 수행한다.
    [[nodiscard]] Result<void> selectNode(std::string_view node_id, bool additive_multi_select = false);
    [[nodiscard]] Result<void> selectNodes(std::vector<std::string> node_ids);
    void clearSelection() noexcept;

    // 선택된 모든 노드를 스냅 적용해 일괄 이동한다(단일 Undo 트랜잭션).
    [[nodiscard]] Result<std::uint64_t> moveSelectedNodes(double delta_x, double delta_y);

    // 지정 노드의 크기를 스냅 적용해 변경한다.
    [[nodiscard]] Result<std::uint64_t> resizeNode(std::string_view node_id, double new_width, double new_height);

    // Property / Style / Event / Data Binding / ControlTemplate 편집 연산이다.
    [[nodiscard]] Result<std::uint64_t> editProperty(
        std::string_view node_id,
        std::string_view property_name,
        std::string_view value);
    [[nodiscard]] Result<std::uint64_t> editStyle(
        std::string_view selector,
        std::string_view property_name,
        std::string_view value);
    [[nodiscard]] Result<std::uint64_t> bindEvent(
        std::string_view node_id,
        std::string_view event_name,
        std::string_view handler_name);
    [[nodiscard]] Result<std::uint64_t> bindData(
        std::string_view node_id,
        std::string_view property_name,
        std::string_view binding_expr);
    [[nodiscard]] Result<std::uint64_t> editControlTemplate(
        std::string_view target_control,
        std::string_view template_body_gxml);

    // Undo / Redo 실행 후 Design Surface와 Inspector를 즉시 재동기화한다.
    [[nodiscard]] Result<std::uint64_t> undo();
    [[nodiscard]] Result<std::uint64_t> redo();
    [[nodiscard]] bool canUndo() const noexcept;
    [[nodiscard]] bool canRedo() const noexcept;

    // 현재 상태 조회(리비전, 소스, 6대 Inspector 스냅샷, 디자인 표면 좌표).
    [[nodiscard]] std::uint64_t revision() const noexcept;
    [[nodiscard]] const std::string& gxmlSource() const noexcept;
    [[nodiscard]] const std::string& gcssSource() const noexcept;
    [[nodiscard]] DesignerInspectorSnapshot inspectorSnapshot() const;
    [[nodiscard]] std::optional<LayoutRect> surfaceNodeBounds(std::string_view node_id) const;

    // Visual Design Surface + Toolbox + Inspector + Split View + 선택 오버레이를 실제 GPU DisplayList로 렌더링한다.
    [[nodiscard]] Result<DisplayList> renderDesignerGui(LayoutSize viewport, FontId font = FontId{1});

private:
    UiDesignerWorkspace(
        std::unique_ptr<DesignerEngine> engine,
        std::unique_ptr<UiControlHost> preview_host,
        std::shared_ptr<ThemeManager> theme_manager,
        std::shared_ptr<ControlTemplateRegistry> templates);

    [[nodiscard]] Result<void> syncPreviewFromEngine();
    void initDefaultToolbox();

    std::unique_ptr<DesignerEngine> engine_;
    std::unique_ptr<UiControlHost> preview_host_;
    std::shared_ptr<ThemeManager> theme_manager_;
    std::shared_ptr<ControlTemplateRegistry> templates_;
    CompiledGxmlPackage active_package_{};
    DesignerViewMode view_mode_{DesignerViewMode::split_horizontal};
    DesignerSnapConfig snap_{};
    std::vector<DesignerToolboxItem> toolbox_;
    std::unordered_map<std::string, LayoutRect> design_rects_;
};

} // namespace graphics_ui::core
