#include <graphics-ui/core/terminal_git.hpp>

#include <algorithm>
#include <charconv>
#include <new>
#include <unordered_set>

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
            if (i + 1 >= n) return false;
            const unsigned char b1 = bytes[i + 1];
            if ((b1 & 0xC0u) != 0x80u) return false;
            i += 2;
            continue;
        }
        if (b0 >= 0xE0u && b0 <= 0xEFu) {
            if (i + 2 >= n) return false;
            const unsigned char b1 = bytes[i + 1];
            const unsigned char b2 = bytes[i + 2];
            if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u) return false;
            if (b0 == 0xE0u && b1 < 0xA0u) return false; // overlong
            if (b0 == 0xEDu && b1 >= 0xA0u) return false; // UTF-16 surrogate
            i += 3;
            continue;
        }
        if (b0 >= 0xF0u && b0 <= 0xF4u) {
            if (i + 3 >= n) return false;
            const unsigned char b1 = bytes[i + 1];
            const unsigned char b2 = bytes[i + 2];
            const unsigned char b3 = bytes[i + 3];
            if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u || (b3 & 0xC0u) != 0x80u) return false;
            if (b0 == 0xF0u && b1 < 0x90u) return false; // overlong
            if (b0 == 0xF4u && b1 > 0x8Fu) return false; // > U+10FFFF
            i += 4;
            continue;
        }
        return false;
    }
    return true;
}

bool isBlank(std::string_view text) noexcept {
    for (const char ch : text) {
        if (ch != ' ' && ch != '\t' && ch != '\r' && ch != '\n') return false;
    }
    return true;
}

std::optional<GitFileCode> parseGitCodeChar(char c) noexcept {
    switch (c) {
        case ' ': return GitFileCode::unmodified;
        case 'M': return GitFileCode::modified;
        case 'T': return GitFileCode::modified;
        case 'A': return GitFileCode::added;
        case 'D': return GitFileCode::deleted;
        case 'R': return GitFileCode::renamed;
        case 'C': return GitFileCode::copied;
        case 'U': return GitFileCode::unmerged;
        case '?': return GitFileCode::untracked;
        case '!': return GitFileCode::ignored;
        default: return std::nullopt;
    }
}

bool isUnmergedPair(char x, char y) noexcept {
    return (x == 'D' && y == 'D') || (x == 'A' && y == 'U') || (x == 'U' && y == 'D') ||
           (x == 'U' && y == 'A') || (x == 'D' && y == 'U') || (x == 'A' && y == 'A') ||
           (x == 'U' && y == 'U');
}

bool parseSizeT(std::string_view text, std::size_t& out) noexcept {
    if (text.empty()) return false;
    std::size_t value = 0;
    const auto res = std::from_chars(text.data(), text.data() + text.size(), value);
    if (res.ec != std::errc{} || res.ptr != text.data() + text.size()) return false;
    out = value;
    return true;
}

bool parseHunkStart(std::string_view header, std::size_t& old_start, std::size_t& new_start) noexcept {
    // 형식: @@ -old_start[,old_count] +new_start[,new_count] @@ ...
    const std::size_t minus_pos = header.find('-');
    if (minus_pos == std::string_view::npos) return false;
    const std::size_t plus_pos = header.find('+', minus_pos + 1);
    if (plus_pos == std::string_view::npos) return false;

    auto extract_num = [](std::string_view s, std::size_t start) -> std::optional<std::size_t> {
        std::size_t end = start;
        while (end < s.size() && s[end] >= '0' && s[end] <= '9') ++end;
        std::size_t v = 0;
        if (!parseSizeT(s.substr(start, end - start), v)) return std::nullopt;
        return v;
    };

    const auto o = extract_num(header, minus_pos + 1);
    const auto n = extract_num(header, plus_pos + 1);
    if (!o || !n) return false;
    old_start = *o;
    new_start = *n;
    return true;
}

} // namespace

// --- TerminalSessionModel ---

Result<std::unique_ptr<TerminalSessionModel>> TerminalSessionModel::create() {
    std::unique_ptr<TerminalSessionModel> model(new (std::nothrow) TerminalSessionModel(std::this_thread::get_id()));
    if (!model) return std::unexpected(ErrorCode::out_of_memory);
    return model;
}

