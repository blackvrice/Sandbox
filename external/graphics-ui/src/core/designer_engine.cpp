#include <graphics-ui/core/designer_engine.hpp>

#include <algorithm>
#include <new>
#include <unordered_set>

namespace graphics_ui::core {

namespace {

bool isValidUtf8(std::string_view text) noexcept {
    const auto* bytes = reinterpret_cast<const unsigned char*>(text.data());
    const std::size_t n = text.size();
    std::size_t i = 0;
    while (i < n) {
        const unsigned char b0 = bytes[i];
        if (b0 <= 0x7Fu) {
            ++i;
            continue;
        }
        if (b0 >= 0xC2u && b0 <= 0xDFu) {
            if (i + 1 >= n || (bytes[i + 1] & 0xC0u) != 0x80u) return false;
            i += 2;
            continue;
        }
        if (b0 >= 0xE0u && b0 <= 0xEFu) {
            if (i + 2 >= n) return false;
            const unsigned char b1 = bytes[i + 1];
            const unsigned char b2 = bytes[i + 2];
            if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u) return false;
            if (b0 == 0xE0u && b1 < 0xA0u) return false;
            if (b0 == 0xEDu && b1 >= 0xA0u) return false;
            i += 3;
            continue;
        }
        if (b0 >= 0xF0u && b0 <= 0xF4u) {
            if (i + 3 >= n) return false;
            const unsigned char b1 = bytes[i + 1];
            const unsigned char b2 = bytes[i + 2];
            const unsigned char b3 = bytes[i + 3];
            if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u || (b3 & 0xC0u) != 0x80u) return false;
            if (b0 == 0xF0u && b1 < 0x90u) return false;
            if (b0 == 0xF4u && b1 > 0x8Fu) return false;
            i += 4;
            continue;
        }
        return false;
    }
    return true;
}

bool isUtf8Boundary(std::string_view text, std::size_t offset) noexcept {
    if (offset > text.size()) return false;
    if (offset == 0 || offset == text.size()) return true;
    const unsigned char b = static_cast<unsigned char>(text[offset]);
    return (b & 0xC0u) != 0x80u;
}

bool isNameChar(char c) noexcept {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
           c == '_' || c == '-' || c == ':';
}

bool isValidIdentifier(std::string_view name) noexcept {
    if (name.empty()) return false;
    const char first = name.front();
    if (!((first >= 'a' && first <= 'z') || (first >= 'A' && first <= 'Z') || first == '_')) return false;
    for (const char c : name) {
        if (!isNameChar(c)) return false;
    }
    return true;
}

bool isValidCssProperty(std::string_view prop) noexcept {
    if (prop.empty()) return false;
    for (const char c : prop) {
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_')) {
            return false;
        }
    }
    return true;
}

std::string_view trimAscii(std::string_view s) noexcept {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r' || s.front() == '\n')) {
        s.remove_prefix(1);
    }
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n')) {
        s.remove_suffix(1);
    }
    return s;
}

std::string escapeXmlAttr(std::string_view val) {
    std::string out;
    out.reserve(val.size());
    for (const char c : val) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '"': out += "&quot;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            default: out.push_back(c); break;
        }
    }
    return out;
}

} // namespace

Result<std::unique_ptr<DesignerEngine>> DesignerEngine::create() {
    std::unique_ptr<DesignerEngine> engine(new (std::nothrow) DesignerEngine(std::this_thread::get_id()));
    if (!engine) return std::unexpected(ErrorCode::out_of_memory);
    return engine;
}

Result<void> DesignerEngine::checkOwner() const noexcept {
    if (std::this_thread::get_id() != owner_thread_) return std::unexpected(ErrorCode::wrong_thread);
    return {};
}

