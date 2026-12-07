#pragma once

#include <graphics-ui/core/core.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace graphics_ui::core {

/// 터미널 세션 수명 상태.
enum class TerminalState : std::uint8_t {
    idle,
    running,
    closing,
    exited,
    failed,
};

/// 터미널 출력 스트림 구분.
enum class TerminalStream : std::uint8_t {
    stdout_stream,
    stderr_stream,
    stdin_echo,
    system,
};

/// 터미널 스크롤백 한 줄.
struct TerminalLine {
    std::uint64_t sequence{};
    TerminalStream stream{TerminalStream::stdout_stream};
    std::string text;

    bool operator==(const TerminalLine&) const = default;
};

/// 터미널 세션 요약 스냅샷.
struct TerminalSessionSummary {
    std::uint64_t session_id{};
    TerminalState state{TerminalState::idle};
    std::string title;
    std::string command;
    std::string working_dir;
    std::optional<std::int32_t> exit_code;
    bool tool_missing{false};
    std::string error_detail;

    bool operator==(const TerminalSessionSummary&) const = default;
};

/// OS·프로세스 비의존 터미널 수명·UTF-8 출력/입력·취소/종료 모델.
class TerminalSessionModel {
public:
    static constexpr std::size_t max_scrollback_lines = 16384;
    static constexpr std::size_t max_pending_inputs = 256;

    [[nodiscard]] static Result<std::unique_ptr<TerminalSessionModel>> create();

    TerminalSessionModel(const TerminalSessionModel&) = delete;
    TerminalSessionModel& operator=(const TerminalSessionModel&) = delete;
    ~TerminalSessionModel() = default;

    /// 새 터미널 세션을 시작한다(이미 실행 중이면 busy, 빈 명령 또는 잘못된 UTF-8이면 invalid_argument).
    [[nodiscard]] Result<std::uint64_t> startSession(
        std::string_view title,
        std::string_view command,
        std::string_view working_dir = {});

    /// 셸/도구 부재 오류를 기록하고 세션을 failed 상태로 전환한다.
    [[nodiscard]] Result<void> reportToolMissing(std::uint64_t session_id, std::string_view detail);

    /// UTF-8 출력 청크를 추가한다(줄 경계 분할 지원, 잘못된 UTF-8 거부, 오래된 session_id는 stale_handle).
    [[nodiscard]] Result<void> appendOutput(
        std::uint64_t session_id,
        TerminalStream stream,
        std::string_view utf8_chunk);

    /// 실행 중인 세션에 UTF-8 입력을 적재한다(호스트 어댑터가 takePendingInputs로 소비).
    [[nodiscard]] Result<void> enqueueInput(
        std::uint64_t session_id,
        std::string_view utf8_input,
        bool echo_to_output = true);

    /// 보류 중인 입력 큐를 꺼낸다.
    [[nodiscard]] Result<std::vector<std::string>> takePendingInputs(std::uint64_t session_id);

    /// 실행 취소/종료를 요청한다(running -> closing).
    [[nodiscard]] Result<void> requestCancel(std::uint64_t session_id);

    /// 세션 종료를 확정하고 미완성 출력 줄을 플러시한다.
    [[nodiscard]] Result<TerminalSessionSummary> finishSession(std::uint64_t session_id, std::int32_t exit_code);

    /// 스크롤백 버퍼만 비운다(현재 세션 상태는 보존).
    [[nodiscard]] Result<void> clearScrollback();

    [[nodiscard]] TerminalState state() const noexcept { return summary_.state; }
    [[nodiscard]] const TerminalSessionSummary& summary() const noexcept { return summary_; }
    [[nodiscard]] const std::vector<TerminalLine>& lines() const noexcept { return lines_; }

private:
    explicit TerminalSessionModel(std::thread::id owner) noexcept : owner_thread_(owner) {}

    [[nodiscard]] Result<void> checkOwner() const noexcept;
    void pushLine(TerminalStream stream, std::string text);
    void flushPendingStreams();

    std::thread::id owner_thread_;
    std::uint64_t next_session_id_{1};
    std::uint64_t next_sequence_{1};
    TerminalSessionSummary summary_;
    std::string pending_stdout_;
    std::string pending_stderr_;
    std::vector<TerminalLine> lines_;
    std::vector<std::string> pending_inputs_;
};

/// Git 상태 파일 코드.
enum class GitFileCode : std::uint8_t {
    unmodified,
    modified,
    added,
    deleted,
    renamed,
    copied,
    unmerged,
    untracked,
    ignored,
};

/// git status --porcelain=v1 항목.
struct GitStatusEntry {
    std::string path;
    std::optional<std::string> orig_path;
    GitFileCode index_status{GitFileCode::unmodified};
    GitFileCode worktree_status{GitFileCode::unmodified};

    [[nodiscard]] bool isStaged() const noexcept {
        return index_status != GitFileCode::unmodified &&
               index_status != GitFileCode::untracked &&
               index_status != GitFileCode::ignored;
    }

    [[nodiscard]] bool isUnstaged() const noexcept {
        return worktree_status != GitFileCode::unmodified &&
               worktree_status != GitFileCode::untracked &&
               worktree_status != GitFileCode::ignored;
    }

    [[nodiscard]] bool isUntracked() const noexcept {
        return index_status == GitFileCode::untracked && worktree_status == GitFileCode::untracked;
    }

    [[nodiscard]] bool isUnmerged() const noexcept {
        return index_status == GitFileCode::unmerged || worktree_status == GitFileCode::unmerged;
    }

    bool operator==(const GitStatusEntry&) const = default;
};