Result<void> TerminalSessionModel::checkOwner() const noexcept {
    if (std::this_thread::get_id() != owner_thread_) return std::unexpected(ErrorCode::wrong_thread);
    return {};
}

void TerminalSessionModel::pushLine(TerminalStream stream, std::string text) {
    if (lines_.size() >= max_scrollback_lines) {
        const std::size_t drop = (lines_.size() - max_scrollback_lines) + 1;
        lines_.erase(lines_.begin(), lines_.begin() + static_cast<std::ptrdiff_t>(drop));
    }
    lines_.push_back(TerminalLine{next_sequence_++, stream, std::move(text)});
}

void TerminalSessionModel::flushPendingStreams() {
    if (!pending_stdout_.empty()) {
        pushLine(TerminalStream::stdout_stream, std::move(pending_stdout_));
        pending_stdout_.clear();
    }
    if (!pending_stderr_.empty()) {
        pushLine(TerminalStream::stderr_stream, std::move(pending_stderr_));
        pending_stderr_.clear();
    }
}

Result<std::uint64_t> TerminalSessionModel::startSession(
    std::string_view title,
    std::string_view command,
    std::string_view working_dir) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (command.empty() || !isValidUtf8(title) || !isValidUtf8(command) || !isValidUtf8(working_dir)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (summary_.state == TerminalState::running || summary_.state == TerminalState::closing) {
        return std::unexpected(ErrorCode::busy);
    }

    const std::uint64_t id = next_session_id_++;
    summary_ = TerminalSessionSummary{
        id,
        TerminalState::running,
        title.empty() ? std::string(command) : std::string(title),
        std::string(command),
        std::string(working_dir),
        std::nullopt,
        false,
        {},
    };
    pending_stdout_.clear();
    pending_stderr_.clear();
    pending_inputs_.clear();
    return id;
}

Result<void> TerminalSessionModel::reportToolMissing(std::uint64_t session_id, std::string_view detail) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (!isValidUtf8(detail)) return std::unexpected(ErrorCode::invalid_argument);
    if (session_id == 0 || session_id != summary_.session_id) return std::unexpected(ErrorCode::stale_handle);
    if (summary_.state != TerminalState::running && summary_.state != TerminalState::closing) {
        return std::unexpected(ErrorCode::closed);
    }

    flushPendingStreams();
    summary_.state = TerminalState::failed;
    summary_.tool_missing = true;
    summary_.error_detail = std::string(detail);
    pending_inputs_.clear();
    if (!detail.empty()) {
        pushLine(TerminalStream::system, std::string(detail));
    }
    return {};
}

Result<void> TerminalSessionModel::appendOutput(
    std::uint64_t session_id,
    TerminalStream stream,
    std::string_view utf8_chunk) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (!isValidUtf8(utf8_chunk)) return std::unexpected(ErrorCode::invalid_argument);
    if (session_id == 0 || session_id != summary_.session_id) return std::unexpected(ErrorCode::stale_handle);
    if (summary_.state != TerminalState::running && summary_.state != TerminalState::closing) {
        return std::unexpected(ErrorCode::closed);
    }
    if (utf8_chunk.empty()) return {};

    if (stream == TerminalStream::system || stream == TerminalStream::stdin_echo) {
        pushLine(stream, std::string(utf8_chunk));
        return {};
    }

    std::string& pending = (stream == TerminalStream::stderr_stream) ? pending_stderr_ : pending_stdout_;
    std::size_t pos = 0;
    while (pos < utf8_chunk.size()) {
        const std::size_t nl = utf8_chunk.find('\n', pos);
        if (nl == std::string_view::npos) {
            pending.append(utf8_chunk.substr(pos));
            break;
        }
        std::string_view part = utf8_chunk.substr(pos, nl - pos);
        if (!part.empty() && part.back() == '\r') {
            part.remove_suffix(1);
        }
        pending.append(part);
        if (!pending.empty() && pending.back() == '\r') {
            pending.pop_back();
        }
        pushLine(stream, std::move(pending));
        pending.clear();
        pos = nl + 1;
    }
    return {};
}

