#pragma once
// 에셋 패널 (UI-R3-04, ADR-0283) — ImGui "에셋" 창 (editor/ui/AssetBrowserPanel — ADR-0146) 과 같은 일을 작업 공간 패널로.
//
//   보기   앱이 frame 마다 setProject (없으면 빈 경로). 목록 = 프로젝트 assets/ 의 id 있는 에셋 (asset::scanProjectAssets — 거르기 ·
//          경로 순은 services::filterAssets, 참조 수는 services::countReferences — ImGui 창과 같은 함수). 줄마다 썸네일 (PNG 를 긴 변
//          kThumb 로 줄인 그림 — PanelContext::images 의 GuiImageStore, 앱이 디코더를 건다) · 경로 · 크기 · 참조 수. 바뀐 뒤 ·
//          kRescanFrames frame 마다 다시 훑는다.
//   일     [다시 훑기] · [가져오기 (n)] (id 없는 원본 n 개 — asset::importAssets, .meta) · 거르기 칸 (제 줄). 고른 에셋 = 아래 칸: id · 바이트 · 쓰는 곳
//          (팩 materials.json — asset::referencesTo) · 새 경로 + [옮기기] (asset::moveAsset — 경로 참조를 고쳐 쓴다) · [다시 읽기]
//          (Hot Reload — 앱이 스프라이트를 다시 올린다) · [지우기] (asset::deleteAsset — 휴지통, 쓰는 곳이 있으면 한 번 더 묻는 메뉴).
//          옮기기 · 다시 읽기는 ProjectFilesChanged 의도 (command = 새 경로, text = 옛 경로, asset = id — 탐색기와 같은 길).
//          줄을 끌어 목록 밖에 놓으면 DropProjectFile (value = kDragSource — 작업 공간이 놓은 패널로: 장면 = 그림의 개체 · UI 디자이너 =
//          고른 image 의 그림, ImGui 창의 끌기 원천과 같은 에셋 id).
//   파일을 쓰는 일은 모두 core/asset — 패널은 고르고 부르기만 한다 (25 S2).

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <graphics-ui/core/scroll.hpp>

#include "core/asset/AssetRefs.hpp"
#include "editor/gui/StudioPanels.hpp"
#include "editor/gui/TextField.hpp"

namespace sbx::editor::gui {

class AssetBrowserPanel final : public uihost::IUiScreen {
public:
    static constexpr u32 kRescanFrames = 120;     // 탐색기와 같다 (2 초쯤)
    static constexpr u32 kThumb = 48;              // 썸네일 긴 변 (ImGui 창과 같다)
    static constexpr double kRowHeight = 54.0;     // 썸네일 + 위아래 3
    static constexpr double kDragThreshold = 4.0;  // UI 단위 — 탐색기와 같다
    static constexpr int kDragSource = 22;         // DropProjectFile 의 value — 끈 패널 (작업 공간의 kAssets)

    explicit AssetBrowserPanel(PanelContext& ctx)
        : m_ctx(ctx), m_filter("거르기 — 경로 · id (대소문자 무시)", 13.0), m_moveTo("새 경로 (assets/…)", 13.0) {}

    // 앱이 frame 마다 (같으면 아무 일도 하지 않는다). 빈 경로 = 프로젝트 없음
    void setProject(const std::filesystem::path& dir);
    void rescan() noexcept { m_stale = true; }
    void setStatus(std::string text, bool error);

    [[nodiscard]] const asset::AssetScan& scan() const noexcept { return m_scan; }
    [[nodiscard]] const std::vector<const asset::AssetEntry*>& shown() const noexcept { return m_shown; }
    [[nodiscard]] const std::string& selected() const noexcept { return m_selected; } // 경로
    [[nodiscard]] const std::string& status() const noexcept { return m_status; }
    [[nodiscard]] bool statusError() const noexcept { return m_statusError; }
    [[nodiscard]] usize referencesOf(std::string_view path) const;
    // 그 에셋의 썸네일 핸들 (저장소에 없거나 PNG 가 아니면 빈 핸들)
    [[nodiscard]] graphics_ui::core::ImageHandle thumbnailOf(std::string_view path) const;
    [[nodiscard]] bool dragging() const noexcept { return m_dragging; }
    [[nodiscard]] gui::ComponentHandle filterHandle() const noexcept { return m_filter.handle(); }
    [[nodiscard]] gui::ComponentHandle moveToHandle() const noexcept { return m_moveTo.handle(); }
    [[nodiscard]] gui::ComponentHandle listHandle() const noexcept { return m_listNode; }
    [[nodiscard]] gui::ComponentHandle importHandle() const noexcept { return m_importNode; }
    [[nodiscard]] gui::ComponentHandle moveHandle() const noexcept { return m_moveNode; }
    [[nodiscard]] gui::ComponentHandle reloadHandle() const noexcept { return m_reloadNode; }
    [[nodiscard]] gui::ComponentHandle deleteHandle() const noexcept { return m_deleteNode; }
    // 시험: 그 줄의 목록 안 자리 (목록 상자 기준, 보이지 않으면 nullopt)
    [[nodiscard]] std::optional<gui::LayoutRect> rowBounds(usize line) const;

    // 일 (단추 · 시험 · 메뉴가 부른다)
    void select(const std::string& path);
    void importMissing();
    void moveSelected(const std::string& to);
    void reloadSelected();
    void deleteSelected(bool force);

    Expected<void> mount(uihost::UiHost& host) override;
    Expected<void> layout(uihost::UiHost& host, const gui::ComponentSnapshot& tree, std::vector<gui::LayoutNode>& out) override;
    Expected<void> paint(uihost::UiHost& host, const gui::LayoutFrame& frame, uihost::PaintList& out) override;

private:
    void scanIfDue();
    void refilter();
    void changed(const std::string& path, const std::string& oldPath, const std::string& id);
    [[nodiscard]] const asset::AssetEntry* selectedEntry() const;
    [[nodiscard]] std::optional<usize> rowAt(double x, double y) const; // 호스트 좌표
    [[nodiscard]] bool insideList(double x, double y) const;
    gui::EventReply listEvent(const gui::RoutedEvent& ev);
    void confirmDelete(usize uses);

    PanelContext& m_ctx;
    TextField m_filter;
    TextField m_moveTo;
    std::filesystem::path m_project;
    bool m_stale = true;
    u32 m_age = 0;
    asset::AssetScan m_scan;
    std::vector<asset::AssetRef> m_refs;
    std::vector<const asset::AssetEntry*> m_shown;
    std::vector<gui::ListItemKey> m_keys;
    std::string m_appliedFilter = "\x01";
    std::string m_selected;
    std::string m_status;
    bool m_statusError = false;
    uihost::UiHost* m_host = nullptr;
    gui::ComponentHandle m_root, m_bar, m_rescanNode, m_importNode, m_statusNode, m_listNode, m_detailNode, m_moveRow, m_moveNode,
        m_actRow, m_reloadNode, m_deleteNode;
    std::unique_ptr<gui::Button> m_rescanButton, m_importButton, m_moveButton, m_reloadButton, m_deleteButton;
    gui::ListView m_list;
    gui::LayoutRect m_listBounds;
    std::optional<usize> m_press;
    gui::LayoutPoint m_pressAt;
    bool m_dragging = false;
    bool m_outside = false;
};

} // namespace sbx::editor::gui
