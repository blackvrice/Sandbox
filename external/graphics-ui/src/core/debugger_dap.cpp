#include <graphics-ui/core/debugger_dap.hpp>

#include <algorithm>
#include <charconv>
#include <new>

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
            if ((bytes[i + 1] & 0xC0u) != 0x80u) return false;
            i += 2;
            continue;
        }
        if (b0 >= 0xE0u && b0 <= 0xEFu) {
            if (i + 2 >= n) return false;
            const unsigned char b1 = bytes[i + 1];
            const unsigned char b2 = bytes[i + 2];
            if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u) return false;
            if (b0 == 0xE0u && b1 < 0xA0u) return false;
            if (b0 == 0xEDu && b1 >= 0xA0u) return false;
            i += 3;
            continue;
        }
        if (b0 >= 0xF0u && b0 <= 0xF4u) {
            if (i + 3 >= n) return false;
            const unsigned char b1 = bytes[i + 1];
            const unsigned char b2 = bytes[i + 2];
            const unsigned char b3 = bytes[i + 3];
            if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u || (b3 & 0xC0u) != 0x80u) return false;
            if (b0 == 0xF0u && b1 < 0x90u) return false;
            if (b0 == 0xF4u && b1 > 0x8Fu) return false;
            i += 4;
            continue;
        }
        return false;
    }
    return true;
}

bool isBlank(std::string_view text) noexcept {
    for (const char c : text) {
        if (c != ' ' && c != '\t' && c != '\r' && c != '\n') return false;
    }
    return true;
}

std::string_view trimAscii(std::string_view s) noexcept {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) s.remove_suffix(1);
    return s;
}

bool iequalsAscii(std::string_view a, std::string_view b) noexcept {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        const char ca = (a[i] >= 'A' && a[i] <= 'Z') ? static_cast<char>(a[i] - 'A' + 'a') : a[i];
        const char cb = (b[i] >= 'A' && b[i] <= 'Z') ? static_cast<char>(b[i] - 'A' + 'a') : b[i];
        if (ca != cb) return false;
    }
    return true;
}

} // namespace

std::string encodeDapFrame(std::string_view json_payload) {
    std::string out = "Content-Length: " + std::to_string(json_payload.size()) + "\r\n\r\n";
    out.append(json_payload);
    return out;
}

Result<std::vector<std::string>> DapFrameDecoder::feed(std::string_view chunk) {
    if (buffer_.size() + chunk.size() > max_frame_bytes * 2u) {
        return std::unexpected(ErrorCode::limit_exceeded);
    }

    std::string staged = buffer_;
    staged.append(chunk);

    std::vector<std::string> frames;
    std::size_t cursor = 0;
    while (cursor < staged.size()) {
        const std::size_t header_end = staged.find("\r\n\r\n", cursor);
        if (header_end == std::string::npos) {
            if (staged.size() - cursor > 4096u) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
            break;
        }

        const std::string_view headers(staged.data() + cursor, header_end - cursor);
        std::optional<std::size_t> content_length;
        std::size_t line_pos = 0;
        while (line_pos < headers.size()) {
            std::size_t eol = headers.find("\r\n", line_pos);
            if (eol == std::string_view::npos) eol = headers.size();
            const std::string_view line = headers.substr(line_pos, eol - line_pos);
            line_pos = (eol < headers.size()) ? (eol + 2) : headers.size();

            const std::size_t colon = line.find(':');
            if (colon == std::string_view::npos) return std::unexpected(ErrorCode::invalid_argument);
            const std::string_view key = trimAscii(line.substr(0, colon));
            const std::string_view val = trimAscii(line.substr(colon + 1));
            if (iequalsAscii(key, "Content-Length")) {
                std::size_t len = 0;
                const auto parsed = std::from_chars(val.data(), val.data() + val.size(), len);
                if (parsed.ec != std::errc{} || parsed.ptr != val.data() + val.size()) {
                    return std::unexpected(ErrorCode::invalid_argument);
                }
                content_length = len;
            }
        }

        if (!content_length) return std::unexpected(ErrorCode::invalid_argument);
        if (*content_length > max_frame_bytes) return std::unexpected(ErrorCode::limit_exceeded);

        const std::size_t body_start = header_end + 4u;
        if (staged.size() - body_start < *content_length) {
            break;
        }

        frames.emplace_back(staged.data() + body_start, *content_length);
        cursor = body_start + *content_length;
    }

    buffer_.assign(staged.data() + cursor, staged.size() - cursor);
    return frames;
}