Result<void> TerminalSessionModel::enqueueInput(
    std::uint64_t session_id,
    std::string_view utf8_input,
    bool echo_to_output) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (!isValidUtf8(utf8_input)) return std::unexpected(ErrorCode::invalid_argument);
    if (session_id == 0 || session_id != summary_.session_id) return std::unexpected(ErrorCode::stale_handle);
    if (summary_.state != TerminalState::running) return std::unexpected(ErrorCode::closed);
    if (pending_inputs_.size() >= max_pending_inputs) return std::unexpected(ErrorCode::queue_full);

    pending_inputs_.emplace_back(utf8_input);
    if (echo_to_output) {
        std::string_view echoed = utf8_input;
        while (!echoed.empty() && (echoed.back() == '\n' || echoed.back() == '\r')) {
            echoed.remove_suffix(1);
        }
        pushLine(TerminalStream::stdin_echo, std::string(echoed));
    }
    return {};
}

Result<std::vector<std::string>> TerminalSessionModel::takePendingInputs(std::uint64_t session_id) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (session_id == 0 || session_id != summary_.session_id) return std::unexpected(ErrorCode::stale_handle);
    std::vector<std::string> out = std::move(pending_inputs_);
    pending_inputs_.clear();
    return out;
}

Result<void> TerminalSessionModel::requestCancel(std::uint64_t session_id) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (session_id == 0 || session_id != summary_.session_id) return std::unexpected(ErrorCode::stale_handle);
    if (summary_.state != TerminalState::running && summary_.state != TerminalState::closing) {
        return std::unexpected(ErrorCode::closed);
    }
    summary_.state = TerminalState::closing;
    return {};
}

Result<TerminalSessionSummary> TerminalSessionModel::finishSession(std::uint64_t session_id, std::int32_t exit_code) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (session_id == 0 || session_id != summary_.session_id) return std::unexpected(ErrorCode::stale_handle);
    if (summary_.state != TerminalState::running && summary_.state != TerminalState::closing) {
        return std::unexpected(ErrorCode::closed);
    }

    flushPendingStreams();
    pending_inputs_.clear();
    summary_.state = TerminalState::exited;
    summary_.exit_code = exit_code;
    return summary_;
}

Result<void> TerminalSessionModel::clearScrollback() {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    lines_.clear();
    return {};
}

// --- GitWorkspaceModel ---

Result<std::unique_ptr<GitWorkspaceModel>> GitWorkspaceModel::create() {
    std::unique_ptr<GitWorkspaceModel> model(new (std::nothrow) GitWorkspaceModel(std::this_thread::get_id()));
    if (!model) return std::unexpected(ErrorCode::out_of_memory);
    return model;
}

Result<void> GitWorkspaceModel::checkOwner() const noexcept {
    if (std::this_thread::get_id() != owner_thread_) return std::unexpected(ErrorCode::wrong_thread);
    return {};
}

Result<void> GitWorkspaceModel::validateMutationPreconditions(std::uint64_t expected_revision) const noexcept {
    if (!tool_available_) return std::unexpected(ErrorCode::evaluation_failed);
    if (pending_proposal_.has_value()) return std::unexpected(ErrorCode::busy);
    if (expected_revision != status_revision_) return std::unexpected(ErrorCode::stale_handle);
    return {};
}

Result<void> GitWorkspaceModel::setToolAvailable(bool available, std::string_view info_or_error) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (!isValidUtf8(info_or_error)) return std::unexpected(ErrorCode::invalid_argument);
    tool_available_ = available;
    tool_info_ = std::string(info_or_error);
    return {};
}

