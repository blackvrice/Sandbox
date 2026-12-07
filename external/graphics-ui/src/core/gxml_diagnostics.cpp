#include <graphics-ui/core/gxml_diagnostics.hpp>

#include <algorithm>
#include <cctype>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

namespace graphics_ui::core {
namespace {

std::pair<std::uint32_t, std::uint32_t> offsetToLineCol(std::string_view text, std::size_t offset) noexcept {
    std::uint32_t line = 1;
    std::uint32_t col = 1;
    const std::size_t limit = std::min(offset, text.size());
    for (std::size_t i = 0; i < limit; ++i) {
        if (text[i] == '\n') {
            ++line;
            col = 1;
        } else {
            ++col;
        }
    }
    return {line, col};
}

std::string jsonEscape(std::string_view s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (char c : s) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default: out.push_back(c); break;
        }
    }
    return out;
}

std::string_view trimView(std::string_view sv) noexcept {
    while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.front()))) sv.remove_prefix(1);
    while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.back()))) sv.remove_suffix(1);
    return sv;
}

void diagnoseGxml(std::string_view path, std::string_view gxml, std::vector<GxmlDiagnostic>& out) {
    struct TagEntry {
        std::string name;
        std::size_t offset{0};
    };
    std::vector<TagEntry> stack;
    std::unordered_set<std::string> seen_ids;
    std::size_t i = 0;

    while (i < gxml.size()) {
        if (gxml[i] != '<') {
            ++i;
            continue;
        }
        if (gxml.substr(i).starts_with("<!--")) {
            const auto end_c = gxml.find("-->", i + 4);
            if (end_c == std::string_view::npos) {
                const auto [ln, col] = offsetToLineCol(gxml, i);
                out.push_back({std::string(path), ln, col, "GXML006", GxmlDiagnosticSeverity::error,
                               "Unclosed XML comment", {"Add closing '-->'"}});
                return;
            }
            i = end_c + 3;
            continue;
        }
        if (gxml.substr(i).starts_with("<?")) {
            const auto end_pi = gxml.find("?>", i + 2);
            if (end_pi == std::string_view::npos) {
                const auto [ln, col] = offsetToLineCol(gxml, i);
                out.push_back({std::string(path), ln, col, "GXML006", GxmlDiagnosticSeverity::error,
                               "Unclosed XML declaration", {"Add closing '?>'"}});
                return;
            }
            i = end_pi + 2;
            continue;
        }

        const std::size_t tag_start = i;
        ++i;
        if (i < gxml.size() && gxml[i] == '/') {
            ++i;
            const auto close = gxml.find('>', i);
            if (close == std::string_view::npos) {
                const auto [ln, col] = offsetToLineCol(gxml, tag_start);
                out.push_back({std::string(path), ln, col, "GXML002", GxmlDiagnosticSeverity::error,
                               "Unclosed closing tag", {"Add '>'"}});
                return;
            }
            const std::string closing_name(trimView(gxml.substr(i, close - i)));
            if (stack.empty()) {
                const auto [ln, col] = offsetToLineCol(gxml, tag_start);
                out.push_back({std::string(path), ln, col, "GXML003", GxmlDiagnosticSeverity::error,
                               "Unexpected closing tag </" + closing_name + "> with no matching open tag",
                               {"Remove </" + closing_name + ">"}});
            } else if (stack.back().name != closing_name) {
                const auto [ln, col] = offsetToLineCol(gxml, tag_start);
                out.push_back({std::string(path), ln, col, "GXML001", GxmlDiagnosticSeverity::error,
                               "Mismatched closing tag </" + closing_name + ">, expected </" + stack.back().name + ">",
                               {"Replace with </" + stack.back().name + ">"}});
                stack.pop_back();
            } else {
                stack.pop_back();
            }
            i = close + 1;
            continue;
        }

        const auto close = gxml.find('>', i);
        if (close == std::string_view::npos) {
            const auto [ln, col] = offsetToLineCol(gxml, tag_start);
            out.push_back({std::string(path), ln, col, "GXML002", GxmlDiagnosticSeverity::error,
                           "Unclosed opening tag", {"Add '>' or '/>'"}});
            return;
        }
        std::string_view inside = trimView(gxml.substr(i, close - i));
        bool self_closing = false;
        if (inside.ends_with("/")) {
            self_closing = true;
            inside.remove_suffix(1);
            inside = trimView(inside);
        }
        std::size_t sp = 0;
        while (sp < inside.size() && !std::isspace(static_cast<unsigned char>(inside[sp]))) ++sp;
        const std::string tag_name(inside.substr(0, sp));

        // 중복 속성 및 중복 id 경고 검출.
        std::unordered_set<std::string> local_attrs;
        std::size_t p = sp;
        while (p < inside.size()) {
            while (p < inside.size() && std::isspace(static_cast<unsigned char>(inside[p]))) ++p;
            if (p >= inside.size()) break;
            const auto eq = inside.find('=', p);
            if (eq == std::string_view::npos) break;
            const std::string attr_key(trimView(inside.substr(p, eq - p)));
            if (!local_attrs.insert(attr_key).second) {
                const auto [ln, col] = offsetToLineCol(gxml, tag_start);
                out.push_back({std::string(path), ln, col, "GXML004", GxmlDiagnosticSeverity::error,
                               "Duplicate attribute '" + attr_key + "' on <" + tag_name + ">",
                               {"Remove duplicate '" + attr_key + "' attribute"}});
            }
            p = eq + 1;
            while (p < inside.size() && std::isspace(static_cast<unsigned char>(inside[p]))) ++p;
            if (p >= inside.size() || (inside[p] != '"' && inside[p] != '\'')) break;
            const char q = inside[p++];
            const auto end_q = inside.find(q, p);
            if (end_q == std::string_view::npos) break;
            const std::string attr_val(inside.substr(p, end_q - p));
            if (attr_key == "id" && !attr_val.empty()) {
                if (!seen_ids.insert(attr_val).second) {
                    const auto [ln, col] = offsetToLineCol(gxml, tag_start);
                    out.push_back({std::string(path), ln, col, "GXML101", GxmlDiagnosticSeverity::warning,
                                   "Duplicate element id '" + attr_val + "'",
                                   {"Use a unique id for <" + tag_name + ">"}});
                }
            }
            p = end_q + 1;
        }

        if (!self_closing && !tag_name.empty()) {
            stack.push_back({tag_name, tag_start});
        }
        i = close + 1;
    }

    for (auto it = stack.rbegin(); it != stack.rend(); ++it) {
        const auto [ln, col] = offsetToLineCol(gxml, it->offset);
        out.push_back({std::string(path), ln, col, "GXML002", GxmlDiagnosticSeverity::error,
                       "Unclosed tag <" + it->name + ">",
                       {"Add closing </" + it->name + ">"}});
    }
}

