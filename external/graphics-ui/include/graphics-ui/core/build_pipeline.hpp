#pragma once

#include <graphics-ui/core/core.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <vector>

namespace graphics_ui::core {

/// 빌드 파이프라인 단계.
enum class BuildStage : std::uint8_t {
    configure,
    aot_compile,
    build,
    run,
};

/// 빌드 실행 상태 머신.
enum class BuildRunState : std::uint8_t {
    idle,
    running,
    cancelling,
    succeeded,
    failed,
    cancelled,
};

/// 구조화된 진단 심각도.
enum class BuildDiagnosticSeverity : std::uint8_t {
    note,
    warning,
    error,
};

/// CMake Preset 또는 빌드 구성 사양.
struct BuildPreset {
    std::string name;
    std::string display_name;
    std::string generator;
    std::string binary_dir;
    std::string build_type; // Debug / Release 등.
    bool enable_aot{false};

    bool operator==(const BuildPreset&) const = default;
};

/// 생성된 파일의 줄을 원본 GXML/GCSS 소스로 역매핑하기 위한 항목.
struct BuildSourceMapEntry {
    std::string generated_file;
    std::size_t generated_line{};
    std::string source_file;
    std::size_t source_line{};

    bool operator==(const BuildSourceMapEntry&) const = default;
};

/// 컴파일러(MSVC/GCC/Clang) 또는 GXML/GCSS에서 파싱된 구조화 오류/경고 항목.
struct BuildDiagnostic {
    std::string file;
    std::size_t line{};
    std::size_t column{};
    BuildDiagnosticSeverity severity{BuildDiagnosticSeverity::error};
    std::string code;
    std::string message;
    /// 소스맵에 일치하는 항목이 있을 경우 역매핑된 원본 파일·줄 번호.
    std::optional<std::string> mapped_source_file;
    std::optional<std::size_t> mapped_source_line;

    bool operator==(const BuildDiagnostic&) const = default;
};

/// 현재/최근 빌드 실행 요약 스냅샷.
struct BuildRunSummary {
    std::uint64_t run_id{};
    BuildStage stage{BuildStage::build};
    BuildRunState state{BuildRunState::idle};
    std::string preset_name;
    std::string target_name;
    std::optional<std::int32_t> exit_code;
    std::size_t error_count{};
    std::size_t warning_count{};

    bool operator==(const BuildRunSummary&) const = default;
};

/// OS·프로세스 비의존 CMake Presets/빌드/AOT/실행 상태·Output·Error List 모델.
/// 프리셋 로드 시 절대 자동 실행하지 않으며, 명시적 startRun()으로만 실행을 시작한다.
class BuildPipelineModel {
public:
    static constexpr std::size_t max_output_lines = 16384;
    static constexpr std::size_t max_diagnostics = 4096;

    [[nodiscard]] static Result<std::unique_ptr<BuildPipelineModel>> create();

    BuildPipelineModel(const BuildPipelineModel&) = delete;
    BuildPipelineModel& operator=(const BuildPipelineModel&) = delete;
    ~BuildPipelineModel() = default;

    /// 프리셋 목록을 로드한다(자동 실행 없음; idle 상태 유지).
    [[nodiscard]] Result<void> loadPresets(std::vector<BuildPreset> presets);
    [[nodiscard]] const std::vector<BuildPreset>& presets() const noexcept { return presets_; }
    [[nodiscard]] const std::optional<std::string>& activePreset() const noexcept { return active_preset_; }
    [[nodiscard]] Result<void> selectPreset(std::string_view name);

    /// 생성된 파일 -> 원본 GXML/GCSS 소스맵 엔트리를 등록한다.
    [[nodiscard]] Result<void> registerSourceMap(std::vector<BuildSourceMapEntry> entries);

    /// 명시적 실행 시작(이미 실행 중이면 busy, 미등록 프리셋이면 invalid_argument).
    [[nodiscard]] Result<std::uint64_t> startRun(
        BuildStage stage,
        std::string_view preset_name,
        std::string_view target_name = {});

    /// 실행 중 Output 청크를 추가하고 진단 라인을 구조화 파싱한다(오래된 run_id는 stale_handle).
    [[nodiscard]] Result<void> appendOutput(std::uint64_t run_id, std::string_view utf8_chunk);

    /// 실행 취소 요청(running -> cancelling).
    [[nodiscard]] Result<void> requestCancel(std::uint64_t run_id);

    /// 실행 종료 확정(cancelling이면 cancelled, 아니면 exit_code==0 기준 succeeded/failed).
    [[nodiscard]] Result<BuildRunSummary> finishRun(std::uint64_t run_id, std::int32_t exit_code);

    [[nodiscard]] BuildRunState state() const noexcept { return summary_.state; }
    [[nodiscard]] std::uint64_t runCount() const noexcept { return run_count_; }
    [[nodiscard]] const BuildRunSummary& summary() const noexcept { return summary_; }
    [[nodiscard]] const std::vector<std::string>& outputLines() const noexcept { return output_lines_; }
    [[nodiscard]] const std::vector<BuildDiagnostic>& diagnostics() const noexcept { return diagnostics_; }

    /// 단일 컴파일러/GXML 출력 라인을 구조화된 진단으로 파싱한다(진단 라인이 아니면 nullopt).
    [[nodiscard]] static std::optional<BuildDiagnostic> parseDiagnosticLine(std::string_view line);

private:
    explicit BuildPipelineModel(std::thread::id owner) noexcept : owner_thread_(owner) {}

    [[nodiscard]] Result<void> checkOwner() const noexcept;
    [[nodiscard]] static std::string normalizePath(std::string_view path);
    void ingestLine(std::string_view line);
    void applySourceMap(BuildDiagnostic& diag) const;

    std::thread::id owner_thread_;
    std::vector<BuildPreset> presets_;
    std::optional<std::string> active_preset_;
    std::unordered_map<std::string, std::unordered_map<std::size_t, std::pair<std::string, std::size_t>>> source_map_;
    std::uint64_t next_run_id_{1};
    std::uint64_t run_count_{0};
    BuildRunSummary summary_;
    std::string pending_line_;
    std::vector<std::string> output_lines_;
    std::vector<BuildDiagnostic> diagnostics_;
};

} // namespace graphics_ui::core
