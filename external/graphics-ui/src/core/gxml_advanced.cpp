#include <graphics-ui/core/gxml_advanced.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstring>

namespace graphics_ui::core {
namespace {

constexpr std::array<std::byte, 8> kAotMagic = {
    std::byte{'G'}, std::byte{'U'}, std::byte{'I'}, std::byte{'A'},
    std::byte{1},   std::byte{0},   std::byte{0},   std::byte{0},
};
constexpr std::size_t kMaxAotBytes = 4 * 1024 * 1024;
constexpr std::uint32_t kMaxCount = 8192;
constexpr std::uint32_t kMaxStringLen = 4096;

std::string_view trim(std::string_view sv) noexcept {
    while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.front()))) sv.remove_prefix(1);
    while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.back()))) sv.remove_suffix(1);
    return sv;
}

std::optional<RenderColor> parseHexColor(std::string_view s) noexcept {
    s = trim(s);
    if (s.size() != 7 || s[0] != '#') return std::nullopt;
    auto hexByte = [](char hi, char lo) -> std::optional<std::uint8_t> {
        auto val = [](char c) -> int {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
            if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
            return -1;
        };
        const int a = val(hi), b = val(lo);
        if (a < 0 || b < 0) return std::nullopt;
        return static_cast<std::uint8_t>((a << 4) | b);
    };
    const auto r = hexByte(s[1], s[2]);
    const auto g = hexByte(s[3], s[4]);
    const auto b = hexByte(s[5], s[6]);
    if (!r || !g || !b) return std::nullopt;
    return RenderColor{*r, *g, *b, 255};
}

std::optional<double> parseDouble(std::string_view s) noexcept {
    s = trim(s);
    if (s.empty()) return std::nullopt;
    if (s.ends_with("px")) s.remove_suffix(2);
    if (s.ends_with("%")) s.remove_suffix(1);
    double out = 0.0;
    const auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), out);
    if (ec != std::errc{} || ptr != s.data() + s.size() || !std::isfinite(out)) return std::nullopt;
    return out;
}

std::optional<GcssPseudoState> parsePseudo(std::string_view s) noexcept {
    if (s == "hover") return GcssPseudoState::hover;
    if (s == "active" || s == "pressed") return GcssPseudoState::active;
    if (s == "focus") return GcssPseudoState::focus;
    if (s == "disabled") return GcssPseudoState::disabled;
    if (s == "checked") return GcssPseudoState::checked;
    if (s == "selected") return GcssPseudoState::selected;
    if (s == "first-child") return GcssPseudoState::first_child;
    if (s == "last-child") return GcssPseudoState::last_child;
    if (s == "focus-visible") return GcssPseudoState::focus_visible;
    if (s == "error") return GcssPseudoState::error;
    if (s == "root") return GcssPseudoState::root;
    return std::nullopt;
}

std::optional<MaterialKind> parseMaterialKind(std::string_view s) noexcept {
    s = trim(s);
    if (s.starts_with("material(") && s.ends_with(")")) {
        s.remove_prefix(9);
        s.remove_suffix(1);
        s = trim(s);
    }
    if (s == "none" || s == "solid") return MaterialKind::solid;
    if (s == "acrylic" || s == "acrylic_inspired") return MaterialKind::acrylic_inspired;
    if (s == "mica" || s == "mica_inspired") return MaterialKind::mica_inspired;
    if (s == "frosted" || s == "frosted_glass" || s == "glass") return MaterialKind::frosted_glass;
    if (s == "aero" || s == "aero_glass") return MaterialKind::aero_glass;
    if (s == "glossy") return MaterialKind::glossy;
    return std::nullopt;
}

std::uint64_t fnv1a64(std::span<const std::byte> data) noexcept {
    std::uint64_t h = 14695981039346656037ULL;
    for (const auto b : data) {
        h ^= static_cast<std::uint64_t>(std::to_integer<std::uint8_t>(b));
        h *= 1099511628211ULL;
    }
    return h;
}

// 바이너리 직렬화/역직렬화 헬퍼.
struct Writer {
    std::vector<std::byte> buf;

    template <typename T>
    void pod(const T& v) {
        const auto* p = reinterpret_cast<const std::byte*>(&v);
        buf.insert(buf.end(), p, p + sizeof(T));
    }

    void str(std::string_view s) {
        const auto len = static_cast<std::uint32_t>(s.size());
        pod(len);
        const auto* p = reinterpret_cast<const std::byte*>(s.data());
        buf.insert(buf.end(), p, p + len);
    }
};

struct Reader {
    std::span<const std::byte> data;
    std::size_t pos{0};

    template <typename T>
    bool pod(T& out) noexcept {
        if (pos + sizeof(T) > data.size()) return false;
        std::memcpy(&out, data.data() + pos, sizeof(T));
        pos += sizeof(T);
        return true;
    }

    bool str(std::string& out) {
        std::uint32_t len = 0;
        if (!pod(len) || len > kMaxStringLen || pos + len > data.size()) return false;
        out.assign(reinterpret_cast<const char*>(data.data() + pos), len);
        pos += len;
        return true;
    }
};

bool isValidXmlNameStart(char c) noexcept {
    const auto u = static_cast<unsigned char>(c);
    return std::isalpha(u) || c == '_';
}

bool isValidXmlNameChar(char c) noexcept {
    const auto u = static_cast<unsigned char>(c);
    return std::isalnum(u) || c == '_' || c == '-' || c == '.' || c == ':';
}

bool isValidXmlName(std::string_view name) noexcept {
    if (name.empty() || !isValidXmlNameStart(name.front())) return false;
    for (char c : name) {
        if (!isValidXmlNameChar(c)) return false;
    }
    return true;
}

