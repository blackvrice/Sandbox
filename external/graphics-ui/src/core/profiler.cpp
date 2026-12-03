#include <graphics-ui/core/profiler.hpp>

#include <algorithm>
#include <cmath>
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
            if (i + 1 >= n || (bytes[i + 1] & 0xC0u) != 0x80u) return false;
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

bool isNonNegativeFinite(double v) noexcept {
    return std::isfinite(v) && v >= 0.0;
}

double pickPercentile(const std::vector<double>& sorted, double ratio) noexcept {
    if (sorted.empty()) return 0.0;
    const std::size_t idx = static_cast<std::size_t>(
        std::ceil(ratio * static_cast<double>(sorted.size())));
    const std::size_t clamped = (idx == 0) ? 0 : std::min(idx - 1, sorted.size() - 1);
    return sorted[clamped];
}

} // namespace

Result<std::unique_ptr<ProfilerSessionModel>> ProfilerSessionModel::create() {
    std::unique_ptr<ProfilerSessionModel> model(new (std::nothrow) ProfilerSessionModel(std::this_thread::get_id()));
    if (!model) return std::unexpected(ErrorCode::out_of_memory);
    return model;
}

Result<void> ProfilerSessionModel::checkOwner() const noexcept {
    if (std::this_thread::get_id() != owner_thread_) return std::unexpected(ErrorCode::wrong_thread);
    return {};
}

ProfilerPercentiles ProfilerSessionModel::calcPercentiles(std::vector<double> values) {
    if (values.empty()) return ProfilerPercentiles{};
    std::sort(values.begin(), values.end());
    return ProfilerPercentiles{
        pickPercentile(values, 0.50),
        pickPercentile(values, 0.95),
        pickPercentile(values, 0.99),
        values.back(),
        values.size(),
    };
}

Result<std::uint64_t> ProfilerSessionModel::startCapture(ProfilerProvenance provenance) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (provenance.backend_name.empty() || provenance.workload_id.empty() ||
        !isValidUtf8(provenance.backend_name) || !isValidUtf8(provenance.adapter_name) ||
        !isValidUtf8(provenance.workload_id)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (state_ == ProfilerState::capturing) return std::unexpected(ErrorCode::busy);

    capture_id_ = next_capture_id_++;
    provenance_ = std::move(provenance);
    samples_.clear();
    state_ = ProfilerState::capturing;
    return capture_id_;
}

Result<void> ProfilerSessionModel::recordFrame(std::uint64_t capture_id, const ProfilerFrameSample& sample) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (capture_id == 0 || capture_id != capture_id_) return std::unexpected(ErrorCode::stale_handle);
    if (state_ != ProfilerState::capturing) return std::unexpected(ErrorCode::closed);

    if (!isNonNegativeFinite(sample.cpu_layout_us) || !isNonNegativeFinite(sample.cpu_paint_us) ||
        !isNonNegativeFinite(sample.cpu_submit_us) || !isNonNegativeFinite(sample.wait_fence_us)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (sample.gpu_pass_us.has_value()) {
        if (!provenance_.gpu_timestamps_supported || !isNonNegativeFinite(*sample.gpu_pass_us)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
    }
    if (sample.instrumentation_overhead_us.has_value()) {
        if (!provenance_.instrumentation_enabled || !isNonNegativeFinite(*sample.instrumentation_overhead_us)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
    }

    if (samples_.size() >= max_retained_frames) {
        samples_.erase(samples_.begin());
    }
    samples_.push_back(sample);
    return {};
}

Result<ProfilerAggregateReport> ProfilerSessionModel::stopCapture(std::uint64_t capture_id) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (capture_id == 0 || capture_id != capture_id_) return std::unexpected(ErrorCode::stale_handle);
    if (state_ != ProfilerState::capturing) return std::unexpected(ErrorCode::closed);

    state_ = ProfilerState::stopped;
    return computeReport();
}

Result<ProfilerAggregateReport> ProfilerSessionModel::computeReport() const {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (state_ == ProfilerState::idle) return std::unexpected(ErrorCode::closed);

    std::vector<double> cpu_totals;
    std::vector<double> waits;
    std::vector<double> gpus;
    std::vector<double> overheads;
    cpu_totals.reserve(samples_.size());
    waits.reserve(samples_.size());

    std::uint64_t peak_pmr = 0;
    std::optional<std::uint64_t> peak_ws;
    std::optional<std::uint64_t> peak_gpu_mem;

    for (const auto& s : samples_) {
        cpu_totals.push_back(s.cpuTotalUs());
        waits.push_back(s.wait_fence_us);
        if (s.gpu_pass_us) gpus.push_back(*s.gpu_pass_us);
        if (s.instrumentation_overhead_us) overheads.push_back(*s.instrumentation_overhead_us);
        if (s.core_pmr_live_bytes > peak_pmr) peak_pmr = s.core_pmr_live_bytes;
        if (s.process_working_set_bytes) {
            peak_ws = peak_ws ? std::max(*peak_ws, *s.process_working_set_bytes) : *s.process_working_set_bytes;
        }
        if (s.gpu_dedicated_bytes) {
            peak_gpu_mem = peak_gpu_mem ? std::max(*peak_gpu_mem, *s.gpu_dedicated_bytes) : *s.gpu_dedicated_bytes;
        }
    }

    ProfilerAggregateReport report;
    report.provenance = provenance_;
    report.frame_count = samples_.size();
    report.cpu_total_us = calcPercentiles(std::move(cpu_totals));
    report.wait_fence_us = calcPercentiles(std::move(waits));
    if (!gpus.empty()) {
        report.gpu_pass_us = calcPercentiles(std::move(gpus));
    }
    if (!overheads.empty()) {
        report.instrumentation_overhead_us = calcPercentiles(std::move(overheads));
    }
    report.peak_core_pmr_bytes = peak_pmr;
    report.peak_process_working_set_bytes = peak_ws;
    report.peak_gpu_dedicated_bytes = peak_gpu_mem;
    return report;
}

Result<ProfilerOverheadComparison> ProfilerSessionModel::compareOverhead(
    const ProfilerAggregateReport& baseline_off,
    const ProfilerAggregateReport& profiled_on) {
    if (baseline_off.frame_count == 0 || profiled_on.frame_count == 0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (baseline_off.provenance.workload_id.empty() ||
        baseline_off.provenance.workload_id != profiled_on.provenance.workload_id) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    const double p50_delta = profiled_on.cpu_total_us.p50_us - baseline_off.cpu_total_us.p50_us;
    const double p95_delta = profiled_on.cpu_total_us.p95_us - baseline_off.cpu_total_us.p95_us;
    std::optional<double> ratio;
    if (baseline_off.cpu_total_us.p50_us > 0.0) {
        ratio = p50_delta / baseline_off.cpu_total_us.p50_us;
    }
    return ProfilerOverheadComparison{
        baseline_off.provenance.workload_id,
        p50_delta,
        p95_delta,
        ratio,
    };
}

} // namespace graphics_ui::core