void diagnoseGcss(std::string_view path, std::string_view gcss, std::vector<GxmlDiagnostic>& out) {
    const auto& known_props = GxmlToolingMetadata::standardGcssProperties();
    std::unordered_set<std::string> known_set(known_props.begin(), known_props.end());

    std::size_t i = 0;
    while (i < gcss.size()) {
        while (i < gcss.size() && std::isspace(static_cast<unsigned char>(gcss[i]))) ++i;
        if (i >= gcss.size()) break;
        if (gcss.substr(i).starts_with("/*")) {
            const auto end_comment = gcss.find("*/", i + 2);
            if (end_comment == std::string_view::npos) {
                const auto [ln, col] = offsetToLineCol(gcss, i);
                out.push_back({std::string(path), ln, col, "GCSS001", GxmlDiagnosticSeverity::error,
                               "Unclosed GCSS comment", {"Add closing '*/'"}});
                return;
            }
            i = end_comment + 2;
            continue;
        }
        if (gcss.substr(i).starts_with("@keyframes") || gcss.substr(i).starts_with("@media")) {
            const auto bo = gcss.find('{', i);
            if (bo == std::string_view::npos) {
                const auto [ln, col] = offsetToLineCol(gcss, i);
                out.push_back({std::string(path), ln, col, "GCSS001", GxmlDiagnosticSeverity::error,
                               "Unclosed @-rule block", {"Add '{ ... }'"}});
                return;
            }
            int depth = 1;
            std::size_t j = bo + 1;
            while (j < gcss.size() && depth > 0) {
                if (gcss[j] == '{') ++depth;
                else if (gcss[j] == '}') --depth;
                ++j;
            }
            if (depth != 0) {
                const auto [ln, col] = offsetToLineCol(gcss, bo);
                out.push_back({std::string(path), ln, col, "GCSS001", GxmlDiagnosticSeverity::error,
                               "Missing closing '}' in @-rule block", {"Add closing '}'"}});
                return;
            }
            i = j;
            continue;
        }

        const auto bo = gcss.find('{', i);
        const auto bc = gcss.find('}', bo == std::string_view::npos ? gcss.size() : bo);
        if (bo == std::string_view::npos || bc == std::string_view::npos) {
            const auto [ln, col] = offsetToLineCol(gcss, i);
            out.push_back({std::string(path), ln, col, "GCSS001", GxmlDiagnosticSeverity::error,
                           "Unclosed GCSS rule block", {"Add matching '{' and '}'"}});
            return;
        }
        const std::string_view decls = trimView(gcss.substr(bo + 1, bc - bo - 1));
        if (decls.empty()) {
            const auto [ln, col] = offsetToLineCol(gcss, i);
            out.push_back({std::string(path), ln, col, "GCSS101", GxmlDiagnosticSeverity::warning,
                           "Empty GCSS rule block", {"Add style declarations or remove empty rule"}});
        } else {
            std::size_t p = 0;
            while (p < decls.size()) {
                const auto semi = decls.find(';', p);
                const auto decl = trimView(decls.substr(p, semi == std::string_view::npos ? decls.size() - p : semi - p));
                const std::size_t abs_off = bo + 1 + p;
                p = (semi == std::string_view::npos) ? decls.size() : semi + 1;
                if (decl.empty()) continue;
                const auto colon = decl.find(':');
                if (colon == std::string_view::npos) continue;
                const std::string prop_name(trimView(decl.substr(0, colon)));
                if (!prop_name.starts_with("--") && !known_set.contains(prop_name)) {
                    const auto [ln, col] = offsetToLineCol(gcss, abs_off);
                    out.push_back({std::string(path), ln, col, "GCSS003", GxmlDiagnosticSeverity::error,
                                   "Unknown GCSS property '" + prop_name + "'",
                                   {"Check standard GCSS properties in GxmlToolingMetadata"}});
                }
            }
        }
        i = bc + 1;
    }
}

} // namespace

