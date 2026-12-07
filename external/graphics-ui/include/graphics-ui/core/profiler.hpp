#pragma once

#include <graphics-ui/core/core.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace graphics_ui::core {

/// 프로파일러 캡처 상태.
enum class ProfilerState : std::uint8_t {
    idle,
    capturing,
    stopped,
};

/// 프로파일링 샘플 출처(Provenance) 및 계측 조건.
struct ProfilerProvenance {
    std::string backend_name;
    std::string adapter_name;
    std::string workload_id;
    bool gpu_timestamps_supported{false};
    bool instrumentation_enabled{false};

    bool operator==(const ProfilerProvenance&) const = default;
};

/// 단일 프레임의 CPU·Wait·GPU 타임스탬프 및 메모리 샘플.
/// 미지원/미측정 GPU 또는 프로세스 메모리 필드는 반드시 std::nullopt로 유지한다.
struct ProfilerFrameSample {
    std::uint64_t frame_index{};
    double cpu_layout_us{0.0};
    double cpu_paint_us{0.0};
    double cpu_submit_us{0.0};
    double wait_fence_us{0.0};
    std::optional<double> gpu_pass_us;
    std::optional<double> instrumentation_overhead_us;
    std::uint64_t core_pmr_live_bytes{};
    std::optional<std::uint64_t> process_working_set_bytes;
    std::optional<std::uint64_t> gpu_dedicated_bytes;

    [[nodiscard]] double cpuTotalUs() const noexcept {
        return cpu_layout_us + cpu_paint_us + cpu_submit_us;
    }

    bool operator==(const ProfilerFrameSample&) const = default;
};

/// 백분위수(P50/P95/P99/Max) 통계 요약.
struct ProfilerPercentiles {
    double p50_us{0.0};
    double p95_us{0.0};
    double p99_us{0.0};
    double max_us{0.0};
    std::size_t sample_count{};

    bool operator==(const ProfilerPercentiles&) const = default;
};

/// 프로파일러 집계 보고서.
struct ProfilerAggregateReport {
    ProfilerProvenance provenance;
    std::size_t frame_count{};
    ProfilerPercentiles cpu_total_us;
    ProfilerPercentiles wait_fence_us;
    std::optional<ProfilerPercentiles> gpu_pass_us;
    std::optional<ProfilerPercentiles> instrumentation_overhead_us;
    std::uint64_t peak_core_pmr_bytes{};
    std::optional<std::uint64_t> peak_process_working_set_bytes;
    std::optional<std::uint64_t> peak_gpu_dedicated_bytes;

    bool operator==(const ProfilerAggregateReport&) const = default;
};

/// 프로파일링 OFF 기준선 대비 ON 계측 오버헤드 비교 결과.
struct ProfilerOverheadComparison {
    std::string workload_id;
    double cpu_p50_delta_us{0.0};
    double cpu_p95_delta_us{0.0};
    std::optional<double> cpu_p50_overhead_ratio;

    bool operator==(const ProfilerOverheadComparison&) const = default;
};

/// OS·GPU 비의존 CPU/Wait/GPU/Memory 프로파일러 세션 및 집계 모델.
class ProfilerSessionModel {
public:
    static constexpr std::size_t max_retained_frames = 4096;

    [[nodiscard]] static Result<std::unique_ptr<ProfilerSessionModel>> create();

    ProfilerSessionModel(const ProfilerSessionModel&) = delete;
    ProfilerSessionModel& operator=(const ProfilerSessionModel&) = delete;
    ~ProfilerSessionModel() = default;

    /// 새 프로파일 캡처를 시작한다(이미 캡처 중이면 busy, provenance 누락 시 invalid_argument).
    [[nodiscard]] Result<std::uint64_t> startCapture(ProfilerProvenance provenance);

    /// 프레임 샘플을 기록한다(음수/NaN/Inf 및 미지원 GPU 필드 주입 거부, 오래된 capture_id는 stale_handle).
    [[nodiscard]] Result<void> recordFrame(std::uint64_t capture_id, const ProfilerFrameSample& sample);

    /// 캡처를 종료하고 집계 보고서를 반환한다.
    [[nodiscard]] Result<ProfilerAggregateReport> stopCapture(std::uint64_t capture_id);

    /// 현재 보유 중인 샘플의 집계 보고서를 계산한다.
    [[nodiscard]] Result<ProfilerAggregateReport> computeReport() const;

    /// 동일 workload의 프로파일링 OFF 기준선과 ON 계측 보고서의 오버헤드를 비교한다.
    [[nodiscard]] static Result<ProfilerOverheadComparison> compareOverhead(
        const ProfilerAggregateReport& baseline_off,
        const ProfilerAggregateReport& profiled_on);

    [[nodiscard]] ProfilerState state() const noexcept { return state_; }
    [[nodiscard]] std::uint64_t captureId() const noexcept { return capture_id_; }
    [[nodiscard]] const ProfilerProvenance& provenance() const noexcept { return provenance_; }
    [[nodiscard]] const std::vector<ProfilerFrameSample>& samples() const noexcept { return samples_; }

private:
    explicit ProfilerSessionModel(std::thread::id owner) noexcept : owner_thread_(owner) {}

    [[nodiscard]] Result<void> checkOwner() const noexcept;
    [[nodiscard]] static ProfilerPercentiles calcPercentiles(std::vector<double> values);

    std::thread::id owner_thread_;
    ProfilerState state_{ProfilerState::idle};
    std::uint64_t next_capture_id_{1};
    std::uint64_t capture_id_{0};
    ProfilerProvenance provenance_;
    std::vector<ProfilerFrameSample> samples_;
};

} // namespace graphics_ui::core
