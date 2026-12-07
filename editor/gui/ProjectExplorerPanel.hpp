#pragma once
// 프로젝트 탐색기 (UI-R3-01, ADR-0271) — ImGui "프로젝트" 창 (editor/ui/ProjectExplorerPanel — ADR-0167) 과 같은 서비스
// (services::ProjectFiles — 트리 · 거르기 · 새 폴더 · 이름 바꾸기 · 옮기기 · 복제 · 휴지통 · 새 스크립트 자리) 위의 작업 공간 패널.
//
//   보기   앱이 frame 마다 setProject (프로젝트 폴더 — 없으면 빈 경로). 폴더 먼저 · 이름 순 트리 (listProjectFiles), 폴더 접기 (▾ ▸ — 거르기
//          중에는 모두 편다). 바뀐 뒤 · kRescanFrames frame 마다 다시 훑는다 (밖에서 바뀐 파일). 에셋 원본은 에셋 id 를 같이 안다
//          (asset::scanProjectAssets — 옮긴 에셋의 스프라이트를 앱이 다시 올린다)
//   일     누르기 = 고르기, 두 번 누르기 · Enter = 폴더 접기 / 펴기 · 파일은 OpenProjectFile 의도 (앱 — .ts 는 콘텐츠 패널의 스크립트)
//          오른쪽 누르기 · Shift+F10 = 맥락 메뉴 (PanelContext::menu — 작업 공간이 연다): 새 폴더 · 새 스크립트 · 이름 바꾸기 (F2) · 복제 ·
//          휴지통으로 (Delete — 한 번 더 묻는 메뉴) · 경로 복사. 이름은 위의 한 줄 칸 (Enter = 하기 · Esc = 그만)
//          끌어다 놓기 — 줄을 누른 채 kDragThreshold 넘게 움직여 폴더 줄에 놓으면 그 폴더로 (빈 곳 = 맨 위), 자기 · 자기 아래는 거절, Esc = 그만.
//          목록 밖에 놓으면 DropProjectFile (UI-R3-10, ADR-0272 — 작업 공간이 놓은 패널로: 장면 · UI 디자이너)
//   파일이 바뀌면 ProjectFilesChanged 의도 (command = 새 경로, text = 옛 경로, assetId) — 앱이 에셋 · UI 문서 목록을 다시.
//   파일을 쓰는 일은 모두 services::ProjectFiles (25 S2 — 패널은 고르고 부르기만), 새 스크립트는 앱 (팩 · 스크립트 id 를 안다).

#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <graphics-ui/core/scroll.hpp>

#include "editor/gui/StudioPanels.hpp"
#include "editor/gui/TextField.hpp"
#include "editor/services/ProjectFiles.hpp"

namespace sbx::editor::gui {

class ProjectExplorerPanel final : public uihost::IUiScreen {
public:
    static constexpr u32 kRescanFrames = 120;      // ImGui 창과 같다 (2 초쯤)
    static constexpr u64 kDoubleClickFrames = 20;  // 목록 패널과 같다
    static constexpr double kDragThreshold = 4.0;  // UI 단위 — 이보다 적게 움직이면 누르기
    static constexpr double kRowHeight = 20.0;

    explicit ProjectExplorerPanel(PanelContext& ctx)
        : m_ctx(ctx), m_filter("거르기 — 경로 (대소문자 무시)", 13.0), m_ask("", 13.0) {}

    // 앱이 frame 마다 (같으면 아무 일도 하지 않는다). 빈 경로 = 프로젝트 없음
    void setProject(const std::filesystem::path& dir);
    void rescan() noexcept { m_stale = true; } // 다음 배치에서 다시 훑는다
    void setStatus(std::string text, bool error);

