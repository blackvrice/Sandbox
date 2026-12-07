#include <graphics-ui/core/webview_host.hpp>

#include <graphics-ui/core/text.hpp>

#include <algorithm>
#include <cctype>
#include <utility>

namespace graphics_ui::core {
namespace {

std::string toLowerAscii(std::string_view s) {
    std::string out(s);
    for (char& c : out) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

Result<void> validateUrlAgainstPolicy(std::string_view url, const WebViewSecurityPolicy& policy) {
    if (url.empty() || !textBoundaries(url)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const std::size_t colon = url.find(':');
    if (colon == std::string_view::npos || colon == 0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const std::string scheme = toLowerAscii(url.substr(0, colon));
    const bool scheme_ok = std::any_of(
        policy.allowed_schemes.begin(), policy.allowed_schemes.end(),
        [&](const std::string& allowed) { return toLowerAscii(allowed) == scheme; });
    if (!scheme_ok) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    if (!policy.allowed_hosts.empty()) {
        std::string_view rest = url.substr(colon + 1);
        if (rest.starts_with("//")) {
            rest.remove_prefix(2);
        }
        const std::size_t slash = rest.find_first_of("/:?#");
        const std::string host = toLowerAscii((slash == std::string_view::npos) ? rest : rest.substr(0, slash));
        const bool host_ok = std::any_of(
            policy.allowed_hosts.begin(), policy.allowed_hosts.end(),
            [&](const std::string& allowed) { return toLowerAscii(allowed) == host; });
        if (!host_ok) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
    }
    return {};
}

} // namespace

struct WebViewSession::Impl {
    std::shared_ptr<WebViewBackend> backend;
    WebViewSecurityPolicy policy;
    std::uint64_t generation{1};
    bool closed{false};
    std::vector<std::string> history;
    std::size_t history_index{0};
    bool has_history{false};
    std::uint64_t next_seq{1};
    MessageHandler handler;
};

WebViewSession::WebViewSession(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}
WebViewSession::~WebViewSession() noexcept = default;

Result<std::unique_ptr<WebViewSession>> WebViewSession::create(
    std::shared_ptr<WebViewBackend> backend,
    WebViewSecurityPolicy policy) {
    if (!backend) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    auto impl = std::make_unique<Impl>();
    impl->backend = std::move(backend);
    impl->policy = std::move(policy);
    return std::unique_ptr<WebViewSession>(new WebViewSession(std::move(impl)));
}

std::uint64_t WebViewSession::generation() const noexcept { return impl_->generation; }
bool WebViewSession::isClosed() const noexcept { return impl_->closed; }

std::string_view WebViewSession::currentUrl() const noexcept {
    if (!impl_->has_history || impl_->history.empty()) {
        return {};
    }
    return impl_->history[impl_->history_index];
}

bool WebViewSession::canGoBack() const noexcept {
    return !impl_->closed && impl_->has_history && impl_->history_index > 0;
}

bool WebViewSession::canGoForward() const noexcept {
    return !impl_->closed && impl_->has_history && (impl_->history_index + 1 < impl_->history.size());
}

Result<void> WebViewSession::navigate(std::string_view url) {
    if (impl_->closed) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    auto check = validateUrlAgainstPolicy(url, impl_->policy);
    if (!check) {
        return check;
    }
    auto loaded = impl_->backend->loadUrl(url);
    if (!loaded) {
        return loaded;
    }
    if (impl_->has_history && impl_->history_index + 1 < impl_->history.size()) {
        impl_->history.erase(
            impl_->history.begin() + static_cast<std::ptrdiff_t>(impl_->history_index + 1),
            impl_->history.end());
    }
    impl_->history.emplace_back(url);
    impl_->history_index = impl_->history.size() - 1;
    impl_->has_history = true;
    ++impl_->generation;
    return {};
}

Result<void> WebViewSession::setHtml(std::string_view html_utf8, std::string_view base_url) {
    if (impl_->closed) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (!impl_->policy.allow_inline_html) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!textBoundaries(html_utf8)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    auto check = validateUrlAgainstPolicy(base_url, impl_->policy);
    if (!check) {
        return check;
    }
    auto loaded = impl_->backend->loadHtml(html_utf8, base_url);
    if (!loaded) {
        return loaded;
    }
    ++impl_->generation;
    return {};
}

Result<void> WebViewSession::goBack() {
    if (!canGoBack()) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    const std::string& target = impl_->history[impl_->history_index - 1];
    auto loaded = impl_->backend->loadUrl(target);
    if (!loaded) {
        return loaded;
    }
    --impl_->history_index;
    ++impl_->generation;
    return {};
}

Result<void> WebViewSession::goForward() {
    if (!canGoForward()) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    const std::string& target = impl_->history[impl_->history_index + 1];
    auto loaded = impl_->backend->loadUrl(target);
    if (!loaded) {
        return loaded;
    }
    ++impl_->history_index;
    ++impl_->generation;
    return {};
}

Result<void> WebViewSession::reload() {
    if (impl_->closed || !impl_->has_history) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    return impl_->backend->loadUrl(impl_->history[impl_->history_index]);
}

Result<std::uint64_t> WebViewSession::postMessageToWeb(std::string_view channel, std::string_view payload_json) {
    if (impl_->closed) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (!impl_->policy.allow_js_bridge) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (channel.empty() || payload_json.size() > impl_->policy.max_message_bytes ||
        !textBoundaries(channel) || !textBoundaries(payload_json)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    auto posted = impl_->backend->postMessage(channel, payload_json);
    if (!posted) {
        return std::unexpected(posted.error());
    }
    return impl_->next_seq++;
}

Result<void> WebViewSession::setMessageHandler(MessageHandler handler) {
    if (impl_->closed) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    impl_->handler = std::move(handler);
    return {};
}

Result<void> WebViewSession::dispatchMessageFromWeb(std::string_view channel, std::string_view payload_json) {
    if (impl_->closed) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (!impl_->policy.allow_js_bridge) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (channel.empty() || payload_json.size() > impl_->policy.max_message_bytes ||
        !textBoundaries(channel) || !textBoundaries(payload_json)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (impl_->handler) {
        const WebViewMessage msg{std::string(channel), std::string(payload_json), impl_->next_seq++};
        impl_->handler(msg);
    }
    return {};
}

void WebViewSession::close() noexcept {
    impl_->closed = true;
    impl_->handler = {};
    ++impl_->generation;
}

Result<void> MockWebViewBackend::loadUrl(std::string_view url) {
    urls_.emplace_back(url);
    return {};
}

Result<void> MockWebViewBackend::loadHtml(std::string_view html, std::string_view /*base_url*/) {
    htmls_.emplace_back(html);
    return {};
}

Result<void> MockWebViewBackend::postMessage(std::string_view channel, std::string_view payload_json) {
    messages_.push_back(WebViewMessage{std::string(channel), std::string(payload_json), messages_.size() + 1});
    return {};
}

} // namespace graphics_ui::core