void DapFrameDecoder::reset() noexcept {
    buffer_.clear();
}

// --- DebugSessionModel ---

Result<std::unique_ptr<DebugSessionModel>> DebugSessionModel::create() {
    std::unique_ptr<DebugSessionModel> model(new (std::nothrow) DebugSessionModel(std::this_thread::get_id()));
    if (!model) return std::unexpected(ErrorCode::out_of_memory);
    return model;
}

Result<void> DebugSessionModel::checkOwner() const noexcept {
    if (std::this_thread::get_id() != owner_thread_) return std::unexpected(ErrorCode::wrong_thread);
    return {};
}

std::string DebugSessionModel::normalizePath(std::string_view path) {
    std::string out(path);
    std::replace(out.begin(), out.end(), '\\', '/');
    return out;
}

std::string DebugSessionModel::escapeJson(std::string_view text) {
    std::string out;
    out.reserve(text.size() + 8);
    for (const char c : text) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default: out.push_back(c); break;
        }
    }
    return out;
}

void DebugSessionModel::queueRequest(std::string_view command, std::string_view arguments_json) {
    const std::uint64_t seq = next_seq_++;
    std::string payload = "{\"seq\":" + std::to_string(seq) +
                          ",\"type\":\"request\",\"command\":\"" + escapeJson(command) + "\"";
    if (!arguments_json.empty()) {
        payload += ",\"arguments\":";
        payload.append(arguments_json);
    }
    payload += "}";
    outbound_frames_.push_back(encodeDapFrame(payload));
}

Result<std::uint64_t> DebugSessionModel::beginLaunch(
    std::string_view adapter_id,
    std::string_view program_path,
    std::vector<std::string> args) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (adapter_id.empty() || program_path.empty() || !isValidUtf8(adapter_id) || !isValidUtf8(program_path)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    for (const auto& a : args) {
        if (!isValidUtf8(a)) return std::unexpected(ErrorCode::invalid_argument);
    }
    if (summary_.state == DebugSessionState::initializing ||
        summary_.state == DebugSessionState::running ||
        summary_.state == DebugSessionState::paused ||
        summary_.state == DebugSessionState::terminating) {
        return std::unexpected(ErrorCode::busy);
    }

    const std::uint64_t sid = next_session_id_++;
    summary_ = DebugSessionSummary{
        sid,
        DebugSessionState::initializing,
        DebugProcessOwnership::launched_owned,
        std::string(adapter_id),
        normalizePath(program_path),
        0,
        std::nullopt,
        std::nullopt,
        {},
        std::nullopt,
        {},
    };
    call_stack_.clear();
    outbound_frames_.clear();

    queueRequest("initialize", "{\"adapterID\":\"" + escapeJson(adapter_id) + "\",\"linesStartAt1\":true}");
    std::string launch_args = "{\"program\":\"" + escapeJson(summary_.target_label) + "\",\"args\":[";
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (i > 0) launch_args += ",";
        launch_args += "\"" + escapeJson(args[i]) + "\"";
    }
    launch_args += "]}";
    queueRequest("launch", launch_args);
    return sid;
}

Result<std::uint64_t> DebugSessionModel::beginAttach(std::string_view adapter_id, std::uint64_t process_id) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (adapter_id.empty() || process_id == 0 || !isValidUtf8(adapter_id)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (summary_.state == DebugSessionState::initializing ||
        summary_.state == DebugSessionState::running ||
        summary_.state == DebugSessionState::paused ||
        summary_.state == DebugSessionState::terminating) {
        return std::unexpected(ErrorCode::busy);
    }

    const std::uint64_t sid = next_session_id_++;
    summary_ = DebugSessionSummary{
        sid,
        DebugSessionState::initializing,
        DebugProcessOwnership::attached_external,
        std::string(adapter_id),
        "pid:" + std::to_string(process_id),
        0,
        std::nullopt,
        std::nullopt,
        {},
        std::nullopt,
        {},
    };
    call_stack_.clear();
    outbound_frames_.clear();

    queueRequest("initialize", "{\"adapterID\":\"" + escapeJson(adapter_id) + "\",\"linesStartAt1\":true}");
    queueRequest("attach", "{\"processId\":" + std::to_string(process_id) + "}");
    return sid;
}