Result<std::vector<DesignerNodeSpan>> DesignerEngine::parseGxmlNodes(std::string_view gxml) {
    if (!isValidUtf8(gxml)) return std::unexpected(ErrorCode::invalid_argument);

    struct OpenFrame {
        std::string tag;
        std::optional<std::size_t> node_index;
    };

    std::vector<DesignerNodeSpan> nodes;
    std::vector<OpenFrame> stack;
    std::unordered_set<std::string> seen_ids;

    std::size_t i = 0;
    const std::size_t n = gxml.size();
    while (i < n) {
        if (gxml[i] != '<') {
            ++i;
            continue;
        }
        if (gxml.substr(i, 4) == "<!--") {
            const std::size_t end = gxml.find("-->", i + 4);
            if (end == std::string_view::npos) return std::unexpected(ErrorCode::invalid_argument);
            i = end + 3;
            continue;
        }
        if (gxml.substr(i, 2) == "<?") {
            const std::size_t end = gxml.find("?>", i + 2);
            if (end == std::string_view::npos) return std::unexpected(ErrorCode::invalid_argument);
            i = end + 2;
            continue;
        }

        const std::size_t tag_start = i;
        ++i;
        if (i >= n) return std::unexpected(ErrorCode::invalid_argument);

        const bool is_close = (gxml[i] == '/');
        if (is_close) ++i;

        const std::size_t name_start = i;
        while (i < n && isNameChar(gxml[i])) ++i;
        const std::string_view tag_name = gxml.substr(name_start, i - name_start);
        if (tag_name.empty()) return std::unexpected(ErrorCode::invalid_argument);

        if (is_close) {
            while (i < n && (gxml[i] == ' ' || gxml[i] == '\t' || gxml[i] == '\r' || gxml[i] == '\n')) ++i;
            if (i >= n || gxml[i] != '>') return std::unexpected(ErrorCode::invalid_argument);
            ++i;
            if (stack.empty() || stack.back().tag != tag_name) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
            if (stack.back().node_index) {
                nodes[*stack.back().node_index].end_byte = i;
            }
            stack.pop_back();
            continue;
        }

        // 시작 태그 속성 스캔
        std::optional<std::string> found_id;
        bool self_closing = false;
        while (i < n) {
            while (i < n && (gxml[i] == ' ' || gxml[i] == '\t' || gxml[i] == '\r' || gxml[i] == '\n')) ++i;
            if (i >= n) return std::unexpected(ErrorCode::invalid_argument);
            if (gxml[i] == '>') {
                ++i;
                break;
            }
            if (gxml[i] == '/') {
                if (i + 1 >= n || gxml[i + 1] != '>') return std::unexpected(ErrorCode::invalid_argument);
                self_closing = true;
                i += 2;
                break;
            }

            const std::size_t an_start = i;
            while (i < n && isNameChar(gxml[i])) ++i;
            const std::string_view attr_name = gxml.substr(an_start, i - an_start);
            if (attr_name.empty()) return std::unexpected(ErrorCode::invalid_argument);

            while (i < n && (gxml[i] == ' ' || gxml[i] == '\t' || gxml[i] == '\r' || gxml[i] == '\n')) ++i;
            if (i >= n || gxml[i] != '=') return std::unexpected(ErrorCode::invalid_argument);
            ++i;
            while (i < n && (gxml[i] == ' ' || gxml[i] == '\t' || gxml[i] == '\r' || gxml[i] == '\n')) ++i;
            if (i >= n || (gxml[i] != '"' && gxml[i] != '\'')) return std::unexpected(ErrorCode::invalid_argument);
            const char quote = gxml[i++];
            const std::size_t val_start = i;
            while (i < n && gxml[i] != quote) ++i;
            if (i >= n) return std::unexpected(ErrorCode::invalid_argument);
            const std::string_view attr_val = gxml.substr(val_start, i - val_start);
            ++i; // 닫는 따옴표 소비

            if (attr_name == "id") {
                if (attr_val.empty()) return std::unexpected(ErrorCode::invalid_argument);
                found_id = std::string(attr_val);
            }
        }

        std::optional<std::string> parent_id;
        for (auto it = stack.rbegin(); it != stack.rend(); ++it) {
            if (it->node_index) {
                parent_id = nodes[*it->node_index].id;
                break;
            }
        }

        std::optional<std::size_t> node_idx;
        if (found_id) {
            if (!seen_ids.insert(*found_id).second) {
                return std::unexpected(ErrorCode::invalid_argument); // 중복 ID 거부
            }
            node_idx = nodes.size();
            nodes.push_back(DesignerNodeSpan{
                *found_id,
                std::string(tag_name),
                tag_start,
                i,
                self_closing ? i : 0u,
                parent_id,
            });
        }

        if (!self_closing) {
            stack.push_back(OpenFrame{std::string(tag_name), node_idx});
        }
    }

    if (!stack.empty()) return std::unexpected(ErrorCode::invalid_argument);
    return nodes;
}