void appendUtf8CodePoint(std::string& out, std::uint32_t cp) {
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

Result<std::string> unescapeXml(std::string_view raw) {
    std::string out;
    out.reserve(raw.size());
    std::size_t i = 0;
    while (i < raw.size()) {
        if (raw[i] != '&') {
            out.push_back(raw[i++]);
            continue;
        }
        const auto semi = raw.find(';', i + 1);
        if (semi == std::string_view::npos) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        const std::string_view ent = raw.substr(i + 1, semi - i - 1);
        if (ent == "lt") out.push_back('<');
        else if (ent == "gt") out.push_back('>');
        else if (ent == "amp") out.push_back('&');
        else if (ent == "quot") out.push_back('"');
        else if (ent == "apos") out.push_back('\'');
        else if (ent.starts_with("#x") || ent.starts_with("#X")) {
            std::uint32_t cp = 0;
            const auto hex = ent.substr(2);
            const auto [ptr, ec] = std::from_chars(hex.data(), hex.data() + hex.size(), cp, 16);
            if (ec != std::errc{} || ptr != hex.data() + hex.size() || cp == 0 || cp > 0x10FFFFu) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
            appendUtf8CodePoint(out, cp);
        } else if (ent.starts_with("#")) {
            std::uint32_t cp = 0;
            const auto dec = ent.substr(1);
            const auto [ptr, ec] = std::from_chars(dec.data(), dec.data() + dec.size(), cp, 10);
            if (ec != std::errc{} || ptr != dec.data() + dec.size() || cp == 0 || cp > 0x10FFFFu) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
            appendUtf8CodePoint(out, cp);
        } else {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        i = semi + 1;
    }
    return out;
}

struct ParsedGxmlDocument {
    std::vector<GxmlTemplateNode> nodes;
    std::unordered_map<std::string, std::string> namespaces;
    std::vector<std::string> imports;
    std::unordered_map<std::string, std::vector<GxmlTemplateNode>> user_controls;
};

struct OpenTagFrame {
    std::string full_tag;
    std::optional<std::uint32_t> node_index;
    bool is_user_control_def{false};
    std::string user_control_name;
};

Result<ParsedGxmlDocument> parseGxmlHierarchy(std::string_view gxml) {
    ParsedGxmlDocument doc;
    std::vector<OpenTagFrame> stack;
    std::size_t i = 0;

    auto activeNodes = [&]() -> std::vector<GxmlTemplateNode>& {
        for (auto it = stack.rbegin(); it != stack.rend(); ++it) {
            if (it->is_user_control_def) {
                return doc.user_controls[it->user_control_name];
            }
        }
        return doc.nodes;
    };

    auto activeParentIndex = [&]() -> std::optional<std::uint32_t> {
        for (auto it = stack.rbegin(); it != stack.rend(); ++it) {
            if (it->is_user_control_def) return std::nullopt;
            if (it->node_index) return it->node_index;
        }
        return std::nullopt;
    };

    while (i < gxml.size()) {
        // 태그 사이의 텍스트 콘텐츠 처리.
        if (gxml[i] != '<') {
            const auto next_lt = gxml.find('<', i);
            const std::string_view raw_text = gxml.substr(i, next_lt == std::string_view::npos ? gxml.size() - i : next_lt - i);
            const std::string_view trimmed = trim(raw_text);
            if (!trimmed.empty()) {
                if (stack.empty() || !stack.back().node_index) {
                    return std::unexpected(ErrorCode::invalid_argument);
                }
                auto decoded = unescapeXml(trimmed);
                if (!decoded) return std::unexpected(decoded.error());
                auto& target = activeNodes()[*stack.back().node_index];
                if (target.text_template.empty()) {
                    target.text_template = std::move(*decoded);
                }
            }
            if (next_lt == std::string_view::npos) break;
            i = next_lt;
            continue;
        }

        // XML 주석 <!-- ... --> 처리.
        if (gxml.substr(i).starts_with("<!--")) {
            const auto end_comment = gxml.find("-->", i + 4);
            if (end_comment == std::string_view::npos) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
            i = end_comment + 3;
            continue;
        }

        // XML 선언 <?xml ... ?> 처리.
        if (gxml.substr(i).starts_with("<?")) {
            const auto end_pi = gxml.find("?>", i + 2);
            if (end_pi == std::string_view::npos) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
            i = end_pi + 2;
            continue;
        }

        ++i; // '<' 건너뛰기.
        if (i >= gxml.size()) return std::unexpected(ErrorCode::invalid_argument);

        // 닫는 태그 </Tag> 엄격 스택 매칭 검증.
        if (gxml[i] == '/') {
            ++i;
            const auto close = gxml.find('>', i);
            if (close == std::string_view::npos) return std::unexpected(ErrorCode::invalid_argument);
            const std::string_view closing_tag = trim(gxml.substr(i, close - i));
            if (closing_tag.empty() || !isValidXmlName(closing_tag) || stack.empty()) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
            if (stack.back().full_tag != closing_tag) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
            stack.pop_back();
            i = close + 1;
            continue;
        }

        // 여는 태그 또는 self-closing 태그 끝 '>' 찾기(따옴표 내부 '>' 무시).
        std::size_t close = std::string_view::npos;
        bool in_quote = false;
        char quote_char = '\0';
        for (std::size_t k = i; k < gxml.size(); ++k) {
            const char ch = gxml[k];
            if (in_quote) {
                if (ch == quote_char) in_quote = false;
            } else {
                if (ch == '"' || ch == '\'') {
                    in_quote = true;
                    quote_char = ch;
                } else if (ch == '<') {
                    return std::unexpected(ErrorCode::invalid_argument);
                } else if (ch == '>') {
                    close = k;
                    break;
                }
            }
        }
        if (close == std::string_view::npos || in_quote) {
            return std::unexpected(ErrorCode::invalid_argument);
        }

        std::string_view inside = trim(gxml.substr(i, close - i));
        bool self_closing = false;
        if (inside.ends_with("/")) {
            self_closing = true;
            inside.remove_suffix(1);
            inside = trim(inside);
        }
        if (inside.empty()) return std::unexpected(ErrorCode::invalid_argument);

        std::size_t sp = 0;
        while (sp < inside.size() && !std::isspace(static_cast<unsigned char>(inside[sp]))) ++sp;
        const std::string_view full_tag = inside.substr(0, sp);
        if (!isValidXmlName(full_tag)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }

        // 속성 파싱(중복 속성 거부 + XML Entity Escaping 해제).
        std::unordered_map<std::string, std::string> raw_attrs;
        std::size_t p = sp;
        while (p < inside.size()) {
            while (p < inside.size() && std::isspace(static_cast<unsigned char>(inside[p]))) ++p;
            if (p >= inside.size()) break;
            const auto eq = inside.find('=', p);
            if (eq == std::string_view::npos) return std::unexpected(ErrorCode::invalid_argument);
            const auto key = trim(inside.substr(p, eq - p));
            if (!isValidXmlName(key)) return std::unexpected(ErrorCode::invalid_argument);
            p = eq + 1;
            while (p < inside.size() && std::isspace(static_cast<unsigned char>(inside[p]))) ++p;
            if (p >= inside.size() || (inside[p] != '"' && inside[p] != '\'')) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
            const char q = inside[p++];
            const auto end_q = inside.find(q, p);
            if (end_q == std::string_view::npos) return std::unexpected(ErrorCode::invalid_argument);
            const auto raw_val = inside.substr(p, end_q - p);
            p = end_q + 1;

            auto decoded_val = unescapeXml(raw_val);
            if (!decoded_val) return std::unexpected(decoded_val.error());
            const std::string key_str(key);
            if (raw_attrs.contains(key_str)) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
            raw_attrs.emplace(key_str, std::move(*decoded_val));
        }

        // Namespace 선언(xmlns / xmlns:prefix) 수집.
        for (auto it = raw_attrs.begin(); it != raw_attrs.end(); ) {
            if (it->first == "xmlns") {
                doc.namespaces[""] = it->second;
                it = raw_attrs.erase(it);
            } else if (it->first.starts_with("xmlns:")) {
                doc.namespaces[it->first.substr(6)] = it->second;
                it = raw_attrs.erase(it);
            } else {
                ++it;
            }
        }

        // <Import src="..."/> 지시문 처리.
        if (full_tag == "Import") {
            const auto src_it = raw_attrs.find("src");
            if (src_it == raw_attrs.end() || src_it->second.empty()) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
            doc.imports.push_back(src_it->second);
            if (!self_closing) {
                stack.push_back(OpenTagFrame{std::string(full_tag), std::nullopt, false, {}});
            }
            i = close + 1;
            continue;
        }

        // <UserControl name="..."/> 또는 <ControlTemplate target="..."/> 템플릿 정의 처리.
        if (full_tag == "UserControl" || full_tag == "ControlTemplate") {
            const std::string key_attr = (full_tag == "UserControl") ? "name" : "target";
            const auto name_it = raw_attrs.find(key_attr);
            if (name_it == raw_attrs.end() || name_it->second.empty()) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
            doc.user_controls[name_it->second].clear();
            if (!self_closing) {
                stack.push_back(OpenTagFrame{std::string(full_tag), std::nullopt, true, name_it->second});
            }
            i = close + 1;
            continue;
        }

        GxmlTemplateNode node;
        if (const auto colon = full_tag.find(':'); colon != std::string_view::npos) {
            node.namespace_prefix = std::string(full_tag.substr(0, colon));
            node.tag = std::string(full_tag.substr(colon + 1));
        } else {
            node.tag = std::string(full_tag);
        }
        node.is_content_property = (node.tag.find('.') != std::string::npos);
        node.parent_index = activeParentIndex();

        for (auto& [k, v] : raw_attrs) {
            if (k == "id") node.id = std::move(v);
            else if (k == "class") node.class_name = std::move(v);
            else if (k == "g:if") node.condition_expr = std::move(v);
            else if (k == "g:for") node.repeat_source = std::move(v);
            else if (k == "theme") node.theme_resource_ref = std::move(v);
            else if (k == "text") node.text_template = std::move(v);
            else node.attributes.emplace(k, std::move(v));
        }

        auto& target_list = activeNodes();
        if (node.id.empty()) {
            node.id = node.tag + "_" + std::to_string(target_list.size());
        }
        const auto new_idx = static_cast<std::uint32_t>(target_list.size());
        target_list.push_back(std::move(node));
        if (!self_closing) {
            stack.push_back(OpenTagFrame{std::string(full_tag), new_idx, false, {}});
        }
        i = close + 1;
    }

    // 닫히지 않은 태그가 남아 있으면 엄격 거부.
    if (!stack.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    return doc;
}

Result<void> parseGcss(std::string_view gcss,
                       std::vector<GcssAdvancedRule>& out_rules,
                       std::vector<GcssKeyframes>& out_keyframes) {
    std::size_t i = 0;
    std::uint32_t order = 0;
    while (i < gcss.size()) {
        while (i < gcss.size() && std::isspace(static_cast<unsigned char>(gcss[i]))) ++i;
        if (i >= gcss.size()) break;
        if (gcss.substr(i).starts_with("/*")) {
            const auto end_comment = gcss.find("*/", i + 2);
            if (end_comment == std::string_view::npos) return std::unexpected(ErrorCode::invalid_argument);
            i = end_comment + 2;
            continue;
        }

        if (gcss.substr(i).starts_with("@media")) {
            i += 6;
            const auto brace_open = gcss.find('{', i);
            if (brace_open == std::string_view::npos) return std::unexpected(ErrorCode::invalid_argument);
            const auto cond_text = trim(gcss.substr(i, brace_open - i));
            if (cond_text.empty()) return std::unexpected(ErrorCode::invalid_argument);
            i = brace_open + 1;
            int depth = 1;
            std::size_t j = i;
            while (j < gcss.size() && depth > 0) {
                if (gcss[j] == '{') ++depth;
                else if (gcss[j] == '}') --depth;
                ++j;
            }
            if (depth != 0) return std::unexpected(ErrorCode::invalid_argument);
            const std::string_view body = gcss.substr(i, j - i - 1);
            i = j;

            GcssMediaCondition mc{};
            std::size_t cp = 0;
            bool parsed_any_cond = false;
            while (cp < cond_text.size()) {
                const auto lp = cond_text.find('(', cp);
                if (lp == std::string_view::npos) break;
                const auto rp = cond_text.find(')', lp + 1);
                if (rp == std::string_view::npos) return std::unexpected(ErrorCode::invalid_argument);
                const auto clause = trim(cond_text.substr(lp + 1, rp - lp - 1));
                cp = rp + 1;
                const auto colon = clause.find(':');
                if (colon == std::string_view::npos) return std::unexpected(ErrorCode::invalid_argument);
                const auto mk = trim(clause.substr(0, colon));
                const auto mv = trim(clause.substr(colon + 1));
                if (mk == "min-width") {
                    const auto d = parseDouble(mv);
                    if (!d || *d < 0.0) return std::unexpected(ErrorCode::invalid_argument);
                    mc.min_width = *d;
                } else if (mk == "max-width") {
                    const auto d = parseDouble(mv);
                    if (!d || *d < 0.0) return std::unexpected(ErrorCode::invalid_argument);
                    mc.max_width = *d;
                } else if (mk == "prefers-color-scheme") {
                    if (mv == "dark") mc.prefers_dark = true;
                    else if (mv == "light") mc.prefers_dark = false;
                    else return std::unexpected(ErrorCode::invalid_argument);
                } else if (mk == "density") {
                    if (mv == "compact") mc.density = ThemeDensity::compact;
                    else if (mv == "standard") mc.density = ThemeDensity::standard;
                    else if (mv == "comfortable") mc.density = ThemeDensity::comfortable;
                    else return std::unexpected(ErrorCode::invalid_argument);
                } else {
                    return std::unexpected(ErrorCode::invalid_argument);
                }
                parsed_any_cond = true;
            }
            if (!parsed_any_cond) return std::unexpected(ErrorCode::invalid_argument);

            std::vector<GcssAdvancedRule> sub_rules;
            std::vector<GcssKeyframes> sub_kf;
            if (auto sub_res = parseGcss(body, sub_rules, sub_kf); !sub_res) {
                return std::unexpected(sub_res.error());
            }
            for (auto& sr : sub_rules) {
                sr.media = mc;
                sr.source_order = order++;
                out_rules.push_back(std::move(sr));
            }
            for (auto& skf : sub_kf) {
                out_keyframes.push_back(std::move(skf));
            }
            continue;
        }

        if (gcss.substr(i).starts_with("@keyframes")) {
            i += 10;
            const auto brace_open = gcss.find('{', i);
            if (brace_open == std::string_view::npos) return std::unexpected(ErrorCode::invalid_argument);
            const auto kf_name = trim(gcss.substr(i, brace_open - i));
            if (kf_name.empty()) return std::unexpected(ErrorCode::invalid_argument);
            i = brace_open + 1;
            // 중첩 중괄호 끝 찾기.
            int depth = 1;
            std::size_t j = i;
            while (j < gcss.size() && depth > 0) {
                if (gcss[j] == '{') ++depth;
                else if (gcss[j] == '}') --depth;
                ++j;
            }
            if (depth != 0) return std::unexpected(ErrorCode::invalid_argument);
            const std::string_view body = gcss.substr(i, j - i - 1);
            i = j;

            GcssKeyframes kf;
            kf.name = std::string(kf_name);
            std::size_t k = 0;
            while (k < body.size()) {
                while (k < body.size() && std::isspace(static_cast<unsigned char>(body[k]))) ++k;
                if (k >= body.size()) break;
                const auto sb = body.find('{', k);
                const auto eb = body.find('}', sb == std::string_view::npos ? body.size() : sb);
                if (sb == std::string_view::npos || eb == std::string_view::npos) {
                    return std::unexpected(ErrorCode::invalid_argument);
                }
                const auto step_key = trim(body.substr(k, sb - k));
                double pct_val = 0.0;
                if (step_key == "from") {
                    pct_val = 0.0;
                } else if (step_key == "to") {
                    pct_val = 100.0;
                } else {
                    const auto pct = parseDouble(step_key);
                    if (!pct) return std::unexpected(ErrorCode::invalid_argument);
                    pct_val = *pct;
                }
                GcssKeyframeStep step;
                step.offset = std::clamp(pct_val / 100.0, 0.0, 1.0);
                std::string_view props = body.substr(sb + 1, eb - sb - 1);
                std::size_t p = 0;
                while (p < props.size()) {
                    const auto semi = props.find(';', p);
                    const auto decl = trim(props.substr(p, semi == std::string_view::npos ? props.size() - p : semi - p));
                    p = (semi == std::string_view::npos) ? props.size() : semi + 1;
                    if (decl.empty()) continue;
                    const auto colon = decl.find(':');
                    if (colon == std::string_view::npos) return std::unexpected(ErrorCode::invalid_argument);
                    const auto pk = trim(decl.substr(0, colon));
                    const auto pv = parseDouble(decl.substr(colon + 1));
                    if (!pv) return std::unexpected(ErrorCode::invalid_argument);
                    if (pk == "opacity") step.opacity = *pv;
                    else if (pk == "translate-x") step.translate_x = *pv;
                    else if (pk == "translate-y") step.translate_y = *pv;
                    else if (pk == "scale") step.scale = *pv;
                }
                kf.steps.push_back(step);
                k = eb + 1;
            }
            if (kf.steps.empty()) return std::unexpected(ErrorCode::invalid_argument);
            std::ranges::sort(kf.steps, {}, &GcssKeyframeStep::offset);
            out_keyframes.push_back(std::move(kf));
            continue;
        }

        const auto brace_open = gcss.find('{', i);
        const auto brace_close = gcss.find('}', brace_open == std::string_view::npos ? gcss.size() : brace_open);
        if (brace_open == std::string_view::npos || brace_close == std::string_view::npos) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        const auto selector_group = trim(gcss.substr(i, brace_open - i));
        const auto decls = gcss.substr(brace_open + 1, brace_close - brace_open - 1);
        i = brace_close + 1;
        if (selector_group.empty()) return std::unexpected(ErrorCode::invalid_argument);

        // 선언 블록 먼저 파싱(선택자 그룹의 각 규칙에 복제).
        GcssAdvancedRule decl_template;
        std::size_t p = 0;
        while (p < decls.size()) {
            const auto semi = decls.find(';', p);
            const auto decl = trim(decls.substr(p, semi == std::string_view::npos ? decls.size() - p : semi - p));
            p = (semi == std::string_view::npos) ? decls.size() : semi + 1;
            if (decl.empty()) continue;
            const auto colon = decl.find(':');
            if (colon == std::string_view::npos) return std::unexpected(ErrorCode::invalid_argument);
            const auto pk = trim(decl.substr(0, colon));
            const auto pv = trim(decl.substr(colon + 1));
            if (pk.starts_with("--")) {
                if (pk.size() <= 2 || pv.empty()) return std::unexpected(ErrorCode::invalid_argument);
                decl_template.custom_properties[std::string(pk)] = std::string(pv);
            } else if (pk == "color") {
                if (pv.starts_with("var(") || pv.starts_with("theme(")) {
                    decl_template.color_expr = std::string(pv);
                } else {
                    const auto c = parseHexColor(pv);
                    if (!c) return std::unexpected(ErrorCode::invalid_argument);
                    decl_template.color = *c;
                }
            } else if (pk == "background" || pk == "background-color") {
                if (pv.starts_with("var(") || pv.starts_with("theme(")) {
                    decl_template.background_expr = std::string(pv);
                } else {
                    const auto c = parseHexColor(pv);
                    if (!c) return std::unexpected(ErrorCode::invalid_argument);
                    decl_template.background = *c;
                }
            } else if (pk == "opacity") {
                const auto d = parseDouble(pv);
                if (!d || *d < 0.0 || *d > 1.0) return std::unexpected(ErrorCode::invalid_argument);
                decl_template.opacity = *d;
            } else if (pk == "material") {
                const auto m = parseMaterialKind(pv);
                if (!m) return std::unexpected(ErrorCode::invalid_argument);
                decl_template.material_ref = *m;
            } else if (pk == "animation") {
                decl_template.animation_name = std::string(pv);
            } else if (pk == "width") {
                const auto d = parseDouble(pv);
                if (!d || *d < 0.0) return std::unexpected(ErrorCode::invalid_argument);
                decl_template.extended.width = *d;
            } else if (pk == "height") {
                const auto d = parseDouble(pv);
                if (!d || *d < 0.0) return std::unexpected(ErrorCode::invalid_argument);
                decl_template.extended.height = *d;
            } else if (pk == "min-width") {
                const auto d = parseDouble(pv);
                if (!d || *d < 0.0) return std::unexpected(ErrorCode::invalid_argument);
                decl_template.extended.min_width = *d;
            } else if (pk == "max-width") {
                const auto d = parseDouble(pv);
                if (!d || *d < 0.0) return std::unexpected(ErrorCode::invalid_argument);
                decl_template.extended.max_width = *d;
            } else if (pk == "min-height") {
                const auto d = parseDouble(pv);
                if (!d || *d < 0.0) return std::unexpected(ErrorCode::invalid_argument);
                decl_template.extended.min_height = *d;
            } else if (pk == "max-height") {
                const auto d = parseDouble(pv);
                if (!d || *d < 0.0) return std::unexpected(ErrorCode::invalid_argument);
                decl_template.extended.max_height = *d;
            } else if (pk == "margin") {
                const auto d = parseDouble(pv);
                if (!d || *d < 0.0) return std::unexpected(ErrorCode::invalid_argument);
                decl_template.extended.margin = *d;
            } else if (pk == "padding") {
                const auto d = parseDouble(pv);
                if (!d || *d < 0.0) return std::unexpected(ErrorCode::invalid_argument);
                decl_template.extended.padding = *d;
            } else if (pk == "gap") {
                const auto d = parseDouble(pv);
                if (!d || *d < 0.0) return std::unexpected(ErrorCode::invalid_argument);
                decl_template.extended.gap = *d;
            } else if (pk == "flex-grow") {
                const auto d = parseDouble(pv);
                if (!d || *d < 0.0) return std::unexpected(ErrorCode::invalid_argument);
                decl_template.extended.flex_grow = *d;
            } else if (pk == "font-family") {
                std::string_view ff = pv;
                if (ff.size() >= 2 && ((ff.front() == '"' && ff.back() == '"') || (ff.front() == '\'' && ff.back() == '\''))) {
                    ff = ff.substr(1, ff.size() - 2);
                }
                if (ff.empty()) return std::unexpected(ErrorCode::invalid_argument);
                decl_template.extended.font_family = std::string(ff);
            } else if (pk == "font-size") {
                const auto d = parseDouble(pv);
                if (!d || *d <= 0.0) return std::unexpected(ErrorCode::invalid_argument);
                decl_template.extended.font_size = *d;
            } else if (pk == "font-weight") {
                const auto d = parseDouble(pv);
                if (!d || *d < 100.0 || *d > 900.0) return std::unexpected(ErrorCode::invalid_argument);
                decl_template.extended.font_weight = static_cast<std::uint16_t>(std::llround(*d));
            } else if (pk == "border-color") {
                const auto c = parseHexColor(pv);
                if (!c) return std::unexpected(ErrorCode::invalid_argument);
                decl_template.extended.border_color = *c;
            } else if (pk == "border-width") {
                const auto d = parseDouble(pv);
                if (!d || *d < 0.0) return std::unexpected(ErrorCode::invalid_argument);
                decl_template.extended.border_width = *d;
            } else if (pk == "border-radius") {
                const auto d = parseDouble(pv);
                if (!d || *d < 0.0) return std::unexpected(ErrorCode::invalid_argument);
                decl_template.extended.border_radius = *d;
            } else if (pk == "background-gradient") {
                // linear-gradient(#RRGGBB, #RRGGBB)
                std::string_view gv = pv;
                if (!gv.starts_with("linear-gradient(") || !gv.ends_with(")")) {
                    return std::unexpected(ErrorCode::invalid_argument);
                }
                gv.remove_prefix(16);
                gv.remove_suffix(1);
                const auto comma = gv.find(',');
                if (comma == std::string_view::npos) return std::unexpected(ErrorCode::invalid_argument);
                const auto c1 = parseHexColor(gv.substr(0, comma));
                const auto c2 = parseHexColor(gv.substr(comma + 1));
                if (!c1 || !c2) return std::unexpected(ErrorCode::invalid_argument);
                decl_template.extended.gradient_start = *c1;
                decl_template.extended.gradient_end = *c2;
            } else if (pk == "box-shadow") {
                // 예: "12px #000000"
                const auto sp = pv.find(' ');
                if (sp == std::string_view::npos) return std::unexpected(ErrorCode::invalid_argument);
                const auto rad = parseDouble(pv.substr(0, sp));
                const auto col = parseHexColor(pv.substr(sp + 1));
                if (!rad || *rad < 0.0 || !col) return std::unexpected(ErrorCode::invalid_argument);
                decl_template.extended.shadow_radius = *rad;
                decl_template.extended.shadow_color = *col;
            } else if (pk == "elevation") {
                const auto d = parseDouble(pv);
                if (!d || *d < 0.0) return std::unexpected(ErrorCode::invalid_argument);
                decl_template.extended.elevation = *d;
            } else if (pk == "transform") {
                if (pv.starts_with("translate(") && pv.ends_with(")")) {
                    const auto inner = pv.substr(10, pv.size() - 11);
                    const auto comma = inner.find(',');
                    if (comma == std::string_view::npos) return std::unexpected(ErrorCode::invalid_argument);
                    const auto tx = parseDouble(inner.substr(0, comma));
                    const auto ty = parseDouble(inner.substr(comma + 1));
                    if (!tx || !ty) return std::unexpected(ErrorCode::invalid_argument);
                    decl_template.extended.translate_x = *tx;
                    decl_template.extended.translate_y = *ty;
                } else if (pv.starts_with("scale(") && pv.ends_with(")")) {
                    const auto sc = parseDouble(pv.substr(6, pv.size() - 7));
                    if (!sc || *sc <= 0.0) return std::unexpected(ErrorCode::invalid_argument);
                    decl_template.extended.scale = *sc;
                } else {
                    return std::unexpected(ErrorCode::invalid_argument);
                }
            } else if (pk == "blur-radius") {
                const auto d = parseDouble(pv);
                if (!d || *d < 0.0) return std::unexpected(ErrorCode::invalid_argument);
                decl_template.extended.blur_radius = *d;
            } else if (pk == "tint-opacity") {
                const auto d = parseDouble(pv);
                if (!d || *d < 0.0 || *d > 1.0) return std::unexpected(ErrorCode::invalid_argument);
                decl_template.extended.tint_opacity = *d;
            } else if (pk == "transition") {
                // 예: "opacity 200ms"
                const auto sp = pv.find(' ');
                if (sp == std::string_view::npos) return std::unexpected(ErrorCode::invalid_argument);
                const auto prop = trim(pv.substr(0, sp));
                std::string_view dur = trim(pv.substr(sp + 1));
                if (dur.ends_with("ms")) dur.remove_suffix(2);
                const auto ms = parseDouble(dur);
                if (prop.empty() || !ms || *ms < 0.0) return std::unexpected(ErrorCode::invalid_argument);
                decl_template.extended.transition_property = std::string(prop);
                decl_template.extended.transition_duration_ms = *ms;
            } else {
                return std::unexpected(ErrorCode::invalid_argument);
            }
        }

        // 선택자 그룹(쉼표 분리, 대괄호/따옴표 내부 쉼표 무시) 파싱.
        auto isIdentChar = [](char c) noexcept {
            const auto u = static_cast<unsigned char>(c);
            return std::isalnum(u) || c == '_' || c == '-';
        };

        auto parseSingleSelectorChain = [&](std::string_view sel_text,
                                            std::vector<GcssSelectorStep>& out_chain,
                                            GcssSpecificity& out_spec) -> Result<void> {
            sel_text = trim(sel_text);
            if (sel_text.empty()) return std::unexpected(ErrorCode::invalid_argument);

            std::size_t pos = 0;
            GcssCombinator pending_comb = GcssCombinator::none;
            bool expect_compound = true;

            while (pos < sel_text.size()) {
                if (!expect_compound) {
                    bool saw_space = false;
                    while (pos < sel_text.size() && std::isspace(static_cast<unsigned char>(sel_text[pos]))) {
                        saw_space = true;
                        ++pos;
                    }
                    if (pos >= sel_text.size()) break;
                    const char ch = sel_text[pos];
                    if (ch == '>' || ch == '+' || ch == '~') {
                        pending_comb = (ch == '>')
                            ? GcssCombinator::child
                            : (ch == '+' ? GcssCombinator::adjacent_sibling : GcssCombinator::general_sibling);
                        ++pos;
                        while (pos < sel_text.size() && std::isspace(static_cast<unsigned char>(sel_text[pos]))) ++pos;
                        if (pos >= sel_text.size()) return std::unexpected(ErrorCode::invalid_argument);
                        expect_compound = true;
                    } else if (saw_space) {
                        pending_comb = GcssCombinator::descendant;
                        expect_compound = true;
                    } else {
                        return std::unexpected(ErrorCode::invalid_argument);
                    }
                }

                // 복합 선택자 1개 파싱.
                GcssCompoundSelector comp;
                bool matched_any = false;
                while (pos < sel_text.size()) {
                    const char c = sel_text[pos];
                    if (std::isspace(static_cast<unsigned char>(c)) || c == '>' || c == '+' || c == '~') {
                        break;
                    }
                    if (c == '*') {
                        if (matched_any || !comp.tag.empty()) return std::unexpected(ErrorCode::invalid_argument);
                        comp.tag = "*";
                        ++pos;
                        matched_any = true;
                    } else if (c == '#') {
                        ++pos;
                        const std::size_t start = pos;
                        while (pos < sel_text.size() && isIdentChar(sel_text[pos])) ++pos;
                        if (pos == start) return std::unexpected(ErrorCode::invalid_argument);
                        comp.id = std::string(sel_text.substr(start, pos - start));
                        ++out_spec.id_weight;
                        matched_any = true;
                    } else if (c == '.') {
                        ++pos;
                        const std::size_t start = pos;
                        while (pos < sel_text.size() && isIdentChar(sel_text[pos])) ++pos;
                        if (pos == start) return std::unexpected(ErrorCode::invalid_argument);
                        comp.classes.emplace_back(sel_text.substr(start, pos - start));
                        ++out_spec.class_weight;
                        matched_any = true;
                    } else if (c == '[') {
                        ++pos;
                        const auto rb = sel_text.find(']', pos);
                        if (rb == std::string_view::npos) return std::unexpected(ErrorCode::invalid_argument);
                        const std::string_view inner = trim(sel_text.substr(pos, rb - pos));
                        pos = rb + 1;
                        if (inner.empty()) return std::unexpected(ErrorCode::invalid_argument);

                        GcssAttributeSelector attr;
                        const auto eq = inner.find('=');
                        if (eq == std::string_view::npos) {
                            for (char ac : inner) {
                                if (!isIdentChar(ac) && ac != '.') return std::unexpected(ErrorCode::invalid_argument);
                            }
                            attr.name = std::string(inner);
                            attr.op = GcssAttrOp::exists;
                        } else {
                            std::string_view lhs = inner.substr(0, eq);
                            attr.op = GcssAttrOp::equals;
                            if (!lhs.empty() && (lhs.back() == '^' || lhs.back() == '$' || lhs.back() == '*')) {
                                if (lhs.back() == '^') attr.op = GcssAttrOp::prefix;
                                else if (lhs.back() == '$') attr.op = GcssAttrOp::suffix;
                                else attr.op = GcssAttrOp::contains;
                                lhs.remove_suffix(1);
                            }
                            lhs = trim(lhs);
                            if (lhs.empty()) return std::unexpected(ErrorCode::invalid_argument);
                            for (char ac : lhs) {
                                if (!isIdentChar(ac) && ac != '.') return std::unexpected(ErrorCode::invalid_argument);
                            }
                            attr.name = std::string(lhs);
                            std::string_view rhs = trim(inner.substr(eq + 1));
                            if (rhs.size() >= 2 && ((rhs.front() == '"' && rhs.back() == '"') ||
                                                    (rhs.front() == '\'' && rhs.back() == '\''))) {
                                rhs = rhs.substr(1, rhs.size() - 2);
                            } else if (rhs.empty()) {
                                return std::unexpected(ErrorCode::invalid_argument);
                            }
                            attr.value = std::string(rhs);
                        }
                        comp.attributes.push_back(std::move(attr));
                        ++out_spec.class_weight;
                        matched_any = true;
                    } else if (c == ':') {
                        if (pos + 1 < sel_text.size() && sel_text[pos + 1] == ':') {
                            // Template Part ::part(name) 파싱.
                            pos += 2;
                            if (!sel_text.substr(pos).starts_with("part(")) {
                                return std::unexpected(ErrorCode::invalid_argument);
                            }
                            pos += 5;
                            const auto rp = sel_text.find(')', pos);
                            if (rp == std::string_view::npos) return std::unexpected(ErrorCode::invalid_argument);
                            const auto part_name = trim(sel_text.substr(pos, rp - pos));
                            if (part_name.empty()) return std::unexpected(ErrorCode::invalid_argument);
                            for (char pc : part_name) {
                                if (!isIdentChar(pc)) return std::unexpected(ErrorCode::invalid_argument);
                            }
                            comp.template_part = std::string(part_name);
                            ++out_spec.type_weight;
                            pos = rp + 1;
                            matched_any = true;
                        } else {
                            ++pos;
                            const std::size_t start = pos;
                            while (pos < sel_text.size() && isIdentChar(sel_text[pos])) ++pos;
                            const auto ps_tok = sel_text.substr(start, pos - start);
                            const auto ps = parsePseudo(ps_tok);
                            if (!ps) return std::unexpected(ErrorCode::invalid_argument);
                            comp.pseudos.push_back(*ps);
                            ++out_spec.class_weight;
                            matched_any = true;
                        }
                    } else if (isIdentChar(c)) {
                        if (matched_any || !comp.tag.empty()) return std::unexpected(ErrorCode::invalid_argument);
                        const std::size_t start = pos;
                        while (pos < sel_text.size() && isIdentChar(sel_text[pos])) ++pos;
                        comp.tag = std::string(sel_text.substr(start, pos - start));
                        ++out_spec.type_weight;
                        matched_any = true;
                    } else {
                        return std::unexpected(ErrorCode::invalid_argument);
                    }
                }
                if (!matched_any) return std::unexpected(ErrorCode::invalid_argument);
                out_chain.push_back(GcssSelectorStep{std::move(comp), pending_comb});
                pending_comb = GcssCombinator::none;
                expect_compound = false;
            }
            if (expect_compound || out_chain.empty()) return std::unexpected(ErrorCode::invalid_argument);
            return {};
        };

        // 쉼표로 그룹 분리.
        std::size_t gpos = 0;
        bool in_bracket = false;
        bool in_q = false;
        char qch = '\0';
        std::vector<std::string_view> group_parts;
        for (std::size_t k = 0; k <= selector_group.size(); ++k) {
            if (k < selector_group.size()) {
                const char ch = selector_group[k];
                if (in_q) {
                    if (ch == qch) in_q = false;
                    continue;
                }
                if (ch == '"' || ch == '\'') { in_q = true; qch = ch; continue; }
                if (ch == '[') { in_bracket = true; continue; }
                if (ch == ']') { in_bracket = false; continue; }
                if (ch != ',' || in_bracket) continue;
            }
            const auto part = trim(selector_group.substr(gpos, k - gpos));
            if (part.empty()) return std::unexpected(ErrorCode::invalid_argument);
            group_parts.push_back(part);
            gpos = k + 1;
        }
        if (in_q || in_bracket) return std::unexpected(ErrorCode::invalid_argument);

        const std::uint32_t group_order = order++;
        for (const auto part : group_parts) {
            GcssAdvancedRule rule = decl_template;
            rule.source_order = group_order;
            if (auto sr = parseSingleSelectorChain(part, rule.selector_chain, rule.specificity); !sr) {
                return std::unexpected(sr.error());
            }
            // 하위 호환용 subject 필드 채우기.
            const auto& subj = rule.selector_chain.back().compound;
            rule.tag = subj.tag;
            rule.id = subj.id;
            if (!subj.classes.empty()) rule.class_name = subj.classes.front();
            if (!subj.pseudos.empty()) rule.pseudo = subj.pseudos.front();
            out_rules.push_back(std::move(rule));
        }
    }
    return {};
}

} // namespace

// ---------------------------------------------------------------------------
// GxmlBindingEngine
// ---------------------------------------------------------------------------

Result<void> GxmlBindingEngine::registerConverter(GxmlValueConverter converter) {
    if (converter.id.empty() || !converter.to_ui || !converter.from_ui) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    converters_[converter.id] = std::move(converter);
    return {};
}

Result<void> GxmlBindingEngine::registerValidator(GxmlValidationRule rule) {
    if (rule.id.empty() || !rule.validate) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    validators_[rule.id] = std::move(rule);
    return {};
}

Result<void> GxmlBindingEngine::bind(GxmlBindingSpec spec) {
    if (spec.node_id.empty() || spec.field_name.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!spec.converter_id.empty() && !converters_.contains(spec.converter_id)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!spec.validator_id.empty() && !validators_.contains(spec.validator_id)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    bindings_[spec.node_id] = std::move(spec);
    return {};
}

Result<StateValue> GxmlBindingEngine::pullToUi(std::string_view node_id, const StateValue& model_value) const {
    const auto it = bindings_.find(std::string(node_id));
    if (it == bindings_.end()) return std::unexpected(ErrorCode::stale_handle);
    if (!it->second.converter_id.empty()) {
        return converters_.at(it->second.converter_id).to_ui(model_value);
    }
    return model_value;
}

Result<StateValue> GxmlBindingEngine::pushFromUi(std::string_view node_id, const StateValue& ui_value) {
    const std::string key(node_id);
    const auto it = bindings_.find(key);
    if (it == bindings_.end()) return std::unexpected(ErrorCode::stale_handle);
    if (it->second.mode != BindingMode::two_way) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    StateValue converted = ui_value;
    if (!it->second.converter_id.empty()) {
        auto conv = converters_.at(it->second.converter_id).from_ui(ui_value);
        if (!conv) {
            last_errors_[key] = "Value conversion failed";
            return std::unexpected(conv.error());
        }
        converted = std::move(conv.value());
    }
    if (!it->second.validator_id.empty()) {
        const auto& rule = validators_.at(it->second.validator_id);
        if (auto vr = rule.validate(converted); !vr) {
            last_errors_[key] = rule.message.empty() ? "Validation failed" : rule.message;
            return std::unexpected(vr.error());
        }
    }
    last_errors_.erase(key);
    last_valid_[key] = converted;
    return converted;
}

std::string GxmlBindingEngine::lastValidationError(std::string_view node_id) const {
    if (const auto it = last_errors_.find(std::string(node_id)); it != last_errors_.end()) {
        return it->second;
    }
    return {};
}

// ---------------------------------------------------------------------------
// Runtime Parse & Binary AOT Compiler/Loader
// ---------------------------------------------------------------------------

namespace {

void writeOptDouble(Writer& w, const std::optional<double>& v) {
    const std::uint8_t has = v ? 1u : 0u;
    w.pod(has);
    if (v) w.pod(*v);
}

bool readOptDouble(Reader& r, std::optional<double>& v) {
    std::uint8_t has = 0;
    if (!r.pod(has)) return false;
    if (has) {
        double d = 0.0;
        if (!r.pod(d)) return false;
        v = d;
    } else {
        v.reset();
    }
    return true;
}

void writeOptColor(Writer& w, const std::optional<RenderColor>& v) {
    const std::uint8_t has = v ? 1u : 0u;
    w.pod(has);
    if (v) w.pod(*v);
}

bool readOptColor(Reader& r, std::optional<RenderColor>& v) {
    std::uint8_t has = 0;
    if (!r.pod(has)) return false;
    if (has) {
        RenderColor c{};
        if (!r.pod(c)) return false;
        v = c;
    } else {
        v.reset();
    }
    return true;
}

void writeOptString(Writer& w, const std::optional<std::string>& v) {
    const std::uint8_t has = v ? 1u : 0u;
    w.pod(has);
    if (v) w.str(*v);
}

bool readOptString(Reader& r, std::optional<std::string>& v) {
    std::uint8_t has = 0;
    if (!r.pod(has)) return false;
    if (has) {
        std::string s;
        if (!r.str(s)) return false;
        v = std::move(s);
    } else {
        v.reset();
    }
    return true;
}

void writeExtendedProps(Writer& w, const GcssExtendedProperties& e) {
    writeOptDouble(w, e.width);
    writeOptDouble(w, e.height);
    writeOptDouble(w, e.min_width);
    writeOptDouble(w, e.max_width);
    writeOptDouble(w, e.min_height);
    writeOptDouble(w, e.max_height);
    writeOptDouble(w, e.margin);
    writeOptDouble(w, e.padding);
    writeOptDouble(w, e.gap);
    writeOptDouble(w, e.flex_grow);
    writeOptString(w, e.font_family);
    writeOptDouble(w, e.font_size);
    const std::uint8_t has_fw = e.font_weight ? 1u : 0u;
    w.pod(has_fw);
    if (e.font_weight) w.pod(*e.font_weight);
    writeOptColor(w, e.border_color);
    writeOptDouble(w, e.border_width);
    writeOptDouble(w, e.border_radius);
    writeOptColor(w, e.gradient_start);
    writeOptColor(w, e.gradient_end);
    writeOptColor(w, e.shadow_color);
    writeOptDouble(w, e.shadow_radius);
    writeOptDouble(w, e.elevation);
    writeOptDouble(w, e.translate_x);
    writeOptDouble(w, e.translate_y);
    writeOptDouble(w, e.scale);
    writeOptDouble(w, e.blur_radius);
    writeOptDouble(w, e.tint_opacity);
    writeOptString(w, e.transition_property);
    writeOptDouble(w, e.transition_duration_ms);
}

bool readExtendedProps(Reader& r, GcssExtendedProperties& e) {
    if (!readOptDouble(r, e.width) || !readOptDouble(r, e.height) ||
        !readOptDouble(r, e.min_width) || !readOptDouble(r, e.max_width) ||
        !readOptDouble(r, e.min_height) || !readOptDouble(r, e.max_height) ||
        !readOptDouble(r, e.margin) || !readOptDouble(r, e.padding) ||
        !readOptDouble(r, e.gap) || !readOptDouble(r, e.flex_grow) ||
        !readOptString(r, e.font_family) || !readOptDouble(r, e.font_size)) {
        return false;
    }
    std::uint8_t has_fw = 0;
    if (!r.pod(has_fw)) return false;
    if (has_fw) {
        std::uint16_t fw = 400;
        if (!r.pod(fw)) return false;
        e.font_weight = fw;
    } else {
        e.font_weight.reset();
    }
    return readOptColor(r, e.border_color) && readOptDouble(r, e.border_width) &&
           readOptDouble(r, e.border_radius) && readOptColor(r, e.gradient_start) &&
           readOptColor(r, e.gradient_end) && readOptColor(r, e.shadow_color) &&
           readOptDouble(r, e.shadow_radius) && readOptDouble(r, e.elevation) &&
           readOptDouble(r, e.translate_x) && readOptDouble(r, e.translate_y) &&
           readOptDouble(r, e.scale) && readOptDouble(r, e.blur_radius) &&
           readOptDouble(r, e.tint_opacity) && readOptString(r, e.transition_property) &&
           readOptDouble(r, e.transition_duration_ms);
}

void writeTemplateNode(Writer& w, const GxmlTemplateNode& n) {
    w.str(n.id);
    w.str(n.tag);
    w.str(n.class_name);
    w.str(n.condition_expr);
    w.str(n.repeat_source);
    w.str(n.theme_resource_ref);
    w.str(n.text_template);
    const std::uint8_t has_parent = n.parent_index ? 1u : 0u;
    w.pod(has_parent);
    if (n.parent_index) w.pod(*n.parent_index);
    w.str(n.namespace_prefix);
    const std::uint8_t is_cp = n.is_content_property ? 1u : 0u;
    w.pod(is_cp);
    w.pod(static_cast<std::uint32_t>(n.attributes.size()));
    for (const auto& [k, v] : n.attributes) {
        w.str(k);
        w.str(v);
    }
}

bool readTemplateNode(Reader& r, GxmlTemplateNode& n) {
    if (!r.str(n.id) || !r.str(n.tag) || !r.str(n.class_name) || !r.str(n.condition_expr) ||
        !r.str(n.repeat_source) || !r.str(n.theme_resource_ref) || !r.str(n.text_template)) {
        return false;
    }
    std::uint8_t has_parent = 0;
    if (!r.pod(has_parent)) return false;
    if (has_parent) {
        std::uint32_t pi = 0;
        if (!r.pod(pi)) return false;
        n.parent_index = pi;
    } else {
        n.parent_index.reset();
    }
    if (!r.str(n.namespace_prefix)) return false;
    std::uint8_t is_cp = 0;
    if (!r.pod(is_cp)) return false;
    n.is_content_property = (is_cp != 0);
    std::uint32_t attr_count = 0;
    if (!r.pod(attr_count) || attr_count > kMaxCount) return false;
    n.attributes.clear();
    for (std::uint32_t a = 0; a < attr_count; ++a) {
        std::string k, v;
        if (!r.str(k) || !r.str(v)) return false;
        n.attributes.emplace(std::move(k), std::move(v));
    }
    return true;
}

} // namespace

Result<CompiledGxmlPackage> parseGxmlGcssRuntime(std::string_view gxml_text, std::string_view gcss_text) {
    auto doc = parseGxmlHierarchy(gxml_text);
    if (!doc) return std::unexpected(doc.error());

    CompiledGxmlPackage pkg;
    pkg.version = 1;
    pkg.nodes = std::move(doc->nodes);
    pkg.namespaces = std::move(doc->namespaces);
    pkg.imports = std::move(doc->imports);
    pkg.user_controls = std::move(doc->user_controls);
    if (auto css_res = parseGcss(gcss_text, pkg.rules, pkg.keyframes); !css_res) {
        return std::unexpected(css_res.error());
    }
    return pkg;
}

Result<std::vector<std::byte>> compileGxmlGcssToAot(std::string_view gxml_text, std::string_view gcss_text) {
    auto pkg_res = parseGxmlGcssRuntime(gxml_text, gcss_text);
    if (!pkg_res) return std::unexpected(pkg_res.error());
    const auto& pkg = pkg_res.value();

    Writer w;
    w.buf.insert(w.buf.end(), kAotMagic.begin(), kAotMagic.end());
    w.pod(pkg.version);

    w.pod(static_cast<std::uint32_t>(pkg.nodes.size()));
    for (const auto& n : pkg.nodes) {
        writeTemplateNode(w, n);
    }

    w.pod(static_cast<std::uint32_t>(pkg.rules.size()));
    for (const auto& r : pkg.rules) {
        w.str(r.tag);
        w.str(r.id);
        w.str(r.class_name);
        w.pod(r.pseudo);
        w.pod(r.specificity);
        w.pod(r.source_order);
        const std::uint8_t flags =
            (r.color ? 1u : 0u) | (r.background ? 2u : 0u) | (r.opacity ? 4u : 0u) | (r.material_ref ? 8u : 0u);
        w.pod(flags);
        if (r.color) w.pod(*r.color);
        if (r.background) w.pod(*r.background);
        if (r.opacity) w.pod(*r.opacity);
        if (r.material_ref) w.pod(*r.material_ref);
        w.str(r.animation_name);
        w.pod(static_cast<std::uint32_t>(r.selector_chain.size()));
        for (const auto& step : r.selector_chain) {
            w.pod(step.combinator_from_prev);
            w.str(step.compound.tag);
            w.str(step.compound.id);
            w.pod(static_cast<std::uint32_t>(step.compound.classes.size()));
            for (const auto& c : step.compound.classes) w.str(c);
            w.pod(static_cast<std::uint32_t>(step.compound.attributes.size()));
            for (const auto& a : step.compound.attributes) {
                w.str(a.name);
                w.pod(a.op);
                w.str(a.value);
            }
            w.pod(static_cast<std::uint32_t>(step.compound.pseudos.size()));
            for (const auto ps : step.compound.pseudos) w.pod(ps);
            w.str(step.compound.template_part);
        }
        writeExtendedProps(w, r.extended);
        w.pod(static_cast<std::uint32_t>(r.custom_properties.size()));
        for (const auto& [ck, cv] : r.custom_properties) {
            w.str(ck);
            w.str(cv);
        }
        w.str(r.color_expr);
        w.str(r.background_expr);
        const std::uint8_t has_media = r.media ? 1u : 0u;
        w.pod(has_media);
        if (r.media) {
            writeOptDouble(w, r.media->min_width);
            writeOptDouble(w, r.media->max_width);
            const std::uint8_t has_pd = r.media->prefers_dark ? 1u : 0u;
            w.pod(has_pd);
            if (r.media->prefers_dark) w.pod(static_cast<std::uint8_t>(*r.media->prefers_dark ? 1u : 0u));
            const std::uint8_t has_dn = r.media->density ? 1u : 0u;
            w.pod(has_dn);
            if (r.media->density) w.pod(*r.media->density);
        }
    }

    w.pod(static_cast<std::uint32_t>(pkg.keyframes.size()));
    for (const auto& kf : pkg.keyframes) {
        w.str(kf.name);
        w.pod(static_cast<std::uint32_t>(kf.steps.size()));
        for (const auto& st : kf.steps) {
            w.pod(st);
        }
    }

    // Namespace / Import / UserControl 계층 메타데이터 직렬화.
    w.pod(static_cast<std::uint32_t>(pkg.namespaces.size()));
    for (const auto& [k, v] : pkg.namespaces) {
        w.str(k);
        w.str(v);
    }
    w.pod(static_cast<std::uint32_t>(pkg.imports.size()));
    for (const auto& imp : pkg.imports) {
        w.str(imp);
    }
    w.pod(static_cast<std::uint32_t>(pkg.user_controls.size()));
    for (const auto& [uc_name, uc_nodes] : pkg.user_controls) {
        w.str(uc_name);
        w.pod(static_cast<std::uint32_t>(uc_nodes.size()));
        for (const auto& un : uc_nodes) {
            writeTemplateNode(w, un);
        }
    }

    const std::uint64_t checksum = fnv1a64(w.buf);
    w.pod(checksum);
    return std::move(w.buf);
}

Result<CompiledGxmlPackage> loadGxmlGcssFromAot(std::span<const std::byte> aot_bytes) {
    if (aot_bytes.size() < kAotMagic.size() + sizeof(std::uint64_t) + sizeof(std::uint32_t) ||
        aot_bytes.size() > kMaxAotBytes) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!std::equal(kAotMagic.begin(), kAotMagic.end(), aot_bytes.begin())) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const auto payload = aot_bytes.first(aot_bytes.size() - sizeof(std::uint64_t));
    std::uint64_t stored_checksum = 0;
    std::memcpy(&stored_checksum, aot_bytes.data() + payload.size(), sizeof(std::uint64_t));
    if (stored_checksum != fnv1a64(payload)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    Reader r{payload, kAotMagic.size()};
    CompiledGxmlPackage pkg;
    if (!r.pod(pkg.version) || pkg.version != 1) return std::unexpected(ErrorCode::invalid_argument);

    std::uint32_t node_count = 0;
    if (!r.pod(node_count) || node_count > kMaxCount) return std::unexpected(ErrorCode::invalid_argument);
    pkg.nodes.resize(node_count);
    for (auto& n : pkg.nodes) {
        if (!readTemplateNode(r, n)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
    }

    std::uint32_t rule_count = 0;
    if (!r.pod(rule_count) || rule_count > kMaxCount) return std::unexpected(ErrorCode::invalid_argument);
    pkg.rules.resize(rule_count);
    for (auto& rule : pkg.rules) {
        std::uint8_t flags = 0;
        if (!r.str(rule.tag) || !r.str(rule.id) || !r.str(rule.class_name) || !r.pod(rule.pseudo) ||
            !r.pod(rule.specificity) || !r.pod(rule.source_order) || !r.pod(flags)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (flags & 1u) { RenderColor c; if (!r.pod(c)) return std::unexpected(ErrorCode::invalid_argument); rule.color = c; }
        if (flags & 2u) { RenderColor c; if (!r.pod(c)) return std::unexpected(ErrorCode::invalid_argument); rule.background = c; }
        if (flags & 4u) { double d = 0.0; if (!r.pod(d)) return std::unexpected(ErrorCode::invalid_argument); rule.opacity = d; }
        if (flags & 8u) { MaterialKind m; if (!r.pod(m)) return std::unexpected(ErrorCode::invalid_argument); rule.material_ref = m; }
        if (!r.str(rule.animation_name)) return std::unexpected(ErrorCode::invalid_argument);
        std::uint32_t chain_count = 0;
        if (!r.pod(chain_count) || chain_count > kMaxCount) return std::unexpected(ErrorCode::invalid_argument);
        rule.selector_chain.resize(chain_count);
        for (auto& step : rule.selector_chain) {
            std::uint32_t cls_n = 0, attr_n = 0, ps_n = 0;
            if (!r.pod(step.combinator_from_prev) || !r.str(step.compound.tag) || !r.str(step.compound.id) ||
                !r.pod(cls_n) || cls_n > kMaxCount) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
            step.compound.classes.resize(cls_n);
            for (auto& c : step.compound.classes) {
                if (!r.str(c)) return std::unexpected(ErrorCode::invalid_argument);
            }
            if (!r.pod(attr_n) || attr_n > kMaxCount) return std::unexpected(ErrorCode::invalid_argument);
            step.compound.attributes.resize(attr_n);
            for (auto& a : step.compound.attributes) {
                if (!r.str(a.name) || !r.pod(a.op) || !r.str(a.value)) return std::unexpected(ErrorCode::invalid_argument);
            }
            if (!r.pod(ps_n) || ps_n > kMaxCount) return std::unexpected(ErrorCode::invalid_argument);
            step.compound.pseudos.resize(ps_n);
            for (auto& ps : step.compound.pseudos) {
                if (!r.pod(ps)) return std::unexpected(ErrorCode::invalid_argument);
            }
            if (!r.str(step.compound.template_part)) return std::unexpected(ErrorCode::invalid_argument);
        }
        if (!readExtendedProps(r, rule.extended)) return std::unexpected(ErrorCode::invalid_argument);
        std::uint32_t cp_count = 0;
        if (!r.pod(cp_count) || cp_count > kMaxCount) return std::unexpected(ErrorCode::invalid_argument);
        for (std::uint32_t c = 0; c < cp_count; ++c) {
            std::string ck, cv;
            if (!r.str(ck) || !r.str(cv)) return std::unexpected(ErrorCode::invalid_argument);
            rule.custom_properties.emplace(std::move(ck), std::move(cv));
        }
        if (!r.str(rule.color_expr) || !r.str(rule.background_expr)) return std::unexpected(ErrorCode::invalid_argument);
        std::uint8_t has_media = 0;
        if (!r.pod(has_media)) return std::unexpected(ErrorCode::invalid_argument);
        if (has_media) {
            GcssMediaCondition mc{};
            if (!readOptDouble(r, mc.min_width) || !readOptDouble(r, mc.max_width)) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
            std::uint8_t has_pd = 0;
            if (!r.pod(has_pd)) return std::unexpected(ErrorCode::invalid_argument);
            if (has_pd) {
                std::uint8_t pd = 0;
                if (!r.pod(pd)) return std::unexpected(ErrorCode::invalid_argument);
                mc.prefers_dark = (pd != 0);
            }
            std::uint8_t has_dn = 0;
            if (!r.pod(has_dn)) return std::unexpected(ErrorCode::invalid_argument);
            if (has_dn) {
                ThemeDensity dn{};
                if (!r.pod(dn)) return std::unexpected(ErrorCode::invalid_argument);
                mc.density = dn;
            }
            rule.media = mc;
        }
    }

    std::uint32_t kf_count = 0;
    if (!r.pod(kf_count) || kf_count > kMaxCount) return std::unexpected(ErrorCode::invalid_argument);
    pkg.keyframes.resize(kf_count);
    for (auto& kf : pkg.keyframes) {
        std::uint32_t step_count = 0;
        if (!r.str(kf.name) || !r.pod(step_count) || step_count > kMaxCount) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        kf.steps.resize(step_count);
        for (auto& st : kf.steps) {
            if (!r.pod(st)) return std::unexpected(ErrorCode::invalid_argument);
        }
    }

    std::uint32_t ns_count = 0;
    if (!r.pod(ns_count) || ns_count > kMaxCount) return std::unexpected(ErrorCode::invalid_argument);
    for (std::uint32_t n = 0; n < ns_count; ++n) {
        std::string k, v;
        if (!r.str(k) || !r.str(v)) return std::unexpected(ErrorCode::invalid_argument);
        pkg.namespaces.emplace(std::move(k), std::move(v));
    }

    std::uint32_t imp_count = 0;
    if (!r.pod(imp_count) || imp_count > kMaxCount) return std::unexpected(ErrorCode::invalid_argument);
    pkg.imports.resize(imp_count);
    for (auto& imp : pkg.imports) {
        if (!r.str(imp)) return std::unexpected(ErrorCode::invalid_argument);
    }

    std::uint32_t uc_count = 0;
    if (!r.pod(uc_count) || uc_count > kMaxCount) return std::unexpected(ErrorCode::invalid_argument);
    for (std::uint32_t u = 0; u < uc_count; ++u) {
        std::string uc_name;
        std::uint32_t uc_node_count = 0;
        if (!r.str(uc_name) || !r.pod(uc_node_count) || uc_node_count > kMaxCount) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        std::vector<GxmlTemplateNode> uc_nodes(uc_node_count);
        for (auto& un : uc_nodes) {
            if (!readTemplateNode(r, un)) return std::unexpected(ErrorCode::invalid_argument);
        }
        pkg.user_controls.emplace(std::move(uc_name), std::move(uc_nodes));
    }

    if (r.pos != payload.size()) return std::unexpected(ErrorCode::invalid_argument);
    return pkg;
}

// ---------------------------------------------------------------------------
// Template Evaluation, GCSS Specificity Resolution, Keyframes, Hot Reload
// ---------------------------------------------------------------------------

Result<std::vector<GxmlEvaluatedNode>> evaluateGxmlTemplates(
    const CompiledGxmlPackage& pkg,
    const std::unordered_map<std::string, bool>& bool_flags,
    const std::unordered_map<std::string, std::vector<std::string>>& repeat_lists,
    const ThemeProfile& theme) {

    auto resolveThemeColor = [&](std::string_view ref) -> std::optional<RenderColor> {
        if (ref.empty()) return std::nullopt;
        if (ref == "theme:accent") return theme.colors.accent;
        if (ref == "theme:surface") return theme.colors.surface;
        if (ref == "theme:background") return theme.colors.background;
        if (ref == "theme:text_primary") return theme.colors.text_primary;
        if (ref == "theme:border") return theme.colors.border;
        return std::nullopt;
    };

    auto evalCondition = [&](std::string_view expr) -> bool {
        if (expr.empty()) return true;
        bool negate = false;
        if (expr.starts_with("!")) {
            negate = true;
            expr.remove_prefix(1);
        }
        const auto it = bool_flags.find(std::string(expr));
        const bool val = (it != bool_flags.end()) ? it->second : false;
        return negate ? !val : val;
    };

    // 부모 -> 자식 인덱스 목록 구축.
    auto evalNodeList = [&](const std::vector<GxmlTemplateNode>& src_nodes,
                            const std::string& root_parent_id,
                            const std::string& id_prefix,
                            const std::string& item_value,
                            std::vector<GxmlEvaluatedNode>& out,
                            auto& self_ref) -> void {
        std::vector<std::vector<std::size_t>> children(src_nodes.size());
        std::vector<std::size_t> roots;
        for (std::size_t idx = 0; idx < src_nodes.size(); ++idx) {
            if (src_nodes[idx].parent_index && *src_nodes[idx].parent_index < src_nodes.size()) {
                children[*src_nodes[idx].parent_index].push_back(idx);
            } else {
                roots.push_back(idx);
            }
        }

        auto replaceItem = [](std::string text, std::string_view item) -> std::string {
            if (item.empty()) return text;
            std::size_t pos = 0;
            while ((pos = text.find("{item}", pos)) != std::string::npos) {
                text.replace(pos, 6, item);
                pos += item.size();
            }
            return text;
        };

        auto visit = [&](std::size_t idx,
                         const std::string& parent_id,
                         const std::string& cur_prefix,
                         const std::string& cur_item,
                         auto& visit_ref) -> void {
            const auto& node = src_nodes[idx];
            if (!evalCondition(node.condition_expr)) {
                return; // 부모 g:if가 false이면 서브트리 전체 스킵.
            }
            const auto theme_color = resolveThemeColor(node.theme_resource_ref);

            auto emitSingle = [&](const std::string& inst_id,
                                  const std::string& inst_item,
                                  const std::string& child_prefix) {
                // UserControl 템플릿 인스턴스화 지원.
                if (const auto uc_it = pkg.user_controls.find(node.tag); uc_it != pkg.user_controls.end()) {
                    self_ref(uc_it->second, parent_id, inst_id + "::", inst_item, out, self_ref);
                    return;
                }
                std::string resolved_text = replaceItem(node.text_template, inst_item);
                std::unordered_map<std::string, std::string> resolved_attrs;
                resolved_attrs.reserve(node.attributes.size());
                for (const auto& [ak, av] : node.attributes) {
                    resolved_attrs.emplace(ak, replaceItem(av, inst_item));
                }
                out.push_back(GxmlEvaluatedNode{
                    inst_id,
                    node.tag,
                    node.class_name,
                    std::move(resolved_text),
                    theme_color,
                    parent_id,
                    std::move(resolved_attrs),
                });
                for (const std::size_t cidx : children[idx]) {
                    visit_ref(cidx, inst_id, child_prefix, inst_item, visit_ref);
                }
            };

            const std::string base_id = cur_prefix.empty() ? node.id : (cur_prefix + node.id);
            if (!node.repeat_source.empty()) {
                const auto it = repeat_lists.find(node.repeat_source);
                if (it == repeat_lists.end()) return;
                for (std::size_t r = 0; r < it->second.size(); ++r) {
                    const std::string inst_id = base_id + "#" + std::to_string(r);
                    emitSingle(inst_id, it->second[r], inst_id + "/");
                }
            } else {
                emitSingle(base_id, cur_item, cur_prefix);
            }
        };

        for (const std::size_t ridx : roots) {
            visit(ridx, root_parent_id, id_prefix, item_value, visit);
        }
    };

    std::vector<GxmlEvaluatedNode> out;
    evalNodeList(pkg.nodes, "", "", "", out, evalNodeList);
    return out;
}

namespace {

bool matchesCompound(const GcssCompoundSelector& sel, const GcssMatchNode& node) {
    if (!sel.tag.empty() && sel.tag != "*" && sel.tag != node.tag) return false;
    if (!sel.id.empty() && sel.id != node.id) return false;
    for (const auto& req_cls : sel.classes) {
        if (std::find(node.classes.begin(), node.classes.end(), req_cls) == node.classes.end()) {
            return false;
        }
    }
    for (const auto& attr : sel.attributes) {
        const auto it = node.attributes.find(attr.name);
        if (it == node.attributes.end()) return false;
        const std::string_view val = it->second;
        switch (attr.op) {
        case GcssAttrOp::exists: break;
        case GcssAttrOp::equals:
            if (val != attr.value) return false;
            break;
        case GcssAttrOp::prefix:
            if (!val.starts_with(attr.value)) return false;
            break;
        case GcssAttrOp::suffix:
            if (!val.ends_with(attr.value)) return false;
            break;
        case GcssAttrOp::contains:
            if (val.find(attr.value) == std::string_view::npos) return false;
            break;
        }
    }
    for (const auto ps : sel.pseudos) {
        if (ps == GcssPseudoState::none) continue;
        if (std::find(node.pseudos.begin(), node.pseudos.end(), ps) == node.pseudos.end()) {
            return false;
        }
    }
    if (!sel.template_part.empty() && sel.template_part != node.template_part) return false;
    return true;
}

bool matchesSelectorChain(const GcssAdvancedRule& rule, const GcssMatchContext& ctx) {
    if (rule.selector_chain.empty()) {
        GcssCompoundSelector legacy;
        legacy.tag = rule.tag;
        legacy.id = rule.id;
        if (!rule.class_name.empty()) legacy.classes.push_back(rule.class_name);
        if (rule.pseudo != GcssPseudoState::none) legacy.pseudos.push_back(rule.pseudo);
        return matchesCompound(legacy, ctx.target);
    }
    const auto& chain = rule.selector_chain;
    if (!matchesCompound(chain.back().compound, ctx.target)) return false;

    std::size_t anc_idx = 0;
    std::size_t sib_idx = 0;
    for (std::size_t step_i = chain.size() - 1; step_i > 0; --step_i) {
        const GcssCombinator comb = chain[step_i].combinator_from_prev;
        const auto& prev_comp = chain[step_i - 1].compound;
        if (comb == GcssCombinator::child) {
            if (anc_idx >= ctx.ancestors.size() || !matchesCompound(prev_comp, ctx.ancestors[anc_idx])) {
                return false;
            }
            ++anc_idx;
        } else if (comb == GcssCombinator::descendant) {
            bool found = false;
            while (anc_idx < ctx.ancestors.size()) {
                if (matchesCompound(prev_comp, ctx.ancestors[anc_idx++])) {
                    found = true;
                    break;
                }
            }
            if (!found) return false;
        } else if (comb == GcssCombinator::adjacent_sibling) {
            if (sib_idx >= ctx.previous_siblings.size() ||
                !matchesCompound(prev_comp, ctx.previous_siblings[sib_idx])) {
                return false;
            }
            ++sib_idx;
        } else if (comb == GcssCombinator::general_sibling) {
            bool found = false;
            while (sib_idx < ctx.previous_siblings.size()) {
                if (matchesCompound(prev_comp, ctx.previous_siblings[sib_idx++])) {
                    found = true;
                    break;
                }
            }
            if (!found) return false;
        }
    }
    return true;
}

} // namespace

GcssResolvedStyle resolveGcssStyleInContext(
    const CompiledGxmlPackage& pkg,
    const GcssMatchContext& ctx,
    const ThemeProfile& theme) {

    GcssResolvedStyle out;
    out.color = theme.colors.text_primary;
    out.background = theme.colors.surface;
    out.material = theme.surface_material.kind;

    std::vector<const GcssAdvancedRule*> matched;
    for (const auto& rule : pkg.rules) {
        if (matchesSelectorChain(rule, ctx)) {
            matched.push_back(&rule);
        }
    }

    std::ranges::sort(matched, [](const GcssAdvancedRule* a, const GcssAdvancedRule* b) {
        if (a->specificity != b->specificity) return a->specificity < b->specificity;
        return a->source_order < b->source_order;
    });

    for (const auto* r : matched) {
        if (r->color) { out.color = *r->color; out.has_explicit_visual = true; }
        if (r->background) { out.background = *r->background; out.has_explicit_visual = true; }
        if (r->opacity) { out.opacity = *r->opacity; out.has_explicit_visual = true; }
        if (r->material_ref) { out.material = *r->material_ref; out.has_explicit_visual = true; }
        if (!r->animation_name.empty()) out.animation_name = r->animation_name;
        const auto& e = r->extended;
        if (e.width) out.extended.width = e.width;
        if (e.height) out.extended.height = e.height;
        if (e.min_width) out.extended.min_width = e.min_width;
        if (e.max_width) out.extended.max_width = e.max_width;
        if (e.min_height) out.extended.min_height = e.min_height;
        if (e.max_height) out.extended.max_height = e.max_height;
        if (e.margin) out.extended.margin = e.margin;
        if (e.padding) out.extended.padding = e.padding;
        if (e.gap) out.extended.gap = e.gap;
        if (e.flex_grow) out.extended.flex_grow = e.flex_grow;
        if (e.font_family) out.extended.font_family = e.font_family;
        if (e.font_size) { out.extended.font_size = e.font_size; out.has_explicit_visual = true; }
        if (e.font_weight) out.extended.font_weight = e.font_weight;
        if (e.border_color) { out.extended.border_color = e.border_color; out.has_explicit_visual = true; }
        if (e.border_width) { out.extended.border_width = e.border_width; out.has_explicit_visual = true; }
        if (e.border_radius) out.extended.border_radius = e.border_radius;
        if (e.gradient_start) { out.extended.gradient_start = e.gradient_start; out.has_explicit_visual = true; }
        if (e.gradient_end) { out.extended.gradient_end = e.gradient_end; out.has_explicit_visual = true; }
        if (e.shadow_color) { out.extended.shadow_color = e.shadow_color; out.has_explicit_visual = true; }
        if (e.shadow_radius) { out.extended.shadow_radius = e.shadow_radius; out.has_explicit_visual = true; }
        if (e.elevation) out.extended.elevation = e.elevation;
        if (e.translate_x) out.extended.translate_x = e.translate_x;
        if (e.translate_y) out.extended.translate_y = e.translate_y;
        if (e.scale) out.extended.scale = e.scale;
        if (e.blur_radius) out.extended.blur_radius = e.blur_radius;
        if (e.tint_opacity) out.extended.tint_opacity = e.tint_opacity;
        if (e.transition_property) out.extended.transition_property = e.transition_property;
        if (e.transition_duration_ms) out.extended.transition_duration_ms = e.transition_duration_ms;
    }
    return out;
}

void applyGcssStyleToLayout(const GcssResolvedStyle& style, LayoutStyle& layout) noexcept {
    const auto& e = style.extended;
    if (e.width) layout.preferred_width = *e.width;
    if (e.height) layout.preferred_height = *e.height;
    if (e.min_width) layout.limits.width.minimum = *e.min_width;
    if (e.max_width) layout.limits.width.maximum = *e.max_width;
    if (e.min_height) layout.limits.height.minimum = *e.min_height;
    if (e.max_height) layout.limits.height.maximum = *e.max_height;
    if (e.padding) layout.padding = LayoutInsets{*e.padding, *e.padding, *e.padding, *e.padding};
    if (e.gap) layout.gap = *e.gap;
    if (e.flex_grow) layout.flex_grow = *e.flex_grow;
}

GcssResolvedStyle resolveGcssStyle(
    const CompiledGxmlPackage& pkg,
    std::string_view tag,
    std::string_view id,
    std::string_view class_name,
    GcssPseudoState pseudo,
    const ThemeProfile& theme) {

    GcssMatchContext ctx;
    ctx.target.tag = std::string(tag);
    ctx.target.id = std::string(id);
    if (!class_name.empty()) ctx.target.classes.emplace_back(class_name);
    if (pseudo != GcssPseudoState::none) ctx.target.pseudos.push_back(pseudo);
    return resolveGcssStyleInContext(pkg, ctx, theme);
}

Result<GcssKeyframeStep> sampleGcssKeyframes(
    const CompiledGxmlPackage& pkg,
    std::string_view animation_name,
    double progress) {

    if (!std::isfinite(progress)) return std::unexpected(ErrorCode::invalid_argument);
    const double t = std::clamp(progress, 0.0, 1.0);
    const auto it = std::ranges::find(pkg.keyframes, animation_name, &GcssKeyframes::name);
    if (it == pkg.keyframes.end() || it->steps.empty()) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    const auto& steps = it->steps;
    if (t <= steps.front().offset) return steps.front();
    if (t >= steps.back().offset) return steps.back();

    for (std::size_t i = 0; i + 1 < steps.size(); ++i) {
        const auto& a = steps[i];
        const auto& b = steps[i + 1];
        if (t >= a.offset && t <= b.offset) {
            const double span = b.offset - a.offset;
            const double f = (span > 1e-9) ? (t - a.offset) / span : 0.0;
            return GcssKeyframeStep{
                t,
                a.opacity + (b.opacity - a.opacity) * f,
                a.translate_x + (b.translate_x - a.translate_x) * f,
                a.translate_y + (b.translate_y - a.translate_y) * f,
                a.scale + (b.scale - a.scale) * f,
            };
        }
    }
    return steps.back();
}

Result<void> GxmlHotReloadController::applySource(
    std::uint64_t version, std::string_view gxml_text, std::string_view gcss_text) {
    if (version <= version_) return std::unexpected(ErrorCode::stale_handle);
    auto parsed = parseGxmlGcssRuntime(gxml_text, gcss_text);
    if (!parsed) return std::unexpected(parsed.error());
    active_ = std::move(parsed.value());
    version_ = version;
    return {};
}

Result<void> GxmlHotReloadController::applyAot(std::uint64_t version, std::span<const std::byte> aot_bytes) {
    if (version <= version_) return std::unexpected(ErrorCode::stale_handle);
    auto loaded = loadGxmlGcssFromAot(aot_bytes);
    if (!loaded) return std::unexpected(loaded.error());
    active_ = std::move(loaded.value());
    version_ = version;
    return {};
}

// ---------------------------------------------------------------------------
// P28-05: var() / theme() / Media Query / Inheritance / Partial Recompute Engine
// ---------------------------------------------------------------------------

namespace {

std::string colorToHex(RenderColor c) {
    static constexpr char kHex[] = "0123456789abcdef";
    std::string s = "#000000";
    s[1] = kHex[(c.red >> 4) & 0xFu];
    s[2] = kHex[c.red & 0xFu];
    s[3] = kHex[(c.green >> 4) & 0xFu];
    s[4] = kHex[c.green & 0xFu];
    s[5] = kHex[(c.blue >> 4) & 0xFu];
    s[6] = kHex[c.blue & 0xFu];
    return s;
}

std::optional<RenderColor> resolveThemeTokenColor(std::string_view token, const ThemeProfile& theme) noexcept {
    if (token == "accent") return theme.colors.accent;
    if (token == "primary") return theme.colors.primary;
    if (token == "surface") return theme.colors.surface;
    if (token == "surface_elevated") return theme.colors.surface_elevated;
    if (token == "background") return theme.colors.background;
    if (token == "text_primary") return theme.colors.text_primary;
    if (token == "text_secondary") return theme.colors.text_secondary;
    if (token == "border") return theme.colors.border;
    if (token == "error") return theme.colors.error;
    if (token == "warning") return theme.colors.warning;
    if (token == "success") return theme.colors.success;
    return std::nullopt;
}

Result<std::string> resolveVarRecursive(
    std::string_view expr,
    const std::unordered_map<std::string, std::string>& variables,
    const ThemeProfile& theme,
    std::vector<std::string>& visiting,
    std::vector<std::string>* out_deps) {

    expr = trim(expr);
    if (expr.starts_with("theme(") && expr.ends_with(")")) {
        const auto tok = trim(expr.substr(6, expr.size() - 7));
        const auto col = resolveThemeTokenColor(tok, theme);
        if (!col) return std::unexpected(ErrorCode::invalid_argument);
        return colorToHex(*col);
    }
    if (!expr.starts_with("var(") || !expr.ends_with(")")) {
        return std::string(expr);
    }

    const std::string_view inner = trim(expr.substr(4, expr.size() - 5));
    // 첫 번째 최상위 쉼표 찾기(중첩 var() 내부 쉼표 무시).
    std::size_t comma = std::string_view::npos;
    int depth = 0;
    for (std::size_t i = 0; i < inner.size(); ++i) {
        if (inner[i] == '(') ++depth;
        else if (inner[i] == ')') --depth;
        else if (inner[i] == ',' && depth == 0) {
            comma = i;
            break;
        }
    }

    const std::string_view var_name_sv = trim(comma == std::string_view::npos ? inner : inner.substr(0, comma));
    const std::string_view fallback_sv = (comma == std::string_view::npos) ? std::string_view{} : trim(inner.substr(comma + 1));
    if (!var_name_sv.starts_with("--") || var_name_sv.size() <= 2) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const std::string var_name(var_name_sv);
    if (out_deps && std::find(out_deps->begin(), out_deps->end(), var_name) == out_deps->end()) {
        out_deps->push_back(var_name);
    }
    // 순환 참조 검출.
    if (std::find(visiting.begin(), visiting.end(), var_name) != visiting.end()) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }

    const auto it = variables.find(var_name);
    if (it == variables.end()) {
        if (!fallback_sv.empty()) {
            return resolveVarRecursive(fallback_sv, variables, theme, visiting, out_deps);
        }
        return std::unexpected(ErrorCode::invalid_argument);
    }

    visiting.push_back(var_name);
    auto resolved = resolveVarRecursive(it->second, variables, theme, visiting, out_deps);
    visiting.pop_back();
    return resolved;
}

bool matchesMedia(const std::optional<GcssMediaCondition>& media, const GcssMediaEnvironment& env) noexcept {
    if (!media) return true;
    if (media->min_width && env.viewport_width < *media->min_width) return false;
    if (media->max_width && env.viewport_width > *media->max_width) return false;
    if (media->prefers_dark && env.is_dark_theme != *media->prefers_dark) return false;
    if (media->density && env.density != *media->density) return false;
    return true;
}

} // namespace

Result<std::string> resolveGcssVariableExpr(
    std::string_view expr,
    const std::unordered_map<std::string, std::string>& variables,
    const ThemeProfile& theme) {
    std::vector<std::string> visiting;
    return resolveVarRecursive(expr, variables, theme, visiting, nullptr);
}

void GcssStyleEngine::setPackage(CompiledGxmlPackage pkg) {
    pkg_ = std::move(pkg);
    root_vars_.clear();
    for (const auto& rule : pkg_.rules) {
        if (rule.pseudo == GcssPseudoState::root && matchesMedia(rule.media, media_env_)) {
            for (const auto& [k, v] : rule.custom_properties) {
                root_vars_[k] = v;
            }
        }
    }
    invalidateAll();
}

void GcssStyleEngine::setTheme(ThemeProfile theme) {
    theme_ = std::move(theme);
    invalidateAll();
}

void GcssStyleEngine::setMediaEnvironment(GcssMediaEnvironment env) {
    media_env_ = env;
    root_vars_.clear();
    for (const auto& rule : pkg_.rules) {
        if (rule.pseudo == GcssPseudoState::root && matchesMedia(rule.media, media_env_)) {
            for (const auto& [k, v] : rule.custom_properties) {
                root_vars_[k] = v;
            }
        }
    }
    invalidateAll();
}

void GcssStyleEngine::setVariableOverride(std::string name, std::string value) {
    var_overrides_[name] = std::move(value);
    (void)invalidateVariable(name);
}

Result<GcssResolvedStyle> GcssStyleEngine::resolveNode(
    std::string_view node_id,
    const GcssMatchContext& ctx,
    const GcssResolvedStyle* parent_style) {

    const std::string key(node_id);
    if (const auto cached = cache_.find(key); cached != cache_.end()) {
        return cached->second;
    }

    ++recompute_count_;
    GcssResolvedStyle out;
    out.color = parent_style ? parent_style->color : theme_.colors.text_primary;
    out.background = theme_.colors.surface;
    out.material = theme_.surface_material.kind;
    if (parent_style) {
        out.extended.font_family = parent_style->extended.font_family;
        out.extended.font_size = parent_style->extended.font_size;
        out.extended.font_weight = parent_style->extended.font_weight;
        out.scoped_variables = parent_style->scoped_variables;
    }
    // :root 변수 + 런타임 오버라이드 병합.
    for (const auto& [k, v] : root_vars_) {
        if (!out.scoped_variables.contains(k)) out.scoped_variables[k] = v;
    }
    for (const auto& [k, v] : var_overrides_) {
        out.scoped_variables[k] = v;
    }

    std::vector<const GcssAdvancedRule*> matched;
    for (const auto& rule : pkg_.rules) {
        if (rule.pseudo == GcssPseudoState::root) continue;
        if (!matchesMedia(rule.media, media_env_)) continue;
        if (matchesSelectorChain(rule, ctx)) {
            matched.push_back(&rule);
        }
    }
    std::ranges::sort(matched, [](const GcssAdvancedRule* a, const GcssAdvancedRule* b) {
        if (a->specificity != b->specificity) return a->specificity < b->specificity;
        return a->source_order < b->source_order;
    });

    std::string final_color_expr;
    std::string final_bg_expr;
    for (const auto* r : matched) {
        for (const auto& [vk, vv] : r->custom_properties) {
            out.scoped_variables[vk] = vv;
        }
        if (r->color) { out.color = *r->color; final_color_expr.clear(); out.has_explicit_visual = true; }
        if (!r->color_expr.empty()) { final_color_expr = r->color_expr; out.has_explicit_visual = true; }
        if (r->background) { out.background = *r->background; final_bg_expr.clear(); out.has_explicit_visual = true; }
        if (!r->background_expr.empty()) { final_bg_expr = r->background_expr; out.has_explicit_visual = true; }
        if (r->opacity) { out.opacity = *r->opacity; out.has_explicit_visual = true; }
        if (r->material_ref) { out.material = *r->material_ref; out.has_explicit_visual = true; }
        if (!r->animation_name.empty()) out.animation_name = r->animation_name;
        const auto& e = r->extended;
        if (e.width) out.extended.width = e.width;
        if (e.height) out.extended.height = e.height;
        if (e.padding) out.extended.padding = e.padding;
        if (e.gap) out.extended.gap = e.gap;
        if (e.font_family) out.extended.font_family = e.font_family;
        if (e.font_size) out.extended.font_size = e.font_size;
        if (e.font_weight) out.extended.font_weight = e.font_weight;
        if (e.border_color) out.extended.border_color = e.border_color;
        if (e.border_width) out.extended.border_width = e.border_width;
        if (e.border_radius) out.extended.border_radius = e.border_radius;
    }

    std::vector<std::string> deps;
    if (!final_color_expr.empty()) {
        std::vector<std::string> visiting;
        auto res = resolveVarRecursive(final_color_expr, out.scoped_variables, theme_, visiting, &deps);
        if (!res) return std::unexpected(res.error());
        const auto parsed = parseHexColor(*res);
        if (!parsed) return std::unexpected(ErrorCode::invalid_argument);
        out.color = *parsed;
    }
    if (!final_bg_expr.empty()) {
        std::vector<std::string> visiting;
        auto res = resolveVarRecursive(final_bg_expr, out.scoped_variables, theme_, visiting, &deps);
        if (!res) return std::unexpected(res.error());
        const auto parsed = parseHexColor(*res);
        if (!parsed) return std::unexpected(ErrorCode::invalid_argument);
        out.background = *parsed;
    }

    node_var_deps_[key] = std::move(deps);
    cache_[key] = out;
    return out;
}

std::size_t GcssStyleEngine::invalidateVariable(std::string_view var_name) {
    std::size_t invalidated = 0;
    for (const auto& [nid, deps] : node_var_deps_) {
        if (std::find(deps.begin(), deps.end(), var_name) != deps.end()) {
            if (cache_.erase(nid) > 0) ++invalidated;
        }
    }
    return invalidated;
}

void GcssStyleEngine::invalidateNode(std::string_view node_id) {
    cache_.erase(std::string(node_id));
}

void GcssStyleEngine::invalidateAll() {
    cache_.clear();
}

} // namespace graphics_ui::core