Result<void> DebugSessionModel::completeInitialize(std::uint64_t session_id) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (session_id == 0 || session_id != summary_.session_id) return std::unexpected(ErrorCode::stale_handle);
    if (summary_.state != DebugSessionState::initializing) return std::unexpected(ErrorCode::closed);

    summary_.state = DebugSessionState::running;
    if (!breakpoints_.empty()) {
        queueRequest("setBreakpoints", "{\"count\":" + std::to_string(breakpoints_.size()) + "}");
    }
    queueRequest("configurationDone", "{}");
    return {};
}

Result<std::uint64_t> DebugSessionModel::addBreakpoint(
    std::string_view file,
    std::size_t line,
    std::string_view condition) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (file.empty() || line == 0 || !isValidUtf8(file) || !isValidUtf8(condition)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const std::string norm = normalizePath(file);
    const auto dup = std::find_if(breakpoints_.begin(), breakpoints_.end(), [&](const DebugBreakpoint& bp) {
        return bp.file == norm && bp.line == line;
    });
    if (dup != breakpoints_.end()) return std::unexpected(ErrorCode::invalid_argument);

    const std::uint64_t id = next_bp_id_++;
    breakpoints_.push_back(DebugBreakpoint{id, norm, line, std::string(condition), true, false, 0});
    return id;
}

Result<void> DebugSessionModel::removeBreakpoint(std::uint64_t bp_id) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    const auto it = std::find_if(breakpoints_.begin(), breakpoints_.end(), [&](const DebugBreakpoint& bp) {
        return bp.id == bp_id;
    });
    if (it == breakpoints_.end()) return std::unexpected(ErrorCode::stale_handle);
    breakpoints_.erase(it);
    return {};
}

Result<void> DebugSessionModel::setBreakpointVerified(
    std::uint64_t session_id,
    std::uint64_t bp_id,
    bool verified,
    std::size_t bound_line) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (session_id == 0 || session_id != summary_.session_id) return std::unexpected(ErrorCode::stale_handle);
    const auto it = std::find_if(breakpoints_.begin(), breakpoints_.end(), [&](const DebugBreakpoint& bp) {
        return bp.id == bp_id;
    });
    if (it == breakpoints_.end()) return std::unexpected(ErrorCode::stale_handle);
    it->verified = verified;
    it->bound_line = verified ? (bound_line > 0 ? bound_line : it->line) : 0;
    return {};
}

Result<std::uint64_t> DebugSessionModel::reportStopped(
    std::uint64_t session_id,
    std::uint64_t thread_id,
    std::string_view reason,
    std::vector<DebugStackFrame> frames) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (session_id == 0 || session_id != summary_.session_id) return std::unexpected(ErrorCode::stale_handle);
    if (summary_.state != DebugSessionState::running && summary_.state != DebugSessionState::paused) {
        return std::unexpected(ErrorCode::closed);
    }
    if (thread_id == 0 || !isValidUtf8(reason)) return std::unexpected(ErrorCode::invalid_argument);
    for (const auto& f : frames) {
        if (!isValidUtf8(f.name) || !isValidUtf8(f.file)) return std::unexpected(ErrorCode::invalid_argument);
    }

    summary_.state = DebugSessionState::paused;
    ++summary_.stop_generation;
    summary_.active_thread_id = thread_id;
    summary_.stop_reason = std::string(reason);
    call_stack_ = std::move(frames);
    summary_.active_frame_id = call_stack_.empty() ? std::nullopt : std::optional<std::uint64_t>{call_stack_.front().id};
    return summary_.stop_generation;
}

Result<void> DebugSessionModel::selectStackFrame(
    std::uint64_t session_id,
    std::uint64_t stop_generation,
    std::uint64_t frame_id) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (session_id == 0 || session_id != summary_.session_id || stop_generation != summary_.stop_generation) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (summary_.state != DebugSessionState::paused) return std::unexpected(ErrorCode::closed);
    const auto it = std::find_if(call_stack_.begin(), call_stack_.end(), [&](const DebugStackFrame& f) {
        return f.id == frame_id;
    });
    if (it == call_stack_.end()) return std::unexpected(ErrorCode::invalid_argument);
    summary_.active_frame_id = frame_id;
    return {};
}