bool GxmlDiagnosticReport::hasErrors() const noexcept {
    return errorCount() > 0;
}

std::size_t GxmlDiagnosticReport::errorCount() const noexcept {
    std::size_t n = 0;
    for (const auto& d : diagnostics) {
        if (d.severity == GxmlDiagnosticSeverity::error) ++n;
    }
    return n;
}

std::size_t GxmlDiagnosticReport::warningCount() const noexcept {
    std::size_t n = 0;
    for (const auto& d : diagnostics) {
        if (d.severity == GxmlDiagnosticSeverity::warning) ++n;
    }
    return n;
}

std::string GxmlDiagnosticReport::toCompilerText() const {
    std::ostringstream oss;
    for (const auto& d : diagnostics) {
        const char* sev = (d.severity == GxmlDiagnosticSeverity::error)
            ? "error"
            : (d.severity == GxmlDiagnosticSeverity::warning ? "warning" : "info");
        oss << d.file_path << ":" << d.line << ":" << d.column << ": "
            << sev << " [" << d.code << "]: " << d.message;
        if (!d.fix_suggestions.empty()) {
            oss << " (suggestion: " << d.fix_suggestions.front() << ")";
        }
        oss << "\n";
    }
    return oss.str();
}

std::string GxmlDiagnosticReport::toLspDiagnosticsJson() const {
    std::ostringstream oss;
    oss << "[";
    for (std::size_t i = 0; i < diagnostics.size(); ++i) {
        const auto& d = diagnostics[i];
        if (i > 0) oss << ",";
        const std::uint32_t lsp_line = d.line > 0 ? (d.line - 1u) : 0u;
        const std::uint32_t lsp_col = d.column > 0 ? (d.column - 1u) : 0u;
        // LSP Severity: 1=Error, 2=Warning, 3=Information.
        const int lsp_sev = (d.severity == GxmlDiagnosticSeverity::error)
            ? 1
            : (d.severity == GxmlDiagnosticSeverity::warning ? 2 : 3);
        oss << "{\"file\":\"" << jsonEscape(d.file_path) << "\","
            << "\"range\":{\"start\":{\"line\":" << lsp_line << ",\"character\":" << lsp_col << "},"
            << "\"end\":{\"line\":" << lsp_line << ",\"character\":" << (lsp_col + 1u) << "}},"
            << "\"severity\":" << lsp_sev << ","
            << "\"code\":\"" << jsonEscape(d.code) << "\","
            << "\"message\":\"" << jsonEscape(d.message) << "\","
            << "\"suggestions\":[";
        for (std::size_t s = 0; s < d.fix_suggestions.size(); ++s) {
            if (s > 0) oss << ",";
            oss << "\"" << jsonEscape(d.fix_suggestions[s]) << "\"";
        }
        oss << "]}";
    }
    oss << "]";
    return oss.str();
}

