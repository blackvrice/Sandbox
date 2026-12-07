#pragma once

#include <graphics-ui/core/application_host.hpp>
#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/theme_engine.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace graphics_ui::core {

// 플랫폼별 운영체제 통합 기능 지원 여부를 보고하는 Capability 구조체다.
struct PlatformCapabilities {
    bool clipboard{};
    bool os_file_drag_drop{};
    bool system_tray{};
    bool system_notification{};
    bool native_menu{};
    bool global_hotkey{};
    bool file_association{};
    bool uri_scheme{};
    bool open_url{};
    bool open_file{};
    bool reveal_in_file_manager{};
    bool standard_paths{};
    bool system_theme_detection{};
    bool system_locale_detection{};
    bool system_font_detection{};
    bool operator==(const PlatformCapabilities&) const = default;
};

// OS 표준 사용자/앱 디렉터리 종류다.
enum class StandardPathKind : std::uint8_t {
    home = 0,
    config,
    cache,
    documents,
    downloads,
    temp,
};

// 시스템 알림(Toast/Notification) 요청 명세다.
struct SystemNotificationSpec {
    std::string title;
    std::string body;
    bool silent{false};
    bool operator==(const SystemNotificationSpec&) const = default;
};

// 플랫폼별 운영체제 통합 백엔드(Win32, Linux XDG/DBus, macOS AppKit)가 구현하는 인터페이스다.
class PlatformIntegrationBackend {
public:
    virtual ~PlatformIntegrationBackend() noexcept = default;
    [[nodiscard]] virtual PlatformCapabilities capabilities() const noexcept = 0;
    [[nodiscard]] virtual Result<std::string> standardPath(StandardPathKind kind) const = 0;
    [[nodiscard]] virtual Result<SystemThemeSnapshot> detectSystemTheme() const = 0;
    [[nodiscard]] virtual Result<std::string> detectSystemLocale() const = 0;
    [[nodiscard]] virtual Result<std::vector<std::string>> enumerateSystemFonts() const = 0;
    [[nodiscard]] virtual Result<void> openUrl(std::string_view url) = 0;
    [[nodiscard]] virtual Result<void> openFile(std::string_view path) = 0;
    [[nodiscard]] virtual Result<void> revealInFileManager(std::string_view path) = 0;
    [[nodiscard]] virtual Result<void> showNotification(const SystemNotificationSpec& spec) = 0;
    [[nodiscard]] virtual Result<void> registerGlobalHotkey(std::uint32_t id, KeyChord chord) = 0;
    [[nodiscard]] virtual Result<void> unregisterGlobalHotkey(std::uint32_t id) = 0;
};

// Capability 사전 검증 및 URL/경로 보안 검증을 제공하는 OS 통합 공통 서비스다.
class PlatformIntegrationService {
public:
    explicit PlatformIntegrationService(std::shared_ptr<PlatformIntegrationBackend> backend) noexcept;

    [[nodiscard]] PlatformCapabilities capabilities() const noexcept;
    [[nodiscard]] Result<std::string> standardPath(StandardPathKind kind) const;
    [[nodiscard]] Result<SystemThemeSnapshot> detectSystemTheme() const;
    [[nodiscard]] Result<std::string> detectSystemLocale() const;
    [[nodiscard]] Result<std::vector<std::string>> enumerateSystemFonts() const;
    [[nodiscard]] Result<void> openUrl(std::string_view url);
    [[nodiscard]] Result<void> openFile(std::string_view path);
    [[nodiscard]] Result<void> revealInFileManager(std::string_view path);
    [[nodiscard]] Result<void> showNotification(const SystemNotificationSpec& spec);
    [[nodiscard]] Result<void> registerGlobalHotkey(std::uint32_t id, KeyChord chord);
    [[nodiscard]] Result<void> unregisterGlobalHotkey(std::uint32_t id);

private:
    std::shared_ptr<PlatformIntegrationBackend> backend_;
};

// 헤드리스 테스트 및 CI 검증을 위한 모의 OS 통합 백엔드다.
class MockPlatformIntegrationBackend final : public PlatformIntegrationBackend {
public:
    PlatformCapabilities caps{true, true, true, true, true, true, true, true, true, true, true, true, true, true, true};
    SystemThemeSnapshot theme_snapshot{HostOsKind::windows, true, false, false, 1.0, std::nullopt};
    std::string locale{"ko-KR"};
    std::vector<std::string> fonts{"Segoe UI", "Cascadia Code", "Malgun Gothic"};
    std::vector<std::string> opened_urls;
    std::vector<std::string> revealed_paths;
    std::vector<SystemNotificationSpec> notifications;
    std::vector<std::uint32_t> registered_hotkeys;

    [[nodiscard]] PlatformCapabilities capabilities() const noexcept override { return caps; }
    [[nodiscard]] Result<std::string> standardPath(StandardPathKind kind) const override;
    [[nodiscard]] Result<SystemThemeSnapshot> detectSystemTheme() const override { return theme_snapshot; }
    [[nodiscard]] Result<std::string> detectSystemLocale() const override { return locale; }
    [[nodiscard]] Result<std::vector<std::string>> enumerateSystemFonts() const override { return fonts; }
    [[nodiscard]] Result<void> openUrl(std::string_view url) override;
    [[nodiscard]] Result<void> openFile(std::string_view path) override;
    [[nodiscard]] Result<void> revealInFileManager(std::string_view path) override;
    [[nodiscard]] Result<void> showNotification(const SystemNotificationSpec& spec) override;
    [[nodiscard]] Result<void> registerGlobalHotkey(std::uint32_t id, KeyChord chord) override;
    [[nodiscard]] Result<void> unregisterGlobalHotkey(std::uint32_t id) override;
};

} // namespace graphics_ui::core
