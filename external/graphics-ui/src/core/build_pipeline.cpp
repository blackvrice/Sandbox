#include <graphics-ui/core/build_pipeline.hpp>

#include <graphics-ui/core/text.hpp>

#include <algorithm>
#include <cctype>
#include <charconv>
#include <unordered_set>

namespace graphics_ui::core {

namespace {

[[nodiscard]] bool parseSize(std::string_view text, std::size_t& out) noexcept {
    if (text.empty()) return false;
    std::size_t value = 0;
    const auto [ptr, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (ec != std::errc{} || ptr != text.data() + text.size()) return false;
    out = value;
    return true;
}

[[nodiscard]] std::string_view trimLeft(std::string_view s) noexcept {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
    return s;
}

[[nodiscard]] std::string_view trimRight(std::string_view s) noexcept {
    while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ' || s.back() == '\t')) {
        s.remove_suffix(1);
    }
    return s;
}

[[nodiscard]] std::optional<BuildDiagnosticSeverity> parseSeverityWord(std::string_view word) noexcept {
    if (word == "error" || word == "fatal error") return BuildDiagnosticSeverity::error;
    if (word == "warning") return BuildDiagnosticSeverity::warning;
    if (word == "note") return BuildDiagnosticSeverity::note;
    return std::nullopt;
}

} // namespace

Result<std::unique_ptr<BuildPipelineModel>> BuildPipelineModel::create() {
    try {
        return std::unique_ptr<BuildPipelineModel>(new BuildPipelineModel(std::this_thread::get_id()));
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<void> BuildPipelineModel::checkOwner() const noexcept {
    if (std::this_thread::get_id() != owner_thread_) return std::unexpected(ErrorCode::wrong_thread);
    return {};
}

std::string BuildPipelineModel::normalizePath(std::string_view path) {
    std::string out;
    out.reserve(path.size());
    for (const char ch : path) out.push_back(ch == '\\' ? '/' : ch);
    while (out.starts_with("./")) out.erase(0, 2);
    return out;
}

std::optional<BuildDiagnostic> BuildPipelineModel::parseDiagnosticLine(std::string_view raw_line) {
    const std::string_view line = trimRight(trimLeft(raw_line));
    if (line.empty()) return std::nullopt;

    // 1) MSVC 형식: path(line[,col]): error|warning|fatal error CODE: message
    if (const auto close_paren = line.find("): "); close_paren != std::string_view::npos) {
        const auto open_paren = line.rfind('(', close_paren);
        if (open_paren != std::string_view::npos && open_paren > 0) {
            const std::string_view file_part = line.substr(0, open_paren);
            const std::string_view loc_part = line.substr(open_paren + 1, close_paren - open_paren - 1);
            std::size_t line_no = 0;
            std::size_t col_no = 0;
            bool loc_ok = false;
            if (const auto comma = loc_part.find(','); comma != std::string_view::npos) {
                loc_ok = parseSize(loc_part.substr(0, comma), line_no) &&
                         parseSize(loc_part.substr(comma + 1), col_no);
            } else {
                loc_ok = parseSize(loc_part, line_no);
            }
            if (loc_ok) {
                const std::string_view rest = trimLeft(line.substr(close_paren + 3));
                const auto colon = rest.find(':');
                if (colon != std::string_view::npos) {
                    const std::string_view sev_code = trimRight(rest.substr(0, colon));
                    const std::string_view msg = trimLeft(rest.substr(colon + 1));
                    std::optional<BuildDiagnosticSeverity> sev;
                    std::string code;
                    if (sev_code.starts_with("fatal error")) {
                        sev = BuildDiagnosticSeverity::error;
                        code = std::string(trimLeft(sev_code.substr(11)));
                    } else if (sev_code.starts_with("error")) {
                        sev = BuildDiagnosticSeverity::error;
                        code = std::string(trimLeft(sev_code.substr(5)));
                    } else if (sev_code.starts_with("warning")) {
                        sev = BuildDiagnosticSeverity::warning;
                        code = std::string(trimLeft(sev_code.substr(7)));
                    } else if (sev_code.starts_with("note")) {
                        sev = BuildDiagnosticSeverity::note;
                        code = std::string(trimLeft(sev_code.substr(4)));
                    }
                    if (sev) {
                        return BuildDiagnostic{
                            normalizePath(file_part),
                            line_no,
                            col_no,
                            *sev,
                            std::move(code),
                            std::string(msg),
                            std::nullopt,
                            std::nullopt,
                        };
                    }
                }
            }
        }
    }

    // 2) GCC/Clang 및 GXML/GCSS 형식:
    //    path:line:col: error|warning|note: message
    //    path:line:col: E_CODE: message
    // Windows 드라이브 문자(예: D:/...)를 고려해 인덱스 2 이후부터 ':' 검색
    const std::size_t search_from = (line.size() > 2 && line[1] == ':') ? 2 : 0;
    const auto c1 = line.find(':', search_from);
    if (c1 == std::string_view::npos || c1 == 0) return std::nullopt;
    const auto c2 = line.find(':', c1 + 1);
    if (c2 == std::string_view::npos) return std::nullopt;

    std::size_t line_no = 0;
    if (!parseSize(line.substr(c1 + 1, c2 - c1 - 1), line_no)) return std::nullopt;

    std::size_t col_no = 0;
    std::size_t after_loc = c2 + 1;
    const auto c3 = line.find(':', c2 + 1);
    if (c3 != std::string_view::npos && parseSize(line.substr(c2 + 1, c3 - c2 - 1), col_no)) {
        after_loc = c3 + 1;
    }

    const std::string_view rest = trimLeft(line.substr(after_loc));
    const auto msg_colon = rest.find(':');
    if (msg_colon == std::string_view::npos) return std::nullopt;

    const std::string_view tag = trimRight(rest.substr(0, msg_colon));
    const std::string_view msg = trimLeft(rest.substr(msg_colon + 1));

    if (const auto sev = parseSeverityWord(tag)) {
        return BuildDiagnostic{
            normalizePath(line.substr(0, c1)),
            line_no,
            col_no,
            *sev,
            {},
            std::string(msg),
            std::nullopt,
            std::nullopt,
        };
    }
    if (tag.starts_with("E_")) {
        return BuildDiagnostic{
            normalizePath(line.substr(0, c1)),
            line_no,
            col_no,
            BuildDiagnosticSeverity::error,
            std::string(tag),
            std::string(msg),
            std::nullopt,
            std::nullopt,
        };
    }
    return std::nullopt;
}

Result<void> BuildPipelineModel::loadPresets(std::vector<BuildPreset> presets) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    if (summary_.state == BuildRunState::running || summary_.state == BuildRunState::cancelling) {
        return std::unexpected(ErrorCode::busy);
    }
    std::unordered_set<std::string_view> names;
    for (const auto& preset : presets) {
        if (preset.name.empty() || !names.insert(preset.name).second) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
    }
    presets_ = std::move(presets);
    if (presets_.empty()) {
        active_preset_.reset();
    } else if (!active_preset_ || !names.contains(*active_preset_)) {
        active_preset_ = presets_.front().name;
    }
    // 프로젝트/프리셋 로드 시 절대 자동 실행하지 않는다.
    return {};
}

Result<void> BuildPipelineModel::selectPreset(std::string_view name) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    if (summary_.state == BuildRunState::running || summary_.state == BuildRunState::cancelling) {
        return std::unexpected(ErrorCode::busy);
    }
    const auto it = std::ranges::find(presets_, name, &BuildPreset::name);
    if (it == presets_.end()) return std::unexpected(ErrorCode::invalid_argument);
    active_preset_ = it->name;
    return {};
}

Result<void> BuildPipelineModel::registerSourceMap(std::vector<BuildSourceMapEntry> entries) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    for (const auto& entry : entries) {
        if (entry.generated_file.empty() || entry.source_file.empty() ||
            entry.generated_line == 0 || entry.source_line == 0) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
    }
    source_map_.clear();
    for (const auto& entry : entries) {
        source_map_[normalizePath(entry.generated_file)][entry.generated_line] = {
            normalizePath(entry.source_file),
            entry.source_line,
        };
    }
    return {};
}