GxmlDiagnosticReport analyzeGxmlGcssWithDiagnostics(
    std::string_view gxml_path,
    std::string_view gxml_text,
    std::string_view gcss_path,
    std::string_view gcss_text) {

    GxmlDiagnosticReport report;
    diagnoseGxml(gxml_path, gxml_text, report.diagnostics);
    diagnoseGcss(gcss_path, gcss_text, report.diagnostics);

    auto parsed = parseGxmlGcssRuntime(gxml_text, gcss_text);
    if (parsed) {
        // 순환 CSS 변수 사전 검사(GCSS004).
        std::unordered_map<std::string, std::string> root_vars;
        for (const auto& r : parsed->rules) {
            if (r.pseudo == GcssPseudoState::root) {
                for (const auto& [k, v] : r.custom_properties) root_vars[k] = v;
            }
        }
        const ThemeProfile default_theme{};
        for (const auto& [k, v] : root_vars) {
            auto chk = resolveGcssVariableExpr("var(" + k + ")", root_vars, default_theme);
            if (!chk && chk.error() == ErrorCode::evaluation_failed) {
                report.diagnostics.push_back({
                    std::string(gcss_path), 1, 1, "GCSS004", GxmlDiagnosticSeverity::error,
                    "Circular CSS variable reference detected for '" + k + "'",
                    {"Break the var() cycle for '" + k + "'"},
                });
            }
        }
        if (!report.hasErrors()) {
            report.package = std::move(*parsed);
        }
    } else if (!report.hasErrors()) {
        report.diagnostics.push_back({
            std::string(gxml_path), 1, 1, "GXML000", GxmlDiagnosticSeverity::error,
            "GXML/GCSS syntax or semantic error",
            {"Verify tag nesting, XML entities, and GCSS syntax"},
        });
    }
    return report;
}

const std::vector<std::string>& GxmlToolingMetadata::standardControlTags() {
    static const std::vector<std::string> kTags = {
        "Window", "Panel", "StackPanel", "Grid", "WrapPanel", "FlexPanel", "DockPanel", "ScrollView",
        "Button", "ToggleButton", "RepeatButton", "CheckBox", "RadioButton", "TextBox", "PasswordBox",
        "NumericUpDown", "Slider", "RangeSlider", "ProgressBar", "Spinner", "Separator", "Image",
        "Icon", "Hyperlink", "Expander", "ComboBox", "ListBox", "TreeView", "DataGrid", "PropertyGrid",
        "TabControl", "DatePicker", "TimePicker", "Calendar", "ColorPicker", "FontPicker", "SearchBox",
        "Breadcrumb", "MenuBar", "ContextMenu", "ToolBar", "StatusBar", "Ribbon", "CommandPalette",
        "Tooltip", "Popup", "Flyout", "Toast", "NotificationPanel", "Drawer", "Accordion", "Wizard",
        "DockingPanel", "CodeEditor", "RichTextEditor", "ImageViewer", "TableEditor", "PlotView", "GraphView",
    };
    return kTags;
}

const std::vector<std::string>& GxmlToolingMetadata::standardGcssProperties() {
    static const std::vector<std::string> kProps = {
        "color", "background", "background-color", "opacity", "material", "animation",
        "width", "height", "min-width", "max-width", "min-height", "max-height",
        "margin", "padding", "gap", "flex-grow",
        "font-family", "font-size", "font-weight",
        "border-color", "border-width", "border-radius",
        "background-gradient", "box-shadow", "elevation", "transform",
        "blur-radius", "tint-opacity", "transition",
    };
    return kProps;
}

const std::vector<std::string>& GxmlToolingMetadata::standardPseudoClasses() {
    static const std::vector<std::string> kPseudos = {
        "hover", "active", "focus", "disabled", "checked", "selected",
        "first-child", "last-child", "focus-visible", "error", "root",
    };
    return kPseudos;
}

const std::vector<std::string>& GxmlToolingMetadata::standardControlProperties() {
    static const std::vector<std::string> kCtrlProps = {
        "id", "class", "label", "text", "x", "y", "width", "height",
        "enabled", "disabled", "visible", "checked", "value", "min", "max",
        "placeholder", "tooltip", "command", "onClick", "onChange",
        "target", "content", "g:if", "g:for",
    };
    return kCtrlProps;
}

const std::vector<std::string>& GxmlToolingMetadata::standardThemeTokens() {
    static const std::vector<std::string> kTokens = {
        "accent", "primary", "on_primary", "surface", "surface_elevated", "surface_variant",
        "background", "text_primary", "text_secondary", "text_disabled",
        "border", "divider", "focus_ring", "error", "warning", "success",
    };
    return kTokens;
}