Result<std::string> DesignerEngine::applySourcePatches(
    std::string_view source,
    std::vector<DesignerTextPatch> patches) {
    if (patches.empty()) return std::string(source);

    for (const auto& p : patches) {
        if (p.start_byte > p.end_byte || p.end_byte > source.size()) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (!isUtf8Boundary(source, p.start_byte) || !isUtf8Boundary(source, p.end_byte) ||
            !isValidUtf8(p.replacement)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
    }

    std::sort(patches.begin(), patches.end(), [](const DesignerTextPatch& a, const DesignerTextPatch& b) {
        if (a.start_byte != b.start_byte) return a.start_byte < b.start_byte;
        return a.end_byte < b.end_byte;
    });
    for (std::size_t i = 1; i < patches.size(); ++i) {
        if (patches[i].start_byte < patches[i - 1].end_byte) {
            return std::unexpected(ErrorCode::invalid_argument); // 겹치는 패치 거부
        }
    }

    std::string result(source);
    for (auto it = patches.rbegin(); it != patches.rend(); ++it) {
        result.replace(it->start_byte, it->end_byte - it->start_byte, it->replacement);
    }
    return result;
}

void DesignerEngine::pruneSelectionToNodes() {
    std::vector<std::string> kept;
    for (const auto& id : selected_ids_) {
        if (findNode(id) != nullptr) kept.push_back(id);
    }
    selected_ids_ = std::move(kept);
}

const DesignerNodeSpan* DesignerEngine::findNode(std::string_view node_id) const noexcept {
    for (const auto& n : nodes_) {
        if (n.id == node_id) return &n;
    }
    return nullptr;
}

Result<std::uint64_t> DesignerEngine::loadDocument(std::string_view gxml_source, std::string_view gcss_source) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (!isValidUtf8(gcss_source)) return std::unexpected(ErrorCode::invalid_argument);

    auto parsed = parseGxmlNodes(gxml_source);
    if (!parsed) return std::unexpected(parsed.error());

    gxml_ = std::string(gxml_source);
    gcss_ = std::string(gcss_source);
    nodes_ = std::move(*parsed);
    selected_ids_.clear();
    undo_stack_.clear();
    redo_stack_.clear();
    ++revision_;
    return revision_;
}

Result<void> DesignerEngine::selectNodes(std::vector<std::string> node_ids) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    std::vector<std::string> unique_ids;
    std::unordered_set<std::string> seen;
    for (const auto& id : node_ids) {
        if (findNode(id) == nullptr) return std::unexpected(ErrorCode::stale_handle);
        if (seen.insert(id).second) unique_ids.push_back(id);
    }
    selected_ids_ = std::move(unique_ids);
    return {};
}

