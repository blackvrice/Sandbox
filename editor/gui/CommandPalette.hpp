#pragma once
// 명령 팔레트 (ADR-0227 — UI-R2-08 의 떠 있는 팔레트, IDE-P3-09) — 명령 표 (CommandService) 위의 GraphicsUI 화면. DockWorkspace 의 떠 있는 창
// (openModal) 에 띄운다. Studio 작업 공간 · GenesyraIDE 가 같이 쓴다 (GenesyraGuiKit).
//
//   위    찾기 칸 (열면 포커스) — 치는 대로 CommandService::search (제목 앞 → 제목 안 → id, 대소문자 무시)
//   목록  제목 · 오른쪽에 단축키 (shortcut, 없으면 keyHint). 꺼진 명령 (when 거짓) 은 흐리게 — 고를 수는 있지만 실행하지 않는다
//   키    ↑↓ (끝에서 돌아간다) · PgUp · PgDn, Enter = 고른 명령 → pick(id) 뒤 닫기, Esc = 닫기. 줄 누르기 = 그 명령
//
// 실행은 쓰는 곳이 한다 (pick) — 팔레트는 명령 표를 빌리기만 한다 (열린 동안 표가 살아 있어야 한다).
// 명령이 아닌 고르기 목록 (GenesyraIDE 의 파일로 가기 — ADR-0230) 도 같은 화면: 항목을 명령 표로 만들고 Options 로 글 · 찾기만 바꾼다.

#include <functional>
#include <string>
#include <vector>

#include <graphics-ui/core/controls.hpp>
#include <graphics-ui/core/scroll.hpp>

#include "editor/gui/TextField.hpp"
#include "editor/services/CommandService.hpp"
#include "editor/services/StudioTokens.hpp"
#include "uihost/UiHost.hpp"

namespace sbx::editor::gui {

// 화면의 글 · 찾기 — 빈 칸은 명령 팔레트의 것 그대로. 클래스 밖에 둔다: 안에 두면 기본 인자 "Options options = {}" 가
// 바깥 클래스가 끝나기 전에 기본 멤버 초기화 (searchIds = true) 를 써야 해서 GCC · Clang 이 받지 않는다
struct CommandPaletteOptions {
    std::string placeholder; // 찾기 칸이 비었을 때
    std::string noun;        // 아래 줄 "{noun} n 개"
    std::string verb;        // 아래 줄 "Enter {verb}"
    bool searchIds = true;   // 제목에 없으면 id 로도 찾는다 (고르기 목록의 id 는 사람이 치는 글이 아니다 — 끈다)
};

class CommandPalette final : public uihost::IUiScreen {
public:
    static constexpr double kRowHeight = 26.0;
    static constexpr gui::LayoutSize kSize{620, 420}; // openModal 의 크기 (논리 단위)

    using Options = CommandPaletteOptions;

    // commands · theme 는 빌린다. pick = 고른 명령 (켜진 것만), close = 닫아 달라 (Esc · 실행 뒤)
    CommandPalette(const services::StudioTheme& theme, const services::CommandService& commands, std::function<void(const std::string& id)> pick,
                   std::function<void()> close, Options options = {});

    void setQuery(std::string query); // 시험 · 처음 글
    [[nodiscard]] const std::string& query() const noexcept { return m_field.value(); }
    [[nodiscard]] const std::vector<const services::CommandSpec*>& results() const noexcept { return m_results; }
    [[nodiscard]] usize selected() const noexcept { return m_selected; }
    [[nodiscard]] std::optional<gui::LayoutRect> rowBounds(usize row) const; // 화면 기준

    Expected<void> mount(uihost::UiHost& host) override;
    Expected<void> layout(uihost::UiHost& host, const gui::ComponentSnapshot& tree, std::vector<gui::LayoutNode>& out) override;
    Expected<void> paint(uihost::UiHost& host, const gui::LayoutFrame& frame, uihost::PaintList& out) override;

private:
    void refilter();
    void accept(usize row);
    bool keys(const gui::KeyEvent& k);
    gui::EventReply listEvent(const gui::RoutedEvent& ev);

    const services::StudioTheme& m_theme;
    const services::CommandService& m_commands;
    std::function<void(const std::string&)> m_pick;
    std::function<void()> m_close;
    Options m_options;
    TextField m_field{"명령 찾기 — 이름 · id (예: 저장 · 찾기 · 실행)", 14.0};
    std::vector<const services::CommandSpec*> m_results;
    usize m_selected = 0;
    std::vector<gui::ListItemKey> m_keys;
    uihost::UiHost* m_host = nullptr;
    gui::ComponentHandle m_root, m_fieldNode, m_listNode, m_hintNode;
    gui::ListView m_list;
    gui::LayoutRect m_listBounds;
};

} // namespace sbx::editor::gui