const std::vector<std::string>& GxmlToolingMetadata::standardTemplateParts() {
    static const std::vector<std::string> kParts = {
        "PART_Root", "PART_Border", "PART_ContentPresenter", "PART_ItemsPresenter",
        "PART_CheckIndicator", "PART_Indicator", "PART_Thumb", "PART_Track",
        "PART_Popup", "PART_Header", "PART_Accent",
    };
    return kParts;
}

std::string GxmlToolingMetadata::exportMetadataJson() {
    auto writeArr = [](std::ostringstream& oss, const std::vector<std::string>& items) {
        oss << "[";
        for (std::size_t i = 0; i < items.size(); ++i) {
            if (i > 0) oss << ",";
            oss << "\"" << jsonEscape(items[i]) << "\"";
        }
        oss << "]";
    };
    std::ostringstream oss;
    oss << "{\"control_tags\":";
    writeArr(oss, standardControlTags());
    oss << ",\"control_properties\":";
    writeArr(oss, standardControlProperties());
    oss << ",\"gcss_properties\":";
    writeArr(oss, standardGcssProperties());
    oss << ",\"pseudo_classes\":";
    writeArr(oss, standardPseudoClasses());
    oss << ",\"theme_tokens\":";
    writeArr(oss, standardThemeTokens());
    oss << ",\"template_parts\":";
    writeArr(oss, standardTemplateParts());
    oss << "}";
    return oss.str();
}

namespace {

bool isSymbolChar(char c) noexcept {
    const unsigned char u = static_cast<unsigned char>(c);
    return std::isalnum(u) || c == '_' || c == '-';
}

bool isValidRenameIdentifier(std::string_view s) noexcept {
    if (s.empty() || s.size() > 128) return false;
    for (char c : s) {
        if (!isSymbolChar(c)) return false;
    }
    return true;
}

std::string extractTokenAt(std::string_view text, std::size_t offset) {
    if (text.empty()) return {};
    if (offset >= text.size()) offset = text.size() - 1;
    std::size_t s = offset;
    while (s > 0 && isSymbolChar(text[s - 1])) --s;
    std::size_t e = offset;
    while (e < text.size() && isSymbolChar(text[e])) ++e;
    return std::string(text.substr(s, e - s));
}

void collectOccurrences(
    std::string_view file_path,
    std::string_view text,
    std::string_view pattern,
    std::size_t symbol_offset_in_pattern,
    std::size_t symbol_len,
    std::vector<GxmlSourceLocation>& out) {
    if (pattern.empty()) return;
    std::size_t pos = 0;
    while (pos < text.size()) {
        const auto found = text.find(pattern, pos);
        if (found == std::string_view::npos) break;
        const std::size_t sym_start = found + symbol_offset_in_pattern;
        const std::size_t sym_end = sym_start + symbol_len;
        const bool left_ok = (found == 0) || !isSymbolChar(text[found - 1]) || pattern.front() == '#' || pattern.front() == '"' || pattern.front() == '(' || pattern.front() == ':';
        const bool right_ok = (found + pattern.size() >= text.size()) ||
                              !isSymbolChar(text[found + pattern.size()]) ||
                              pattern.back() == '"' || pattern.back() == ')';
        if (left_ok && right_ok) {
            const auto [ln, col] = offsetToLineCol(text, sym_start);
            out.push_back(GxmlSourceLocation{std::string(file_path), ln, col, sym_start, sym_end});
        }
        pos = found + 1;
    }
}

} // namespace

