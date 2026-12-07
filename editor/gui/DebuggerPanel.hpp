#pragma once
// 작업 공간 "디버거" 패널 (UI-R5-03, ADR-0211) — ImGui "스크립트 디버거" 창 (drawScriptDebugPanel) 과 같은 서비스 (ScriptDebugService —
// 앱이 빌려 준다) 위의 GraphicsUI 화면. 기록 (리플레이) 을 골라 디버그 재생 — 라이브 월드는 그대로.
//
//   위      기록 ‹ › · 열기 · 다시 찾기
//   단추    시작 (틱 칸 — 비면 처음 중단점) · 계속 · 한 줄 (Over) · 들어가기 (Into) · 나가기 (Out) · 그만 · 처음부터 · 편집기에서 보기
//           — 상태 (Ready · Running · Paused · Finished · Failed) 마다 켜진다 (ImGui 창과 같은 규칙)
//   목록    멈춘 자리 · 호출 스택 (누르면 그 프레임 — 지역 · 감시가 그 프레임) · 지역 (이름 · 타입 · 값) · 감시 (안쪽이 아닌 프레임은
//           디버그 스레드에 묻는다 — 멈춤 · 프레임 · 식 수가 바뀔 때만) · 중단점 (sites — 0 이면 "그 줄에 코드 없음") · logpoint 글 ·
//           재생 결과 (해시 일치 · 끝 해시 · 실패 · 그침). 감시 · 중단점 줄을 고르고 [빼기]
//   아래    감시 칸 · 더하기 (Enter) · 빼기
//   중단점  팩 · 파일 · 줄 · logpoint 글 칸 · 놓기 (Enter — ADR-0212). 목록의 중단점을 고르면 칸이 그것으로 (글을 고쳐 다시 놓으면 그 줄의
//           logpoint 가 바뀐다 — 비우면 멈춘다). ImGui 창의 손 중단점 줄과 같다
//   편집기  중단점은 콘텐츠 패널의 줄 번호 칸 (왼쪽) 으로도 놓는다 · 멈춘 줄을 칠한다 (ContentPanel::setDebugger). [편집기에서 보기] 는
//           작업 공간이 콘텐츠 패널을 그 스크립트 · 줄로 (showInEditor 콜백)
//   쓰는 곳  Studio 작업 공간 · GenesyraIDE (GenesyraGuiKit — ADR-0223). 편집기 연결은 쓰는 곳이 (Studio = 콘텐츠 패널, IDE = 편집기 패널)
//   frame   보이는 동안 layout 마다 service.update() (멈추면 미뤄 둔 중단점 바꾸기를 넣는다 — ImGui 창과 같다)

#include <array>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <graphics-ui/core/controls.hpp>
#include <graphics-ui/core/scroll.hpp>

#include "editor/gui/TextField.hpp"
#include "editor/services/StudioTokens.hpp"
#include "uihost/UiHost.hpp"
#include "editor/services/ScriptDebugService.hpp"

namespace sbx::editor::gui {

class DebuggerPanel final : public uihost::IUiScreen {
public:
    // theme = 화면의 테마 (빌림 — Studio 작업 공간 · GenesyraIDE 가 같이 쓴다, ADR-0223 에서 GenesyraGuiKit 으로)
    explicit DebuggerPanel(const services::StudioTheme& theme)
        : m_theme(theme), m_tick("틱에서 멈춤", 13.0), m_watch("감시 식 — m.current · xs[0]", 13.0), m_bpPack("팩", 13.0),
          m_bpFile("scripts/a.ts", 13.0), m_bpLine("줄", 13.0), m_bpLog("logpoint 글 (비면 멈춤) — x={m.current}", 13.0) {}

    // 앱이 빌려 준다 (없으면 "디버거 없음"). savesRoot = 기록을 찾을 폴더, contentRoot = 팩을 읽을 콘텐츠 폴더
    void setDebugger(services::ScriptDebugService* service, std::filesystem::path savesRoot, std::filesystem::path contentRoot);
    void setShowInEditor(std::function<void(const services::DebugLocation&)> show) { m_showInEditor = std::move(show); }

    Expected<void> mount(uihost::UiHost& host) override;
    Expected<void> layout(uihost::UiHost& host, const gui::ComponentSnapshot& tree, std::vector<gui::LayoutNode>& out) override;
    Expected<void> paint(uihost::UiHost& host, const gui::LayoutFrame& frame, uihost::PaintList& out) override;

    struct Row {
        enum class Kind : u8 { Header, Paused, Frame, Local, Watch, Breakpoint, Log, Result, Hint };
        Kind kind = Kind::Hint;
        usize index = 0; // Frame · Watch · Breakpoint 의 차례
        std::string text;
        u8 tone = 0; // 0 보통 · 1 흐림 · 2 강조 · 3 경고 · 4 오류 · 5 성공
    };
    [[nodiscard]] const std::vector<Row>& rows() const noexcept { return m_rows; }
    [[nodiscard]] std::string status() const;
    [[nodiscard]] const std::string& message() const noexcept { return m_message; }
    [[nodiscard]] const std::vector<services::RecordingEntry>& recordings() const noexcept { return m_recordings; }
    [[nodiscard]] usize recordingIndex() const noexcept { return m_recording; }
    [[nodiscard]] usize frame() const noexcept { return m_frame; }
    [[nodiscard]] std::optional<usize> selectedRow() const noexcept { return m_selRow; }

    enum class Part : u8 {
        Prev, Next, Open, Rescan, Start, Continue, Over, Into, Out, Stop, Restart, Show, AddWatch, Remove, SetBreakpoint, // 단추
        List, Tick, Watch, BpPack, BpFile, BpLine, BpLog
    };
    [[nodiscard]] gui::ComponentHandle handle(Part p) const noexcept;
    [[nodiscard]] bool enabled(Part p) const noexcept;
    [[nodiscard]] std::optional<gui::LayoutRect> rowBounds(usize row) const;

private:
    void rescan();
    void rebuild();
    void applyEnabled();
    void act(Part p);
    void clickRow(usize row);
    gui::EventReply listEvent(const gui::RoutedEvent& ev);

    const services::StudioTheme& m_theme;
    TextField m_tick, m_watch, m_bpPack, m_bpFile, m_bpLine, m_bpLog;
    services::ScriptDebugService* m_service = nullptr;
    std::filesystem::path m_savesRoot, m_contentRoot;
    std::function<void(const services::DebugLocation&)> m_showInEditor;
    std::vector<services::RecordingEntry> m_recordings;
    bool m_scanned = false;
    usize m_recording = 0;
    std::string m_message;
    std::optional<script::DebugSnapshot> m_snap;
    usize m_frame = 0;
    u64 m_frameStop = 0;
    usize m_frameWatchKey = static_cast<usize>(-1);
    std::vector<script::vm::WatchResult> m_frameWatches;
    std::vector<Row> m_rows;
    std::vector<gui::ListItemKey> m_keys;
    std::optional<usize> m_selRow;
    uihost::UiHost* m_host = nullptr;
    gui::ComponentHandle m_root, m_top, m_name, m_bar, m_bottom, m_bpRow, m_listNode, m_status, m_messageNode;
    std::array<gui::ComponentHandle, 22> m_parts{};
    std::array<std::unique_ptr<gui::Button>, 15> m_buttons; // Prev ~ SetBreakpoint
    gui::ListView m_list;
    gui::LayoutRect m_listBounds;
};

} // namespace sbx::editor::gui
