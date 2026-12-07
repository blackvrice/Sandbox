#pragma once

#include <graphics-ui/core/command_bars.hpp>
#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/docking.hpp>
#include <graphics-ui/core/splitter_tabs.hpp>
#include <graphics-ui/core/text_document.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <vector>

namespace graphics_ui::core {

/// IDE 셸의 최상위 화면 모드.
enum class IdeShellMode : std::uint8_t {
    start_screen,
    workspace,
};

/// IDE 프로젝트 파일의 논리 언어 분류.
enum class IdeDocumentLanguage : std::uint8_t {
    plain_text,
    cpp,
    gxml,
    gcss,
    cmake,
    json,
};

/// 프로젝트 탐색기 항목.
struct IdeFileEntry {
    std::string path;
    bool is_directory{false};
    IdeDocumentLanguage language{IdeDocumentLanguage::plain_text};

    bool operator==(const IdeFileEntry&) const = default;
};

/// 최근 프로젝트 기록 항목.
struct IdeRecentProject {
    std::string name;
    std::string root_path;

    bool operator==(const IdeRecentProject&) const = default;
};

/// 열기/생성할 IDE 프로젝트 사양.
struct IdeProjectSpec {
    std::string name;
    std::string root_path;
    std::vector<IdeFileEntry> files;
};

/// 열린 문서 탭 요약 정보.
struct IdeOpenDocumentInfo {
    TabId tab_id{};
    std::string path;
    IdeDocumentLanguage language{IdeDocumentLanguage::plain_text};
    std::uint64_t revision{};
    std::uint64_t saved_revision{};
    bool dirty{false};

    bool operator==(const IdeOpenDocumentInfo&) const = default;
};

/// 미저장 문서가 존재할 때 닫기/종료 가드가 반환하는 결과.
struct IdeCloseDecision {
    bool allowed{false};
    std::vector<TabId> unsaved_tabs;

    bool operator==(const IdeCloseDecision&) const = default;
};

/// OS·GPU 독립 Native IDE MVP Shell 및 프로젝트/문서 탭/저장·종료 가드 모델.
class IdeWorkspaceShell {
public:
    using SaveWriter = std::function<Result<void>(std::string_view path, std::string_view utf8_content)>;

    static constexpr std::size_t max_recent_projects = 16;
    static constexpr std::size_t max_open_documents = 256;

    [[nodiscard]] static Result<std::unique_ptr<IdeWorkspaceShell>> create();

    IdeWorkspaceShell(const IdeWorkspaceShell&) = delete;
    IdeWorkspaceShell& operator=(const IdeWorkspaceShell&) = delete;
    ~IdeWorkspaceShell() = default;

    [[nodiscard]] IdeShellMode mode() const noexcept { return mode_; }
    [[nodiscard]] const std::optional<IdeRecentProject>& activeProject() const noexcept { return active_project_; }
    [[nodiscard]] const std::vector<IdeRecentProject>& recentProjects() const noexcept { return recent_projects_; }
    [[nodiscard]] const std::vector<IdeFileEntry>& projectFiles() const noexcept { return project_files_; }

    /// 프로젝트를 열고 워크스페이스 모드로 전환한다(기존 미저장 문서가 있으면 force=false일 때 거부).
    [[nodiscard]] Result<IdeCloseDecision> openProject(IdeProjectSpec spec, bool force = false);

    /// 현재 프로젝트를 닫고 시작 화면으로 복귀한다.
    [[nodiscard]] Result<IdeCloseDecision> closeProject(bool force = false);

    /// 프로젝트 탐색기에 파일/폴더 항목을 추가한다.
    [[nodiscard]] Result<void> addProjectFile(IdeFileEntry entry);

    /// UTF-8 문서를 탭으로 연다(이미 열려 있으면 기존 탭을 활성화).
    [[nodiscard]] Result<TabId> openDocument(std::string_view path, std::string_view utf8_content);

    /// 열린 문서에 버전형 편집을 적용하고 dirty 상태를 갱신한다.
    [[nodiscard]] Result<TextDocumentEditResult> editDocument(
        TabId tab_id, std::uint64_t expected_revision, const TextDocumentEdit& edit);