Result<void> DebugSessionModel::requestStep(
    std::uint64_t session_id,
    std::uint64_t stop_generation,
    DebugStepKind kind) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (session_id == 0 || session_id != summary_.session_id || stop_generation != summary_.stop_generation) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (summary_.state != DebugSessionState::paused || !summary_.active_thread_id) {
        return std::unexpected(ErrorCode::closed);
    }

    std::string_view cmd = "continue";
    switch (kind) {
        case DebugStepKind::continue_exec: cmd = "continue"; break;
        case DebugStepKind::step_over: cmd = "next"; break;
        case DebugStepKind::step_in: cmd = "stepIn"; break;
        case DebugStepKind::step_out: cmd = "stepOut"; break;
    }

    queueRequest(cmd, "{\"threadId\":" + std::to_string(*summary_.active_thread_id) + "}");
    summary_.state = DebugSessionState::running;
    ++summary_.stop_generation;
    call_stack_.clear();
    summary_.active_frame_id.reset();
    return {};
}

Result<std::uint64_t> DebugSessionModel::addWatch(std::string_view expression) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (isBlank(expression) || !isValidUtf8(expression)) return std::unexpected(ErrorCode::invalid_argument);
    const std::uint64_t id = next_watch_id_++;
    watches_.push_back(DebugWatchEntry{id, std::string(expression), std::nullopt, std::nullopt, std::nullopt, 0});
    return id;
}

Result<void> DebugSessionModel::removeWatch(std::uint64_t watch_id) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    const auto it = std::find_if(watches_.begin(), watches_.end(), [&](const DebugWatchEntry& w) {
        return w.id == watch_id;
    });
    if (it == watches_.end()) return std::unexpected(ErrorCode::stale_handle);
    watches_.erase(it);
    return {};
}

Result<void> DebugSessionModel::updateWatchValue(
    std::uint64_t session_id,
    std::uint64_t stop_generation,
    std::uint64_t watch_id,
    std::optional<std::string> value,
    std::optional<std::string> type_name,
    std::optional<std::string> error_message) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (session_id == 0 || session_id != summary_.session_id || stop_generation != summary_.stop_generation) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (summary_.state != DebugSessionState::paused) return std::unexpected(ErrorCode::closed);
    if ((value && !isValidUtf8(*value)) || (type_name && !isValidUtf8(*type_name)) ||
        (error_message && !isValidUtf8(*error_message))) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const auto it = std::find_if(watches_.begin(), watches_.end(), [&](const DebugWatchEntry& w) {
        return w.id == watch_id;
    });
    if (it == watches_.end()) return std::unexpected(ErrorCode::stale_handle);
    it->value = std::move(value);
    it->type_name = std::move(type_name);
    it->error_message = std::move(error_message);
    it->evaluated_generation = stop_generation;
    return {};
}

Result<void> DebugSessionModel::requestTerminate(std::uint64_t session_id, bool force_terminate_external) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (session_id == 0 || session_id != summary_.session_id) return std::unexpected(ErrorCode::stale_handle);
    if (summary_.state != DebugSessionState::initializing &&
        summary_.state != DebugSessionState::running &&
        summary_.state != DebugSessionState::paused) {
        return std::unexpected(ErrorCode::closed);
    }

    if (summary_.ownership == DebugProcessOwnership::launched_owned) {
        queueRequest("terminate", "{\"restart\":false}");
    } else {
        queueRequest(
            "disconnect",
            std::string("{\"terminateDebuggee\":") + (force_terminate_external ? "true}" : "false}"));
    }
    summary_.state = DebugSessionState::terminating;
    return {};
}

Result<DebugSessionSummary> DebugSessionModel::finishSession(
    std::uint64_t session_id,
    std::optional<std::int32_t> exit_code,
    std::string_view error_detail) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (session_id == 0 || session_id != summary_.session_id) return std::unexpected(ErrorCode::stale_handle);
    if (!isValidUtf8(error_detail)) return std::unexpected(ErrorCode::invalid_argument);
    if (summary_.state == DebugSessionState::terminated || summary_.state == DebugSessionState::failed) {
        return std::unexpected(ErrorCode::closed);
    }

    call_stack_.clear();
    summary_.active_frame_id.reset();
    summary_.exit_code = exit_code;
    summary_.error_detail = std::string(error_detail);
    summary_.state = error_detail.empty() ? DebugSessionState::terminated : DebugSessionState::failed;
    return summary_;
}

Result<std::vector<std::string>> DebugSessionModel::takeOutboundFrames(std::uint64_t session_id) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (session_id == 0 || session_id != summary_.session_id) return std::unexpected(ErrorCode::stale_handle);
    std::vector<std::string> out = std::move(outbound_frames_);
    outbound_frames_.clear();
    return out;
}

} // namespace graphics_ui::core