Result<std::uint64_t> BuildPipelineModel::startRun(
    BuildStage stage,
    std::string_view preset_name,
    std::string_view target_name) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    if (summary_.state == BuildRunState::running || summary_.state == BuildRunState::cancelling) {
        return std::unexpected(ErrorCode::busy);
    }
    const auto it = std::ranges::find(presets_, preset_name, &BuildPreset::name);
    if (it == presets_.end()) return std::unexpected(ErrorCode::invalid_argument);

    const std::uint64_t id = next_run_id_++;
    ++run_count_;
    active_preset_ = it->name;
    pending_line_.clear();
    output_lines_.clear();
    diagnostics_.clear();
    summary_ = BuildRunSummary{
        id,
        stage,
        BuildRunState::running,
        it->name,
        std::string(target_name),
        std::nullopt,
        0,
        0,
    };
    return id;
}

void BuildPipelineModel::applySourceMap(BuildDiagnostic& diag) const {
    const auto file_it = source_map_.find(diag.file);
    if (file_it == source_map_.end()) return;
    const auto line_it = file_it->second.find(diag.line);
    if (line_it == file_it->second.end()) return;
    diag.mapped_source_file = line_it->second.first;
    diag.mapped_source_line = line_it->second.second;
}

void BuildPipelineModel::ingestLine(std::string_view line) {
    if (output_lines_.size() >= max_output_lines) {
        output_lines_.erase(output_lines_.begin());
    }
    output_lines_.emplace_back(line);

    if (diagnostics_.size() < max_diagnostics) {
        if (auto diag = parseDiagnosticLine(line)) {
            applySourceMap(*diag);
            if (diag->severity == BuildDiagnosticSeverity::error) ++summary_.error_count;
            else if (diag->severity == BuildDiagnosticSeverity::warning) ++summary_.warning_count;
            diagnostics_.push_back(std::move(*diag));
        }
    }
}