    /// 열린 문서를 호스트 저장 콜백으로 저장한다. 콜백 실패 시 dirty 상태와 문서 내용이 보존된다.
    [[nodiscard]] Result<void> saveDocument(TabId tab_id, const SaveWriter& writer);

    /// 모든 미저장 문서를 순차 저장한다. 하나라도 실패하면 실패한 문서와 이후 문서는 dirty 유지.
    [[nodiscard]] Result<void> saveAll(const SaveWriter& writer);

    /// 단일 문서 탭 닫기 요청(미저장 문서이고 force=false면 거부하고 unsaved_tabs 반환).
    [[nodiscard]] Result<IdeCloseDecision> requestCloseDocument(TabId tab_id, bool force = false);

    /// IDE 종료 요청(미저장 문서가 있고 force=false면 거부하고 unsaved_tabs 반환).
    [[nodiscard]] Result<IdeCloseDecision> requestExit(bool force = false);

    /// 활성 문서 탭 전환 및 조회.
    [[nodiscard]] Result<void> activateDocument(TabId tab_id);
    [[nodiscard]] Result<std::optional<TabId>> activeDocument() const noexcept;
    [[nodiscard]] Result<IdeOpenDocumentInfo> documentInfo(TabId tab_id) const;
    [[nodiscard]] Result<std::string> documentText(TabId tab_id) const;
    [[nodiscard]] Result<std::vector<IdeOpenDocumentInfo>> openDocuments() const;

    /// IDE 셸의 도킹 레이아웃·탭 모델·커맨드 레지스트리·상태 표시줄 접근자.
    [[nodiscard]] DockLayout& dockLayout() noexcept { return *dock_; }
    [[nodiscard]] const DockLayout& dockLayout() const noexcept { return *dock_; }
    [[nodiscard]] TabControlModel& tabControl() noexcept { return *tabs_; }
    [[nodiscard]] const TabControlModel& tabControl() const noexcept { return *tabs_; }
    [[nodiscard]] CommandRegistry& commands() noexcept { return *commands_; }
    [[nodiscard]] const CommandRegistry& commands() const noexcept { return *commands_; }
    [[nodiscard]] StatusBarModel& statusBar() noexcept { return *status_bar_; }
    [[nodiscard]] const StatusBarModel& statusBar() const noexcept { return *status_bar_; }

    /// 도킹 레이아웃과 셸 상태를 바이트로 저장/복원한다(손상된 입력은 거부하고 기존 상태 보존).
    [[nodiscard]] Result<std::vector<std::byte>> saveDockState() const;
    [[nodiscard]] Result<void> restoreDockState(std::span<const std::byte> bytes);

    /// 확장자 기반으로 논리 언어 분류를 추론한다.
    [[nodiscard]] static IdeDocumentLanguage inferLanguage(std::string_view path) noexcept;

private:
    struct OpenDocument {
        TabId tab_id{};
        std::string path;
        IdeDocumentLanguage language{IdeDocumentLanguage::plain_text};
        std::unique_ptr<TextDocument> document;
        std::uint64_t saved_revision{};
    };

    IdeWorkspaceShell(
        std::thread::id owner,
        std::unique_ptr<DockLayout> dock,
        std::unique_ptr<TabControlModel> tabs,
        std::unique_ptr<CommandRegistry> commands,
        std::unique_ptr<StatusBarModel> status_bar) noexcept;

    [[nodiscard]] Result<void> checkOwner() const noexcept;
    [[nodiscard]] std::vector<TabId> collectUnsavedTabs() const;
    void recordRecentProject(const IdeRecentProject& project);
    void refreshStatusBar();
    void clearOpenDocuments();

    std::thread::id owner_thread_;
    IdeShellMode mode_{IdeShellMode::start_screen};
    std::uint64_t next_tab_id_{1};
    std::optional<IdeRecentProject> active_project_;
    std::vector<IdeRecentProject> recent_projects_;
    std::vector<IdeFileEntry> project_files_;
    std::vector<OpenDocument> open_docs_;
    std::unique_ptr<DockLayout> dock_;
    std::unique_ptr<TabControlModel> tabs_;
    std::unique_ptr<CommandRegistry> commands_;
    std::unique_ptr<StatusBarModel> status_bar_;
};

} // namespace graphics_ui::core
