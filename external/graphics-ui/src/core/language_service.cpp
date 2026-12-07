#include <graphics-ui/core/language_service.hpp>

#include "utf8.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstring>
#include <limits>
#include <new>
#include <stdexcept>
#include <unordered_map>

#if !(defined(__cpp_lib_to_chars) && __cpp_lib_to_chars >= 201611L)
// 부동소수 from_chars 가 없는 표준 라이브러리 — parseJsonDouble 의 strtod_l 경로.
#include <cerrno>
#include <cstdlib>
#include <locale.h>
#if defined(__APPLE__)
#include <xlocale.h>
#endif
#endif

namespace graphics_ui::core {
namespace {

// ---------- UTF-8 <-> UTF-16 변환 ----------
template <class DocLike>
Result<LspPosition> utf8ByteToLspPositionImpl(const DocLike& doc, std::size_t byte_offset) {
    if (byte_offset > doc.byteLength()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const auto line = doc.lineAtByte(byte_offset);
    if (!line) return std::unexpected(line.error());
    const auto range = doc.lineRange(*line);
    if (!range) return std::unexpected(range.error());
    const std::size_t rel = byte_offset - range->start;
    const auto slice = doc.readRange(range->start, rel);
    if (!slice) return std::unexpected(slice.error());

    std::size_t cursor = 0;
    std::uint32_t utf16_units = 0;
    while (cursor < slice->size()) {
        char32_t scalar = 0;
        if (!detail::decodeUtf8(*slice, cursor, &scalar)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        utf16_units += (scalar > 0xFFFFu) ? 2u : 1u;
    }
    if (*line > std::numeric_limits<std::uint32_t>::max()) {
        return std::unexpected(ErrorCode::limit_exceeded);
    }
    return LspPosition{static_cast<std::uint32_t>(*line), utf16_units};
}

template <class DocLike>
Result<std::size_t> lspPositionToUtf8ByteImpl(const DocLike& doc, LspPosition position) {
    const auto range = doc.lineRange(position.line);
    if (!range) return std::unexpected(range.error());
    const auto line_text = doc.lineText(position.line, false);
    if (!line_text) return std::unexpected(line_text.error());

    std::size_t cursor = 0;
    std::uint32_t utf16_units = 0;
    while (cursor < line_text->size() && utf16_units < position.character) {
        char32_t scalar = 0;
        const std::size_t before = cursor;
        if (!detail::decodeUtf8(*line_text, cursor, &scalar)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        const std::uint32_t step = (scalar > 0xFFFFu) ? 2u : 1u;
        if (utf16_units + step > position.character) {
            return range->start + before;
        }
        utf16_units += step;
    }
    return range->start + cursor;
}

// ---------- 경량 JSON 인코더 / 파서 ----------
void appendJsonString(std::string& out, std::string_view text) {
    out.push_back('"');
    for (unsigned char c : text) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\b': out += "\\b"; break;
        case '\f': out += "\\f"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c < 0x20u) {
                static constexpr char hex[] = "0123456789abcdef";
                out += "\\u00";
                out.push_back(hex[(c >> 4) & 0xFu]);
                out.push_back(hex[c & 0xFu]);
            } else {
                out.push_back(static_cast<char>(c));
            }
            break;
        }
    }
    out.push_back('"');
}

struct JsonValue {
    using Array = std::vector<JsonValue>;
    using Object = std::vector<std::pair<std::string, JsonValue>>;
    std::variant<std::nullptr_t, bool, std::int64_t, double, std::string, Array, Object> data{nullptr};

    const JsonValue* find(std::string_view key) const noexcept {
        if (const auto* obj = std::get_if<Object>(&data)) {
            for (const auto& [k, v] : *obj) {
                if (k == key) return &v;
            }
        }
        return nullptr;
    }

    std::string asString(std::string_view fallback = {}) const {
        if (const auto* s = std::get_if<std::string>(&data)) return *s;
        return std::string(fallback);
    }

    std::optional<std::int64_t> asInt() const noexcept {
        if (const auto* i = std::get_if<std::int64_t>(&data)) return *i;
        if (const auto* d = std::get_if<double>(&data)) return static_cast<std::int64_t>(*d);
        return std::nullopt;
    }

