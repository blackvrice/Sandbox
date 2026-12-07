#include <graphics-ui/core/platform_integration.hpp>

#include <graphics-ui/core/text.hpp>

#include <algorithm>
#include <cctype>
#include <utility>

namespace graphics_ui::core {
namespace {

bool isSafeTextField(std::string_view value) noexcept {
    if (value.empty()) return false;
    for (const unsigned char ch : value) {
        if (ch < 0x20u || ch == 0x7Fu) return false;
    }
    return static_cast<bool>(textBoundaries(value));
}

bool isAllowedExternalUrl(std::string_view url) noexcept {
    if (!isSafeTextField(url)) return false;
    const std::size_t colon = url.find(':');
    if (colon == std::string_view::npos || colon == 0) return false;
    std::string scheme(url.substr(0, colon));
    for (char& c : scheme) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return scheme == "https" || scheme == "http" || scheme == "mailto";
}

} // namespace

PlatformIntegrationService::PlatformIntegrationService(std::shared_ptr<PlatformIntegrationBackend> backend) noexcept
    : backend_(std::move(backend)) {}

PlatformCapabilities PlatformIntegrationService::capabilities() const noexcept {
    return backend_ ? backend_->capabilities() : PlatformCapabilities{};
}

Result<std::string> PlatformIntegrationService::standardPath(StandardPathKind kind) const {
    if (!backend_ || !backend_->capabilities().standard_paths) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    return backend_->standardPath(kind);
}

Result<SystemThemeSnapshot> PlatformIntegrationService::detectSystemTheme() const {
    if (!backend_ || !backend_->capabilities().system_theme_detection) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    return backend_->detectSystemTheme();
}

Result<std::string> PlatformIntegrationService::detectSystemLocale() const {
    if (!backend_ || !backend_->capabilities().system_locale_detection) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    return backend_->detectSystemLocale();
}

Result<std::vector<std::string>> PlatformIntegrationService::enumerateSystemFonts() const {
    if (!backend_ || !backend_->capabilities().system_font_detection) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    return backend_->enumerateSystemFonts();
}

Result<void> PlatformIntegrationService::openUrl(std::string_view url) {
    if (!backend_ || !backend_->capabilities().open_url) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    if (!isAllowedExternalUrl(url)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    return backend_->openUrl(url);
}

Result<void> PlatformIntegrationService::openFile(std::string_view path) {
    if (!backend_ || !backend_->capabilities().open_file) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    if (!isSafeTextField(path)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    return backend_->openFile(path);
}

Result<void> PlatformIntegrationService::revealInFileManager(std::string_view path) {
    if (!backend_ || !backend_->capabilities().reveal_in_file_manager) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    if (!isSafeTextField(path)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    return backend_->revealInFileManager(path);
}

Result<void> PlatformIntegrationService::showNotification(const SystemNotificationSpec& spec) {
    if (!backend_ || !backend_->capabilities().system_notification) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    if (!isSafeTextField(spec.title) || (!spec.body.empty() && !isSafeTextField(spec.body))) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    return backend_->showNotification(spec);
}

Result<void> PlatformIntegrationService::registerGlobalHotkey(std::uint32_t id, KeyChord chord) {
    if (!backend_ || !backend_->capabilities().global_hotkey) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    if (id == 0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    return backend_->registerGlobalHotkey(id, chord);
}

Result<void> PlatformIntegrationService::unregisterGlobalHotkey(std::uint32_t id) {
    if (!backend_ || !backend_->capabilities().global_hotkey) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    if (id == 0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    return backend_->unregisterGlobalHotkey(id);
}

Result<std::string> MockPlatformIntegrationBackend::standardPath(StandardPathKind kind) const {
    switch (kind) {
    case StandardPathKind::home: return std::string("/mock/home");
    case StandardPathKind::config: return std::string("/mock/config");
    case StandardPathKind::cache: return std::string("/mock/cache");
    case StandardPathKind::documents: return std::string("/mock/documents");
    case StandardPathKind::downloads: return std::string("/mock/downloads");
    case StandardPathKind::temp: return std::string("/mock/temp");
    }
    return std::unexpected(ErrorCode::invalid_argument);
}

Result<void> MockPlatformIntegrationBackend::openUrl(std::string_view url) {
    opened_urls.emplace_back(url);
    return {};
}

Result<void> MockPlatformIntegrationBackend::openFile(std::string_view /*path*/) { return {}; }

Result<void> MockPlatformIntegrationBackend::revealInFileManager(std::string_view path) {
    revealed_paths.emplace_back(path);
    return {};
}

Result<void> MockPlatformIntegrationBackend::showNotification(const SystemNotificationSpec& spec) {
    notifications.push_back(spec);
    return {};
}

Result<void> MockPlatformIntegrationBackend::registerGlobalHotkey(std::uint32_t id, KeyChord /*chord*/) {
    if (std::find(registered_hotkeys.begin(), registered_hotkeys.end(), id) != registered_hotkeys.end()) {
        return std::unexpected(ErrorCode::busy);
    }
    registered_hotkeys.push_back(id);
    return {};
}

Result<void> MockPlatformIntegrationBackend::unregisterGlobalHotkey(std::uint32_t id) {
    auto it = std::find(registered_hotkeys.begin(), registered_hotkeys.end(), id);
    if (it == registered_hotkeys.end()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    registered_hotkeys.erase(it);
    return {};
}

} // namespace graphics_ui::core
