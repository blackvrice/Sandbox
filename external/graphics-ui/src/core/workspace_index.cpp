#include <graphics-ui/core/workspace_index.hpp>

#include <graphics-ui/core/text.hpp>

#include <algorithm>
#include <cctype>

namespace graphics_ui::core {

namespace {

[[nodiscard]] bool isWordByte(unsigned char ch) noexcept {
    return std::isalnum(ch) != 0 || ch == '_';
}

[[nodiscard]] char asciiLower(char ch) noexcept {
    if (ch >= 'A' && ch <= 'Z') return static_cast<char>(ch - 'A' + 'a');
    return ch;
}

[[nodiscard]] bool endsWithIgnoreCase(std::string_view text, std::string_view suffix) noexcept {
    if (text.size() < suffix.size()) return false;
    const auto offset = text.size() - suffix.size();
    for (std::size_t i = 0; i < suffix.size(); ++i) {
        if (asciiLower(text[offset + i]) != asciiLower(suffix[i])) return false;
    }
    return true;
}

[[nodiscard]] bool containsIgnoreCase(std::string_view haystack, std::string_view needle) noexcept {
    if (needle.empty()) return true;
    if (needle.size() > haystack.size()) return false;
    for (std::size_t i = 0; i + needle.size() <= haystack.size(); ++i) {
        bool match = true;
        for (std::size_t j = 0; j < needle.size(); ++j) {
            if (asciiLower(haystack[i + j]) != asciiLower(needle[j])) {
                match = false;
                break;
            }
        }
        if (match) return true;
    }
    return false;
}

[[nodiscard]] std::pair<std::size_t, std::size_t> offsetToLineCol(
    const std::vector<std::size_t>& line_starts, std::size_t offset) noexcept {
    const auto it = std::upper_bound(line_starts.begin(), line_starts.end(), offset);
    const std::size_t line = (it == line_starts.begin()) ? 0 : static_cast<std::size_t>((it - line_starts.begin()) - 1);
    return {line, offset - line_starts[line]};
}

[[nodiscard]] std::string extractLinePreview(
    std::string_view text, const std::vector<std::size_t>& line_starts, std::size_t line) {
    const std::size_t start = line_starts[line];
    std::size_t end = (line + 1 < line_starts.size()) ? line_starts[line + 1] : text.size();
    while (end > start && (text[end - 1] == '\n' || text[end - 1] == '\r')) --end;
    const std::size_t capped = std::min(end - start, std::size_t{200});
    return std::string(text.substr(start, capped));
}

[[nodiscard]] bool isCppKeyword(std::string_view word) noexcept {
    return word == "if" || word == "for" || word == "while" || word == "switch" ||
           word == "catch" || word == "return" || word == "sizeof" || word == "alignof" ||
           word == "decltype" || word == "static_assert" || word == "namespace";
}

void extractCppSymbols(std::string_view path, std::string_view text,
                       const std::vector<std::size_t>& line_starts,
                       std::vector<WorkspaceSymbol>& out) {
    const std::size_t n = text.size();
    std::size_t i = 0;
    auto skipWsAndComments = [&](std::size_t pos) {
        while (pos < n) {
            if (std::isspace(static_cast<unsigned char>(text[pos]))) {
                ++pos;
            } else if (pos + 1 < n && text[pos] == '/' && text[pos + 1] == '/') {
                pos += 2;
                while (pos < n && text[pos] != '\n') ++pos;
            } else if (pos + 1 < n && text[pos] == '/' && text[pos + 1] == '*') {
                pos += 2;
                while (pos + 1 < n && !(text[pos] == '*' && text[pos + 1] == '/')) ++pos;
                if (pos + 1 < n) pos += 2;
            } else {
                break;
            }
        }
        return pos;
    };

    while (i < n) {
        i = skipWsAndComments(i);
        if (i >= n) break;

        // 문자열/문자 리터럴 건너뛰기
        if (text[i] == '"' || text[i] == '\'') {
            const char quote = text[i++];
            while (i < n) {
                if (text[i] == '\\' && i + 1 < n) {
                    i += 2;
                    continue;
                }
                if (text[i++] == quote) break;
            }
            continue;
        }

        if (std::isalpha(static_cast<unsigned char>(text[i])) || text[i] == '_') {
            const std::size_t id_start = i;
            while (i < n && isWordByte(static_cast<unsigned char>(text[i]))) ++i;
            const std::string_view token = text.substr(id_start, i - id_start);

            // class / struct / enum [class] Name
            if (token == "class" || token == "struct" || token == "enum") {
                std::size_t next = skipWsAndComments(i);
                if (token == "enum" && next < n && std::isalpha(static_cast<unsigned char>(text[next]))) {
                    std::size_t kw_end = next;
                    while (kw_end < n && isWordByte(static_cast<unsigned char>(text[kw_end]))) ++kw_end;
                    const std::string_view maybe_class = text.substr(next, kw_end - next);
                    if (maybe_class == "class" || maybe_class == "struct") {
                        next = skipWsAndComments(kw_end);
                    }
                }
                if (next < n && (std::isalpha(static_cast<unsigned char>(text[next])) || text[next] == '_')) {
                    const std::size_t name_start = next;
                    std::size_t name_end = next;
                    while (name_end < n && isWordByte(static_cast<unsigned char>(text[name_end]))) ++name_end;
                    const std::size_t after = skipWsAndComments(name_end);
                    if (after < n && (text[after] == '{' || text[after] == ':' || text[after] == ';')) {
                        const auto [line, col] = offsetToLineCol(line_starts, name_start);
                        out.push_back({
                            std::string(text.substr(name_start, name_end - name_start)),
                            WorkspaceSymbolKind::type_decl,
                            std::string(path),
                            line,
                            col,
                        });
                    }
                    i = name_end;
                    continue;
                }
            }

            // 함수 정의 휴리스틱: 식별자(...) [const|noexcept|override]* {
            if (!isCppKeyword(token)) {
                const std::size_t after_id = skipWsAndComments(i);
                if (after_id < n && text[after_id] == '(') {
                    std::size_t depth = 1;
                    std::size_t scan = after_id + 1;
                    while (scan < n && depth > 0) {
                        if (text[scan] == '(') ++depth;
                        else if (text[scan] == ')') --depth;
                        ++scan;
                    }
                    if (depth == 0) {
                        std::size_t tail = skipWsAndComments(scan);
                        // const, noexcept, override, final 등 한정자 건너뛰기
                        for (int k = 0; k < 4 && tail < n; ++k) {
                            if (std::isalpha(static_cast<unsigned char>(text[tail]))) {
                                std::size_t wend = tail;
                                while (wend < n && isWordByte(static_cast<unsigned char>(text[wend]))) ++wend;
                                const auto qual = text.substr(tail, wend - tail);
                                if (qual == "const" || qual == "noexcept" || qual == "override" || qual == "final") {
                                    tail = skipWsAndComments(wend);
                                    continue;
                                }
                            }
                            break;
                        }
                        if (tail < n && text[tail] == '{') {
                            const auto [line, col] = offsetToLineCol(line_starts, id_start);
                            out.push_back({
                                std::string(token),
                                WorkspaceSymbolKind::function_decl,
                                std::string(path),
                                line,
                                col,
                            });
                        }
                    }
                }
            }
            continue;
        }
        ++i;
    }
}

void extractGxmlSymbols(std::string_view path, std::string_view text,
                        const std::vector<std::size_t>& line_starts,
                        std::vector<WorkspaceSymbol>& out) {
    std::size_t pos = 0;
    while (pos < text.size()) {
        const auto lt = text.find('<', pos);
        if (lt == std::string_view::npos) break;
        const auto gt = text.find('>', lt + 1);
        if (gt == std::string_view::npos) break;
        const std::string_view tag_body = text.substr(lt + 1, gt - lt - 1);
        if (!tag_body.empty() && tag_body[0] != '/' && tag_body[0] != '!' && tag_body[0] != '?') {
            std::size_t tag_end = 0;
            while (tag_end < tag_body.size() && !std::isspace(static_cast<unsigned char>(tag_body[tag_end])) &&
                   tag_body[tag_end] != '/') {
                ++tag_end;
            }
            const std::string_view tag_name = tag_body.substr(0, tag_end);
            const auto id_pos = tag_body.find("id=\"");
            if (id_pos != std::string_view::npos) {
                const auto val_start = id_pos + 4;
                const auto val_end = tag_body.find('"', val_start);
                if (val_end != std::string_view::npos && val_end > val_start) {
                    WorkspaceSymbolKind kind = WorkspaceSymbolKind::gxml_id;
                    if (tag_name == "Component" || tag_name == "Template") {
                        kind = WorkspaceSymbolKind::gxml_component;
                    } else if (tag_name == "Resource") {
                        kind = WorkspaceSymbolKind::gxml_resource;
                    }
                    const auto [line, col] = offsetToLineCol(line_starts, lt + 1 + val_start);
                    out.push_back({
                        std::string(tag_body.substr(val_start, val_end - val_start)),
                        kind,
                        std::string(path),
                        line,
                        col,
                    });
                }
            }
        }
        pos = gt + 1;
    }
}

void extractGcssSymbols(std::string_view path, std::string_view text,
                        const std::vector<std::size_t>& line_starts,
                        std::vector<WorkspaceSymbol>& out) {
    std::size_t pos = 0;
    while (pos < text.size()) {
        const auto dash = text.find("--", pos);
        if (dash == std::string_view::npos) break;
        std::size_t end = dash + 2;
        while (end < text.size() &&
               (std::isalnum(static_cast<unsigned char>(text[end])) || text[end] == '-' || text[end] == '_')) {
            ++end;
        }
        std::size_t colon = end;
        while (colon < text.size() && std::isspace(static_cast<unsigned char>(text[colon]))) ++colon;
        if (end > dash + 2 && colon < text.size() && text[colon] == ':') {
            const auto [line, col] = offsetToLineCol(line_starts, dash);
            out.push_back({
                std::string(text.substr(dash, end - dash)),
                WorkspaceSymbolKind::gcss_token,
                std::string(path),
                line,
                col,
            });
        }
        pos = end;
    }
}

} // namespace

WorkspaceIndex::WorkspaceIndex(std::thread::id owner) noexcept
    : owner_thread_(owner),
      excluded_prefixes_({"out/", "build/", ".git/", ".deps/", "node_modules/"}) {}

Result<std::unique_ptr<WorkspaceIndex>> WorkspaceIndex::create() {
    try {
        return std::unique_ptr<WorkspaceIndex>(new WorkspaceIndex(std::this_thread::get_id()));
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<void> WorkspaceIndex::checkOwner() const noexcept {
    if (std::this_thread::get_id() != owner_thread_) return std::unexpected(ErrorCode::wrong_thread);
    return {};
}

std::string WorkspaceIndex::normalizePath(std::string_view path) {
    std::string out;
    out.reserve(path.size());
    for (const char ch : path) {
        out.push_back(ch == '\\' ? '/' : ch);
    }
    while (out.starts_with("./")) out.erase(0, 2);
    return out;
}

std::vector<std::size_t> WorkspaceIndex::buildLineStarts(std::string_view text) {
    std::vector<std::size_t> starts{0};
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\n') starts.push_back(i + 1);
    }
    return starts;
}

std::vector<WorkspaceSymbol> WorkspaceIndex::extractSymbols(std::string_view path, std::string_view text) {
    const auto starts = buildLineStarts(text);
    std::vector<WorkspaceSymbol> out;
    if (endsWithIgnoreCase(path, ".cpp") || endsWithIgnoreCase(path, ".hpp") ||
        endsWithIgnoreCase(path, ".cc") || endsWithIgnoreCase(path, ".h")) {
        extractCppSymbols(path, text, starts, out);
    } else if (endsWithIgnoreCase(path, ".gxml")) {
        extractGxmlSymbols(path, text, starts, out);
    } else if (endsWithIgnoreCase(path, ".gcss")) {
        extractGcssSymbols(path, text, starts, out);
    }
    return out;
}

Result<void> WorkspaceIndex::setExcludedPrefixes(std::vector<std::string> prefixes) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    std::vector<std::string> normalized;
    normalized.reserve(prefixes.size());
    for (const auto& p : prefixes) {
        auto n = normalizePath(p);
        if (n.empty()) return std::unexpected(ErrorCode::invalid_argument);
        if (n.back() != '/') n.push_back('/');
        normalized.push_back(std::move(n));
    }
    excluded_prefixes_ = std::move(normalized);
    bool removed_any = false;
    for (auto it = files_.begin(); it != files_.end();) {
        if (isExcluded(it->first)) {
            it = files_.erase(it);
            removed_any = true;
        } else {
            ++it;
        }
    }
    if (removed_any) ++index_version_;
    return {};
}

bool WorkspaceIndex::isExcluded(std::string_view path) const noexcept {
    const auto norm = normalizePath(path);
    for (const auto& prefix : excluded_prefixes_) {
        if (norm.starts_with(prefix)) return true;
        if (norm.find("/" + prefix) != std::string::npos) return true;
    }
    return false;
}

Result<bool> WorkspaceIndex::upsertFile(std::string_view path, std::string_view utf8_content) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    if (path.empty() || path.size() > 1024) return std::unexpected(ErrorCode::invalid_argument);
    if (utf8_content.size() > max_file_bytes) return std::unexpected(ErrorCode::limit_exceeded);
    if (!textBoundaries(utf8_content).has_value()) return std::unexpected(ErrorCode::invalid_argument);