Result<std::uint64_t> GitWorkspaceModel::loadStatusPorcelain(
    std::string_view branch_name,
    std::string_view porcelain_v1_output) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (!isValidUtf8(branch_name) || !isValidUtf8(porcelain_v1_output)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    std::vector<GitStatusEntry> parsed;
    std::size_t pos = 0;
    while (pos < porcelain_v1_output.size()) {
        std::size_t nl = porcelain_v1_output.find('\n', pos);
        if (nl == std::string_view::npos) nl = porcelain_v1_output.size();
        std::string_view line = porcelain_v1_output.substr(pos, nl - pos);
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        pos = (nl < porcelain_v1_output.size()) ? (nl + 1) : porcelain_v1_output.size();

        if (line.empty()) continue;
        if (line.size() < 4 || line[2] != ' ') {
            return std::unexpected(ErrorCode::invalid_argument);
        }

        const char x = line[0];
        const char y = line[1];
        const auto x_code = parseGitCodeChar(x);
        const auto y_code = parseGitCodeChar(y);
        if (!x_code || !y_code) {
            return std::unexpected(ErrorCode::invalid_argument);
        }

        std::string_view path_part = line.substr(3);
        if (path_part.empty()) {
            return std::unexpected(ErrorCode::invalid_argument);
        }

        GitStatusEntry entry;
        if (isUnmergedPair(x, y)) {
            entry.index_status = GitFileCode::unmerged;
            entry.worktree_status = GitFileCode::unmerged;
        } else {
            entry.index_status = *x_code;
            entry.worktree_status = *y_code;
        }

        if (entry.index_status == GitFileCode::renamed || entry.index_status == GitFileCode::copied) {
            const std::size_t arrow = path_part.find(" -> ");
            if (arrow != std::string_view::npos && arrow > 0 && arrow + 4 < path_part.size()) {
                entry.orig_path = std::string(path_part.substr(0, arrow));
                entry.path = std::string(path_part.substr(arrow + 4));
            } else {
                entry.path = std::string(path_part);
            }
        } else {
            entry.path = std::string(path_part);
        }

        parsed.push_back(std::move(entry));
    }

    branch_name_ = std::string(branch_name);
    entries_ = std::move(parsed);
    ++status_revision_;
    return status_revision_;
}

Result<void> GitWorkspaceModel::loadUnifiedDiff(std::string_view path, std::string_view unified_diff_text) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (path.empty() || !isValidUtf8(path) || !isValidUtf8(unified_diff_text)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    std::vector<GitDiffLine> parsed;
    std::size_t old_ln = 0;
    std::size_t new_ln = 0;
    bool in_hunk = false;

    std::size_t pos = 0;
    while (pos < unified_diff_text.size()) {
        std::size_t nl = unified_diff_text.find('\n', pos);
        if (nl == std::string_view::npos) nl = unified_diff_text.size();
        std::string_view line = unified_diff_text.substr(pos, nl - pos);
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        pos = (nl < unified_diff_text.size()) ? (nl + 1) : unified_diff_text.size();

        if (line.starts_with("@@")) {
            std::size_t os = 0;
            std::size_t ns = 0;
            if (parseHunkStart(line, os, ns)) {
                old_ln = os;
                new_ln = ns;
                in_hunk = true;
            }
            parsed.push_back(GitDiffLine{GitDiffLineKind::hunk_header, 0, 0, std::string(line)});
        } else if (!in_hunk && (line.starts_with("diff ") || line.starts_with("index ") ||
                                line.starts_with("--- ") || line.starts_with("+++ "))) {
            parsed.push_back(GitDiffLine{GitDiffLineKind::file_header, 0, 0, std::string(line)});
        } else if (in_hunk && !line.empty() && line[0] == '+') {
            parsed.push_back(GitDiffLine{GitDiffLineKind::added, 0, new_ln++, std::string(line.substr(1))});
        } else if (in_hunk && !line.empty() && line[0] == '-') {
            parsed.push_back(GitDiffLine{GitDiffLineKind::removed, old_ln++, 0, std::string(line.substr(1))});
        } else if (in_hunk && !line.empty() && line[0] == ' ') {
            parsed.push_back(GitDiffLine{GitDiffLineKind::context, old_ln++, new_ln++, std::string(line.substr(1))});
        } else {
            parsed.push_back(GitDiffLine{GitDiffLineKind::context, 0, 0, std::string(line)});
        }
    }

    active_diff_path_ = std::string(path);
    active_diff_lines_ = std::move(parsed);
    return {};
}

