#include "ide/services/IdeSearch.hpp"

#include <algorithm>

#include "foundation/io/FileIo.hpp"
#include "foundation/text/TextPosition.hpp"

namespace sbx::ide::services {

namespace {

char lowerAscii(char c) noexcept {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

// 이름 글자 — 편집기 · 이름 바꾸기와 같다 (ASCII 이름 · '$' · 비 ASCII 바이트)
bool nameChar(char c) noexcept {
    return static_cast<unsigned char>(c) >= 0x80 || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
           c == '_' || c == '$';
}

// 찾을 파일 — 탐색기 트리 (숨김 빼기) 의 글 파일. 글: 저장 안 한 글 → 디스크
template <class F>
void eachText(const IdeProject& project, const IdeUnsaved& unsaved, F&& f) {
    for (const editor::services::ProjectFileEntry& e : project.files()) {
        if (e.kind == editor::services::ProjectFileKind::Folder || ideFileType(e.name) == IdeFileType::Binary || e.size > kMaxOpenFileBytes) {
            continue;
        }
        if (const auto u = unsaved.find(e.rel); u != unsaved.end()) {
            if (!f(e.rel, std::string_view(u->second))) {
                return;
            }
            continue;
        }
        auto path = project.resolve(e.rel);
        auto text = path ? io::readFile(*path) : Expected<std::string>(std::unexpected(path.error()));
        if (!text) {
            continue;
        }
        if (!f(e.rel, std::string_view(*text))) {
            return;
        }
    }
}

} // namespace

std::vector<usize> findMatches(std::string_view text, const IdeSearchOptions& options) {
    std::vector<usize> out;
    const std::string_view q = options.query;
    if (q.empty() || q.find('\n') != std::string_view::npos || q.size() > text.size()) {
        return out;
    }
    std::string foldedText;
    std::string foldedQuery;
    std::string_view hay = text;
    std::string_view needle = q;
    if (!options.caseSensitive) {
        foldedText.assign(text);
        std::ranges::transform(foldedText, foldedText.begin(), lowerAscii);
        foldedQuery.assign(q);
        std::ranges::transform(foldedQuery, foldedQuery.begin(), lowerAscii);
        hay = foldedText;
        needle = foldedQuery;
    }
    for (usize at = hay.find(needle); at != std::string_view::npos; at = hay.find(needle, at + needle.size())) {
        if (options.wholeWord) {
            const bool before = at > 0 && nameChar(text[at - 1]);
            const bool after = at + needle.size() < text.size() && nameChar(text[at + needle.size()]);
            if (before || after) {
                continue;
            }
        }
        out.push_back(at);
    }
    return out;
}

IdeSearchResult searchProject(const IdeProject& project, const IdeSearchOptions& options, const IdeUnsaved& unsaved) {
    IdeSearchResult r;
    eachText(project, unsaved, [&](const std::string& rel, std::string_view text) {
        ++r.searched;
        const std::vector<usize> at = findMatches(text, options);
        if (at.empty()) {
            return true;
        }
        ++r.files;
        for (const usize offset : at) {
            if (r.hits.size() >= options.limit) {
                r.capped = true;
                return false;
            }
            const u32 line = text::lineColAt(text, offset).line;
            std::string preview(text::lineAt(text, line));
            if (!preview.empty() && preview.back() == '\r') {
                preview.pop_back();
            }
            const usize first = preview.find_first_not_of(" \t");
            preview = first == std::string::npos ? std::string() : preview.substr(first);
            r.hits.push_back({rel, offset, options.query.size(), line, std::move(preview)});
        }
        return true;
    });
    return r;
}

IdeReplacePlan planReplace(const IdeProject& project, const IdeSearchOptions& options, std::string_view replacement,
                           const IdeUnsaved& unsaved) {
    IdeReplacePlan plan;
    eachText(project, unsaved, [&](const std::string& rel, std::string_view text) {
        const std::vector<usize> at = findMatches(text, options);
        if (at.empty()) {
            return true;
        }
        std::string out;
        out.reserve(text.size());
        usize from = 0;
        for (const usize a : at) {
            out.append(text.substr(from, a - from));
            out.append(replacement);
            from = a + options.query.size();
        }
        out.append(text.substr(from));
        plan.count += at.size();
        plan.texts.emplace(rel, std::move(out));
        return true;
    });
    return plan;
}

} // namespace sbx::ide::services