Result<DesignerTransactionResult> DesignerEngine::setAttribute(
    std::uint64_t expected_revision,
    std::string_view node_id,
    std::string_view attr_name,
    std::string_view attr_value,
    const CandidateValidator& validator) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (expected_revision != revision_) return std::unexpected(ErrorCode::stale_handle);
    if (!isValidIdentifier(attr_name) || !isValidUtf8(attr_value)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    const DesignerNodeSpan* node = findNode(node_id);
    if (!node) return std::unexpected(ErrorCode::stale_handle);

    const std::string escaped = escapeXmlAttr(attr_value);
    const std::string_view open_tag(gxml_.data() + node->start_byte, node->open_tag_end_byte - node->start_byte);

    // 시작 태그 내부에서 기존 attr_name 검색
    std::size_t i = 1;
    while (i < open_tag.size() && isNameChar(open_tag[i])) ++i;
    while (i < open_tag.size()) {
        while (i < open_tag.size() && (open_tag[i] == ' ' || open_tag[i] == '\t' || open_tag[i] == '\r' || open_tag[i] == '\n')) ++i;
        if (i >= open_tag.size() || open_tag[i] == '>' || open_tag[i] == '/') break;

        const std::size_t an_start = i;
        while (i < open_tag.size() && isNameChar(open_tag[i])) ++i;
        const std::string_view cur_name = open_tag.substr(an_start, i - an_start);

        while (i < open_tag.size() && (open_tag[i] == ' ' || open_tag[i] == '\t' || open_tag[i] == '\r' || open_tag[i] == '\n')) ++i;
        if (i >= open_tag.size() || open_tag[i] != '=') break;
        ++i;
        while (i < open_tag.size() && (open_tag[i] == ' ' || open_tag[i] == '\t' || open_tag[i] == '\r' || open_tag[i] == '\n')) ++i;
        if (i >= open_tag.size() || (open_tag[i] != '"' && open_tag[i] != '\'')) break;
        const char quote = open_tag[i++];
        const std::size_t val_start = i;
        while (i < open_tag.size() && open_tag[i] != quote) ++i;
        const std::size_t val_end = i;
        if (i < open_tag.size()) ++i;

        if (cur_name == attr_name) {
            DesignerTextPatch patch{
                DesignerSourceKind::gxml,
                node->start_byte + val_start,
                node->start_byte + val_end,
                escaped,
            };
            return applyPatches(expected_revision, {std::move(patch)}, validator);
        }
    }

    // 속성이 없으면 닫는 '>' 또는 '/>'(및 그 앞의 기존 공백) 직전에 최소 삽입
    std::size_t insert_at = node->open_tag_end_byte - 1u;
    if (insert_at > node->start_byte && gxml_[insert_at - 1u] == '/') {
        --insert_at;
        while (insert_at > node->start_byte && (gxml_[insert_at - 1u] == ' ' || gxml_[insert_at - 1u] == '\t')) {
            --insert_at;
        }
    }
    DesignerTextPatch patch{
        DesignerSourceKind::gxml,
        insert_at,
        insert_at,
        " " + std::string(attr_name) + "=\"" + escaped + "\"",
    };
    return applyPatches(expected_revision, {std::move(patch)}, validator);
}

Result<DesignerTransactionResult> DesignerEngine::setStyleProperty(
    std::uint64_t expected_revision,
    std::string_view selector,
    std::string_view property,
    std::string_view value,
    const CandidateValidator& validator) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (expected_revision != revision_) return std::unexpected(ErrorCode::stale_handle);
    const std::string_view trimmed_sel = trimAscii(selector);
    const std::string_view trimmed_val = trimAscii(value);
    if (trimmed_sel.empty() || !isValidCssProperty(property) || trimmed_val.empty() ||
        !isValidUtf8(trimmed_sel) || !isValidUtf8(trimmed_val) ||
        trimmed_val.find(';') != std::string_view::npos || trimmed_val.find('}') != std::string_view::npos) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    // 기존 선택자 블록 검색
    std::size_t i = 0;
    const std::size_t n = gcss_.size();
    while (i < n) {
        if (i + 1 < n && gcss_[i] == '/' && gcss_[i + 1] == '*') {
            const std::size_t end = gcss_.find("*/", i + 2);
            if (end == std::string::npos) break;
            i = end + 2;
            continue;
        }
        const std::size_t brace_open = gcss_.find('{', i);
        if (brace_open == std::string::npos) break;
        const std::size_t brace_close = gcss_.find('}', brace_open + 1);
        if (brace_close == std::string::npos) break;

        const std::string_view cur_sel = trimAscii(std::string_view(gcss_.data() + i, brace_open - i));
        if (cur_sel == trimmed_sel) {
            // 블록 내부 선언 스캔
            std::size_t d = brace_open + 1;
            while (d < brace_close) {
                std::size_t semi = gcss_.find(';', d);
                if (semi == std::string::npos || semi > brace_close) semi = brace_close;
                const std::string_view decl(gcss_.data() + d, semi - d);
                const std::size_t colon = decl.find(':');
                if (colon != std::string_view::npos) {
                    const std::string_view prop_name = trimAscii(decl.substr(0, colon));
                    if (prop_name == property) {
                        std::size_t val_start = d + colon + 1;
                        while (val_start < semi && (gcss_[val_start] == ' ' || gcss_[val_start] == '\t')) ++val_start;
                        DesignerTextPatch patch{
                            DesignerSourceKind::gcss,
                            val_start,
                            semi,
                            std::string(trimmed_val),
                        };
                        return applyPatches(expected_revision, {std::move(patch)}, validator);
                    }
                }
                d = (semi < brace_close) ? (semi + 1) : brace_close;
            }

            // 블록 내 기존 속성이 없으면 '}' 직전에 최소 삽입
            DesignerTextPatch patch{
                DesignerSourceKind::gcss,
                brace_close,
                brace_close,
                "  " + std::string(property) + ": " + std::string(trimmed_val) + ";\n",
            };
            return applyPatches(expected_revision, {std::move(patch)}, validator);
        }
        i = brace_close + 1;
    }

    // 선택자가 없으면 문서 끝에 최소 블록 추가
    std::string prefix = (!gcss_.empty() && gcss_.back() != '\n') ? "\n" : "";
    DesignerTextPatch patch{
        DesignerSourceKind::gcss,
        gcss_.size(),
        gcss_.size(),
        prefix + std::string(trimmed_sel) + " {\n  " + std::string(property) + ": " + std::string(trimmed_val) + ";\n}\n",
    };
    return applyPatches(expected_revision, {std::move(patch)}, validator);
}

