#pragma once

#include <graphics-ui/core/theme_engine.hpp>
#include <graphics-ui/core/ui_control_runtime.hpp>
#include <graphics-ui/core/unified_dialog.hpp>

#include <cstddef>
#include <cstdint>
#include <future>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace graphics_ui::core {

// Custom Dialog 14종 GUI 세션 상태 및 실제 렌더링/입력 호스트다.
class CustomDialogHost {
public:
    explicit CustomDialogHost(
        UiControlHost& ui_host,
        std::shared_ptr<ThemeManager> theme_manager);
    ~CustomDialogHost() noexcept;

    CustomDialogHost(const CustomDialogHost&) = delete;
    CustomDialogHost& operator=(const CustomDialogHost&) = delete;

    // 다이얼로그를 비동기로 연다(자동 승인 금지: 실제 accept/cancel 입력으로만 완료).
    [[nodiscard]] Result<std::future<UnifiedDialogResponse>> openAsync(const UnifiedDialogRequest& request);

    // 현재 열려 있는 다이얼로그 상태 조회.
    [[nodiscard]] bool isOpen() const noexcept { return active_.has_value(); }
    [[nodiscard]] std::optional<UnifiedDialogKind> activeKind() const noexcept;
    [[nodiscard]] DialogModality activeModality() const noexcept;
    [[nodiscard]] std::uint64_t ownerWindowToken() const noexcept;
    [[nodiscard]] std::string_view previousFocusId() const noexcept { return previous_focus_id_; }
    [[nodiscard]] std::string_view lastErrorBanner() const noexcept { return error_banner_; }

    // 실제 파일시스템 기반 Custom File Browser 조작.
    [[nodiscard]] CustomFileBrowserModel& fileBrowser() noexcept { return file_browser_; }
    [[nodiscard]] const CustomFileBrowserModel& fileBrowser() const noexcept { return file_browser_; }
    [[nodiscard]] Result<std::size_t> navigateDirectory(std::string_view directory_path);
    [[nodiscard]] Result<void> selectFileEntry(std::size_t visible_index, bool additive = false);

    // 대화상자별 사용자 입력 조작(Input/Color/Font/Progress/Settings/Wizard/Custom).
    void setInputText(std::string text);
    void setSelectedColor(RenderColor color) noexcept;
    void setSelectedFont(FontResource font);
    void setProgress(double ratio, std::string status_text = {});
    void setSettingValue(std::string key, std::string value);
    void setWizardSteps(std::vector<std::string> steps);
    void nextWizardStep() noexcept;
    void prevWizardStep() noexcept;
    [[nodiscard]] std::size_t wizardStepIndex() const noexcept { return wizard_step_; }
    void setCustomContentTitle(std::string subtitle);

    // 실제 사용자 승인/취소 액션(Modal 포커스 복원 및 비동기 future 완료).
    [[nodiscard]] Result<void> accept();
    [[nodiscard]] Result<void> cancel();

    // 키보드 입력(Enter=승인, Escape=취소) 및 다이얼로그 표면 렌더링.
    [[nodiscard]] Result<void> handleKeyDown(KeyCode key);
    void renderActiveDialog(const UiCustomDrawContext& ctx, std::vector<DrawCommand>& out) const;

    // UiControlHost의 다이얼로그 레이어 요소에 마운트한다.
    [[nodiscard]] Result<ComponentHandle> mountOverlayHostElement(
        std::string element_id,
        std::string parent_id,
        LayoutStyle layout_style);

private:
    struct ActiveSession {
        UnifiedDialogRequest request;
        std::promise<UnifiedDialogResponse> promise;
        std::string inherited_theme_id;
        std::uint64_t inherited_theme_revision{1};
        std::string input_text;
        RenderColor selected_color{88, 166, 255, 255};
        FontResource selected_font{"Segoe UI", 14.0, 400, false};
        double progress_ratio{0.0};
        std::string progress_status;
        std::string custom_subtitle;
        std::vector<std::pair<std::string, std::string>> settings_kv;
    };

    void finalizeAndClose(bool accepted);

    UiControlHost& ui_host_;
    std::shared_ptr<ThemeManager> theme_manager_;
    std::string host_element_id_;
    std::string overlay_id_{"__custom_dialog_surface"};
    std::string previous_focus_id_;
    std::string error_banner_;
    CustomFileBrowserModel file_browser_;
    std::vector<std::string> wizard_steps_{"Welcome", "Options", "Confirm"};
    std::size_t wizard_step_{0};
    std::optional<ActiveSession> active_;
};

} // namespace graphics_ui::core
