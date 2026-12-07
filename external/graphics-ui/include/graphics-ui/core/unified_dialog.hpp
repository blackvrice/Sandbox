#pragma once

#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/dialog_tooltip.hpp>
#include <graphics-ui/core/native_file_dialog.hpp>
#include <graphics-ui/core/render.hpp>
#include <graphics-ui/core/resources.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <future>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace graphics_ui::core {

// 다이얼로그 표시 모드를 정의한다.
enum class DialogMode : std::uint8_t {
    auto_select = 0,
    native_only,
    custom_only,
};

// 플랫폼이 지원하지 않는 Native 다이얼로그 요청 시의 폴백 정책이다.
enum class DialogFallbackPolicy : std::uint8_t {
    fallback_to_custom = 0,
    fail_on_unsupported,
};

// 공통 Dialog API가 다루는 14종 다이얼로그 유형이다.
enum class UnifiedDialogKind : std::uint8_t {
    open_file = 0,
    open_multiple_files,
    save_file,
    select_folder,
    message,
    confirmation,
    error,
    color_picker,
    font_picker,
    input_text,
    progress,
    settings,
    wizard,
    custom_content,
};

// 현재 플랫폼 Native 백엔드가 지원하는 다이얼로그 기능 목록이다.
struct DialogCapabilities {
    bool native_open_file{};
    bool native_save_file{};
    bool native_select_folder{};
    bool native_message_box{};
    bool native_color_picker{};
    bool native_font_picker{};
    bool native_print_dialog{};
    bool operator==(const DialogCapabilities&) const = default;
};

// 자체(Custom) 파일 브라우저의 단일 디렉터리 항목이다.
struct CustomFileBrowserEntry {
    std::string name;
    std::string full_path;
    bool is_directory{};
    bool is_hidden{};
    bool accessible{true};
    std::uint64_t size_bytes{};
    std::uint64_t modified_epoch_sec{};
    bool operator==(const CustomFileBrowserEntry&) const = default;
};

// 자체 파일 브라우저의 정렬 기준이다.
enum class FileBrowserSortKey : std::uint8_t {
    name_asc = 0,
    name_desc,
    size_desc,
    modified_desc,
};

// 대규모 디렉터리 탐색·검색·필터·즐겨찾기·다중 선택을 지원하는 Custom 파일 브라우저 상태다.
class CustomFileBrowserModel {
public:
    void setCurrentDirectory(std::string directory);
    [[nodiscard]] std::string_view currentDirectory() const noexcept { return current_dir_; }
    void setEntries(std::vector<CustomFileBrowserEntry> entries);
    void setSearchQuery(std::string query);
    void setShowHidden(bool show_hidden) noexcept { show_hidden_ = show_hidden; }
    void setSortKey(FileBrowserSortKey sort_key) noexcept { sort_key_ = sort_key; }
    void setExtensionFilter(std::vector<std::string> extensions);
    void addFavorite(std::string path);
    void recordRecentPath(std::string path, std::size_t max_recent = 16);
    [[nodiscard]] const std::vector<std::string>& favorites() const noexcept { return favorites_; }
    [[nodiscard]] const std::vector<std::string>& recentPaths() const noexcept { return recent_paths_; }

    [[nodiscard]] std::vector<CustomFileBrowserEntry> visibleEntries() const;
    [[nodiscard]] Result<void> selectIndex(std::size_t visible_index, bool additive);
    [[nodiscard]] const std::vector<std::string>& selectedPaths() const noexcept { return selected_paths_; }

    // 실제 파일시스템 디렉터리를 동기 또는 비동기로 열거한다.
    [[nodiscard]] Result<std::size_t> loadDirectoryFromFilesystem(std::string_view directory_path);
    [[nodiscard]] static std::future<Result<std::vector<CustomFileBrowserEntry>>> enumerateDirectoryAsync(
        std::string directory_path);

private:
    std::string current_dir_;
    std::vector<CustomFileBrowserEntry> entries_;
    std::string search_query_;
    bool show_hidden_{false};
    FileBrowserSortKey sort_key_{FileBrowserSortKey::name_asc};
    std::vector<std::string> extension_filter_;
    std::vector<std::string> favorites_;
    std::vector<std::string> recent_paths_;
    std::vector<std::string> selected_paths_;
};

