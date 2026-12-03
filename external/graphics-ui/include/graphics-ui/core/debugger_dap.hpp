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

/// 디버그 세션 수명 상태.
enum class DebugSessionState : std::uint8_t {
    idle,
    initializing,
    running,
    paused,
    terminating,
    terminated,
    failed,
};

/// 디버기 프로세스 소유권 구분.
enum class DebugProcessOwnership : std::uint8_t {
    none,
    launched_owned,
    attached_external,
};

/// 실행 제어 스텝 종류.
enum class DebugStepKind : std::uint8_t {
    continue_exec,
    step_over,
    step_in,
    step_out,
};

/// 소스 중단점 사양 및 어댑터 검증 상태.
struct DebugBreakpoint {
    std::uint64_t id{};
    std::string file;
    std::size_t line{};
    std::string condition;
    bool enabled{true};
    bool verified{false};
    std::size_t bound_line{};

    bool operator==(const DebugBreakpoint&) const = default;
};

/// 일시 중지 시점의 콜스택 프레임.
struct DebugStackFrame {
    std::uint64_t id{};
    std::string name;
    std::string file;
    std::size_t line{};
    std::size_t column{};

    bool operator==(const DebugStackFrame&) const = default;
};

/// 워치 표현식 및 현재 스텝 평가 결과.
struct DebugWatchEntry {
    std::uint64_t id{};
    std::string expression;
    std::optional<std::string> value;
    std::optional<std::string> type_name;
    std::optional<std::string> error_message;
    std::uint64_t evaluated_generation{};

    bool operator==(const DebugWatchEntry&) const = default;
};

/// 디버그 세션 요약 스냅샷.
struct DebugSessionSummary {
    std::uint64_t session_id{};
    DebugSessionState state{DebugSessionState::idle};
    DebugProcessOwnership ownership{DebugProcessOwnership::none};
    std::string adapter_id;
    std::string target_label;
    std::uint64_t stop_generation{};
    std::optional<std::uint64_t> active_thread_id;
    std::optional<std::uint64_t> active_frame_id;
    std::string stop_reason;
    std::optional<std::int32_t> exit_code;
    std::string error_detail;

    bool operator==(const DebugSessionSummary&) const = default;
};

/// DAP Content-Length 프레임을 인코딩한다.
[[nodiscard]] std::string encodeDapFrame(std::string_view json_payload);

/// DAP Content-Length 스트리밍 디코더.
class DapFrameDecoder {
public:
    static constexpr std::size_t max_frame_bytes = 4u * 1024u * 1024u;

    /// 수신 바이트 청크를 공급하고 완성된 JSON 페이로드 목록을 반환한다.
    [[nodiscard]] Result<std::vector<std::string>> feed(std::string_view chunk);
    void reset() noexcept;
    [[nodiscard]] std::size_t bufferedBytes() const noexcept { return buffer_.size(); }

private:
    std::string buffer_;
};

/// OS·프로세스 비의존 Debugger/DAP 세션·중단점·콜스택·워치·소유권 모델.
class DebugSessionModel {
public:
    [[nodiscard]] static Result<std::unique_ptr<DebugSessionModel>> create();

    DebugSessionModel(const DebugSessionModel&) = delete;
    DebugSessionModel& operator=(const DebugSessionModel&) = delete;
    ~DebugSessionModel() = default;

    /// 명시적 실행(launch) 세션을 시작한다(launched_owned 소유권).
    [[nodiscard]] Result<std::uint64_t> beginLaunch(
        std::string_view adapter_id,
        std::string_view program_path,
        std::vector<std::string> args = {});

    /// 외부 프로세스 attach 세션을 시작한다(attached_external 소유권).
    [[nodiscard]] Result<std::uint64_t> beginAttach(
        std::string_view adapter_id,
        std::uint64_t process_id);

    /// 어댑터 initialize 완료를 반영하고 running 상태로 전환한다.
    [[nodiscard]] Result<void> completeInitialize(std::uint64_t session_id);