    const auto norm = normalizePath(path);
    if (isExcluded(norm)) return false;
    if (files_.find(norm) == files_.end() && files_.size() >= max_indexed_files) {
        return std::unexpected(ErrorCode::limit_exceeded);
    }

    try {
        IndexedFile entry;
        entry.path = norm;
        entry.content.assign(utf8_content);
        entry.line_starts = buildLineStarts(entry.content);
        entry.symbols = extractSymbols(entry.path, entry.content);
        files_[norm] = std::move(entry);
        ++index_version_;
        return true;
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<bool> WorkspaceIndex::removeFile(std::string_view path) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    if (path.empty()) return std::unexpected(ErrorCode::invalid_argument);
    const auto it = files_.find(normalizePath(path));
    if (it == files_.end()) return false;
    files_.erase(it);
    ++index_version_;
    return true;
}

Result<std::string> WorkspaceIndex::fileContent(std::string_view path) const {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    const auto it = files_.find(normalizePath(path));
    if (it == files_.end()) return std::unexpected(ErrorCode::stale_handle);
    return it->second.content;
}

Result<WorkspaceSearchResult> WorkspaceIndex::search(
    const WorkspaceSearchQuery& query,
    const WorkspaceCancelToken* cancel) const {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    if (query.needle.empty() || query.max_hits == 0) return std::unexpected(ErrorCode::invalid_argument);

    WorkspaceSearchResult result;
    result.index_version = index_version_;

    std::vector<const IndexedFile*> ordered;
    ordered.reserve(files_.size());
    for (const auto& [_, file] : files_) ordered.push_back(&file);
    std::sort(ordered.begin(), ordered.end(), [](const IndexedFile* a, const IndexedFile* b) {
        return a->path < b->path;
    });

    const std::size_t needle_len = query.needle.size();
    for (const IndexedFile* file : ordered) {
        if (cancel && cancel->isCancelled()) {
            result.cancelled = true;
            return result;
        }
        const std::string_view text = file->content;
        if (needle_len > text.size()) continue;
        std::size_t pos = 0;
        while (pos + needle_len <= text.size()) {
            if (cancel && cancel->isCancelled()) {
                result.cancelled = true;
                return result;
            }
            bool matched = true;
            if (query.case_sensitive) {
                if (text.compare(pos, needle_len, query.needle) != 0) matched = false;
            } else {
                for (std::size_t j = 0; j < needle_len; ++j) {
                    if (asciiLower(text[pos + j]) != asciiLower(query.needle[j])) {
                        matched = false;
                        break;
                    }
                }
            }
            if (matched && query.whole_word) {
                const bool left_ok = (pos == 0) || !isWordByte(static_cast<unsigned char>(text[pos - 1]));
                const bool right_ok = (pos + needle_len == text.size()) ||
                                      !isWordByte(static_cast<unsigned char>(text[pos + needle_len]));
                if (!left_ok || !right_ok) matched = false;
            }
            if (matched) {
                if (result.hits.size() >= query.max_hits) {
                    result.truncated = true;
                    return result;
                }
                const auto [line, col] = offsetToLineCol(file->line_starts, pos);
                result.hits.push_back({
                    file->path,
                    line,
                    col,
                    pos,
                    needle_len,
                    extractLinePreview(text, file->line_starts, line),
                });
                pos += needle_len;
            } else {
                ++pos;
            }
        }
    }
    return result;
}

Result<WorkspaceReplaceResult> WorkspaceIndex::applyReplace(
    std::uint64_t expected_version,
    const WorkspaceSearchQuery& query,
    std::string_view replacement,
    const WorkspaceCancelToken* cancel) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    if (expected_version != index_version_) return std::unexpected(ErrorCode::stale_handle);
    if (query.needle.empty()) return std::unexpected(ErrorCode::invalid_argument);
    if (!textBoundaries(replacement).has_value()) return std::unexpected(ErrorCode::invalid_argument);