// 공통 Dialog 요청 명세다.
struct UnifiedDialogRequest {
    UnifiedDialogKind kind{UnifiedDialogKind::message};
    DialogMode mode{DialogMode::auto_select};
    DialogFallbackPolicy fallback_policy{DialogFallbackPolicy::fallback_to_custom};
    DialogModality modality{DialogModality::modal};
    std::string title;
    std::string message;
    std::string initial_text;
    RenderColor initial_color{88, 166, 255, 255};
    FontResource initial_font{"Segoe UI", 14.0, 400, false};
    NativeFileDialogSpec file_spec;
    std::uint64_t owner_window_token{};
    bool operator==(const UnifiedDialogRequest&) const = default;
};

// 다이얼로그 실행 결과를 사용자 승인·사용자 취소·실행기 부재·시스템 오류로 명확히 구분한다.
enum class DialogOutcome : std::uint8_t {
    accepted = 0,
    cancelled = 1,
    executor_unavailable = 2,
    error = 3,
};

// 공통 Dialog 응답 결과다.
struct UnifiedDialogResponse {
    DialogMode resolved_mode{DialogMode::custom_only};
    DialogOutcome outcome{DialogOutcome::cancelled};
    bool accepted{false};
    bool cancelled{false};
    bool is_headless_test_executor{false};
    std::vector<std::string> paths;
    std::string text_value;
    RenderColor color_value{};
    FontResource font_value;
    std::string inherited_theme_id;
    std::uint64_t inherited_theme_revision{};
    bool operator==(const UnifiedDialogResponse&) const = default;
};

// Custom 다이얼로그 실행기 콜백(헤드리스 테스트 및 GPU 렌더링 다이얼로그 호스트가 주입한다).
using CustomDialogExecutor = std::function<Result<UnifiedDialogResponse>(
    const UnifiedDialogRequest&,
    std::string_view inherited_theme_id,
    std::uint64_t inherited_theme_revision)>;

// 테스트 전용 명시적 헤드리스 Custom 다이얼로그 실행기를 생성한다.
[[nodiscard]] CustomDialogExecutor makeExplicitHeadlessTestDialogExecutor(UnifiedDialogResponse scripted_response);

// Native/Custom/Auto 모드 결정, Capability 조회, 테마 자동 상속을 통합 관리하는 공통 Dialog 서비스다.
class UnifiedDialogService {
public:
    UnifiedDialogService(
        DialogCapabilities native_capabilities,
        std::shared_ptr<NativeFileDialogHost> native_file_host,
        CustomDialogExecutor custom_executor = {});

    [[nodiscard]] const DialogCapabilities& capabilities() const noexcept { return capabilities_; }
    [[nodiscard]] bool hasCustomExecutor() const noexcept { return static_cast<bool>(custom_executor_); }
    [[nodiscard]] bool supportsNative(UnifiedDialogKind kind) const noexcept;
    [[nodiscard]] Result<DialogMode> resolveMode(
        UnifiedDialogKind kind,
        DialogMode requested_mode,
        DialogFallbackPolicy fallback_policy) const noexcept;

    // 현재 적용된 테마 ID와 리비전을 동기화하여 Custom Dialog가 자동 상속하도록 한다.
    void syncThemeContext(std::string theme_id, std::uint64_t theme_revision);
    [[nodiscard]] std::string_view inheritedThemeId() const noexcept { return theme_id_; }
    [[nodiscard]] std::uint64_t inheritedThemeRevision() const noexcept { return theme_revision_; }

    [[nodiscard]] Result<UnifiedDialogResponse> execute(const UnifiedDialogRequest& request);

private:
    DialogCapabilities capabilities_;
    std::shared_ptr<NativeFileDialogHost> native_file_host_;
    CustomDialogExecutor custom_executor_;
    std::string theme_id_{"graphics.modern.dark"};
    std::uint64_t theme_revision_{1};
};

} // namespace graphics_ui::core