Result<DesignerTransactionResult> DesignerEngine::applyPatches(
    std::uint64_t expected_revision,
    std::vector<DesignerTextPatch> patches,
    const CandidateValidator& validator) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (expected_revision != revision_) return std::unexpected(ErrorCode::stale_handle);
    if (patches.empty()) return std::unexpected(ErrorCode::invalid_argument);

    std::vector<DesignerTextPatch> gxml_patches;
    std::vector<DesignerTextPatch> gcss_patches;
    for (const auto& p : patches) {
        if (p.target == DesignerSourceKind::gxml) {
            gxml_patches.push_back(p);
        } else {
            gcss_patches.push_back(p);
        }
    }

    auto cand_gxml = applySourcePatches(gxml_, std::move(gxml_patches));
    if (!cand_gxml) return std::unexpected(cand_gxml.error());
    auto cand_gcss = applySourcePatches(gcss_, std::move(gcss_patches));
    if (!cand_gcss) return std::unexpected(cand_gcss.error());

    auto cand_nodes = parseGxmlNodes(*cand_gxml);
    if (!cand_nodes) return std::unexpected(cand_nodes.error());

    if (validator && !validator(*cand_gxml, *cand_gcss)) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }

    HistoryEntry entry{
        gxml_,
        gcss_,
        selected_ids_,
        *cand_gxml,
        *cand_gcss,
        selected_ids_,
    };

    gxml_ = std::move(*cand_gxml);
    gcss_ = std::move(*cand_gcss);
    nodes_ = std::move(*cand_nodes);
    pruneSelectionToNodes();
    entry.after_selection = selected_ids_;

    if (undo_stack_.size() >= max_undo_entries) {
        undo_stack_.erase(undo_stack_.begin());
    }
    undo_stack_.push_back(std::move(entry));
    redo_stack_.clear();
    ++revision_;

    return DesignerTransactionResult{revision_, std::move(patches)};
}

Result<std::uint64_t> DesignerEngine::undo(std::uint64_t expected_revision) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (expected_revision != revision_) return std::unexpected(ErrorCode::stale_handle);
    if (undo_stack_.empty()) return std::unexpected(ErrorCode::closed);

    HistoryEntry entry = std::move(undo_stack_.back());
    auto restored_nodes = parseGxmlNodes(entry.before_gxml);
    if (!restored_nodes) return std::unexpected(restored_nodes.error());

    undo_stack_.pop_back();
    gxml_ = entry.before_gxml;
    gcss_ = entry.before_gcss;
    nodes_ = std::move(*restored_nodes);
    selected_ids_ = entry.before_selection;
    redo_stack_.push_back(std::move(entry));
    ++revision_;
    return revision_;
}

Result<std::uint64_t> DesignerEngine::redo(std::uint64_t expected_revision) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (expected_revision != revision_) return std::unexpected(ErrorCode::stale_handle);
    if (redo_stack_.empty()) return std::unexpected(ErrorCode::closed);

    HistoryEntry entry = std::move(redo_stack_.back());
    auto restored_nodes = parseGxmlNodes(entry.after_gxml);
    if (!restored_nodes) return std::unexpected(restored_nodes.error());

    redo_stack_.pop_back();
    gxml_ = entry.after_gxml;
    gcss_ = entry.after_gcss;
    nodes_ = std::move(*restored_nodes);
    selected_ids_ = entry.after_selection;
    undo_stack_.push_back(std::move(entry));
    ++revision_;
    return revision_;
}

} // namespace graphics_ui::core