    bool asBool(bool fallback = false) const noexcept {
        if (const auto* b = std::get_if<bool>(&data)) return *b;
        return fallback;
    }
};

void appendUtf8Scalar(std::string& out, char32_t cp) {
    if (cp <= 0x7Fu) {
        out.push_back(static_cast<char>(cp));
    } else if (cp <= 0x7FFu) {
        out.push_back(static_cast<char>(0xC0u | (cp >> 6)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    } else if (cp <= 0xFFFFu) {
        out.push_back(static_cast<char>(0xE0u | (cp >> 12)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    } else if (cp <= 0x10FFFFu) {
        out.push_back(static_cast<char>(0xF0u | (cp >> 18)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    }
}

// JSON 수(문법은 parseNumber 가 검사한 뒤)를 로케일과 무관하게 double 로 바꾼다.
// 부동소수 std::from_chars 가 없는 표준 라이브러리(Apple libc++ 등 — __cpp_lib_to_chars 미정의)에서는:
// C 로케일에 묶은 strtod_l 을 쓴다. 전역 setlocale 이 소수점을 ',' 로 바꿔도 결과가 같다.
// 범위를 벗어난 값(오버플로·언더플로)은 두 경로 모두 invalid_argument 다.
Result<double> parseJsonDouble(std::string_view slice) noexcept {
#if defined(__cpp_lib_to_chars) && __cpp_lib_to_chars >= 201611L
    double value = 0.0;
    const auto [ptr, ec] = std::from_chars(slice.data(), slice.data() + slice.size(), value);
    if (ec != std::errc{} || ptr != slice.data() + slice.size()) return std::unexpected(ErrorCode::invalid_argument);
    return value;
#else
    static const locale_t c_locale = newlocale(LC_ALL_MASK, "C", locale_t{});
    if (c_locale == locale_t{}) return std::unexpected(ErrorCode::evaluation_failed);
    try {
        const std::string terminated(slice); // strtod_l 은 NUL 종료 문자열을 읽는다.
        char* end = nullptr;
        errno = 0;
        const double value = strtod_l(terminated.c_str(), &end, c_locale);
        if (errno == ERANGE || end != terminated.c_str() + terminated.size())
            return std::unexpected(ErrorCode::invalid_argument);
        return value;
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
#endif
}

class JsonParser {
public:
    explicit JsonParser(std::string_view input) noexcept : text_(input) {}

    Result<JsonValue> parse() {
        skipWs();
        auto val = parseValue(0);
        if (!val) return val;
        skipWs();
        if (pos_ != text_.size()) return std::unexpected(ErrorCode::invalid_argument);
        return val;
    }

private:
    static constexpr int max_depth = 64;

    void skipWs() noexcept {
        while (pos_ < text_.size()) {
            const char c = text_[pos_];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') ++pos_;
            else break;
        }
    }

    Result<JsonValue> parseValue(int depth) {
        if (depth > max_depth) return std::unexpected(ErrorCode::limit_exceeded);
        skipWs();
        if (pos_ >= text_.size()) return std::unexpected(ErrorCode::invalid_argument);
        const char c = text_[pos_];
        if (c == '{') return parseObject(depth + 1);
        if (c == '[') return parseArray(depth + 1);
        if (c == '"') {
            auto s = parseString();
            if (!s) return std::unexpected(s.error());
            return JsonValue{std::move(*s)};
        }
        if (c == 't' && text_.substr(pos_).starts_with("true")) { pos_ += 4; return JsonValue{true}; }
        if (c == 'f' && text_.substr(pos_).starts_with("false")) { pos_ += 5; return JsonValue{false}; }
        if (c == 'n' && text_.substr(pos_).starts_with("null")) { pos_ += 4; return JsonValue{nullptr}; }
        if (c == '-' || (c >= '0' && c <= '9')) return parseNumber();
        return std::unexpected(ErrorCode::invalid_argument);
    }

    Result<std::uint16_t> parseHex4() noexcept {
        if (pos_ + 4 > text_.size()) return std::unexpected(ErrorCode::invalid_argument);
        std::uint16_t val = 0;
        for (int i = 0; i < 4; ++i) {
            const char ch = text_[pos_++];
            val <<= 4;
            if (ch >= '0' && ch <= '9') val |= static_cast<std::uint16_t>(ch - '0');
            else if (ch >= 'a' && ch <= 'f') val |= static_cast<std::uint16_t>(ch - 'a' + 10);
            else if (ch >= 'A' && ch <= 'F') val |= static_cast<std::uint16_t>(ch - 'A' + 10);
            else return std::unexpected(ErrorCode::invalid_argument);
        }
        return val;
    }

    Result<std::string> parseString() {
        if (pos_ >= text_.size() || text_[pos_] != '"') return std::unexpected(ErrorCode::invalid_argument);
        ++pos_;
        std::string out;
        while (pos_ < text_.size()) {
            const char c = text_[pos_++];
            if (c == '"') return out;
            if (c == '\\') {
                if (pos_ >= text_.size()) return std::unexpected(ErrorCode::invalid_argument);
                const char esc = text_[pos_++];
                switch (esc) {
                case '"': out.push_back('"'); break;
                case '\\': out.push_back('\\'); break;
                case '/': out.push_back('/'); break;
                case 'b': out.push_back('\b'); break;
                case 'f': out.push_back('\f'); break;
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                case 'u': {
                    auto hi = parseHex4();
                    if (!hi) return std::unexpected(hi.error());
                    char32_t cp = *hi;
                    if (cp >= 0xD800u && cp <= 0xDBFFu && pos_ + 2 <= text_.size() &&
                        text_[pos_] == '\\' && text_[pos_ + 1] == 'u') {
                        pos_ += 2;
                        auto lo = parseHex4();
                        if (!lo) return std::unexpected(lo.error());
                        if (*lo >= 0xDC00u && *lo <= 0xDFFFu) {
                            cp = 0x10000u + (((cp - 0xD800u) << 10) | (*lo - 0xDC00u));
                        }
                    }
                    appendUtf8Scalar(out, cp);
                    break;
                }
                default:
                    return std::unexpected(ErrorCode::invalid_argument);
                }
            } else {
                out.push_back(c);
            }
        }
        return std::unexpected(ErrorCode::invalid_argument);
    }

    Result<JsonValue> parseNumber() noexcept {
        const std::size_t start = pos_;
        if (text_[pos_] == '-') ++pos_;
        bool is_float = false;
        // RFC 8259 수 문법: 정수부·소수부·지수부마다 숫자가 최소 1개 있어야 한다 ("1." · "1e" · "-" 거부).
        // 부동소수 변환 경로(from_chars / strtod_l)가 받는 모양이 달라도 같은 입력을 같게 판정하도록 여기서 먼저 검사한다.
        const auto skipDigits = [this]() noexcept {
            const std::size_t first = pos_;
            while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') ++pos_;
            return pos_ != first;
        };
        if (!skipDigits()) return std::unexpected(ErrorCode::invalid_argument);
        if (pos_ < text_.size() && text_[pos_] == '.') {
            is_float = true;
            ++pos_;
            if (!skipDigits()) return std::unexpected(ErrorCode::invalid_argument);
        }
        if (pos_ < text_.size() && (text_[pos_] == 'e' || text_[pos_] == 'E')) {
            is_float = true;
            ++pos_;
            if (pos_ < text_.size() && (text_[pos_] == '+' || text_[pos_] == '-')) ++pos_;
            if (!skipDigits()) return std::unexpected(ErrorCode::invalid_argument);
        }
        const std::string_view slice = text_.substr(start, pos_ - start);
        if (!is_float) {
            std::int64_t v = 0;
            const auto [ptr, ec] = std::from_chars(slice.data(), slice.data() + slice.size(), v);
            if (ec == std::errc{} && ptr == slice.data() + slice.size()) return JsonValue{v};
        }
        auto d = parseJsonDouble(slice);
        if (!d) return std::unexpected(d.error());
        return JsonValue{*d};
    }

    Result<JsonValue> parseArray(int depth) {
        ++pos_;
        JsonValue::Array arr;
        skipWs();
        if (pos_ < text_.size() && text_[pos_] == ']') {
            ++pos_;
            return JsonValue{std::move(arr)};
        }
        while (pos_ < text_.size()) {
            auto elem = parseValue(depth);
            if (!elem) return elem;
            arr.push_back(std::move(*elem));
            skipWs();
            if (pos_ < text_.size() && text_[pos_] == ',') {
                ++pos_;
                continue;
            }
            if (pos_ < text_.size() && text_[pos_] == ']') {
                ++pos_;
                return JsonValue{std::move(arr)};
            }
            return std::unexpected(ErrorCode::invalid_argument);
        }
        return std::unexpected(ErrorCode::invalid_argument);
    }

    Result<JsonValue> parseObject(int depth) {
        ++pos_;
        JsonValue::Object obj;
        skipWs();
        if (pos_ < text_.size() && text_[pos_] == '}') {
            ++pos_;
            return JsonValue{std::move(obj)};
        }
        while (pos_ < text_.size()) {
            skipWs();
            auto key = parseString();
            if (!key) return std::unexpected(key.error());
            skipWs();
            if (pos_ >= text_.size() || text_[pos_] != ':') return std::unexpected(ErrorCode::invalid_argument);
            ++pos_;
            auto val = parseValue(depth);
            if (!val) return val;
            obj.emplace_back(std::move(*key), std::move(*val));
            skipWs();
            if (pos_ < text_.size() && text_[pos_] == ',') {
                ++pos_;
                continue;
            }
            if (pos_ < text_.size() && text_[pos_] == '}') {
                ++pos_;
                return JsonValue{std::move(obj)};
            }
            return std::unexpected(ErrorCode::invalid_argument);
        }
        return std::unexpected(ErrorCode::invalid_argument);
    }

    std::string_view text_;
    std::size_t pos_{};
};

LspPosition parsePosition(const JsonValue* node) noexcept {
    if (!node) return {};
    const auto line = node->find("line") ? node->find("line")->asInt() : std::nullopt;
    const auto ch = node->find("character") ? node->find("character")->asInt() : std::nullopt;
    return LspPosition{
        static_cast<std::uint32_t>(std::max<std::int64_t>(0, line.value_or(0))),
        static_cast<std::uint32_t>(std::max<std::int64_t>(0, ch.value_or(0))),
    };
}

LspRange parseRange(const JsonValue* node) noexcept {
    if (!node) return {};
    return LspRange{
        parsePosition(node->find("start")),
        parsePosition(node->find("end")),
    };
}

void appendPositionJson(std::string& out, LspPosition pos) {
    out += "{\"line\":";
    out += std::to_string(pos.line);
    out += ",\"character\":";
    out += std::to_string(pos.character);
    out.push_back('}');
}

enum class PendingKind : std::uint8_t {
    initialize,
    shutdown,
    completion,
    hover,
    definition,
};

struct PendingRequest {
    std::uint64_t id{};
    PendingKind kind{};
    std::string uri;
    std::uint64_t revision{};
    bool cancelled{};
};

} // namespace

// ---------- 공개 유틸리티 ----------

Result<LspPosition> utf8ByteToLspPosition(const TextDocument& document, std::size_t byte_offset) {
    return utf8ByteToLspPositionImpl(document, byte_offset);
}

Result<LspPosition> utf8ByteToLspPosition(const TextDocumentSnapshot& snapshot, std::size_t byte_offset) {
    if (!snapshot.valid()) return std::unexpected(ErrorCode::invalid_argument);
    return utf8ByteToLspPositionImpl(snapshot, byte_offset);
}

Result<std::size_t> lspPositionToUtf8Byte(const TextDocument& document, LspPosition position) {
    return lspPositionToUtf8ByteImpl(document, position);
}

Result<std::size_t> lspPositionToUtf8Byte(const TextDocumentSnapshot& snapshot, LspPosition position) {
    if (!snapshot.valid()) return std::unexpected(ErrorCode::invalid_argument);
    return lspPositionToUtf8ByteImpl(snapshot, position);
}

Result<void> validateDiagnostics(const TextDocument& document, const VersionedDiagnostics& diagnostics) noexcept {
    if (diagnostics.revision != document.revision()) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    return {};
}

Result<void> validateCompletion(const TextDocument& document, const VersionedCompletionList& completion) noexcept {
    if (completion.revision != document.revision()) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    return {};
}

Result<void> validateNavigation(const TextDocument& document, const VersionedNavigationResult& navigation) noexcept {
    if (navigation.revision != document.revision()) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    return {};
}

Result<std::string> encodeLspFrame(std::string_view json_payload) {
    if (json_payload.empty() || json_payload.size() > lsp_max_frame_bytes) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    try {
        std::string frame;
        frame.reserve(32 + json_payload.size());
        frame += "Content-Length: ";
        frame += std::to_string(json_payload.size());
        frame += "\r\n\r\n";
        frame.append(json_payload.data(), json_payload.size());
        return frame;
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<std::vector<std::string>> LspFrameDecoder::feed(std::span<const char> bytes) {
    try {
        if (!bytes.empty()) {
            if (buffer_.size() + bytes.size() > lsp_max_frame_bytes + 4096) {
                return std::unexpected(ErrorCode::limit_exceeded);
            }
            buffer_.append(bytes.data(), bytes.size());
        }

        std::vector<std::string> frames;
        while (!buffer_.empty()) {
            const std::size_t header_end = buffer_.find("\r\n\r\n");
            if (header_end == std::string::npos) {
                if (buffer_.size() > 4096) return std::unexpected(ErrorCode::invalid_argument);
                break;
            }

            std::string_view header_block(buffer_.data(), header_end);
            std::size_t content_length = 0;
            bool saw_length = false;
            std::size_t header_lines = 0;
            std::size_t cursor = 0;

            while (cursor <= header_block.size()) {
                const std::size_t crlf = header_block.find("\r\n", cursor);
                const std::string_view line = (crlf == std::string_view::npos)
                    ? header_block.substr(cursor)
                    : header_block.substr(cursor, crlf - cursor);
                ++header_lines;
                if (header_lines > 16) return std::unexpected(ErrorCode::invalid_argument);

                const std::size_t colon = line.find(':');
                if (colon == std::string_view::npos || colon == 0) {
                    return std::unexpected(ErrorCode::invalid_argument);
                }
                std::string key(line.substr(0, colon));
                for (char& ch : key) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                std::string_view val = line.substr(colon + 1);
                while (!val.empty() && (val.front() == ' ' || val.front() == '\t')) val.remove_prefix(1);
                while (!val.empty() && (val.back() == ' ' || val.back() == '\t')) val.remove_suffix(1);

                if (key == "content-length") {
                    if (saw_length || val.empty()) return std::unexpected(ErrorCode::invalid_argument);
                    std::size_t parsed = 0;
                    const auto [ptr, ec] = std::from_chars(val.data(), val.data() + val.size(), parsed);
                    if (ec != std::errc{} || ptr != val.data() + val.size() || parsed == 0) {
                        return std::unexpected(ErrorCode::invalid_argument);
                    }
                    if (parsed > lsp_max_frame_bytes) return std::unexpected(ErrorCode::limit_exceeded);
                    content_length = parsed;
                    saw_length = true;
                }

                if (crlf == std::string_view::npos) break;
                cursor = crlf + 2;
            }

            if (!saw_length) return std::unexpected(ErrorCode::invalid_argument);

            const std::size_t body_start = header_end + 4;
            if (buffer_.size() - body_start < content_length) {
                break;
            }

            frames.emplace_back(buffer_.substr(body_start, content_length));
            buffer_.erase(0, body_start + content_length);
        }
        return frames;
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

// ---------- LspClientSession ----------

struct LspClientSession::Impl {
    LspSessionState state{LspSessionState::created};
    std::uint64_t next_id{1};
    std::string outgoing;
    LspFrameDecoder decoder;
    std::unordered_map<std::string, std::uint64_t> open_docs;
    std::unordered_map<std::uint64_t, PendingRequest> pending;
    LspSessionStats stats;

    Result<void> queueMessage(std::string_view payload) {
        auto frame = encodeLspFrame(payload);
        if (!frame) return std::unexpected(frame.error());
        try {
            outgoing.append(*frame);
            return {};
        } catch (const std::bad_alloc&) {
            return std::unexpected(ErrorCode::out_of_memory);
        }
    }

    Result<void> sendCancelNotification(std::uint64_t request_id) {
        std::string json = "{\"jsonrpc\":\"2.0\",\"method\":\"$/cancelRequest\",\"params\":{\"id\":";
        json += std::to_string(request_id);
        json += "}}";
        auto queued = queueMessage(json);
        if (!queued) return queued;
        ++stats.cancellations_sent;
        return {};
    }

    Result<void> cancelStaleRequestsForUri(std::string_view uri, std::uint64_t new_revision) {
        for (auto& [id, req] : pending) {
            if (!req.cancelled && req.uri == uri && req.revision != new_revision &&
                (req.kind == PendingKind::completion || req.kind == PendingKind::hover || req.kind == PendingKind::definition)) {
                req.cancelled = true;
                auto res = sendCancelNotification(id);
                if (!res) return res;
            }
        }
        return {};
    }

    Result<void> cancelAllRequestsForUri(std::string_view uri) {
        for (auto& [id, req] : pending) {
            if (!req.cancelled && req.uri == uri &&
                (req.kind == PendingKind::completion || req.kind == PendingKind::hover || req.kind == PendingKind::definition)) {
                req.cancelled = true;
                auto res = sendCancelNotification(id);
                if (!res) return res;
            }
        }
        return {};
    }

    Result<std::uint64_t> sendPositionRequest(
        PendingKind kind,
        std::string_view method,
        std::string_view uri,
        std::uint64_t expected_revision,
        LspPosition position) {
        if (state != LspSessionState::running) return std::unexpected(ErrorCode::invalid_argument);
        auto it = open_docs.find(std::string(uri));
        if (it == open_docs.end()) return std::unexpected(ErrorCode::invalid_argument);
        if (it->second != expected_revision) return std::unexpected(ErrorCode::stale_handle);

        try {
            const std::uint64_t id = next_id++;
            std::string json = "{\"jsonrpc\":\"2.0\",\"id\":";
            json += std::to_string(id);
            json += ",\"method\":";
            appendJsonString(json, method);
            json += ",\"params\":{\"textDocument\":{\"uri\":";
            appendJsonString(json, uri);
            json += "},\"position\":";
            appendPositionJson(json, position);
            json += "}}";

            auto queued = queueMessage(json);
            if (!queued) return std::unexpected(queued.error());
            pending.emplace(id, PendingRequest{id, kind, std::string(uri), expected_revision, false});
            ++stats.requests_sent;
            return id;
        } catch (const std::bad_alloc&) {
            return std::unexpected(ErrorCode::out_of_memory);
        }
    }
};

LspClientSession::LspClientSession(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}
LspClientSession::~LspClientSession() noexcept = default;

Result<std::unique_ptr<LspClientSession>> LspClientSession::create() {
    try {
        return std::unique_ptr<LspClientSession>(new LspClientSession(std::make_unique<Impl>()));
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

LspSessionState LspClientSession::state() const noexcept { return impl_->state; }

LspSessionStats LspClientSession::stats() const noexcept {
    auto s = impl_->stats;
    s.pending_requests = impl_->pending.size();
    return s;
}

Result<std::uint64_t> LspClientSession::initialize(std::string_view root_uri, std::string_view client_name) {
    if (impl_->state != LspSessionState::created) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    try {
        const std::uint64_t id = impl_->next_id++;
        std::string json = "{\"jsonrpc\":\"2.0\",\"id\":";
        json += std::to_string(id);
        json += ",\"method\":\"initialize\",\"params\":{\"processId\":null,\"clientInfo\":{\"name\":";
        appendJsonString(json, client_name);
        json += "},\"rootUri\":";
        if (root_uri.empty()) json += "null";
        else appendJsonString(json, root_uri);
        json += ",\"capabilities\":{\"general\":{\"positionEncodings\":[\"utf-16\"]},"
                "\"textDocument\":{\"publishDiagnostics\":{\"versionSupport\":true},"
                "\"completion\":{},\"hover\":{},\"definition\":{}}}}}";

        auto queued = impl_->queueMessage(json);
        if (!queued) return std::unexpected(queued.error());
        impl_->pending.emplace(id, PendingRequest{id, PendingKind::initialize, {}, 0, false});
        impl_->state = LspSessionState::initializing;
        ++impl_->stats.requests_sent;
        return id;
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<std::uint64_t> LspClientSession::shutdown() {
    if (impl_->state != LspSessionState::running) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    try {
        const std::uint64_t id = impl_->next_id++;
        std::string json = "{\"jsonrpc\":\"2.0\",\"id\":";
        json += std::to_string(id);
        json += ",\"method\":\"shutdown\",\"params\":null}";
        auto queued = impl_->queueMessage(json);
        if (!queued) return std::unexpected(queued.error());
        impl_->pending.emplace(id, PendingRequest{id, PendingKind::shutdown, {}, 0, false});
        impl_->state = LspSessionState::shutting_down;
        ++impl_->stats.requests_sent;
        return id;
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<void> LspClientSession::exit() {
    if (impl_->state == LspSessionState::exited) {
        return std::unexpected(ErrorCode::closed);
    }
    auto queued = impl_->queueMessage("{\"jsonrpc\":\"2.0\",\"method\":\"exit\",\"params\":null}");
    if (!queued) return queued;
    impl_->state = LspSessionState::exited;
    impl_->pending.clear();
    impl_->open_docs.clear();
    return {};
}

Result<void> LspClientSession::openDocument(
    std::string_view uri,
    std::string_view language_id,
    const TextDocument& document) {
    if (impl_->state != LspSessionState::running) return std::unexpected(ErrorCode::invalid_argument);
    if (uri.empty() || language_id.empty()) return std::unexpected(ErrorCode::invalid_argument);

    auto text = document.fullText();
    if (!text) return std::unexpected(text.error());

    try {
        std::string json = "{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/didOpen\",\"params\":{\"textDocument\":{\"uri\":";
        appendJsonString(json, uri);
        json += ",\"languageId\":";
        appendJsonString(json, language_id);
        json += ",\"version\":";
        json += std::to_string(document.revision());
        json += ",\"text\":";
        appendJsonString(json, *text);
        json += "}}}";

        auto queued = impl_->queueMessage(json);
        if (!queued) return queued;
        impl_->open_docs[std::string(uri)] = document.revision();
        return {};
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<void> LspClientSession::changeDocument(std::string_view uri, const TextDocument& document) {
    if (impl_->state != LspSessionState::running) return std::unexpected(ErrorCode::invalid_argument);
    auto it = impl_->open_docs.find(std::string(uri));
    if (it == impl_->open_docs.end()) return std::unexpected(ErrorCode::invalid_argument);
    if (document.revision() <= it->second) return std::unexpected(ErrorCode::stale_handle);

    auto text = document.fullText();
    if (!text) return std::unexpected(text.error());

    try {
        auto cancelled = impl_->cancelStaleRequestsForUri(uri, document.revision());
        if (!cancelled) return cancelled;

        std::string json = "{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/didChange\",\"params\":{\"textDocument\":{\"uri\":";
        appendJsonString(json, uri);
        json += ",\"version\":";
        json += std::to_string(document.revision());
        json += "},\"contentChanges\":[{\"text\":";
        appendJsonString(json, *text);
        json += "}]}}";

        auto queued = impl_->queueMessage(json);
        if (!queued) return queued;
        it->second = document.revision();
        return {};
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<void> LspClientSession::closeDocument(std::string_view uri) {
    if (impl_->state != LspSessionState::running) return std::unexpected(ErrorCode::invalid_argument);
    auto it = impl_->open_docs.find(std::string(uri));
    if (it == impl_->open_docs.end()) return std::unexpected(ErrorCode::invalid_argument);

    try {
        auto cancelled = impl_->cancelAllRequestsForUri(uri);
        if (!cancelled) return cancelled;

        std::string json = "{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/didClose\",\"params\":{\"textDocument\":{\"uri\":";
        appendJsonString(json, uri);
        json += "}}}";
        auto queued = impl_->queueMessage(json);
        if (!queued) return queued;
        impl_->open_docs.erase(it);
        return {};
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<std::uint64_t> LspClientSession::requestCompletion(
    std::string_view uri, std::uint64_t expected_revision, LspPosition position) {
    return impl_->sendPositionRequest(PendingKind::completion, "textDocument/completion", uri, expected_revision, position);
}

Result<std::uint64_t> LspClientSession::requestHover(
    std::string_view uri, std::uint64_t expected_revision, LspPosition position) {
    return impl_->sendPositionRequest(PendingKind::hover, "textDocument/hover", uri, expected_revision, position);
}

Result<std::uint64_t> LspClientSession::requestDefinition(
    std::string_view uri, std::uint64_t expected_revision, LspPosition position) {
    return impl_->sendPositionRequest(PendingKind::definition, "textDocument/definition", uri, expected_revision, position);
}

Result<void> LspClientSession::cancelRequest(std::uint64_t request_id) {
    auto it = impl_->pending.find(request_id);
    if (it == impl_->pending.end()) return std::unexpected(ErrorCode::stale_handle);
    if (it->second.cancelled) return {};
    it->second.cancelled = true;
    return impl_->sendCancelNotification(request_id);
}

std::string LspClientSession::takeOutgoing() {
    std::string out;
    out.swap(impl_->outgoing);
    return out;
}

Result<std::vector<LspEvent>> LspClientSession::feedIncoming(std::span<const char> bytes) {
    auto frames = impl_->decoder.feed(bytes);
    if (!frames) return std::unexpected(frames.error());

    try {
        std::vector<LspEvent> events;
        for (const auto& payload : *frames) {
            JsonParser parser(payload);
            auto parsed = parser.parse();
            if (!parsed) return std::unexpected(parsed.error());

            if (const auto* method_node = parsed->find("method"); method_node && !parsed->find("id")) {
                const std::string method = method_node->asString();
                if (method == "textDocument/publishDiagnostics") {
                    const auto* params = parsed->find("params");
                    if (!params) continue;
                    const std::string uri = params->find("uri") ? params->find("uri")->asString() : std::string{};
                    auto doc_it = impl_->open_docs.find(uri);
                    if (doc_it == impl_->open_docs.end()) {
                        ++impl_->stats.stale_diagnostics_ignored;
                        continue;
                    }
                    const auto version_opt = params->find("version") ? params->find("version")->asInt() : std::nullopt;
                    const std::uint64_t diag_rev = version_opt
                        ? static_cast<std::uint64_t>(std::max<std::int64_t>(0, *version_opt))
                        : doc_it->second;
                    if (version_opt && diag_rev != doc_it->second) {
                        ++impl_->stats.stale_diagnostics_ignored;
                        continue;
                    }
                    VersionedDiagnostics diags;
                    diags.uri = uri;
                    diags.revision = diag_rev;
                    if (const auto* arr_node = params->find("diagnostics")) {
                        if (const auto* arr = std::get_if<JsonValue::Array>(&arr_node->data)) {
                            for (const auto& item : *arr) {
                                LanguageDiagnostic d;
                                d.range = parseRange(item.find("range"));
                                const auto sev = item.find("severity") ? item.find("severity")->asInt() : std::nullopt;
                                if (sev && *sev >= 1 && *sev <= 4) {
                                    d.severity = static_cast<DiagnosticSeverity>(*sev);
                                }
                                if (const auto* code = item.find("code")) {
                                    if (const auto ci = code->asInt()) d.code = std::to_string(*ci);
                                    else d.code = code->asString();
                                }
                                d.source = item.find("source") ? item.find("source")->asString() : std::string{};
                                d.message = item.find("message") ? item.find("message")->asString() : std::string{};
                                diags.items.push_back(std::move(d));
                            }
                        }
                    }
                    events.push_back(std::move(diags));
                }
                continue;
            }

            const auto* id_node = parsed->find("id");
            if (!id_node) continue;
            const auto id_val = id_node->asInt();
            if (!id_val || *id_val < 0) continue;
            const auto req_id = static_cast<std::uint64_t>(*id_val);

            auto pit = impl_->pending.find(req_id);
            if (pit == impl_->pending.end()) {
                ++impl_->stats.stale_replies_ignored;
                continue;
            }
            const PendingRequest req = std::move(pit->second);
            impl_->pending.erase(pit);

            if (req.cancelled) {
                ++impl_->stats.cancelled_replies_ignored;
                continue;
            }
            if (req.kind == PendingKind::completion || req.kind == PendingKind::hover || req.kind == PendingKind::definition) {
                auto doc_it = impl_->open_docs.find(req.uri);
                if (doc_it == impl_->open_docs.end() || doc_it->second != req.revision) {
                    ++impl_->stats.stale_replies_ignored;
                    continue;
                }
            }

            if (const auto* err = parsed->find("error")) {
                LspRequestError e;
                e.request_id = req_id;
                e.code = static_cast<std::int32_t>(err->find("code") ? err->find("code")->asInt().value_or(0) : 0);
                e.message = err->find("message") ? err->find("message")->asString() : std::string{};
                events.push_back(std::move(e));
                continue;
            }

            const auto* result = parsed->find("result");
            if (req.kind == PendingKind::initialize) {
                LspServerInitialized init;
                if (result) {
                    if (const auto* info = result->find("serverInfo")) {
                        init.server_name = info->find("name") ? info->find("name")->asString() : std::string{};
                    }
                    if (const auto* caps = result->find("capabilities")) {
                        init.completion_supported = caps->find("completionProvider") != nullptr &&
                            !std::holds_alternative<std::nullptr_t>(caps->find("completionProvider")->data);
                        init.hover_supported = caps->find("hoverProvider") != nullptr &&
                            !std::holds_alternative<std::nullptr_t>(caps->find("hoverProvider")->data) &&
                            caps->find("hoverProvider")->asBool(true);
                        init.definition_supported = caps->find("definitionProvider") != nullptr &&
                            !std::holds_alternative<std::nullptr_t>(caps->find("definitionProvider")->data) &&
                            caps->find("definitionProvider")->asBool(true);
                    }
                }
                impl_->state = LspSessionState::running;
                auto notified = impl_->queueMessage("{\"jsonrpc\":\"2.0\",\"method\":\"initialized\",\"params\":{}}");
                if (!notified) return std::unexpected(notified.error());
                events.push_back(std::move(init));
            } else if (req.kind == PendingKind::completion) {
                VersionedCompletionList list{req_id, req.uri, req.revision, {}};
                if (result) {
                    const JsonValue::Array* items = std::get_if<JsonValue::Array>(&result->data);
                    if (!items && result->find("items")) {
                        items = std::get_if<JsonValue::Array>(&result->find("items")->data);
                    }
                    if (items) {
                        for (const auto& item : *items) {
                            CompletionItem ci;
                            ci.label = item.find("label") ? item.find("label")->asString() : std::string{};
                            ci.detail = item.find("detail") ? item.find("detail")->asString() : std::string{};
                            ci.insert_text = item.find("insertText") ? item.find("insertText")->asString() : ci.label;
                            ci.kind = static_cast<std::uint32_t>(item.find("kind") ? item.find("kind")->asInt().value_or(0) : 0);
                            list.items.push_back(std::move(ci));
                        }
                    }
                }
                events.push_back(std::move(list));
            } else if (req.kind == PendingKind::hover) {
                VersionedHoverResult hover{req_id, req.uri, req.revision, {}, std::nullopt};
                if (result && !std::holds_alternative<std::nullptr_t>(result->data)) {
                    if (const auto* contents = result->find("contents")) {
                        if (const auto* s = std::get_if<std::string>(&contents->data)) {
                            hover.contents = *s;
                        } else if (contents->find("value")) {
                            hover.contents = contents->find("value")->asString();
                        }
                    }
                    if (const auto* r = result->find("range")) {
                        hover.range = parseRange(r);
                    }
                }
                events.push_back(std::move(hover));
            } else if (req.kind == PendingKind::definition) {
                VersionedNavigationResult nav{req_id, req.uri, req.revision, {}};
                if (result && !std::holds_alternative<std::nullptr_t>(result->data)) {
                    const auto pushLoc = [&](const JsonValue& loc) {
                        if (const auto* u = loc.find("uri")) {
                            nav.locations.push_back(LanguageLocation{u->asString(), parseRange(loc.find("range"))});
                        } else if (const auto* tu = loc.find("targetUri")) {
                            nav.locations.push_back(LanguageLocation{
                                tu->asString(),
                                parseRange(loc.find("targetSelectionRange") ? loc.find("targetSelectionRange") : loc.find("targetRange"))});
                        }
                    };
                    if (const auto* arr = std::get_if<JsonValue::Array>(&result->data)) {
                        for (const auto& loc : *arr) pushLoc(loc);
                    } else {
                        pushLoc(*result);
                    }
                }
                events.push_back(std::move(nav));
            }
        }
        return events;
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

} // namespace graphics_ui::core