    const auto found = search(query, cancel);
    if (!found) return std::unexpected(found.error());
    if (found->cancelled) {
        return WorkspaceReplaceResult{index_version_, 0, 0, true, {}};
    }
    if (found->hits.empty()) {
        return WorkspaceReplaceResult{index_version_, 0, 0, false, {}};
    }

    // 파일별로 히트를 그룹화하고 원자적으로 스테이징한다.
    std::unordered_map<std::string, std::vector<const WorkspaceSearchHit*>> by_file;
    for (const auto& hit : found->hits) {
        by_file[hit.path].push_back(&hit);
    }

    std::vector<IndexedFile> staged_updates;
    staged_updates.reserve(by_file.size());
    std::vector<std::string> modified_paths;
    std::size_t total_replacements = 0;

    for (auto& [path, hits] : by_file) {
        if (cancel && cancel->isCancelled()) {
            return WorkspaceReplaceResult{index_version_, 0, 0, true, {}};
        }
        const auto& original = files_.at(path).content;
        std::string next_content;
        next_content.reserve(original.size());
        std::size_t cursor = 0;
        for (const auto* hit : hits) {
            next_content.append(original.data() + cursor, hit->byte_offset - cursor);
            next_content.append(replacement);
            cursor = hit->byte_offset + hit->byte_length;
            ++total_replacements;
        }
        next_content.append(original.data() + cursor, original.size() - cursor);
        if (next_content.size() > max_file_bytes) return std::unexpected(ErrorCode::limit_exceeded);

        IndexedFile updated;
        updated.path = path;
        updated.content = std::move(next_content);
        updated.line_starts = buildLineStarts(updated.content);
        updated.symbols = extractSymbols(updated.path, updated.content);
        staged_updates.push_back(std::move(updated));
        modified_paths.push_back(path);
    }