/// Unified Diff 줄 종류.
enum class GitDiffLineKind : std::uint8_t {
    file_header,
    hunk_header,
    context,
    added,
    removed,
};

/// Unified Diff 파싱 결과 줄.
struct GitDiffLine {
    GitDiffLineKind kind{GitDiffLineKind::context};
    std::size_t old_line{};
    std::size_t new_line{};
    std::string text;

    bool operator==(const GitDiffLine&) const = default;
};

/// 명시적 UI 확인을 거쳐 실행할 Git 변경 액션 종류.
enum class GitActionKind : std::uint8_t {
    stage,
    unstage,
    commit,
};

/// 호스트가 실제 git 명령으로 수행할 명시적 변경 프로포절.
struct GitActionProposal {
    std::uint64_t proposal_id{};
    std::uint64_t base_revision{};
    GitActionKind kind{GitActionKind::stage};
    std::vector<std::string> paths;
    std::string commit_message;

    bool operator==(const GitActionProposal&) const = default;
};

/// OS·프로세스 비의존 Git 상태·Diff·명시적 Stage/Unstage/Commit 워크플로 모델.
/// 읽기/상태 로드 시 암묵적 Git 변경(silent mutation)을 절대 수행하지 않는다.
class GitWorkspaceModel {
public:
    [[nodiscard]] static Result<std::unique_ptr<GitWorkspaceModel>> create();

    GitWorkspaceModel(const GitWorkspaceModel&) = delete;
    GitWorkspaceModel& operator=(const GitWorkspaceModel&) = delete;
    ~GitWorkspaceModel() = default;

    /// git 도구 가용성과 버전/오류 정보를 설정한다.
    [[nodiscard]] Result<void> setToolAvailable(bool available, std::string_view info_or_error = {});
    [[nodiscard]] bool toolAvailable() const noexcept { return tool_available_; }
    [[nodiscard]] const std::string& toolInfo() const noexcept { return tool_info_; }

    /// git status --porcelain=v1 출력을 원자적으로 파싱·갱신한다(암묵적 변경 없음, 오류 시 이전 상태 보존).
    [[nodiscard]] Result<std::uint64_t> loadStatusPorcelain(
        std::string_view branch_name,
        std::string_view porcelain_v1_output);

    /// 지정 경로의 unified diff 출력을 파싱해 저장한다.
    [[nodiscard]] Result<void> loadUnifiedDiff(std::string_view path, std::string_view unified_diff_text);

    /// 명시적 stage 프로포절을 생성한다(stale revision/도구 부재/미존재 경로 거부).
    [[nodiscard]] Result<GitActionProposal> proposeStage(
        std::uint64_t expected_revision,
        std::vector<std::string> paths);

    /// 명시적 unstage 프로포절을 생성한다(stale revision/도구 부재/미staged 경로 거부).
    [[nodiscard]] Result<GitActionProposal> proposeUnstage(
        std::uint64_t expected_revision,
        std::vector<std::string> paths);

    /// 명시적 commit 프로포절을 생성한다(충돌 존재/staged 없음/빈 메시지 거부).
    [[nodiscard]] Result<GitActionProposal> proposeCommit(
        std::uint64_t expected_revision,
        std::string_view commit_message);

    /// 호스트가 프로포절 실행 결과를 확정한다(오래된 proposal_id는 stale_handle).
    [[nodiscard]] Result<void> confirmAction(
        std::uint64_t proposal_id,
        bool succeeded,
        std::string_view result_summary = {});

    /// 보류 중인 프로포절을 취소한다.
    [[nodiscard]] Result<void> cancelProposal(std::uint64_t proposal_id);

    [[nodiscard]] std::uint64_t statusRevision() const noexcept { return status_revision_; }
    [[nodiscard]] std::uint64_t mutationCount() const noexcept { return mutation_count_; }
    [[nodiscard]] const std::string& branchName() const noexcept { return branch_name_; }
    [[nodiscard]] const std::vector<GitStatusEntry>& entries() const noexcept { return entries_; }
    [[nodiscard]] std::vector<GitStatusEntry> stagedEntries() const;
    [[nodiscard]] std::vector<GitStatusEntry> unstagedEntries() const;
    [[nodiscard]] std::vector<GitStatusEntry> untrackedEntries() const;
    [[nodiscard]] bool hasConflicts() const noexcept;
    [[nodiscard]] const std::string& activeDiffPath() const noexcept { return active_diff_path_; }
    [[nodiscard]] const std::vector<GitDiffLine>& activeDiffLines() const noexcept { return active_diff_lines_; }
    [[nodiscard]] const std::optional<GitActionProposal>& pendingProposal() const noexcept { return pending_proposal_; }
    [[nodiscard]] const std::string& lastActionSummary() const noexcept { return last_action_summary_; }

private:
    explicit GitWorkspaceModel(std::thread::id owner) noexcept : owner_thread_(owner) {}

    [[nodiscard]] Result<void> checkOwner() const noexcept;
    [[nodiscard]] Result<void> validateMutationPreconditions(std::uint64_t expected_revision) const noexcept;

    std::thread::id owner_thread_;
    bool tool_available_{true};
    std::string tool_info_;
    std::uint64_t status_revision_{0};
    std::uint64_t mutation_count_{0};
    std::uint64_t next_proposal_id_{1};
    std::string branch_name_;
    std::vector<GitStatusEntry> entries_;
    std::string active_diff_path_;
    std::vector<GitDiffLine> active_diff_lines_;
    std::optional<GitActionProposal> pending_proposal_;
    std::string last_action_summary_;
};

} // namespace graphics_ui::core