Result<GitActionProposal> GitWorkspaceModel::proposeStage(
    std::uint64_t expected_revision,
    std::vector<std::string> paths) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (const auto pre = validateMutationPreconditions(expected_revision); !pre) {
        return std::unexpected(pre.error());
    }
    if (paths.empty()) return std::unexpected(ErrorCode::invalid_argument);

    std::unordered_set<std::string> seen;
    for (const auto& p : paths) {
        if (p.empty() || !isValidUtf8(p) || !seen.insert(p).second) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        const auto it = std::find_if(entries_.begin(), entries_.end(), [&](const GitStatusEntry& e) {
            return e.path == p && (e.isUnstaged() || e.isUntracked() || e.isUnmerged());
        });
        if (it == entries_.end()) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
    }

    GitActionProposal proposal{
        next_proposal_id_++,
        status_revision_,
        GitActionKind::stage,
        std::move(paths),
        {},
    };
    pending_proposal_ = proposal;
    return proposal;
}

Result<GitActionProposal> GitWorkspaceModel::proposeUnstage(
    std::uint64_t expected_revision,
    std::vector<std::string> paths) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (const auto pre = validateMutationPreconditions(expected_revision); !pre) {
        return std::unexpected(pre.error());
    }
    if (paths.empty()) return std::unexpected(ErrorCode::invalid_argument);

    std::unordered_set<std::string> seen;
    for (const auto& p : paths) {
        if (p.empty() || !isValidUtf8(p) || !seen.insert(p).second) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        const auto it = std::find_if(entries_.begin(), entries_.end(), [&](const GitStatusEntry& e) {
            return e.path == p && e.isStaged();
        });
        if (it == entries_.end()) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
    }

    GitActionProposal proposal{
        next_proposal_id_++,
        status_revision_,
        GitActionKind::unstage,
        std::move(paths),
        {},
    };
    pending_proposal_ = proposal;
    return proposal;
}

Result<GitActionProposal> GitWorkspaceModel::proposeCommit(
    std::uint64_t expected_revision,
    std::string_view commit_message) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (const auto pre = validateMutationPreconditions(expected_revision); !pre) {
        return std::unexpected(pre.error());
    }
    if (hasConflicts()) return std::unexpected(ErrorCode::evaluation_failed);
    if (isBlank(commit_message) || !isValidUtf8(commit_message)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    std::vector<std::string> staged_paths;
    for (const auto& e : entries_) {
        if (e.isStaged()) staged_paths.push_back(e.path);
    }
    if (staged_paths.empty()) return std::unexpected(ErrorCode::invalid_argument);

    GitActionProposal proposal{
        next_proposal_id_++,
        status_revision_,
        GitActionKind::commit,
        std::move(staged_paths),
        std::string(commit_message),
    };
    pending_proposal_ = proposal;
    return proposal;
}

Result<void> GitWorkspaceModel::confirmAction(
    std::uint64_t proposal_id,
    bool succeeded,
    std::string_view result_summary) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (!isValidUtf8(result_summary)) return std::unexpected(ErrorCode::invalid_argument);
    if (!pending_proposal_ || pending_proposal_->proposal_id != proposal_id) {
        return std::unexpected(ErrorCode::stale_handle);
    }

    pending_proposal_.reset();
    last_action_summary_ = std::string(result_summary);
    if (succeeded) {
        ++mutation_count_;
    }
    return {};
}

Result<void> GitWorkspaceModel::cancelProposal(std::uint64_t proposal_id) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (!pending_proposal_ || pending_proposal_->proposal_id != proposal_id) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    pending_proposal_.reset();
    return {};
}

std::vector<GitStatusEntry> GitWorkspaceModel::stagedEntries() const {
    std::vector<GitStatusEntry> out;
    for (const auto& e : entries_) {
        if (e.isStaged()) out.push_back(e);
    }
    return out;
}

std::vector<GitStatusEntry> GitWorkspaceModel::unstagedEntries() const {
    std::vector<GitStatusEntry> out;
    for (const auto& e : entries_) {
        if (e.isUnstaged()) out.push_back(e);
    }
    return out;
}

std::vector<GitStatusEntry> GitWorkspaceModel::untrackedEntries() const {
    std::vector<GitStatusEntry> out;
    for (const auto& e : entries_) {
        if (e.isUntracked()) out.push_back(e);
    }
    return out;
}

bool GitWorkspaceModel::hasConflicts() const noexcept {
    return std::any_of(entries_.begin(), entries_.end(), [](const GitStatusEntry& e) {
        return e.isUnmerged();
    });
}

} // namespace graphics_ui::core
