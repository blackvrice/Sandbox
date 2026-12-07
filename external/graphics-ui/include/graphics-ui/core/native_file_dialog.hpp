#pragma once

#include <graphics-ui/core/core.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace graphics_ui::core {

// OS 네이티브 파일·폴더 선택 다이얼로그의 동작 모드를 정의한다.
enum class FileDialogKind : std::uint8_t {
    open_file = 0,
    open_multiple_files,
    save_file,
    select_folder,
};

// 다이얼로그의 파일 확장자 필터 항목을 표현한다.
struct FileDialogFilter {
    std::string label;                // 예: "GraphicsUI Markup (*.gxml)".
    std::vector<std::string> patterns; // 예: {"*.gxml", "*.gcss"}.
    bool operator==(const FileDialogFilter&) const = default;
};

// OS 독립 네이티브 파일 다이얼로그 요청 스펙이다.
struct NativeFileDialogSpec {
    FileDialogKind kind{FileDialogKind::open_file};
    std::string title;
    std::string initial_directory;
    std::string default_file_name;
    std::string default_extension; // 점(.) 제외 확장자, 예: "gxml".
    std::vector<FileDialogFilter> filters;
    std::size_t default_filter_index{};
    bool confirm_overwrite{true};
    bool require_existing_path{true};
    std::uint64_t owner_window_token{}; // 플랫폼 호스트가 해석하는 불투명 소유 창 토큰.
    bool operator==(const NativeFileDialogSpec&) const = default;
};

// 네이티브 파일 다이얼로그의 종료 상태를 나타낸다.
enum class NativeFileDialogStatus : std::uint8_t {
    selected = 0,
    cancelled,
};

// 네이티브 파일 다이얼로그 실행 결과(UTF-8 경로 목록 포함)다.
struct NativeFileDialogResult {
    NativeFileDialogStatus status{NativeFileDialogStatus::cancelled};
    std::vector<std::string> paths;
    std::size_t selected_filter_index{};
    bool operator==(const NativeFileDialogResult&) const = default;
};

// OS별 네이티브 파일 다이얼로그 백엔드(Win32 IFileDialog, Linux Portal, macOS NSOpenPanel)가 구현하는 인터페이스다.
class NativeFileDialogHost {
public:
    virtual ~NativeFileDialogHost() noexcept = default;
    [[nodiscard]] virtual Result<NativeFileDialogResult> showDialog(const NativeFileDialogSpec& spec) = 0;
};

// 요청 스펙의 UTF-8·필터·확장자·경로 안전성을 검증한다.
[[nodiscard]] Result<void> validateFileDialogSpec(const NativeFileDialogSpec& spec) noexcept;

// 검증과 결과 정규화를 거쳐 주입된 플랫폼 호스트로 다이얼로그를 실행하는 공통 서비스다.
class NativeFileDialogService {
public:
    explicit NativeFileDialogService(std::shared_ptr<NativeFileDialogHost> host) noexcept;

    [[nodiscard]] Result<NativeFileDialogResult> show(const NativeFileDialogSpec& spec);
    [[nodiscard]] Result<NativeFileDialogResult> openFile(
        std::string title,
        std::vector<FileDialogFilter> filters = {},
        std::string initial_directory = {});
    [[nodiscard]] Result<NativeFileDialogResult> saveFile(
        std::string title,
        std::string default_file_name,
        std::string default_extension = {},
        std::vector<FileDialogFilter> filters = {},
        std::string initial_directory = {});
    [[nodiscard]] Result<NativeFileDialogResult> selectFolder(
        std::string title,
        std::string initial_directory = {});

private:
    std::shared_ptr<NativeFileDialogHost> host_;
};

// 헤드리스 테스트 및 자동화를 위한 결정적 큐 기반 모의 파일 다이얼로그 호스트다.
class MockNativeFileDialogHost final : public NativeFileDialogHost {
public:
    void enqueueResult(Result<NativeFileDialogResult> result);
    [[nodiscard]] const std::vector<NativeFileDialogSpec>& recordedSpecs() const noexcept;
    [[nodiscard]] Result<NativeFileDialogResult> showDialog(const NativeFileDialogSpec& spec) override;

private:
    std::vector<Result<NativeFileDialogResult>> queue_;
    std::vector<NativeFileDialogSpec> recorded_;
};

} // namespace graphics_ui::core