std::vector<GxmlCompletionItem> GxmlDevToolsEngine::complete(
    std::string_view source,
    bool is_gcss,
    std::size_t cursor_offset) {
    const std::size_t off = std::min(cursor_offset, source.size());
    const std::string_view prefix = source.substr(0, off);
    std::vector<GxmlCompletionItem> items;

    if (is_gcss) {
        // 1) theme(...) 내부 -> Theme Token 완성.
        const auto th_pos = prefix.rfind("theme(");
        if (th_pos != std::string_view::npos && prefix.find(')', th_pos) == std::string_view::npos) {
            const std::string_view typed = trimView(prefix.substr(th_pos + 6));
            for (const auto& tok : GxmlToolingMetadata::standardThemeTokens()) {
                if (typed.empty() || tok.starts_with(typed)) {
                    items.push_back({tok, "theme_token", "GraphicsUI Theme Token", tok});
                }
            }
            return items;
        }
        // 2) ::part(...) 내부 -> Template Part 완성.
        const auto part_pos = prefix.rfind("::part(");
        if (part_pos != std::string_view::npos && prefix.find(')', part_pos) == std::string_view::npos) {
            const std::string_view typed = trimView(prefix.substr(part_pos + 7));
            for (const auto& part : GxmlToolingMetadata::standardTemplateParts()) {
                if (typed.empty() || part.starts_with(typed)) {
                    items.push_back({part, "template_part", "Standard ControlTemplate Part", part});
                }
            }
            return items;
        }
        // 3) 선언 블록('{') 내부인지 선택자 영역인지 판별.
        const auto last_open = prefix.rfind('{');
        const auto last_close = prefix.rfind('}');
        const bool in_block = (last_open != std::string_view::npos) &&
                              (last_close == std::string_view::npos || last_open > last_close);
        if (in_block) {
            const auto last_sep = prefix.find_last_of("{;\n");
            const std::string_view typed = trimView(prefix.substr(last_sep == std::string_view::npos ? 0 : last_sep + 1));
            for (const auto& prop : GxmlToolingMetadata::standardGcssProperties()) {
                if (typed.empty() || prop.starts_with(typed)) {
                    items.push_back({prop, "gcss_property", "Standard GCSS Property", prop + ": "});
                }
            }
            return items;
        }
        // 4) 선택자 영역에서 ':' 직후 -> Pseudo-Class 완성.
        const auto colon_pos = prefix.rfind(':');
        if (colon_pos != std::string_view::npos &&
            prefix.find_first_of(" \t\r\n{}", colon_pos) == std::string_view::npos) {
            const std::string_view typed = prefix.substr(colon_pos + 1);
            for (const auto& ps : GxmlToolingMetadata::standardPseudoClasses()) {
                if (typed.empty() || ps.starts_with(typed)) {
                    items.push_back({ps, "pseudo", "GCSS Pseudo-Class", ps});
                }
            }
            return items;
        }
        // 기본: 컨트롤 태그 선택자 완성.
        for (const auto& tag : GxmlToolingMetadata::standardControlTags()) {
            items.push_back({tag, "control", "GraphicsUI Control Selector", tag});
        }
        return items;
    }

    // GXML 컨텍스트.
    const auto lt = prefix.rfind('<');
    const auto gt = prefix.rfind('>');
    if (lt != std::string_view::npos && (gt == std::string_view::npos || lt > gt)) {
        const std::string_view inside = prefix.substr(lt + 1);
        const auto sp = inside.find_first_of(" \t\r\n");
        if (sp == std::string_view::npos) {
            // 태그 이름 완성.
            for (const auto& tag : GxmlToolingMetadata::standardControlTags()) {
                if (inside.empty() || tag.starts_with(inside)) {
                    items.push_back({tag, "control", "GraphicsUI GXML Control", tag});
                }
            }
        } else {
            // 속성 이름 완성.
            const auto last_ws = inside.find_last_of(" \t\r\n");
            const std::string_view typed = (last_ws == std::string_view::npos) ? std::string_view{} : inside.substr(last_ws + 1);
            for (const auto& prop : GxmlToolingMetadata::standardControlProperties()) {
                if (typed.empty() || prop.starts_with(typed)) {
                    items.push_back({prop, "property", "GXML Control Property", prop + "=\"\""});
                }
            }
        }
    }
    return items;
}

std::optional<GxmlHoverInfo> GxmlDevToolsEngine::hover(
    std::string_view source,
    bool is_gcss,
    std::size_t cursor_offset) {
    const std::string sym = extractTokenAt(source, cursor_offset);
    if (sym.empty()) return std::nullopt;

    auto contains = [](const std::vector<std::string>& list, const std::string& v) {
        return std::find(list.begin(), list.end(), v) != list.end();
    };
    if (contains(GxmlToolingMetadata::standardTemplateParts(), sym)) {
        return GxmlHoverInfo{sym, "template_part", "Standard GraphicsUI ControlTemplate named part (" + sym + ")."};
    }
    if (contains(GxmlToolingMetadata::standardThemeTokens(), sym)) {
        return GxmlHoverInfo{sym, "theme_token", "GraphicsUI semantic ThemeProfile token referenced via theme(" + sym + ")."};
    }
    if (contains(GxmlToolingMetadata::standardControlTags(), sym)) {
        return GxmlHoverInfo{sym, "control", "GraphicsUI standard UI control element <" + sym + ">."};
    }
    if (is_gcss && contains(GxmlToolingMetadata::standardGcssProperties(), sym)) {
        return GxmlHoverInfo{sym, "gcss_property", "Standard GCSS style property '" + sym + "'."};
    }
    if (is_gcss && contains(GxmlToolingMetadata::standardPseudoClasses(), sym)) {
        return GxmlHoverInfo{sym, "pseudo", "GCSS interactive state pseudo-class :" + sym + "."};
    }
    if (!is_gcss && contains(GxmlToolingMetadata::standardControlProperties(), sym)) {
        return GxmlHoverInfo{sym, "property", "Standard GXML control attribute '" + sym + "'."};
    }
    if (sym.starts_with("--")) {
        return GxmlHoverInfo{sym, "css_variable", "Custom GCSS variable '" + sym + "'."};
    }
    return std::nullopt;
}

