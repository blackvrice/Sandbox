#pragma once

#include <graphics-ui/core/core.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace graphics_ui::core {

// WebView 임베딩 보안 정책을 정의한다.
struct WebViewSecurityPolicy {
    std::vector<std::string> allowed_schemes{"https", "http"};
    std::vector<std::string> allowed_hosts; // 비어 있으면 허용 스킴 내 모든 호스트 허용.
    bool allow_inline_html{true};
    bool allow_js_bridge{true};
    std::size_t max_message_bytes{65536};
    bool operator==(const WebViewSecurityPolicy&) const = default;
};

// 플랫폼별 WebView 백엔드(WebView2 / WebKitGTK / WKWebView)가 구현하는 추상 인터페이스다.
class WebViewBackend {
public:
    virtual ~WebViewBackend() noexcept = default;
    [[nodiscard]] virtual Result<void> loadUrl(std::string_view url) = 0;
    [[nodiscard]] virtual Result<void> loadHtml(std::string_view html, std::string_view base_url) = 0;
    [[nodiscard]] virtual Result<void> postMessage(std::string_view channel, std::string_view payload_json) = 0;
};

// JS <-> C++ 양방향 브릿지 메시지 구조체다.
struct WebViewMessage {
    std::string channel;
    std::string payload_json;
    std::uint64_t sequence{};
    bool operator==(const WebViewMessage&) const = default;
};

// OS 독립 WebView 임베딩 세션(보안 정책, 히스토리, JS 브릿지, 수명/세대 관리)이다.
class WebViewSession {
public:
    using MessageHandler = std::function<void(const WebViewMessage&)>;

    [[nodiscard]] static Result<std::unique_ptr<WebViewSession>> create(
        std::shared_ptr<WebViewBackend> backend,
        WebViewSecurityPolicy policy = {});

    WebViewSession(const WebViewSession&) = delete;
    WebViewSession& operator=(const WebViewSession&) = delete;
    ~WebViewSession() noexcept;

    [[nodiscard]] std::uint64_t generation() const noexcept;
    [[nodiscard]] bool isClosed() const noexcept;
    [[nodiscard]] std::string_view currentUrl() const noexcept;
    [[nodiscard]] bool canGoBack() const noexcept;
    [[nodiscard]] bool canGoForward() const noexcept;

    [[nodiscard]] Result<void> navigate(std::string_view url);
    [[nodiscard]] Result<void> setHtml(std::string_view html_utf8, std::string_view base_url = "https://local.graphicsui/");
    [[nodiscard]] Result<void> goBack();
    [[nodiscard]] Result<void> goForward();
    [[nodiscard]] Result<void> reload();

    [[nodiscard]] Result<std::uint64_t> postMessageToWeb(std::string_view channel, std::string_view payload_json);
    [[nodiscard]] Result<void> setMessageHandler(MessageHandler handler);
    [[nodiscard]] Result<void> dispatchMessageFromWeb(std::string_view channel, std::string_view payload_json);
    void close() noexcept;

private:
    struct Impl;
    explicit WebViewSession(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> impl_;
};

// 헤드리스 테스트 및 자동화용 모의 WebView 백엔드다.
class MockWebViewBackend final : public WebViewBackend {
public:
    [[nodiscard]] Result<void> loadUrl(std::string_view url) override;
    [[nodiscard]] Result<void> loadHtml(std::string_view html, std::string_view base_url) override;
    [[nodiscard]] Result<void> postMessage(std::string_view channel, std::string_view payload_json) override;

    [[nodiscard]] const std::vector<std::string>& loadedUrls() const noexcept { return urls_; }
    [[nodiscard]] const std::vector<std::string>& loadedHtmls() const noexcept { return htmls_; }
    [[nodiscard]] const std::vector<WebViewMessage>& postedMessages() const noexcept { return messages_; }

private:
    std::vector<std::string> urls_;
    std::vector<std::string> htmls_;
    std::vector<WebViewMessage> messages_;
};

} // namespace graphics_ui::core