    std::sort(modified_paths.begin(), modified_paths.end());
    for (auto& updated : staged_updates) {
        std::string key = updated.path;
        files_[std::move(key)] = std::move(updated);
    }
    ++index_version_;
    return WorkspaceReplaceResult{
        index_version_,
        modified_paths.size(),
        total_replacements,
        false,
        std::move(modified_paths),
    };
}

Result<WorkspaceSymbolResult> WorkspaceIndex::findSymbols(
    std::string_view query_substring,
    const WorkspaceCancelToken* cancel) const {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    WorkspaceSymbolResult result;
    result.index_version = index_version_;

    for (const auto& [_, file] : files_) {
        if (cancel && cancel->isCancelled()) {
            result.cancelled = true;
            return result;
        }
        for (const auto& sym : file.symbols) {
            if (containsIgnoreCase(sym.name, query_substring)) {
                result.symbols.push_back(sym);
            }
        }
    }
    std::sort(result.symbols.begin(), result.symbols.end(), [](const WorkspaceSymbol& a, const WorkspaceSymbol& b) {
        if (a.name != b.name) return a.name < b.name;
        if (a.path != b.path) return a.path < b.path;
        return a.line < b.line;
    });
    return result;
}

Result<WorkspaceSymbolResult> WorkspaceIndex::findDefinitions(
    std::string_view symbol_name,
    const WorkspaceCancelToken* cancel) const {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    if (symbol_name.empty()) return std::unexpected(ErrorCode::invalid_argument);
    WorkspaceSymbolResult result;
    result.index_version = index_version_;

    for (const auto& [_, file] : files_) {
        if (cancel && cancel->isCancelled()) {
            result.cancelled = true;
            return result;
        }
        for (const auto& sym : file.symbols) {
            if (sym.name == symbol_name) {
                result.symbols.push_back(sym);
            }
        }
    }
    std::sort(result.symbols.begin(), result.symbols.end(), [](const WorkspaceSymbol& a, const WorkspaceSymbol& b) {
        if (a.path != b.path) return a.path < b.path;
        return a.line < b.line;
    });
    return result;
}

} // namespace graphics_ui::core