std::optional<GxmlSourceLocation> GxmlDevToolsEngine::goToDefinition(
    std::string_view gxml_path,
    std::string_view gxml_text,
    std::string_view gcss_path,
    std::string_view gcss_text,
    std::string_view symbol) {
    if (symbol.empty()) return std::nullopt;
    std::string_view clean = symbol;
    if (clean.starts_with('#')) clean.remove_prefix(1);

    // 1) CSS 변수 정의 (--name: ...).
    if (clean.starts_with("--")) {
        const std::string pat = std::string(clean) + ":";
        const auto pos = gcss_text.find(pat);
        if (pos != std::string_view::npos) {
            const auto [ln, col] = offsetToLineCol(gcss_text, pos);
            return GxmlSourceLocation{std::string(gcss_path), ln, col, pos, pos + clean.size()};
        }
        return std::nullopt;
    }

    // 2) GXML id="..." 정의 (일반 노드 및 PART_* 템플릿 파트 모두 포함).
    const std::string id_pat = "id=\"" + std::string(clean) + "\"";
    const auto pos = gxml_text.find(id_pat);
    if (pos != std::string_view::npos) {
        const std::size_t sym_start = pos + 4;
        const auto [ln, col] = offsetToLineCol(gxml_text, sym_start);
        return GxmlSourceLocation{std::string(gxml_path), ln, col, sym_start, sym_start + clean.size()};
    }
    return std::nullopt;
}

std::vector<GxmlSourceLocation> GxmlDevToolsEngine::findReferences(
    std::string_view gxml_path,
    std::string_view gxml_text,
    std::string_view gcss_path,
    std::string_view gcss_text,
    std::string_view symbol) {
    std::vector<GxmlSourceLocation> refs;
    if (symbol.empty()) return refs;
    std::string_view clean = symbol;
    if (clean.starts_with('#')) clean.remove_prefix(1);

    if (clean.starts_with("--")) {
        collectOccurrences(gcss_path, gcss_text, clean, 0, clean.size(), refs);
        collectOccurrences(gxml_path, gxml_text, clean, 0, clean.size(), refs);
        return refs;
    }

    // GXML id="sym" 정의 + GCSS #sym 선택자 + GCSS ::part(sym) 참조.
    const std::string id_pat = "id=\"" + std::string(clean) + "\"";
    collectOccurrences(gxml_path, gxml_text, id_pat, 4, clean.size(), refs);
    const std::string hash_pat = "#" + std::string(clean);
    collectOccurrences(gcss_path, gcss_text, hash_pat, 1, clean.size(), refs);
    const std::string part_pat = "::part(" + std::string(clean) + ")";
    collectOccurrences(gcss_path, gcss_text, part_pat, 7, clean.size(), refs);
    return refs;
}