    struct Line {
        usize entry = 0; // m_entries 차례
        bool folder = false;
        bool collapsed = false;
    };
    [[nodiscard]] const std::vector<Line>& lines() const noexcept { return m_lines; }
    [[nodiscard]] const services::ProjectFileEntry& entryOf(usize line) const { return m_entries[m_lines[line].entry]; }
    [[nodiscard]] std::string lineText(usize line) const; // "▾ content" · "rules.ts"
    [[nodiscard]] const std::string& selected() const noexcept { return m_selected; }
    [[nodiscard]] const std::string& status() const noexcept { return m_status; }
    [[nodiscard]] bool statusError() const noexcept { return m_statusError; }
    [[nodiscard]] bool asking() const noexcept { return m_askKind != Ask::None; }
    [[nodiscard]] const std::string& askLabel() const noexcept { return m_askLabel; }
    [[nodiscard]] bool dragging() const noexcept { return m_dragging; }
    [[nodiscard]] bool draggingOutside() const noexcept { return m_dragging && m_outside; }
    [[nodiscard]] std::optional<usize> dropLine() const noexcept { return m_dropLine; }
    [[nodiscard]] gui::ComponentHandle filterHandle() const noexcept { return m_filter.handle(); }
    [[nodiscard]] gui::ComponentHandle askHandle() const noexcept { return m_ask.handle(); }
    [[nodiscard]] gui::ComponentHandle listHandle() const noexcept { return m_listNode; }
    // 시험: 그 줄의 목록 안 자리 (목록 상자 기준, 보이지 않으면 nullopt)
    [[nodiscard]] std::optional<gui::LayoutRect> rowBounds(usize line) const;
    [[nodiscard]] std::optional<usize> lineOf(std::string_view rel) const;
    // 바깥 파일을 놓을 폴더 (ADR-0275) — 호스트 좌표의 줄이 폴더면 그것, 파일이면 그 위 폴더, 빈 곳이면 assets (프로젝트 기준 rel)
    [[nodiscard]] std::string dropFolderAt(double x, double y) const;

    // 맥락 메뉴의 일 (시험 · 메뉴 항목이 부른다)
    void askNewFolder(const std::string& parent);
    void askNewScript(const std::string& parent);
    void askRename(const std::string& rel);
    void confirmTrash(const std::string& rel); // 한 번 더 묻는 메뉴 (PanelContext::menu)
    void trash(const std::string& rel, bool force);
    void duplicate(const std::string& rel);
    void moveTo(const std::string& rel, const std::string& folder); // 끌어다 놓기의 일

    Expected<void> mount(uihost::UiHost& host) override;
    Expected<void> layout(uihost::UiHost& host, const gui::ComponentSnapshot& tree, std::vector<gui::LayoutNode>& out) override;
    Expected<void> paint(uihost::UiHost& host, const gui::LayoutFrame& frame, uihost::PaintList& out) override;

private:
    enum class Ask : u8 { None, NewFolder, NewScript, Rename };

    void scanIfDue();
    void rebuild();
    void clickLine(usize line);
    void activate(usize line);
    void openContext(std::optional<usize> line);
    void startAsk(Ask kind, std::string target, std::string label, std::string initial);
    void finishAsk(bool commit);
    void filesChanged(const std::string& rel, const std::string& oldRel);
    [[nodiscard]] bool editable(const std::string& rel) const;
    [[nodiscard]] std::optional<usize> rowAt(double x, double y) const; // 호스트 좌표
    [[nodiscard]] bool insideList(double x, double y) const;            // 호스트 좌표
    gui::EventReply listEvent(const gui::RoutedEvent& ev);

    PanelContext& m_ctx;
    TextField m_filter;
    TextField m_ask;
    std::filesystem::path m_project;
    bool m_stale = true;
    u32 m_age = 0;
    std::vector<services::ProjectFileEntry> m_entries;
    std::map<std::string, std::string, std::less<>> m_assetIds; // 에셋 원본 경로 → id
    std::set<std::string, std::less<>> m_collapsed;            // 접은 폴더 (rel)
    std::vector<Line> m_lines;
    std::vector<gui::ListItemKey> m_keys;
    std::string m_appliedFilter;
    std::string m_selected;
    std::string m_status;
    bool m_statusError = false;
    Ask m_askKind = Ask::None;
    std::string m_askTarget;
    std::string m_askLabel;
    uihost::UiHost* m_host = nullptr;
    gui::ComponentHandle m_root, m_statusNode, m_askNode, m_listNode;
    gui::ListView m_list;
    gui::LayoutRect m_listBounds;
    std::optional<usize> m_lastClick;
    u64 m_lastClickFrame = 0;
    std::optional<usize> m_press;       // 누른 줄 (끌기 원천)
    gui::LayoutPoint m_pressAt;
    bool m_dragging = false;
    std::optional<usize> m_dropLine;    // 끄는 동안 놓을 폴더 줄 (빈 곳 = nullopt)
    bool m_outside = false;             // 끄는 포인터가 목록 밖 (다른 패널에 놓을 것 — UI-R3-10)
};

} // namespace sbx::editor::gui
