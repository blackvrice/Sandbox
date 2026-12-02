#include "editor/gui/CodeBuffer.hpp"

#include <algorithm>
#include <iterator>

#include <graphics-ui/core/text.hpp>

namespace sbx::editor::gui {

namespace {

bool asciiOnly(std::string_view s) noexcept {
    return std::ranges::all_of(s, [](char c) { return static_cast<unsigned char>(c) < 0x80; });
}

// 그 줄의 그래핌 경계 (0 과 길이 포함). ASCII 줄은 바이트마다 (줄 안에 CR 이 없다 — CR LF 묶음이 없다)
std::vector<usize> boundaries(std::string_view s) {
    std::vector<usize> out;
    if (asciiOnly(s)) {
        out.resize(s.size() + 1);
        for (usize i = 0; i <= s.size(); ++i) {
            out[i] = i;
        }
        return out;
    }
    if (auto b = graphics_ui::core::textBoundaries(s); b && !b->graphemes.empty()) {
        out.assign(b->graphemes.begin(), b->graphemes.end());
        return out;
    }
    // 틀린 UTF-8 — 바이트마다 (편집기는 글을 고치지 않는다, 지우기 · 옮기기만 된다)
    out.resize(s.size() + 1);
    for (usize i = 0; i <= s.size(); ++i) {
        out[i] = i;
    }
    return out;
}

// "\r\n" · "\r" → "\n"
std::string normalizeEol(std::string_view s, bool* sawCrlf = nullptr) {
    std::string out;
    out.reserve(s.size());
    for (usize i = 0; i < s.size(); ++i) {
        if (s[i] == '\r') {
            if (i + 1 < s.size() && s[i + 1] == '\n') {
                ++i;
                if (sawCrlf != nullptr) {
                    *sawCrlf = true;
                }
            }
            out.push_back('\n');
        } else {
            out.push_back(s[i]);
        }
    }
    return out;
}

// 글을 at 에 넣었을 때 끝 자리
CodePos endOf(CodePos at, std::string_view text) {
    const usize nl = text.rfind('\n');
    if (nl == std::string_view::npos) {
        return {at.line, at.byte + text.size()};
    }
    return {at.line + static_cast<usize>(std::ranges::count(text, '\n')), text.size() - nl - 1};
}

int charClass(char c) noexcept {
    const auto u = static_cast<unsigned char>(c);
    if (c == ' ' || c == '\t') {
        return 0;
    }
    if (u >= 0x80 || (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_') {
        return 1; // 낱말 (한글 · 그 밖의 글자 포함)
    }
    return 2; // 기호
}

usize leadingSpaces(std::string_view s) noexcept {
    usize n = 0;
    while (n < s.size() && (s[n] == ' ' || s[n] == '\t')) {
        ++n;
    }
    return n;
}

} // namespace

// ---- 문서 ----

void CodeBuffer::setText(std::string_view text) {
    bool crlf = false;
    const std::string norm = normalizeEol(text, &crlf);
    m_crlf = crlf;
    m_lines.clear();
    usize start = 0;
    for (;;) {
        const usize nl = norm.find('\n', start);
        if (nl == std::string::npos) {
            m_lines.emplace_back(norm.substr(start));
            break;
        }
        m_lines.emplace_back(norm.substr(start, nl - start));
        start = nl + 1;
    }
    m_sel = {};
    m_extra.clear();
    m_nextExtra.clear();
    m_undo.clear();
    m_redo.clear();
    m_merge = Merge::None;
    ++m_revision;
    logChange(0);
}

bool CodeBuffer::assign(std::string_view text) {
    m_extra.clear(); // 바깥에서 바뀐 글 — 여러 커서는 버린다 (자리를 옮기지 않는다)
    bool crlf = false;
    const std::string next = normalizeEol(text, &crlf);
    std::string old;
    for (usize i = 0; i < m_lines.size(); ++i) {
        if (i > 0) {
            old += '\n';
        }
        old += m_lines[i];
    }
    m_crlf = crlf;
    if (old == next) {
        return false;
    }
    // 같은 머리 · 꼬리를 빼고, 바뀐 곳을 줄 단위로 넓힌다 (줄 경계는 늘 그래핌 경계)
    const usize common = std::min(old.size(), next.size());
    usize head = 0;
    while (head < common && old[head] == next[head]) {
        ++head;
    }
    usize tail = 0;
    while (tail < common - head && old[old.size() - 1 - tail] == next[next.size() - 1 - tail]) {
        ++tail;
    }
    const usize startNl = head == 0 ? std::string::npos : old.rfind('\n', head - 1);
    const usize start = startNl == std::string::npos ? 0 : startNl + 1;
    usize oldEnd = old.size() - tail; // 다음 줄 처음 (또는 글 끝) 까지 넓힌다
    while (oldEnd > 0 && oldEnd < old.size() && old[oldEnd - 1] != '\n') {
        ++oldEnd;
    }
    const usize newEnd = next.size() - (old.size() - oldEnd);
    const auto posOf = [&](usize offset) {
        const usize line = static_cast<usize>(std::ranges::count(std::string_view(old).substr(0, offset), '\n'));
        const usize nl = offset == 0 ? std::string::npos : old.rfind('\n', offset - 1);
        return CodePos{line, nl == std::string::npos ? offset : offset - nl - 1};
    };
    const CodePos begin = posOf(start);
    const CodePos end = posOf(oldEnd);
    const std::string_view inserted = std::string_view(next).substr(start, newEnd - start);
    const CodePos newEndPos = endOf(begin, inserted);
    // 선택을 새 글로 — 구역 앞은 그대로, 뒤는 줄 수 차만큼 옮기고, 안이면 같은 줄 (구역의 새 마지막 줄까지 · 바꾼 뒤 경계로 맞춘다)
    const usize lastLine = newEndPos.byte == 0 && newEndPos.line > begin.line ? newEndPos.line - 1 : newEndPos.line;
    const auto map = [&](CodePos p) {
        if (p < begin) {
            return p;
        }
        if (end <= p) {
            if (p.line == end.line) {
                return CodePos{newEndPos.line, newEndPos.byte + (p.byte - end.byte)};
            }
            return CodePos{p.line - end.line + newEndPos.line, p.byte};
        }
        return CodePos{std::min(p.line, lastLine), p.byte};
    };
    replace(begin, end, inserted, CodeSelection{map(m_sel.anchor), map(m_sel.caret)}, Merge::None);
    m_sel = {clamp(m_sel.anchor), clamp(m_sel.caret)};
    m_undo.back().after = m_sel; // 다시 하기도 맞춘 선택으로 (Merge::None — 늘 새 단계)
    return true;
}

void CodeBuffer::renumber(u64 after) {
    m_revision = std::max(m_revision, after) + 1;
    m_changes.clear();
    logChange(0);
    breakMerge();
}

void CodeBuffer::logChange(usize line) {
    m_changes.push_back({m_revision, line});
    if (m_changes.size() > kChangeLog) {
        m_changes.erase(m_changes.begin());
    }
}

std::optional<usize> CodeBuffer::firstChangedSince(u64 revision) const {
    if (revision >= m_revision) {
        return m_lines.size();
    }
    if (m_changes.empty() || m_changes.front().revision > revision + 1) {
        return std::nullopt; // 기록이 그 번호까지 거슬러 가지 않는다
    }
    usize first = m_lines.size();
    for (const Change& c : m_changes) {
        if (c.revision > revision) {
            first = std::min(first, c.line);
        }
    }
    return first;
}

std::string CodeBuffer::text() const {
    const std::string_view eol = m_crlf ? "\r\n" : "\n";
    usize total = 0;
    for (const std::string& l : m_lines) {
        total += l.size() + eol.size();
    }
    std::string out;
    out.reserve(total);
    for (usize i = 0; i < m_lines.size(); ++i) {
        if (i > 0) {
            out += eol;
        }
        out += m_lines[i];
    }
    return out;
}

std::string CodeBuffer::textIn(CodePos begin, CodePos end) const {
    begin = clamp(begin);
    end = clamp(end);
    if (end < begin) {
        std::swap(begin, end);
    }
    if (begin.line == end.line) {
        return m_lines[begin.line].substr(begin.byte, end.byte - begin.byte);
    }
    std::string out = m_lines[begin.line].substr(begin.byte);
    for (usize l = begin.line + 1; l < end.line; ++l) {
        out += '\n';
        out += m_lines[l];
    }
    out += '\n';
    out += m_lines[end.line].substr(0, end.byte);
    return out;
}

std::string CodeBuffer::selectedText() const {
    return textIn(m_sel.begin(), m_sel.end());
}

// ---- 자리 ----

usize CodeBuffer::prevBoundary(usize line, usize byte) const {
    const std::string_view s = this->line(line);
    byte = std::min(byte, s.size());
    if (byte == 0) {
        return 0;
    }
    if (static_cast<unsigned char>(s[byte - 1]) < 0x80 && (byte == s.size() || static_cast<unsigned char>(s[byte]) < 0x80)) {
        return byte - 1; // ASCII 사이 (빠른 길 — 앞 글자 · 지금 글자 둘 다 ASCII 면 하나짜리 그래핌)
    }
    const std::vector<usize> b = boundaries(s);
    const auto it = std::ranges::lower_bound(b, byte);
    return it == b.begin() ? 0 : *std::prev(it);
}

usize CodeBuffer::nextBoundary(usize line, usize byte) const {
    const std::string_view s = this->line(line);
    if (byte >= s.size()) {
        return s.size();
    }
    if (static_cast<unsigned char>(s[byte]) < 0x80 && (byte + 1 >= s.size() || static_cast<unsigned char>(s[byte + 1]) < 0x80)) {
        return byte + 1;
    }
    const std::vector<usize> b = boundaries(s);
    const auto it = std::ranges::upper_bound(b, byte);
    return it == b.end() ? s.size() : *it;
}

CodePos CodeBuffer::clamp(CodePos pos) const {
    pos.line = std::min(pos.line, m_lines.size() - 1);
    const std::string_view s = m_lines[pos.line];
    if (pos.byte >= s.size()) {
        pos.byte = s.size();
        return pos;
    }
    if (asciiOnly(s)) {
        return pos;
    }
    const std::vector<usize> b = boundaries(s);
    const auto it = std::ranges::upper_bound(b, pos.byte); // 첫 경계 > byte → 그 앞이 ≤ byte
    pos.byte = it == b.begin() ? 0 : *std::prev(it);
    return pos;
}

void CodeBuffer::setSelection(CodeSelection sel) {
    m_sel = {clamp(sel.anchor), clamp(sel.caret)};
    m_extra.clear();
    breakMerge();
}

void CodeBuffer::moveTo(CodePos pos, bool extend) {
    pos = clamp(pos);
    m_sel.caret = pos;
    if (!extend) {
        m_sel.anchor = pos;
    }
    m_extra.clear();
    breakMerge();
}

void CodeBuffer::selectAll() {
    m_sel = {{0, 0}, {m_lines.size() - 1, m_lines.back().size()}};
    m_extra.clear();
    breakMerge();
}

// ---- 여러 커서 (IDE-P5-04, ADR-0238) ----

std::vector<CodeSelection> CodeBuffer::selections() const {
    std::vector<CodeSelection> all;
    all.reserve(m_extra.size() + 1);
    all.push_back(m_sel);
    all.insert(all.end(), m_extra.begin(), m_extra.end());
    std::ranges::sort(all, [](const CodeSelection& a, const CodeSelection& b) { return a.begin() < b.begin(); });
    return all;
}

void CodeBuffer::normalizeSelections() {
    if (m_extra.empty()) {
        return;
    }
    struct Item {
        CodeSelection sel;
        bool primary = false;
    };
    std::vector<Item> all;
    all.push_back({{clamp(m_sel.anchor), clamp(m_sel.caret)}, true});
    for (const CodeSelection& s : m_extra) {
        all.push_back({{clamp(s.anchor), clamp(s.caret)}, false});
    }
    std::ranges::sort(all, [](const Item& a, const Item& b) { return a.sel.begin() < b.sel.begin(); });
    std::vector<Item> merged;
    for (const Item& it : all) {
        if (!merged.empty()) {
            Item& last = merged.back();
            // 겹치거나 같은 자리의 캐럿 — 하나로 (방향은 주 선택이면 그것, 아니면 앞 것)
            if (it.sel.begin() < last.sel.end() || it.sel.begin() == last.sel.begin()) {
                const CodePos b = std::min(last.sel.begin(), it.sel.begin());
                const CodePos e = std::max(last.sel.end(), it.sel.end());
                const CodeSelection& dir = it.primary ? it.sel : last.sel;
                last.sel = dir.caret < dir.anchor ? CodeSelection{e, b} : CodeSelection{b, e};
                last.primary = last.primary || it.primary;
                continue;
            }
        }
        merged.push_back(it);
    }
    m_extra.clear();
    for (const Item& it : merged) {
        if (it.primary) {
            m_sel = it.sel;
        } else {
            m_extra.push_back(it.sel);
        }
    }
}

void CodeBuffer::addSelection(CodeSelection sel) {
    m_extra.push_back(m_sel);
    m_sel = {clamp(sel.anchor), clamp(sel.caret)};
    normalizeSelections();
    breakMerge();
}

void CodeBuffer::forEachSelection(const std::function<void()>& op) {
    if (m_extra.empty()) {
        op();
        return;
    }
    // 더한 것을 하나씩 주 선택 자리에 놓고 같은 옮기기 (글이 바뀌지 않으니 자리는 그대로 맞다)
    std::vector<CodeSelection> extras = std::move(m_extra);
    m_extra.clear();
    const CodeSelection primary = m_sel;
    for (CodeSelection& s : extras) {
        m_sel = s;
        op();
        s = m_sel;
    }
    m_sel = primary;
    op();
    m_extra = std::move(extras);
    normalizeSelections();
}

CodeSelection CodeBuffer::wordAt(CodePos p) const {
    p = clamp(p);
    const std::string_view s = m_lines[p.line];
    usize b = p.byte;
    usize e = p.byte;
    while (b > 0 && charClass(s[b - 1]) == 1) {
        --b;
    }
    while (e < s.size() && charClass(s[e]) == 1) {
        ++e;
    }
    return {{p.line, b}, {p.line, e}};
}

bool CodeBuffer::addNextOccurrence() {
    if (m_sel.empty()) {
        const CodeSelection w = wordAt(m_sel.caret);
        if (w.empty()) {
            return false;
        }
        m_sel = w;
        normalizeSelections();
        breakMerge();
        return true;
    }
    if (m_sel.begin().line != m_sel.end().line) {
        return false; // 여러 줄 글은 찾지 않는다 (findAll 은 한 줄)
    }
    const std::vector<CodeRange> found = findAll(selectedText(), true);
    const std::vector<CodeSelection> taken = selections();
    const auto isTaken = [&taken](const CodeRange& r) {
        return std::ranges::any_of(taken, [&r](const CodeSelection& s) {
            return s.begin() == CodePos{r.line, r.begin} && s.end() == CodePos{r.line, r.end};
        });
    };
    // 주 선택 (마지막에 더한 것) 뒤의 첫 곳부터 — 끝이면 처음으로
    const CodePos from = m_sel.end();
    const auto start = std::ranges::find_if(found, [&from](const CodeRange& r) { return CodePos{r.line, r.begin} >= from; });
    const usize n = found.size();
    const usize first = static_cast<usize>(start - found.begin());
    for (usize k = 0; k < n; ++k) {
        const CodeRange& r = found[(first + k) % n];
        if (!isTaken(r)) {
            m_extra.push_back(m_sel);
            m_sel = {{r.line, r.begin}, {r.line, r.end}};
            normalizeSelections();
            breakMerge();
            return true;
        }
    }
    return false;
}

usize CodeBuffer::selectAllOccurrences() {
    CodeSelection base = m_sel;
    if (base.empty()) {
        base = wordAt(base.caret);
    }
    if (base.empty() || base.begin().line != base.end().line) {
        return 0;
    }
    const std::string needle = textIn(base.begin(), base.end());
    const std::vector<CodeRange> found = findAll(needle, true);
    if (found.empty()) {
        return 0;
    }
    m_extra.clear();
    m_sel = base;
    for (const CodeRange& r : found) {
        const CodeSelection s{{r.line, r.begin}, {r.line, r.end}};
        if (s.begin() != base.begin()) {
            m_extra.push_back(s);
        }
    }
    normalizeSelections();
    breakMerge();
    return m_extra.size() + 1;
}

void CodeBuffer::applyMulti(const std::function<SelEdit(const CodeSelection&)>& gen) {
    const std::vector<CodeSelection> sels = selections();
    usize primary = 0;
    for (usize i = 0; i < sels.size(); ++i) {
        if (sels[i] == m_sel) {
            primary = i;
            break;
        }
    }
    // 선택마다 편집 — 겹치면 앞 것 끝으로 자른다 (선택은 합쳐져 있어 지우기의 앞 글자만 겹칠 수 있다)
    std::vector<SelEdit> edits;
    edits.reserve(sels.size());
    for (const CodeSelection& s : sels) {
        SelEdit e = gen(s);
        e.begin = clamp(e.begin);
        e.end = clamp(e.end);
        if (e.end < e.begin) {
            std::swap(e.begin, e.end);
        }
        if (!edits.empty() && e.begin < edits.back().end) {
            e.begin = edits.back().end;
            e.end = std::max(e.end, e.begin);
        }
        edits.push_back(std::move(e));
    }
    const usize first = edits.front().begin.line;
    const usize last = edits.back().end.line;
    // 구역 글 · 줄 처음 자리 — 편집을 바이트 자리로 바꿔 앞에서부터 붙인다
    const std::string region = joinLines(first, last);
    std::vector<usize> starts;
    for (usize l = first, at = 0; l <= last; ++l) {
        starts.push_back(at);
        at += m_lines[l].size() + 1;
    }
    const auto offsetOf = [&](CodePos p) { return starts[p.line - first] + p.byte; };
    std::string out;
    out.reserve(region.size() + 16 * edits.size());
    std::vector<usize> carets;
    usize at = 0;
    for (const SelEdit& e : edits) {
        const usize b = offsetOf(e.begin);
        out.append(region, at, b - at);
        out += e.text;
        carets.push_back(out.size());
        at = offsetOf(e.end);
    }
    out.append(region, at, std::string::npos);
    // 새 글의 바이트 자리 → (줄, 바이트)
    const auto posOf = [&](usize off) {
        const usize nl = off == 0 ? std::string::npos : out.rfind('\n', off - 1);
        const usize line = first + static_cast<usize>(std::count(out.begin(), out.begin() + static_cast<std::ptrdiff_t>(off), '\n'));
        return CodePos{line, nl == std::string::npos ? off : off - nl - 1};
    };
    std::vector<CodeSelection> after;
    for (const usize c : carets) {
        const CodePos p = posOf(c);
        after.push_back({p, p});
    }
    m_nextExtra.clear();
    for (usize i = 0; i < after.size(); ++i) {
        if (i != primary) {
            m_nextExtra.push_back(after[i]);
        }
    }
    if (out == region) { // 바뀐 것 없음 (문서 처음의 Backspace 등) — 선택만
        m_sel = after[primary];
        m_extra = std::move(m_nextExtra);
        m_nextExtra.clear();
        normalizeSelections();
        return;
    }
    replace({first, 0}, {last, m_lines[last].size()}, out, after[primary], Merge::None);
    m_nextExtra.clear();
    normalizeSelections();
    m_undo.back().after = m_sel; // 합친 뒤의 선택으로 (다시 하기)
    m_undo.back().afterExtra = m_extra;
}

CodePos CodeBuffer::leftOf(CodePos p) const {
    if (p.byte > 0) {
        return {p.line, prevBoundary(p.line, p.byte)};
    }
    if (p.line > 0) {
        return {p.line - 1, m_lines[p.line - 1].size()};
    }
    return p;
}

CodePos CodeBuffer::rightOf(CodePos p) const {
    if (p.byte < m_lines[p.line].size()) {
        return {p.line, nextBoundary(p.line, p.byte)};
    }
    if (p.line + 1 < m_lines.size()) {
        return {p.line + 1, 0};
    }
    return p;
}

CodePos CodeBuffer::wordLeft(CodePos p) const {
    if (p.byte == 0) {
        return leftOf(p);
    }
    const std::string_view s = m_lines[p.line];
    usize i = p.byte;
    while (i > 0 && charClass(s[i - 1]) == 0) {
        --i;
    }
    if (i > 0) {
        const int c = charClass(s[i - 1]);
        while (i > 0 && charClass(s[i - 1]) == c) {
            --i;
        }
    }
    return clamp({p.line, i}); // 갈래가 바뀌는 곳은 스칼라 경계 — 결합 문자 가운데면 앞 경계로
}

CodePos CodeBuffer::wordRight(CodePos p) const {
    const std::string_view s = m_lines[p.line];
    if (p.byte >= s.size()) {
        return rightOf(p);
    }
    usize i = p.byte;
    const int c = charClass(s[i]);
    while (i < s.size() && charClass(s[i]) == c) {
        ++i;
    }
    while (i < s.size() && charClass(s[i]) == 0) {
        ++i;
    }
    CodePos q = clamp({p.line, i});
    if (q.byte < i) { // 경계가 앞이면 다음 경계로 (뒤로 가지 않는다)
        q.byte = nextBoundary(p.line, q.byte);
    }
    return q;
}

void CodeBuffer::moveLeft(bool extend, bool word) {
    if (!extend && !word && !m_sel.empty()) {
        moveTo(m_sel.begin(), false);
        return;
    }
    moveTo(word ? wordLeft(m_sel.caret) : leftOf(m_sel.caret), extend);
}

void CodeBuffer::moveRight(bool extend, bool word) {
    if (!extend && !word && !m_sel.empty()) {
        moveTo(m_sel.end(), false);
        return;
    }
    moveTo(word ? wordRight(m_sel.caret) : rightOf(m_sel.caret), extend);
}

void CodeBuffer::moveHome(bool extend) {
    const CodePos c = m_sel.caret;
    const usize first = leadingSpaces(m_lines[c.line]);
    moveTo({c.line, c.byte == first ? 0 : first}, extend);
}

void CodeBuffer::moveEnd(bool extend) {
    moveTo({m_sel.caret.line, m_lines[m_sel.caret.line].size()}, extend);
}

// ---- 바꾸기 ----

CodePos CodeBuffer::replaceRaw(CodePos begin, CodePos end, std::string_view text) {
    ++m_revision;
    logChange(begin.line);
    const usize nl = text.find('\n');
    if (nl == std::string_view::npos && begin.line == end.line) { // 한 줄 안 (치기 · 지우기의 대부분)
        m_lines[begin.line].replace(begin.byte, end.byte - begin.byte, text);
        return {begin.line, begin.byte + text.size()};
    }
    const std::string head = m_lines[begin.line].substr(0, begin.byte);
    const std::string tail = m_lines[end.line].substr(end.byte);
    std::vector<std::string> parts;
    usize start = 0;
    for (;;) {
        const usize at = text.find('\n', start);
        if (at == std::string_view::npos) {
            parts.emplace_back(text.substr(start));
            break;
        }
        parts.emplace_back(text.substr(start, at - start));
        start = at + 1;
    }
    const CodePos last{begin.line + parts.size() - 1, (parts.size() == 1 ? head.size() : 0) + parts.back().size()};
    parts.front().insert(0, head);
    parts.back() += tail;
    // 줄 [begin.line, end.line] 을 parts 로 — 같은 수만큼은 덮어 쓰고 남는 쪽만 넣기 · 빼기
    const usize oldCount = end.line - begin.line + 1;
    const usize common = std::min(oldCount, parts.size());
    for (usize i = 0; i < common; ++i) {
        m_lines[begin.line + i] = std::move(parts[i]);
    }
    if (oldCount > parts.size()) {
        const auto from = m_lines.begin() + static_cast<std::ptrdiff_t>(begin.line + common);
        m_lines.erase(from, from + static_cast<std::ptrdiff_t>(oldCount - common));
    } else if (parts.size() > oldCount) {
        m_lines.insert(m_lines.begin() + static_cast<std::ptrdiff_t>(begin.line + common),
                       std::make_move_iterator(parts.begin() + static_cast<std::ptrdiff_t>(common)),
                       std::make_move_iterator(parts.end()));
    }
    return last;
}

void CodeBuffer::replace(CodePos begin, CodePos end, std::string_view text, CodeSelection after, Merge merge) {
    Edit ed{begin, textIn(begin, end), std::string(text), m_sel, after, m_extra, m_nextExtra};
    if (ed.removed.empty() && ed.inserted.empty()) {
        return;
    }
    (void)replaceRaw(begin, end, text);
    m_sel = after;
    m_extra = ed.afterExtra; // 한 선택의 편집이면 빈 것 — 더한 선택을 버린다
    m_redo.clear();
    bool merged = false;
    if (merge != Merge::None && merge == m_merge && !m_undo.empty()) {
        Edit& prev = m_undo.back();
        switch (merge) {
        case Merge::Typing:
            if (ed.removed.empty() && endOf(prev.at, prev.inserted) == ed.at) {
                prev.inserted += ed.inserted;
                prev.after = ed.after;
                prev.afterExtra = ed.afterExtra;
                merged = true;
            }
            break;
        case Merge::EraseBack:
            if (ed.inserted.empty() && prev.inserted.empty() && endOf(ed.at, ed.removed) == prev.at) {
                prev.at = ed.at;
                prev.removed = ed.removed + prev.removed;
                prev.after = ed.after;
                merged = true;
            }
            break;
        case Merge::EraseForward:
            if (ed.inserted.empty() && prev.inserted.empty() && ed.at == prev.at) {
                prev.removed += ed.removed;
                prev.after = ed.after;
                merged = true;
            }
            break;
        case Merge::None:
            break;
        }
    }
    if (!merged) {
        m_undo.push_back(std::move(ed));
        if (m_undo.size() > kUndoLimit) {
            m_undo.erase(m_undo.begin());
        }
    }
    m_merge = merge;
}

void CodeBuffer::insert(std::string_view utf8, bool typed) {
    const std::string text = normalizeEol(utf8);
    if (!m_extra.empty()) {
        applyMulti([&text](const CodeSelection& s) { return SelEdit{s.begin(), s.end(), text}; });
        return;
    }
    const CodePos b = m_sel.begin();
    const CodePos e = m_sel.end();
    if (text.empty() && b == e) {
        return;
    }
    const CodePos caret = endOf(b, text);
    const bool merge = typed && text.find('\n') == std::string::npos;
    replace(b, e, text, {caret, caret}, merge ? Merge::Typing : Merge::None);
}

void CodeBuffer::insertEach(std::string_view utf8) {
    const std::string text = normalizeEol(utf8);
    if (m_extra.empty()) {
        insert(text, false);
        return;
    }
    std::vector<std::string> parts;
    for (usize at = 0;;) {
        const usize nl = text.find('\n', at);
        parts.emplace_back(text.substr(at, nl == std::string::npos ? std::string::npos : nl - at));
        if (nl == std::string::npos) {
            break;
        }
        at = nl + 1;
    }
    if (parts.size() != m_extra.size() + 1) {
        insert(text, false);
        return;
    }
    usize next = 0; // applyMulti 는 선택을 문서 차례로 부른다
    applyMulti([&](const CodeSelection& s) { return SelEdit{s.begin(), s.end(), parts[next++]}; });
}

void CodeBuffer::newline(std::string_view blockPairs) {
    if (!m_extra.empty()) { // 선택마다 — 그 줄의 들여쓰기를 잇는다 (블록 벌리기는 주 선택 하나일 때만)
        applyMulti([this](const CodeSelection& s) {
            const CodePos at = s.begin();
            const std::string_view l = m_lines[at.line];
            return SelEdit{at, s.end(), "\n" + std::string(l.substr(0, std::min(leadingSpaces(l), at.byte)))};
        });
        return;
    }
    const CodePos b = m_sel.begin();
    const std::string_view l = m_lines[b.line];
    const usize indent = std::min(leadingSpaces(l), b.byte);
    const std::string lead(l.substr(0, indent));
    if (m_sel.empty() && b.byte > 0 && b.byte < l.size()) {
        for (usize i = 0; i + 1 < blockPairs.size(); i += 2) {
            if (l[b.byte - 1] == blockPairs[i] && l[b.byte] == blockPairs[i + 1]) {
                // "{|}" → "{\n    |\n}" — 가운데 줄은 한 탭 칸 더
                const std::string inner = lead + std::string(kTabWidth, ' ');
                const CodePos caret{b.line + 1, inner.size()};
                replace(b, b, "\n" + inner + "\n" + lead, {caret, caret}, Merge::None);
                return;
            }
        }
    }
    insert("\n" + lead, false);
}

std::pair<usize, usize> CodeBuffer::selectedLines() const noexcept {
    const CodePos b = m_sel.begin();
    const CodePos e = m_sel.end();
    return {b.line, (e.line > b.line && e.byte == 0) ? e.line - 1 : e.line};
}

std::string CodeBuffer::joinLines(usize first, usize last) const {
    std::string out;
    for (usize l = first; l <= last; ++l) {
        if (l > first) {
            out += '\n';
        }
        out += m_lines[l];
    }
    return out;
}

bool CodeBuffer::moveLines(bool down) {
    const std::pair<usize, usize> lines = selectedLines();
    const usize first = lines.first;
    const usize last = lines.second;
    if (down ? last + 1 >= m_lines.size() : first == 0) {
        return false;
    }
    // 선택은 줄째로 같이 옮긴다 (여러 줄 끝이 줄 처음이면 그 자리도 — 옮긴 줄 묶음의 바로 뒤 줄 처음이 된다)
    const auto shift = [&](CodePos p) {
        p.line = down ? p.line + 1 : p.line - 1;
        return p;
    };
    CodeSelection after{shift(m_sel.anchor), shift(m_sel.caret)};
    if (down) {
        const std::string text = std::string(m_lines[last + 1]) + "\n" + joinLines(first, last);
        replace({first, 0}, {last + 1, m_lines[last + 1].size()}, text, after, Merge::None);
    } else {
        const std::string text = joinLines(first, last) + "\n" + m_lines[first - 1];
        replace({first - 1, 0}, {last, m_lines[last].size()}, text, after, Merge::None);
    }
    // 마지막 줄 너머 (끝이 줄 처음인 선택이 맨 끝으로 갔다) 는 문서 끝으로
    const auto fit = [this](CodePos p) { return p.line >= m_lines.size() ? CodePos{m_lines.size() - 1, m_lines.back().size()} : clamp(p); };
    m_sel = {fit(m_sel.anchor), fit(m_sel.caret)};
    m_undo.back().after = m_sel;
    return true;
}

void CodeBuffer::duplicateLines(bool down) {
    const std::pair<usize, usize> lines = selectedLines();
    const usize first = lines.first;
    const usize last = lines.second;
    const usize n = last - first + 1;
    const auto shift = [&](CodePos p) {
        if (down) {
            p.line += n;
        }
        return p;
    };
    const CodeSelection after{shift(m_sel.anchor), shift(m_sel.caret)};
    const CodePos end{last, m_lines[last].size()};
    replace(end, end, "\n" + joinLines(first, last), after, Merge::None);
    m_sel = {clamp(m_sel.anchor), clamp(m_sel.caret)};
    m_undo.back().after = m_sel;
}

bool CodeBuffer::toggleLineComment(std::string_view token) {
    if (token.empty()) {
        return false;
    }
    const std::pair<usize, usize> lines = selectedLines();
    const usize first = lines.first;
    const usize last = lines.second;
    const auto blank = [&](usize l) { return leadingSpaces(m_lines[l]) == m_lines[l].size(); };
    bool anyText = false;
    bool allCommented = true;
    usize col = static_cast<usize>(-1);
    for (usize l = first; l <= last; ++l) {
        if (blank(l)) {
            continue;
        }
        anyText = true;
        const usize ind = leadingSpaces(m_lines[l]);
        col = std::min(col, ind);
        allCommented = allCommented && std::string_view(m_lines[l]).substr(ind).starts_with(token);
    }
    const bool uncomment = anyText && allCommented;
    if (!anyText) { // 모두 빈 줄 — 그 줄들의 가장 얕은 들여쓰기에 넣는다
        for (usize l = first; l <= last; ++l) {
            col = std::min(col, m_lines[l].size());
        }
    }
    // 줄마다 바꾼 자리 · 바이트 수 (넣기 = +, 빼기 = −) — 선택을 옮기는 데 쓴다
    struct Cut {
        usize at = 0;
        usize removed = 0;
        usize inserted = 0;
    };
    std::vector<Cut> cuts(last - first + 1);
    std::string text;
    const std::string mark = std::string(token) + " ";
    for (usize l = first; l <= last; ++l) {
        if (l > first) {
            text += '\n';
        }
        std::string s = m_lines[l];
        Cut& c = cuts[l - first];
        if (uncomment) {
            if (!blank(l)) {
                c.at = leadingSpaces(s);
                c.removed = token.size() + (c.at + token.size() < s.size() && s[c.at + token.size()] == ' ' ? 1 : 0);
                s.erase(c.at, c.removed);
            }
        } else if (!anyText || !blank(l)) {
            c.at = col;
            c.inserted = mark.size();
            s.insert(c.at, mark);
        }
        text += s;
    }
    const auto shift = [&](CodePos p) {
        if (p.line < first || p.line > last) {
            return p;
        }
        const Cut& c = cuts[p.line - first];
        if (c.inserted > 0 && p.byte >= c.at) {
            p.byte += c.inserted;
        } else if (c.removed > 0 && p.byte > c.at) {
            p.byte = p.byte >= c.at + c.removed ? p.byte - c.removed : c.at;
        }
        return p;
    };
    const CodeSelection after{shift(m_sel.anchor), shift(m_sel.caret)};
    replace({first, 0}, {last, m_lines[last].size()}, text, after, Merge::None);
    return true;
}

void CodeBuffer::insertPair(std::string_view open, std::string_view close) {
    const CodePos b = m_sel.begin();
    const CodePos e = m_sel.end();
    if (b == e) {
        const CodePos caret{b.line, b.byte + open.size()};
        replace(b, b, std::string(open) + std::string(close), {caret, caret}, Merge::None);
        return;
    }
    // 감싸기 — 선택은 안의 글 그대로 (같은 줄이면 끝도 open 만큼 뒤로)
    const auto shift = [&](CodePos p) {
        if (p.line == b.line) {
            p.byte += open.size();
        }
        return p;
    };
    const CodeSelection after{shift(m_sel.anchor), shift(m_sel.caret)};
    replace(b, e, std::string(open) + textIn(b, e) + std::string(close), after, Merge::None);
}

bool CodeBuffer::erasePair() {
    const CodePos c = m_sel.caret;
    if (!m_sel.empty() || c.byte == 0 || c.byte >= m_lines[c.line].size()) {
        return false;
    }
    const CodePos from{c.line, prevBoundary(c.line, c.byte)};
    const CodePos to{c.line, nextBoundary(c.line, c.byte)};
    replace(from, to, {}, {from, from}, Merge::None);
    return true;
}

void CodeBuffer::eraseBack(bool word) {
    if (!m_extra.empty()) {
        applyMulti([this, word](const CodeSelection& s) {
            if (!s.empty()) {
                return SelEdit{s.begin(), s.end(), {}};
            }
            return SelEdit{word ? wordLeft(s.caret) : leftOf(s.caret), s.caret, {}};
        });
        return;
    }
    if (!m_sel.empty()) {
        const CodePos b = m_sel.begin();
        replace(b, m_sel.end(), {}, {b, b}, Merge::None);
        return;
    }
    const CodePos p = m_sel.caret;
    const CodePos q = word ? wordLeft(p) : leftOf(p);
    if (q == p) {
        return;
    }
    replace(q, p, {}, {q, q}, word ? Merge::None : Merge::EraseBack);
}

void CodeBuffer::eraseForward(bool word) {
    if (!m_extra.empty()) {
        applyMulti([this, word](const CodeSelection& s) {
            if (!s.empty()) {
                return SelEdit{s.begin(), s.end(), {}};
            }
            return SelEdit{s.caret, word ? wordRight(s.caret) : rightOf(s.caret), {}};
        });
        return;
    }
    if (!m_sel.empty()) {
        const CodePos b = m_sel.begin();
        replace(b, m_sel.end(), {}, {b, b}, Merge::None);
        return;
    }
    const CodePos p = m_sel.caret;
    const CodePos q = word ? wordRight(p) : rightOf(p);
    if (q == p) {
        return;
    }
    replace(p, q, {}, {p, p}, word ? Merge::None : Merge::EraseForward);
}

void CodeBuffer::indent() {
    if (!m_extra.empty()) { // 선택마다 다음 탭 칸까지 빈칸 (줄 들여쓰기는 하나일 때만)
        applyMulti([](const CodeSelection& s) {
            return SelEdit{s.begin(), s.end(), std::string(kTabWidth - (s.begin().byte % kTabWidth), ' ')};
        });
        return;
    }
    const CodePos b = m_sel.begin();
    const CodePos e = m_sel.end();
    if (b.line == e.line) {
        const usize n = kTabWidth - (b.byte % kTabWidth); // 다음 탭 칸 (바이트 칸 — 들여쓰기는 ASCII 빈칸)
        insert(std::string(n, ' '), false);
        return;
    }
    // 여러 줄 — 끝이 줄 처음이면 그 줄은 빼고 (고른 줄만)
    const usize last = e.byte == 0 ? e.line - 1 : e.line;
    std::string text;
    for (usize l = b.line; l <= last; ++l) {
        if (l > b.line) {
            text += '\n';
        }
        if (!m_lines[l].empty()) {
            text.append(kTabWidth, ' ');
        }
        text += m_lines[l];
    }
    const auto shift = [&](CodePos p) {
        if (p.line >= b.line && p.line <= last && !m_lines[p.line].empty()) { // 지금 (바꾸기 전) 줄 — 빈 줄은 들이지 않았다
            p.byte += kTabWidth;
        }
        return p;
    };
    const CodeSelection after{shift(m_sel.anchor), shift(m_sel.caret)};
    replace({b.line, 0}, {last, m_lines[last].size()}, text, after, Merge::None);
}

void CodeBuffer::unindent() {
    m_extra.clear(); // 줄 단위 — 주 선택으로
    const CodePos b = m_sel.begin();
    const CodePos e = m_sel.end();
    const usize last = (e.line > b.line && e.byte == 0) ? e.line - 1 : e.line;
    std::vector<usize> cut(last - b.line + 1, 0);
    std::string text;
    bool any = false;
    for (usize l = b.line; l <= last; ++l) {
        const std::string_view s = m_lines[l];
        usize n = 0;
        if (!s.empty() && s[0] == '\t') {
            n = 1;
        } else {
            while (n < kTabWidth && n < s.size() && s[n] == ' ') {
                ++n;
            }
        }
        cut[l - b.line] = n;
        any = any || n > 0;
        if (l > b.line) {
            text += '\n';
        }
        text += s.substr(n);
    }
    if (!any) {
        return;
    }
    const auto shift = [&](CodePos p) {
        if (p.line >= b.line && p.line <= last) {
            p.byte -= std::min(p.byte, cut[p.line - b.line]);
        }
        return p;
    };
    const CodeSelection after{shift(m_sel.anchor), shift(m_sel.caret)};
    replace({b.line, 0}, {last, m_lines[last].size()}, text, after, Merge::None);
}

std::vector<CodeRange> CodeBuffer::findAll(std::string_view needle, bool caseSensitive, usize limit) const {
    std::vector<CodeRange> out;
    if (needle.empty() || needle.find('\n') != std::string_view::npos) {
        return out;
    }
    const auto lower = [](char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c; };
    std::string folded;
    std::string pattern(needle);
    if (!caseSensitive) {
        std::ranges::transform(pattern, pattern.begin(), lower);
    }
    for (usize l = 0; l < m_lines.size() && out.size() < limit; ++l) {
        std::string_view hay = m_lines[l];
        if (!caseSensitive) {
            folded.assign(hay.begin(), hay.end());
            std::ranges::transform(folded, folded.begin(), lower);
            hay = folded;
        }
        for (usize at = hay.find(pattern); at != std::string_view::npos && out.size() < limit; at = hay.find(pattern, at + pattern.size())) {
            out.push_back({l, at, at + pattern.size()});
        }
    }
    return out;
}

usize CodeBuffer::replaceRanges(const std::vector<CodeRange>& ranges, std::string_view text) {
    if (ranges.empty()) {
        return 0;
    }
    const usize first = ranges.front().line;
    const usize last = ranges.back().line;
    std::string rebuilt;
    usize r = 0;
    CodePos caret{first, 0};
    for (usize l = first; l <= last; ++l) {
        if (l > first) {
            rebuilt += '\n';
        }
        const std::string& src = m_lines[l];
        const usize lineStart = rebuilt.size();
        usize at = 0;
        while (r < ranges.size() && ranges[r].line == l) {
            const CodeRange& g = ranges[r];
            rebuilt.append(src, at, g.begin - at);
            rebuilt += text;
            at = g.end;
            caret = {l, rebuilt.size() - lineStart};
            ++r;
        }
        rebuilt.append(src, at, std::string::npos);
    }
    replace({first, 0}, {last, m_lines[last].size()}, rebuilt, {caret, caret}, Merge::None);
    return ranges.size();
}

bool CodeBuffer::undo() {
    if (m_undo.empty()) {
        return false;
    }
    Edit e = std::move(m_undo.back());
    m_undo.pop_back();
    (void)replaceRaw(e.at, endOf(e.at, e.inserted), e.removed);
    m_sel = e.before;
    m_extra = e.beforeExtra;
    m_redo.push_back(std::move(e));
    breakMerge();
    return true;
}

bool CodeBuffer::redo() {
    if (m_redo.empty()) {
        return false;
    }
    Edit e = std::move(m_redo.back());
    m_redo.pop_back();
    (void)replaceRaw(e.at, endOf(e.at, e.removed), e.inserted);
    m_sel = e.after;
    m_extra = e.afterExtra;
    m_undo.push_back(std::move(e));
    breakMerge();
    return true;
}

} // namespace sbx::editor::gui