Result<GxmlRenameResult> GxmlDevToolsEngine::renameSymbol(
    std::string_view gxml_text,
    std::string_view gcss_text,
    std::string_view old_symbol,
    std::string_view new_symbol) {
    std::string_view old_clean = old_symbol;
    std::string_view new_clean = new_symbol;
    if (old_clean.starts_with('#')) old_clean.remove_prefix(1);
    if (new_clean.starts_with('#')) new_clean.remove_prefix(1);
    if (!isValidRenameIdentifier(old_clean) || !isValidRenameIdentifier(new_clean)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    const auto refs = findReferences("gxml", gxml_text, "gcss", gcss_text, old_clean);
    if (refs.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    auto applyEdits = [&](std::string src, std::string_view file_tag) -> std::pair<std::string, std::size_t> {
        std::vector<GxmlSourceLocation> file_refs;
        for (const auto& r : refs) {
            if (r.file_path == file_tag) file_refs.push_back(r);
        }
        std::sort(file_refs.begin(), file_refs.end(),
                  [](const GxmlSourceLocation& a, const GxmlSourceLocation& b) {
                      return a.start_byte > b.start_byte;
                  });
        std::size_t count = 0;
        for (const auto& r : file_refs) {
            if (r.end_byte <= src.size() && r.start_byte <= r.end_byte) {
                src.replace(r.start_byte, r.end_byte - r.start_byte, new_clean);
                ++count;
            }
        }
        return {std::move(src), count};
    };

    auto [new_gxml, c1] = applyEdits(std::string(gxml_text), "gxml");
    auto [new_gcss, c2] = applyEdits(std::string(gcss_text), "gcss");
    if (!parseGxmlGcssRuntime(new_gxml, new_gcss)) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    return GxmlRenameResult{std::move(new_gxml), std::move(new_gcss), c1 + c2};
}

Result<std::string> GxmlDevToolsEngine::formatGxml(std::string_view gxml_text, std::size_t indent_spaces) {
    if (!parseGxmlGcssRuntime(gxml_text, "")) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    std::ostringstream out;
    std::size_t depth = 0;
    std::size_t i = 0;
    auto emitIndent = [&](std::size_t d) {
        for (std::size_t k = 0; k < d * indent_spaces; ++k) out << ' ';
    };

    while (i < gxml_text.size()) {
        while (i < gxml_text.size() && std::isspace(static_cast<unsigned char>(gxml_text[i]))) ++i;
        if (i >= gxml_text.size()) break;

        if (gxml_text.substr(i).starts_with("<!--")) {
            const auto end_c = gxml_text.find("-->", i + 4);
            if (end_c == std::string_view::npos) return std::unexpected(ErrorCode::invalid_argument);
            emitIndent(depth);
            out << gxml_text.substr(i, end_c + 3 - i) << "\n";
            i = end_c + 3;
            continue;
        }
        if (gxml_text[i] == '<') {
            const auto close = gxml_text.find('>', i);
            if (close == std::string_view::npos) return std::unexpected(ErrorCode::invalid_argument);
            const std::string_view token = gxml_text.substr(i, close - i + 1);
            const bool is_closing = token.size() >= 2 && token[1] == '/';
            const bool is_self = token.size() >= 2 && token[token.size() - 2] == '/';
            if (is_closing && depth > 0) --depth;
            emitIndent(depth);
            out << token << "\n";
            if (!is_closing && !is_self) ++depth;
            i = close + 1;
            continue;
        }
        const auto next_lt = gxml_text.find('<', i);
        const std::string_view txt = trimView(gxml_text.substr(i, next_lt == std::string_view::npos ? gxml_text.size() - i : next_lt - i));
        if (!txt.empty()) {
            emitIndent(depth);
            out << txt << "\n";
        }
        i = (next_lt == std::string_view::npos) ? gxml_text.size() : next_lt;
    }
    return out.str();
}

Result<std::string> GxmlDevToolsEngine::formatGcss(std::string_view gcss_text, std::size_t indent_spaces) {
    if (!parseGxmlGcssRuntime("<Panel/>", gcss_text)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    std::ostringstream out;
    const std::string ind(indent_spaces, ' ');
    std::size_t i = 0;
    while (i < gcss_text.size()) {
        while (i < gcss_text.size() && std::isspace(static_cast<unsigned char>(gcss_text[i]))) ++i;
        if (i >= gcss_text.size()) break;
        if (gcss_text.substr(i).starts_with("/*")) {
            const auto end_c = gcss_text.find("*/", i + 2);
            if (end_c == std::string_view::npos) return std::unexpected(ErrorCode::invalid_argument);
            out << gcss_text.substr(i, end_c + 2 - i) << "\n";
            i = end_c + 2;
            continue;
        }
        const auto bo = gcss_text.find('{', i);
        if (bo == std::string_view::npos) break;
        const std::string_view sel = trimView(gcss_text.substr(i, bo - i));
        // 중첩 블록 지원(@media/@keyframes).
        int depth = 1;
        std::size_t j = bo + 1;
        while (j < gcss_text.size() && depth > 0) {
            if (gcss_text[j] == '{') ++depth;
            else if (gcss_text[j] == '}') --depth;
            ++j;
        }
        if (depth != 0) return std::unexpected(ErrorCode::invalid_argument);
        const std::string_view body = trimView(gcss_text.substr(bo + 1, j - bo - 2));
        out << sel << " {\n";
        if (body.find('{') != std::string_view::npos) {
            // @media/@keyframes 내부는 한 단계 들여쓰기.
            out << ind << body << "\n";
        } else {
            std::size_t p = 0;
            while (p < body.size()) {
                const auto semi = body.find(';', p);
                const auto decl = trimView(body.substr(p, semi == std::string_view::npos ? body.size() - p : semi - p));
                p = (semi == std::string_view::npos) ? body.size() : semi + 1;
                if (decl.empty()) continue;
                out << ind << decl << ";\n";
            }
        }
        out << "}\n";
        i = j;
    }
    return out.str();
}

} // namespace graphics_ui::core