    /// 중단점을 추가/제거/검증 갱신한다.
    [[nodiscard]] Result<std::uint64_t> addBreakpoint(
        std::string_view file,
        std::size_t line,
        std::string_view condition = {});
    [[nodiscard]] Result<void> removeBreakpoint(std::uint64_t bp_id);
    [[nodiscard]] Result<void> setBreakpointVerified(
        std::uint64_t session_id,
        std::uint64_t bp_id,
        bool verified,
        std::size_t bound_line);

    /// 스레드 중지(breakpoint/step/exception 등) 및 콜스택을 반영한다.
    [[nodiscard]] Result<std::uint64_t> reportStopped(
        std::uint64_t session_id,
        std::uint64_t thread_id,
        std::string_view reason,
        std::vector<DebugStackFrame> frames);

    /// 일시 중지된 스텝에서 활성 스택 프레임을 선택한다.
    [[nodiscard]] Result<void> selectStackFrame(
        std::uint64_t session_id,
        std::uint64_t stop_generation,
        std::uint64_t frame_id);

    /// 일시 중지 상태에서 계속/스텝 요청을 큐잉하고 running으로 전이한다.
    [[nodiscard]] Result<void> requestStep(
        std::uint64_t session_id,
        std::uint64_t stop_generation,
        DebugStepKind kind);

    /// 워치 표현식 추가/제거 및 스텝 세대 검증 기반 평가 결과 갱신.
    [[nodiscard]] Result<std::uint64_t> addWatch(std::string_view expression);
    [[nodiscard]] Result<void> removeWatch(std::uint64_t watch_id);
    [[nodiscard]] Result<void> updateWatchValue(
        std::uint64_t session_id,
        std::uint64_t stop_generation,
        std::uint64_t watch_id,
        std::optional<std::string> value,
        std::optional<std::string> type_name,
        std::optional<std::string> error_message = std::nullopt);

    /// 소유권 정책에 따라 terminate 또는 disconnect 요청을 큐잉한다.
    [[nodiscard]] Result<void> requestTerminate(
        std::uint64_t session_id,
        bool force_terminate_external = false);

    /// 세션 종료 또는 실패를 확정한다.
    [[nodiscard]] Result<DebugSessionSummary> finishSession(
        std::uint64_t session_id,
        std::optional<std::int32_t> exit_code,
        std::string_view error_detail = {});

    /// 호스트 DAP 전송 계층으로 보낼 프레이밍된 아웃바운드 요청을 꺼낸다.
    [[nodiscard]] Result<std::vector<std::string>> takeOutboundFrames(std::uint64_t session_id);

    [[nodiscard]] DebugSessionState state() const noexcept { return summary_.state; }
    [[nodiscard]] const DebugSessionSummary& summary() const noexcept { return summary_; }
    [[nodiscard]] const std::vector<DebugBreakpoint>& breakpoints() const noexcept { return breakpoints_; }
    [[nodiscard]] const std::vector<DebugStackFrame>& callStack() const noexcept { return call_stack_; }
    [[nodiscard]] const std::vector<DebugWatchEntry>& watches() const noexcept { return watches_; }

private:
    explicit DebugSessionModel(std::thread::id owner) noexcept : owner_thread_(owner) {}

    [[nodiscard]] Result<void> checkOwner() const noexcept;
    [[nodiscard]] static std::string normalizePath(std::string_view path);
    [[nodiscard]] static std::string escapeJson(std::string_view text);
    void queueRequest(std::string_view command, std::string_view arguments_json);

    std::thread::id owner_thread_;
    std::uint64_t next_session_id_{1};
    std::uint64_t next_seq_{1};
    std::uint64_t next_bp_id_{1};
    std::uint64_t next_watch_id_{1};
    DebugSessionSummary summary_;
    std::vector<DebugBreakpoint> breakpoints_;
    std::vector<DebugStackFrame> call_stack_;
    std::vector<DebugWatchEntry> watches_;
    std::vector<std::string> outbound_frames_;
};

} // namespace graphics_ui::core