Result<void> BuildPipelineModel::appendOutput(std::uint64_t run_id, std::string_view utf8_chunk) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    if ((summary_.state != BuildRunState::running && summary_.state != BuildRunState::cancelling) ||
        summary_.run_id != run_id) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (!textBoundaries(utf8_chunk).has_value()) return std::unexpected(ErrorCode::invalid_argument);

    pending_line_.append(utf8_chunk);
    std::size_t pos = 0;
    while (true) {
        const auto nl = pending_line_.find('\n', pos);
        if (nl == std::string::npos) break;
        std::string_view line(pending_line_.data() + pos, nl - pos);
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        ingestLine(line);
        pos = nl + 1;
    }
    if (pos > 0) pending_line_.erase(0, pos);
    return {};
}

Result<void> BuildPipelineModel::requestCancel(std::uint64_t run_id) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    if (summary_.run_id != run_id ||
        (summary_.state != BuildRunState::running && summary_.state != BuildRunState::cancelling)) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    summary_.state = BuildRunState::cancelling;
    return {};
}

Result<BuildRunSummary> BuildPipelineModel::finishRun(std::uint64_t run_id, std::int32_t exit_code) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    if (summary_.run_id != run_id ||
        (summary_.state != BuildRunState::running && summary_.state != BuildRunState::cancelling)) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (!pending_line_.empty()) {
        std::string_view tail = pending_line_;
        if (!tail.empty() && tail.back() == '\r') tail.remove_suffix(1);
        ingestLine(tail);
        pending_line_.clear();
    }
    summary_.exit_code = exit_code;
    if (summary_.state == BuildRunState::cancelling) {
        summary_.state = BuildRunState::cancelled;
    } else {
        summary_.state = (exit_code == 0) ? BuildRunState::succeeded : BuildRunState::failed;
    }
    return summary_;
}

} // namespace graphics_ui::core
