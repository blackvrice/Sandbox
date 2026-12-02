#include "editor/gui/CodeEditor.hpp"

#include <algorithm>
#include <cmath>
#include <format>

namespace sbx::editor::gui {

namespace {

constexpr gui::KeyCode kTabKey = 0x09;      // uihost::toGuiKey (VK 값)
constexpr gui::KeyCode kPageUpKey = 0x21;
constexpr gui::KeyCode kPageDownKey = 0x22;
constexpr gui::KeyCode kF1Key = 0x70;
constexpr gui::KeyCode kF24Key = 0x87;
constexpr gui::KeyCode kSlashKey = 0xBF; // VK_OEM_2 — Ctrl+/ 줄 주석
constexpr double kGutterPad = 10.0;
constexpr double kFoldW = 12.0; // 줄 번호 칸 오른쪽 끝의 접기 표시 (▾ / ▸)
constexpr double kBreakW = 16.0; // 줄 번호 칸 왼쪽 끝의 중단점 칸 (점은 4 ~ 12)

gui::RenderColor rc(services::Rgba8 c, u8 alpha = 255) {
    return {c.r, c.g, c.b, alpha};
}

double fit(double v) {
    return v > 0.0 ? v : 0.0;
}

bool has(gui::KeyModifiers mods, gui::KeyModifiers bit) {
    return (static_cast<unsigned>(mods) & static_cast<unsigned>(bit)) != 0;
}

bool wordChar(char c) noexcept {
    const auto u = static_cast<unsigned char>(c);
    return u >= 0x80 || (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

// 여는 글자를 자동으로 닫는 것은 뒤가 비었거나 이 글자들일 때만 (낱말 앞에서는 닫지 않는다)
constexpr std::string_view kCloseBefore = ";:,.=)]}>";

services::Rgba8 tokenColor(CodeTokenKind k, const services::StudioColors& c) {
    // [계획] 디자인 토큰에 구문 색 — 지금은 테마 색에서 (ImGui 편집기의 색 표와 같은 갈래)
    switch (k) {
    case CodeTokenKind::Keyword:
        return c.accent;
    case CodeTokenKind::Type:
        return c.accentHover;
    case CodeTokenKind::Number:
        return c.warning;
    case CodeTokenKind::String:
        return c.success;
    case CodeTokenKind::Comment:
        return c.muted;
    case CodeTokenKind::Text:
    case CodeTokenKind::Name:
    case CodeTokenKind::Punct:
        break;
    }
    return c.text;
}

} // namespace

Expected<void> CodeEditor::mount(uihost::UiHost& host, gui::ComponentHandle handle, Changed changed, KeyHook keys) {
    m_host = &host;
    m_handle = handle;
    m_changed = std::move(changed);
    m_keys = std::move(keys);
    if (auto r = host.input().setFocusable(handle, true); !r) {
        return std::unexpected(uihost::toError(r.error(), "setFocusable"));
    }
    if (auto r = host.input().setHandler(handle, [this](const gui::RoutedEvent& ev) { return onEvent(ev); }); !r) {
        return std::unexpected(uihost::toError(r.error(), "setHandler"));
    }
    if (auto r = host.setWheelHandler(handle, [this](f32 dx, f32 dy) {
            m_scrollY -= static_cast<double>(dy) * lineHeight() * 3.0;
            m_scrollX -= static_cast<double>(dx) * m_em * 4.0;
            clampScroll();
            return true;
        });
        !r) {
        return r;
    }
    uihost::TextTarget target;
    target.insert = [this](std::string_view utf8) {
        if (m_find.open) { // 찾기 줄의 칸으로 (줄바꿈은 뺀다) — 찾을 말이면 연 자리부터 다시 고른다
            std::string add(utf8);
            std::erase_if(add, [](char c) { return c == '\n' || c == '\r'; });
            std::string& field = m_find.field == 0 ? m_find.query : m_find.replacement;
            field = m_find.all[m_find.field] ? add : field + add;
            m_find.all[m_find.field] = false;
            m_find.note.clear();
            if (m_find.field == 0) {
                findFrom(m_find.start);
            }
            return;
        }
        if (inputOpen()) { // 떠 있는 입력 칸 — 문서는 그대로 (줄바꿈은 뺀다)
            std::string add(utf8);
            std::erase_if(add, [](char c) { return c == '\n' || c == '\r'; });
            m_inputText = m_inputAll ? add : m_inputText + add;
            m_inputAll = false;
            return;
        }
        if (m_readOnly) {
            return;
        }
        typeText(utf8);
    };
    target.caret = [this]() -> std::optional<gui::LayoutRect> { return caretRect(); };
    return host.setTextTarget(handle, std::move(target));
}

// ---- 짝 (IDE-P5-04, ADR-0233) ----

void CodeEditor::setEditing(CodeEditing editing) {
    m_editing = std::move(editing);
    m_autoClosed.clear();
}

std::vector<CodePos> CodeEditor::autoClosed() const {
    return m_autoRevision == m_buffer.revision() ? m_autoClosed : std::vector<CodePos>{};
}

bool CodeEditor::autoClosedAtCaret() const {
    return m_autoRevision == m_buffer.revision() && m_buffer.selection().empty() &&
           std::ranges::find(m_autoClosed, m_buffer.selection().caret) != m_autoClosed.end();
}

void CodeEditor::typeText(std::string_view utf8) {
    // 넣은 만큼 같은 줄 뒤의 자동으로 닫은 글자를 민다 (그 밖의 편집이면 기억을 버린다)
    const auto plain = [this](std::string_view text) {
        const bool valid = m_autoRevision == m_buffer.revision();
        const CodeSelection sel = m_buffer.selection();
        m_buffer.insert(text, true);
        if (valid && sel.empty() && text.find_first_of("\r\n") == std::string_view::npos) {
            for (CodePos& p : m_autoClosed) {
                if (p.line == sel.caret.line && p.byte >= sel.caret.byte) {
                    p.byte += text.size();
                }
            }
        } else {
            m_autoClosed.clear();
        }
        m_autoRevision = m_buffer.revision();
    };
    const bool ascii = std::ranges::all_of(utf8, [](char c) { return static_cast<unsigned char>(c) < 0x80 && c != '\n' && c != '\r'; });
    if (!m_editing.pairs.empty() && ascii && !m_buffer.multi()) { // 여러 커서면 짝 없이 (ADR-0238)
        // 한 묶음에 여러 글자가 와도 (빠르게 친 두 글자 · 시험) 글자마다 짝 규칙 — 이어 치기는 그대로 한 단계로 합친다
        for (usize i = 0; i < utf8.size(); ++i) {
            if (!typePair(utf8[i])) {
                plain(utf8.substr(i, 1));
            }
        }
    } else {
        plain(utf8);
    }
    m_lastTyped = std::string(utf8);
    edited();
    m_lastTyped.clear();
}

bool CodeEditor::typePair(char c) {
    const std::string& pairs = m_editing.pairs;
    if (m_autoRevision != m_buffer.revision()) {
        m_autoClosed.clear();
    }
    const CodeSelection sel = m_buffer.selection();
    const CodePos caret = sel.caret;
    const std::string_view line = m_buffer.line(caret.line);
    // 1. 자동으로 닫은 글자 앞에서 그 글자를 치면 넘어간다 (덮어 치기)
    if (sel.empty() && caret.byte < line.size() && line[caret.byte] == c) {
        bool closer = false;
        for (usize i = 1; i < pairs.size(); i += 2) {
            closer = closer || pairs[i] == c;
        }
        if (const auto it = std::ranges::find(m_autoClosed, caret); closer && it != m_autoClosed.end()) {
            m_autoClosed.erase(it);
            m_buffer.moveTo({caret.line, caret.byte + 1}, false);
            m_autoRevision = m_buffer.revision();
            return true;
        }
    }
    // 2. 여는 글자 — 선택이 있으면 감싸고, 없으면 뒤가 비었거나 닫는 쪽 글자일 때 짝을 넣는다
    for (usize i = 0; i + 1 < pairs.size(); i += 2) {
        if (pairs[i] != c) {
            continue;
        }
        const char close = pairs[i + 1];
        const std::string_view open1(&pairs[i], 1);
        const std::string_view close1(&pairs[i + 1], 1);
        if (!sel.empty()) {
            m_buffer.insertPair(open1, close1);
            m_autoClosed.clear();
            m_autoRevision = m_buffer.revision();
            return true;
        }
        const char next = caret.byte < line.size() ? line[caret.byte] : ' ';
        if (next != ' ' && next != '\t' && kCloseBefore.find(next) == std::string_view::npos) {
            return false;
        }
        if (c == close) { // 따옴표 — 낱말 바로 뒤 (it's) · 같은 따옴표 뒤에서는 닫지 않는다
            const char prev = caret.byte > 0 ? line[caret.byte - 1] : ' ';
            if (wordChar(prev) || prev == c) {
                return false;
            }
        }
        for (CodePos& p : m_autoClosed) {
            if (p.line == caret.line && p.byte >= caret.byte) {
                p.byte += 2;
            }
        }
        m_buffer.insertPair(open1, close1);
        m_autoClosed.insert(m_autoClosed.begin(), CodePos{caret.line, caret.byte + 1});
        m_autoRevision = m_buffer.revision();
        return true;
    }
    return false;
}

bool CodeEditor::assignText(std::string_view text) {
    if (m_readOnly || !m_buffer.assign(text)) {
        return false;
    }
    edited();
    return true;
}

void CodeEditor::replace(CodePos begin, CodePos end, std::string_view text) {
    if (m_readOnly) {
        return;
    }
    m_buffer.setSelection({begin, end});
    m_buffer.insert(text, false);
    edited();
}

usize CodeEditor::popupFirst() const {
    if (!m_popup || m_popup->labels.size() <= kPopupRows) {
        return 0;
    }
    const usize sel = std::min(m_popup->selected, m_popup->labels.size() - 1);
    return std::min(sel >= kPopupRows - 1 ? sel - (kPopupRows - 1) : 0, m_popup->labels.size() - kPopupRows);
}

std::optional<gui::LayoutRect> CodeEditor::popupRect() const {
    if (!m_popup || m_popup->labels.empty()) {
        return std::nullopt;
    }
    const double lh = lineHeight();
    const double rows = static_cast<double>(std::min(m_popup->labels.size(), kPopupRows));
    const double h = rows * lh + 4;
    const double w = std::clamp(m_bounds.width * 0.6, std::min(240.0, m_bounds.width), std::max(240.0, std::min(520.0, m_bounds.width)));
    double x = textLeft() + xOf(m_popup->anchor) - m_scrollX;
    double y = topOf(m_popup->anchor.line) + lh;
    if (y + h > m_bounds.height && y - lh - h >= 0.0) {
        y = y - lh - h; // 칸 아래가 모자라면 글자 줄 위로
    }
    x = std::clamp(x, 0.0, std::max(0.0, m_bounds.width - w));
    return gui::LayoutRect{x, y, w, h};
}

// ---- 접기 (ADR-0210) ----

namespace {

// 들여쓰기 폭 (빈칸 1 · 탭 4), 빈 줄 (빈칸뿐) 은 nullopt
std::optional<usize> indentOf(std::string_view s) {
    usize w = 0;
    for (const char ch : s) {
        if (ch == ' ') {
            ++w;
        } else if (ch == '\t') {
            w += CodeBuffer::kTabWidth;
        } else {
            return w;
        }
    }
    return std::nullopt;
}

} // namespace

bool CodeEditor::foldable(usize line) const {
    const std::optional<usize> own = indentOf(m_buffer.line(line));
    if (!own) {
        return false;
    }
    for (usize j = line + 1; j < m_buffer.lineCount(); ++j) {
        if (const std::optional<usize> in = indentOf(m_buffer.line(j))) {
            return *in > *own; // 아래 첫 글 줄이 더 들여 쓰였다
        }
    }
    return false;
}

std::optional<usize> CodeEditor::foldEnd(usize line) const {
    if (!foldable(line)) {
        return std::nullopt;
    }
    const usize own = *indentOf(m_buffer.line(line));
    usize last = line;
    for (usize j = line + 1; j < m_buffer.lineCount(); ++j) {
        const std::optional<usize> in = indentOf(m_buffer.line(j));
        if (!in) {
            continue; // 빈 줄은 건너 — 끝 쪽 빈 줄은 숨기지 않는다 (last 는 글 줄)
        }
        if (*in <= own) {
            break;
        }
        last = j;
    }
    return last;
}

void CodeEditor::syncRows() const {
    if (m_foldRevision != m_buffer.revision() || m_foldLineCount != m_buffer.lineCount()) {
        // 편집 — 접은 줄을 옮긴다: 첫 바뀐 줄 c 앞은 그대로, 뒤는 줄 수 차만큼 (지운 줄 안이면 버린다)
        const std::optional<usize> c = m_buffer.firstChangedSince(m_foldRevision);
        const i64 delta = static_cast<i64>(m_buffer.lineCount()) - static_cast<i64>(m_foldLineCount);
        std::vector<usize> moved;
        if (c) {
            for (const usize s : m_folded) {
                if (s <= *c) {
                    moved.push_back(s);
                } else if (const i64 t = static_cast<i64>(s) + delta; t > static_cast<i64>(*c)) {
                    moved.push_back(static_cast<usize>(t));
                }
            }
        }
        std::erase_if(moved, [&](usize s) { return s >= m_buffer.lineCount() || !foldable(s); });
        m_folded = std::move(moved);
        m_foldRevision = m_buffer.revision();
        m_foldLineCount = m_buffer.lineCount();
        m_rowsValid = false;
    }
    if (m_rowsValid) {
        return;
    }
    m_rows.clear();
    if (!m_folded.empty()) {
        m_rows.reserve(m_buffer.lineCount());
        usize next = 0; // 다음으로 볼 접은 줄의 자리
        for (usize l = 0; l < m_buffer.lineCount(); ++l) {
            m_rows.push_back(l);
            while (next < m_folded.size() && m_folded[next] < l) {
                ++next;
            }
            if (next < m_folded.size() && m_folded[next] == l) {
                if (const std::optional<usize> e = foldEnd(l)) {
                    l = *e; // 숨은 줄을 건너 — 그 안의 접힘도 같이
                }
            }
        }
    }
    m_rowsValid = true;
}

usize CodeEditor::rowCount() const {
    syncRows();
    return m_rows.empty() ? m_buffer.lineCount() : m_rows.size();
}

usize CodeEditor::rowOf(usize line) const {
    syncRows();
    if (m_rows.empty()) {
        return std::min(line, m_buffer.lineCount() - 1);
    }
    const auto it = std::ranges::upper_bound(m_rows, line); // 그 줄 이하의 마지막 보이는 줄 = 숨었으면 접은 줄
    return it == m_rows.begin() ? 0 : static_cast<usize>(it - m_rows.begin()) - 1;
}

usize CodeEditor::lineAtRow(usize row) const {
    syncRows();
    if (m_rows.empty()) {
        return std::min(row, m_buffer.lineCount() - 1);
    }
    return m_rows[std::min(row, m_rows.size() - 1)];
}

bool CodeEditor::folded(usize line) const {
    syncRows();
    return std::ranges::binary_search(m_folded, line);
}

std::vector<usize> CodeEditor::foldedLines() const {
    syncRows();
    return m_folded;
}

bool CodeEditor::foldAt(usize line) {
    syncRows();
    line = std::min(line, m_buffer.lineCount() - 1);
    usize start = line;
    if (!foldable(line) || folded(line)) {
        // 품은 가장 안쪽 = 위로 가장 가까운, 더 얕게 들여 쓴 글 줄 (빈 줄이면 아래 첫 글 줄의 들여쓰기로)
        std::optional<usize> want = indentOf(m_buffer.line(line));
        for (usize j = line + 1; !want && j < m_buffer.lineCount(); ++j) {
            want = indentOf(m_buffer.line(j));
        }
        if (!want) {
            return false;
        }
        bool found = false;
        for (usize s = line; s-- > 0;) {
            const std::optional<usize> in = indentOf(m_buffer.line(s));
            if (in && *in < *want) {
                if (!folded(s) && foldable(s)) {
                    start = s;
                    found = true;
                    break;
                }
                want = *in; // 이미 접혔다 — 그 바깥으로
            }
        }
        if (!found) {
            return false;
        }
    }
    m_folded.insert(std::ranges::upper_bound(m_folded, start), start);
    m_rowsValid = false;
    // 캐럿이 숨으면 접은 줄 끝으로 (보이는 자리)
    const CodePos c = m_buffer.selection().caret;
    if (const std::optional<usize> e = foldEnd(start); e && c.line > start && c.line <= *e) {
        m_buffer.moveTo({start, m_buffer.line(start).size()}, false);
    }
    clampScroll();
    return true;
}

bool CodeEditor::unfoldAt(usize line) {
    syncRows();
    const usize before = m_folded.size();
    std::erase_if(m_folded, [&](usize s) {
        const std::optional<usize> e = foldEnd(s);
        return s == line || (e && s < line && line <= *e);
    });
    m_rowsValid = false;
    return m_folded.size() != before;
}

void CodeEditor::unfoldAll() {
    m_folded.clear();
    m_rowsValid = false;
}

void CodeEditor::unfoldAround(usize line) {
    syncRows();
    if (m_folded.empty()) {
        return;
    }
    const usize before = m_folded.size();
    std::erase_if(m_folded, [&](usize s) {
        const std::optional<usize> e = foldEnd(s);
        return e && s < line && line <= *e; // 그 줄을 숨긴 것만 (그 줄에서 시작하는 접힘은 그대로)
    });
    if (m_folded.size() != before) {
        m_rowsValid = false;
    }
}

void CodeEditor::setText(std::string_view text) {
    m_buffer.setText(text);
    m_folded.clear();
    m_rowsValid = false;
    m_scrollY = 0.0;
    m_scrollX = 0.0;
    m_wantX.reset();
}

CodeEditorView CodeEditor::takeView() {
    syncRows(); // 접은 줄을 지금 글에 맞춘다
    CodeEditorView view{std::move(m_buffer), m_scrollX, m_scrollY, std::move(m_folded)};
    m_buffer = CodeBuffer();
    m_buffer.renumber(view.buffer.revision()); // 빈 문서도 번호는 앞으로만
    m_folded.clear();
    m_foldRevision = m_buffer.revision();
    m_foldLineCount = m_buffer.lineCount();
    m_rowsValid = false;
    m_scrollX = 0.0;
    m_scrollY = 0.0;
    m_wantX.reset();
    m_dragging = false;
    return view;
}

void CodeEditor::restoreView(CodeEditorView view) {
    const u64 seen = m_buffer.revision();
    m_buffer = std::move(view.buffer);
    m_buffer.renumber(seen);
    // 접은 줄은 이 버퍼의 지금 글 기준 — 편집 번호를 맞춰 syncRows 가 옮기지 않게 (그 뒤의 assign 은 옮긴다)
    m_folded = std::move(view.folded);
    std::erase_if(m_folded, [&](usize s) { return s >= m_buffer.lineCount(); });
    m_foldRevision = m_buffer.revision();
    m_foldLineCount = m_buffer.lineCount();
    std::erase_if(m_folded, [&](usize s) { return !foldable(s); });
    m_rowsValid = false;
    m_scrollX = std::max(0.0, view.scrollX);
    m_scrollY = std::max(0.0, view.scrollY);
    m_wantX.reset();
    m_dragging = false;
}

// ---- 보기 ----

double CodeEditor::gutterWidth() const {
    usize digits = 1;
    for (usize n = m_buffer.lineCount(); n >= 10; n /= 10) {
        ++digits;
    }
    digits = std::max<usize>(digits, 3);
    const double digit = m_host != nullptr ? m_host->text().measure("0", m_em).width : m_em * 0.55;
    return static_cast<double>(digits) * digit + 2 * kGutterPad + 8.0 + kFoldW; // 8 = 중단점 칸, kFoldW = 접기 표시
}

double CodeEditor::xOf(CodePos p) const {
    const std::string_view l = m_buffer.line(p.line);
    const std::string_view prefix = l.substr(0, std::min(p.byte, l.size()));
    return m_host != nullptr ? m_host->text().measure(prefix, m_em).width : static_cast<double>(prefix.size()) * m_em * 0.55;
}

usize CodeEditor::firstVisibleLine() const noexcept {
    return lineAtRow(static_cast<usize>(std::max(0.0, std::floor(m_scrollY / lineHeight()))));
}

usize CodeEditor::visibleLineCount() const noexcept {
    return static_cast<usize>(std::max(1.0, std::floor(m_bounds.height / lineHeight())));
}

void CodeEditor::clampScroll() {
    const double maxY = fit(static_cast<double>(rowCount()) * lineHeight() - m_bounds.height + lineHeight());
    m_scrollY = std::clamp(m_scrollY, 0.0, maxY);
    m_scrollX = std::max(0.0, m_scrollX);
}

void CodeEditor::scrollToLine(usize line) {
    m_scrollY = static_cast<double>(rowOf(line)) * lineHeight();
    clampScroll();
}

void CodeEditor::revealCaret() {
    if (m_bounds.height <= 0.0) {
        return; // 아직 그리지 않았다 — 크기를 모른다
    }
    const CodePos c = m_buffer.selection().caret;
    unfoldAround(c.line); // 캐럿이 접힌 안으로 갔다 — 편다
    const double top = static_cast<double>(rowOf(c.line)) * lineHeight();
    if (top < m_scrollY) {
        m_scrollY = top;
    } else if (top + lineHeight() > m_scrollY + m_bounds.height) {
        m_scrollY = top + lineHeight() - m_bounds.height;
    }
    const double textW = fit(m_bounds.width - textLeft() - 8.0);
    const double x = xOf(c);
    if (x < m_scrollX) {
        m_scrollX = std::max(0.0, x - m_em * 4.0);
    } else if (x > m_scrollX + textW) {
        m_scrollX = x - textW + m_em * 4.0;
    }
    clampScroll();
}

CodePos CodeEditor::posAt(double x, double y) const {
    const double row = std::floor((y + m_scrollY) / lineHeight());
    if (row < 0.0) {
        return {0, 0};
    }
    if (static_cast<usize>(row) >= rowCount()) {
        const usize last = m_buffer.lineCount() - 1;
        return {last, m_buffer.line(last).size()};
    }
    const usize line = lineAtRow(static_cast<usize>(row));
    const double tx = x - textLeft() + m_scrollX;
    if (m_host == nullptr) {
        return m_buffer.clamp({line, static_cast<usize>(std::max(0.0, std::round(tx / (m_em * 0.55))))});
    }
    // 그 줄의 가까운 그래핌 경계 (TextField 와 같은 도우미 — 긴 줄은 경계마다 재므로 보이는 줄 하나만)
    return {line, uihost::caretFromX(m_host->text(), m_buffer.line(line), m_em, tx)};
}

gui::LayoutRect CodeEditor::caretRect() const {
    return caretRectAt(m_buffer.selection().caret);
}

gui::LayoutRect CodeEditor::caretRectAt(CodePos c) const {
    return {textLeft() + xOf(c) - m_scrollX, topOf(c.line), 1.5, lineHeight()};
}

bool CodeEditor::addCaretVertical(int dir) {
    const std::vector<CodeSelection> all = m_buffer.selections();
    const CodePos from = dir < 0 ? all.front().caret : all.back().caret;
    if ((dir < 0 && from.line == 0) || (dir > 0 && from.line + 1 >= m_buffer.lineCount())) {
        return false;
    }
    const usize line = dir < 0 ? from.line - 1 : from.line + 1;
    unfoldAround(line);
    // 같은 x — 그 줄의 가까운 그래핌 경계
    const double x = xOf(from);
    const usize byte = m_host != nullptr ? uihost::caretFromX(m_host->text(), m_buffer.line(line), m_em, x)
                                         : static_cast<usize>(std::round(x / (m_em * 0.55)));
    const CodePos p = m_buffer.clamp({line, byte});
    m_buffer.addSelection({p, p});
    m_wantX.reset();
    revealCaret();
    return true;
}

// ---- 입력 ----

bool CodeEditor::erasesPair() const {
    const CodePos c = m_buffer.selection().caret;
    const std::string_view line = m_buffer.line(c.line);
    if (c.byte == 0 || c.byte >= line.size()) {
        return false;
    }
    for (usize i = 0; i + 1 < m_editing.pairs.size(); i += 2) {
        if (line[c.byte - 1] == m_editing.pairs[i] && line[c.byte] == m_editing.pairs[i + 1]) {
            return true;
        }
    }
    return false;
}

std::string CodeEditor::blockPairs() const {
    std::string out; // 여는 · 닫는 글자가 다른 짝만 (괄호) — 따옴표 사이 Enter 는 보통 줄바꿈
    for (usize i = 0; i + 1 < m_editing.pairs.size(); i += 2) {
        if (m_editing.pairs[i] != m_editing.pairs[i + 1]) {
            out += m_editing.pairs[i];
            out += m_editing.pairs[i + 1];
        }
    }
    return out;
}

void CodeEditor::lineOp(bool down, bool duplicate) {
    // 옮길 줄 · 이웃 줄을 숨긴 (또는 거기서 시작하는) 접힘은 편다 — 접은 줄째 옮기기는 [계획]
    const CodeSelection sel = m_buffer.selection();
    const usize from = sel.begin().line > 0 ? sel.begin().line - 1 : 0;
    const usize to = std::min(sel.end().line + 1, m_buffer.lineCount() - 1);
    for (usize l = from; l <= to && !m_folded.empty(); ++l) {
        (void)unfoldAt(l);
    }
    if (duplicate) {
        m_buffer.duplicateLines(down);
    } else if (!m_buffer.moveLines(down)) {
        return;
    }
    edited();
}

void CodeEditor::edited() {
    m_wantX.reset();
    revealCaret();
    if (m_changed) {
        m_changed();
    }
}

void CodeEditor::moved() {
    m_wantX.reset();
    revealCaret();
}

void CodeEditor::moveVertical(long lines, bool extend) {
    const CodePos c = m_buffer.selection().caret;
    if (!m_wantX) {
        m_wantX = xOf(c);
    }
    // 행 (보이는 줄) 으로 옮긴다 — 접힌 줄은 건너뛴다
    const long rows = static_cast<long>(rowCount());
    const long from = static_cast<long>(rowOf(c.line));
    const long target = std::clamp(from + lines, 0L, rows - 1);
    const usize line = lineAtRow(static_cast<usize>(target));
    CodePos p{line, 0};
    if (lines < 0 && target == 0 && from + lines < 0) {
        p = {0, 0}; // 첫 줄 위 = 문서 처음
    } else if (lines > 0 && from + lines >= rows) {
        const usize last = m_buffer.lineCount() - 1;
        p = {last, m_buffer.line(last).size()}; // 끝 줄 아래 = 문서 끝
    } else if (m_host != nullptr) {
        p.byte = uihost::caretFromX(m_host->text(), m_buffer.line(line), m_em, *m_wantX);
    } else {
        p.byte = static_cast<usize>(std::round(*m_wantX / (m_em * 0.55)));
    }
    const std::optional<double> keep = m_wantX;
    m_buffer.moveTo(p, extend);
    revealCaret();
    m_wantX = keep;
}

void CodeEditor::openInput(CodePos anchor, std::string initial, std::string label, InputDone done) {
    finishInput(std::nullopt); // 앞 칸은 취소
    m_inputAnchor = m_buffer.clamp(anchor);
    m_inputText = std::move(initial);
    m_inputLabel = std::move(label);
    m_inputAll = !m_inputText.empty();
    m_inputDone = std::move(done);
}

void CodeEditor::cancelInput() {
    finishInput(std::nullopt);
}

void CodeEditor::finishInput(std::optional<std::string> text) {
    if (!m_inputDone) {
        return;
    }
    InputDone done = std::move(m_inputDone); // 콜백이 다시 열 수 있다 — 먼저 비운다
    m_inputDone = nullptr;
    m_inputRect.reset();
    done(std::move(text));
}

bool CodeEditor::inputKey(const gui::KeyEvent& k) {
    const bool primary = has(k.chord.modifiers, gui::KeyModifiers::control) || has(k.chord.modifiers, gui::KeyModifiers::meta);
    switch (k.chord.key) {
    case gui::enter_key:
        finishInput(m_inputText);
        return true;
    case gui::escape_key:
        finishInput(std::nullopt);
        return true;
    case gui::backspace_key:
        if (m_inputAll) {
            m_inputText.clear();
        } else if (!m_inputText.empty()) {
            usize cut = m_inputText.size() - 1; // 글자 하나 (UTF-8 이어지는 바이트를 건너)
            while (cut > 0 && (static_cast<unsigned char>(m_inputText[cut]) & 0xC0) == 0x80) {
                --cut;
            }
            m_inputText.resize(cut);
        }
        m_inputAll = false;
        return true;
    case gui::left_key:
    case gui::right_key:
    case gui::home_key:
    case gui::end_key:
        m_inputAll = false; // 캐럿은 끝에 (한 줄 이름 칸 — 가운데 고치기는 [계획])
        return true;
    default:
        if (primary && k.chord.key == 'A') {
            m_inputAll = true;
        }
        return true; // 열린 동안 다른 키는 먹는다 (문서 · 패널 단축키로 새지 않게)
    }
}

const std::vector<CodeRange>& CodeEditor::findMatches() const {
    if (m_matchesQuery != m_find.query || m_matchesCase != m_find.caseSensitive || m_matchesRevision != m_buffer.revision()) {
        m_matches = m_buffer.findAll(m_find.query, m_find.caseSensitive);
        m_matchesQuery = m_find.query;
        m_matchesCase = m_find.caseSensitive;
        m_matchesRevision = m_buffer.revision();
    }
    return m_matches;
}

std::optional<usize> CodeEditor::currentMatch() const {
    const CodeSelection& s = m_buffer.selection();
    if (s.empty() || s.begin().line != s.end().line) {
        return std::nullopt;
    }
    const std::vector<CodeRange>& m = findMatches();
    const CodeRange want{s.begin().line, s.begin().byte, s.end().byte};
    const auto it = std::ranges::lower_bound(m, want, [](const CodeRange& a, const CodeRange& b) {
        return a.line != b.line ? a.line < b.line : a.begin < b.begin;
    });
    if (it != m.end() && *it == want) {
        return static_cast<usize>(it - m.begin());
    }
    return std::nullopt;
}

void CodeEditor::openFind(bool replace) {
    cancelInput();
    const CodeSelection& s = m_buffer.selection();
    if (!s.empty() && s.begin().line == s.end().line) {
        m_find.query = m_buffer.selectedText(); // 고른 한 줄 글을 찾을 말로
    }
    m_find.open = true;
    m_find.replace = replace && !m_readOnly;
    m_find.field = m_find.replace && !m_find.query.empty() ? 1 : 0;
    m_find.all = {true, true};
    m_find.start = s.begin();
    m_find.note.clear();
}

void CodeEditor::findFrom(CodePos start) {
    const std::vector<CodeRange>& m = findMatches();
    if (m.empty()) {
        return;
    }
    auto it = std::ranges::find_if(m, [&](const CodeRange& r) { return CodePos{r.line, r.begin} >= start; });
    if (it == m.end()) {
        it = m.begin(); // 끝 — 처음으로
    }
    m_buffer.setSelection({{it->line, it->begin}, {it->line, it->end}});
    m_wantX.reset();
    revealCaret();
}

bool CodeEditor::findNext(bool backwards) {
    const std::vector<CodeRange>& m = findMatches();
    if (m.empty()) {
        return false;
    }
    const CodeSelection s = m_buffer.selection();
    const CodeRange* pick = nullptr;
    if (backwards) {
        for (auto it = m.rbegin(); it != m.rend(); ++it) {
            if (CodePos{it->line, it->begin} < s.begin()) {
                pick = &*it;
                break;
            }
        }
        pick = pick != nullptr ? pick : &m.back(); // 처음 — 끝으로
    } else {
        // 고른 것이 일치면 그 뒤부터 (아니면 캐럿부터)
        const CodePos from = currentMatch() ? s.end() : s.caret;
        for (const CodeRange& r : m) {
            if (CodePos{r.line, r.begin} >= from) { // 일치는 겹치지 않는다 — 지금 일치의 시작은 그 끝보다 앞이라 다시 고르지 않는다
                pick = &r;
                break;
            }
        }
        pick = pick != nullptr ? pick : &m.front();
    }
    m_buffer.setSelection({{pick->line, pick->begin}, {pick->line, pick->end}});
    m_wantX.reset();
    revealCaret();
    return true;
}

void CodeEditor::replaceCurrent() {
    if (m_readOnly) {
        return;
    }
    if (const std::optional<usize> cur = currentMatch()) {
        const CodeRange r = findMatches()[*cur];
        replace({r.line, r.begin}, {r.line, r.end}, m_find.replacement); // 한 단계 · Changed — 캐럿은 바꾼 글 끝
    }
    (void)findNext(false);
}

void CodeEditor::replaceAll() {
    if (m_readOnly) {
        return;
    }
    const std::vector<CodeRange> m = findMatches(); // 복사 — 바꾸면 캐시가 바뀐다
    const usize n = m_buffer.replaceRanges(m, m_find.replacement);
    m_find.note = n == 0 ? std::string("바꿀 곳이 없다") : std::format("{} 곳을 바꿨다", n);
    if (n > 0) {
        edited();
    }
}

bool CodeEditor::findKey(const gui::KeyEvent& k) {
    const gui::KeyModifiers mods = k.chord.modifiers;
    const bool shift = has(mods, gui::KeyModifiers::shift);
    const bool primary = has(mods, gui::KeyModifiers::control) || has(mods, gui::KeyModifiers::meta);
    const bool alt = has(mods, gui::KeyModifiers::alt);
    std::string& field = m_find.field == 0 ? m_find.query : m_find.replacement;
    switch (k.chord.key) {
    case gui::escape_key:
        m_find.open = false;
        return true;
    case gui::enter_key:
        if (primary && m_find.replace) {
            replaceAll();
        } else if (m_find.field == 1 && m_find.replace && !shift) {
            replaceCurrent();
        } else {
            (void)findNext(shift);
        }
        return true;
    case gui::up_key:
    case gui::down_key:
        (void)findNext(k.chord.key == gui::up_key);
        return true;
    case kTabKey:
        if (m_find.replace) {
            m_find.field ^= 1U;
            m_find.all[m_find.field] = true;
        }
        return true;
    case gui::backspace_key:
        if (m_find.all[m_find.field]) {
            field.clear();
        } else if (!field.empty()) {
            usize cut = field.size() - 1;
            while (cut > 0 && (static_cast<unsigned char>(field[cut]) & 0xC0) == 0x80) {
                --cut;
            }
            field.resize(cut);
        }
        m_find.all[m_find.field] = false;
        m_find.note.clear();
        return true;
    default:
        break;
    }
    if (k.chord.key == kF1Key + 2) { // F3
        (void)findNext(shift);
        return true;
    }
    if (primary && !alt && (k.chord.key == 'F' || k.chord.key == 'H')) {
        m_find.replace = k.chord.key == 'H' && !m_readOnly;
        m_find.field = m_find.replace && !m_find.query.empty() ? 1 : 0;
        m_find.all = {true, true};
        return true;
    }
    if (primary && k.chord.key == 'A') {
        m_find.all[m_find.field] = true;
        return true;
    }
    if (alt && k.chord.key == 'C') {
        m_find.caseSensitive = !m_find.caseSensitive;
        return true;
    }
    return true; // 열린 동안 다른 키는 줄이 먹는다
}

bool CodeEditor::onKey(const gui::KeyEvent& k) {
    if (inputOpen()) {
        return inputKey(k);
    }
    if (m_find.open) {
        return findKey(k);
    }
    if (k.chord.key == kF1Key + 2 && !m_find.query.empty()) { // F3 · Shift+F3 — 닫힌 뒤에도
        (void)findNext(has(k.chord.modifiers, gui::KeyModifiers::shift));
        return true;
    }
    if (m_popup && m_popupKeys && m_popupKeys(k)) {
        return true; // 떠 있는 목록이 먼저 (↑↓ · Enter · Esc …)
    }
    const gui::KeyModifiers mods = k.chord.modifiers;
    const bool shift = has(mods, gui::KeyModifiers::shift);
    const bool primary = has(mods, gui::KeyModifiers::control) || has(mods, gui::KeyModifiers::meta); // macOS = Cmd
    const bool alt = has(mods, gui::KeyModifiers::alt);
    const bool edit = !m_readOnly;
    switch (k.chord.key) {
    case gui::left_key:
        m_buffer.forEachSelection([&] { m_buffer.moveLeft(shift, primary || alt); });
        moved();
        return true;
    case gui::right_key:
        m_buffer.forEachSelection([&] { m_buffer.moveRight(shift, primary || alt); });
        moved();
        return true;
    case gui::up_key:
    case gui::down_key:
        if (primary && alt) { // Ctrl+Alt+↑↓ = 위 · 아래 줄에 커서 더하기 (ADR-0238)
            (void)addCaretVertical(k.chord.key == gui::down_key ? 1 : -1);
            return true;
        }
        if (alt && !primary) { // Alt+↑↓ = 줄 옮기기, Shift+Alt+↑↓ = 줄 한 벌 더 (ADR-0233)
            if (edit) {
                lineOp(k.chord.key == gui::down_key, shift);
            }
            return true;
        }
        if (m_buffer.multi()) { // 커서마다 (x 는 저마다)
            m_buffer.forEachSelection([&] {
                m_wantX.reset();
                moveVertical(k.chord.key == gui::down_key ? 1 : -1, shift);
            });
            m_wantX.reset();
            revealCaret();
            return true;
        }
        moveVertical(k.chord.key == gui::down_key ? 1 : -1, shift);
        return true;
    case kPageUpKey:
        m_buffer.clearExtraSelections();
        moveVertical(-static_cast<long>(visibleLineCount()), shift);
        return true;
    case kPageDownKey:
        m_buffer.clearExtraSelections();
        moveVertical(static_cast<long>(visibleLineCount()), shift);
        return true;
    case gui::home_key:
        m_buffer.forEachSelection([&] { primary ? m_buffer.moveDocStart(shift) : m_buffer.moveHome(shift); });
        moved();
        return true;
    case gui::end_key:
        m_buffer.forEachSelection([&] { primary ? m_buffer.moveDocEnd(shift) : m_buffer.moveEnd(shift); });
        moved();
        return true;
    case gui::escape_key:
        if (m_buffer.multi() && mods == gui::KeyModifiers::none) { // Esc = 커서 하나로 (그 밖에는 화면의 것)
            m_buffer.clearExtraSelections();
            return true;
        }
        break;
    case gui::backspace_key:
        if (edit) {
            if (!primary && !alt && !m_buffer.multi() && autoClosedAtCaret() && erasesPair()) {
                // 자동으로 닫은 짝 사이 — 둘 다 지운다 (그 뒤의 기억은 두 글자만큼 당긴다)
                const CodePos c = m_buffer.selection().caret;
                std::erase(m_autoClosed, c);
                for (CodePos& p : m_autoClosed) {
                    if (p.line == c.line && p.byte > c.byte) {
                        p.byte -= 2;
                    }
                }
                (void)m_buffer.erasePair();
                m_autoRevision = m_buffer.revision();
            } else {
                m_buffer.eraseBack(primary || alt);
            }
            edited();
        }
        return true;
    case gui::delete_key:
        if (edit) {
            m_buffer.eraseForward(primary || alt);
            edited();
        }
        return true;
    case gui::enter_key:
        if (primary || alt) {
            return false; // Ctrl+Enter 같은 조합은 화면의 것 (실행 · 적용)
        }
        if (edit) {
            m_buffer.newline(blockPairs());
            edited();
        }
        return true;
    case kTabKey:
        if (primary || alt) {
            return false; // Ctrl+Tab = 탭 바꾸기 (작업 공간)
        }
        if (edit) {
            shift ? m_buffer.unindent() : m_buffer.indent();
            edited();
        }
        return true;
    default:
        break;
    }
    if (primary && !alt) {
        switch (k.chord.key) {
        case 'A':
            m_buffer.selectAll();
            m_wantX.reset();
            return true;
        case 'D': // 다음 같은 글을 커서로 더한다 (ADR-0238)
            if (shift) {
                return false;
            }
            if (m_buffer.addNextOccurrence()) {
                m_wantX.reset();
                revealCaret();
            }
            return true;
        case 'L': // Ctrl+Shift+L — 모든 같은 글
            if (!shift) {
                return false;
            }
            if (m_buffer.selectAllOccurrences() > 0) {
                m_wantX.reset();
                revealCaret();
            }
            return true;
        case 'F':
        case 'H':
            if (has(mods, gui::KeyModifiers::shift)) {
                return false; // Ctrl+Shift+F · H = 여러 파일 (소비자 — ADR-0213)
            }
            openFind(k.chord.key == 'H');
            return true;
        case 0xDB: // Ctrl+Shift+[ — 접기 (uihost::toGuiKey: LeftBracket = VK_OEM_4)
            (void)foldAt(m_buffer.selection().caret.line);
            return true;
        case 0xDD: // Ctrl+Shift+] — 펴기
            (void)unfoldAt(m_buffer.selection().caret.line);
            return true;
        case kSlashKey: // Ctrl+/ — 줄 주석 (ADR-0233). 언어에 줄 주석이 없으면 화면의 것
            if (m_editing.lineComment.empty() || shift) {
                return false;
            }
            if (edit && m_buffer.toggleLineComment(m_editing.lineComment)) {
                edited();
            }
            return true;
        case 'C':
        case 'X': {
            // 여러 커서 — 빈 것이 아닌 선택들을 문서 차례로 줄로 잇는다 (ADR-0238)
            std::string copied;
            usize parts = 0;
            for (const CodeSelection& s : m_buffer.selections()) {
                if (!s.empty()) {
                    copied += (parts++ > 0 ? "\n" : "") + m_buffer.textIn(s.begin(), s.end());
                }
            }
            if (parts == 0) {
                return true;
            }
            const gui::TextEditCallbacks cb = m_host->editCallbacks({});
            if (cb.write_clipboard) {
                (void)cb.write_clipboard(copied);
            }
            if (k.chord.key == 'X' && edit) {
                m_buffer.eraseBack();
                edited();
            }
            return true;
        }
        case 'V': {
            const gui::TextEditCallbacks cb = m_host->editCallbacks({});
            if (edit && cb.read_clipboard) {
                if (auto r = cb.read_clipboard(); r && !r->empty()) {
                    m_buffer.insertEach(*r);
                    edited();
                }
            }
            return true;
        }
        case 'Z':
            if (edit && (shift ? m_buffer.redo() : m_buffer.undo())) {
                edited();
            }
            return true;
        case 'Y':
            if (edit && !shift && m_buffer.redo()) {
                edited();
            }
            return true;
        default:
            return false; // 다른 Ctrl 조합 — 화면 (저장 · 찾기 …)
        }
    }
    if (alt || k.chord.key == gui::escape_key || (k.chord.key >= kF1Key && k.chord.key <= kF24Key)) {
        return false;
    }
    // 글자 키 (확정 글자는 글자 대상으로 따로 온다) — 패널 단축키로 새지 않게 여기서 먹는다
    return true;
}

gui::EventReply CodeEditor::onEvent(const gui::RoutedEvent& ev) {
    if (ev.phase != gui::EventPhase::target) {
        return {};
    }
    if (const auto* k = std::get_if<gui::KeyEvent>(&ev.input)) {
        if (k->action != gui::KeyAction::down) {
            return {};
        }
        if (onKey(*k)) {
            return {true, true};
        }
        if (m_keys && m_keys(*k)) {
            return {true, true};
        }
        return {};
    }
    const auto* p = std::get_if<gui::PointerEvent>(&ev.input);
    if (p == nullptr) {
        return {};
    }
    const double lx = p->x - m_bounds.x;
    const double ly = p->y - m_bounds.y;
    switch (p->action) {
    case gui::PointerAction::down: {
        if (p->button != gui::PointerButton::primary) {
            return {};
        }
        (void)m_host->input().setFocus(m_handle);
        if (m_find.open) {
            if (const auto r = m_findRect; r && lx >= r->x && lx < r->x + r->width && ly >= r->y && ly < r->y + r->height) {
                return {true, true}; // 줄 안 — 그대로
            }
            m_find.open = false; // 줄 밖 — 닫고 보통 누르기로
        }
        if (inputOpen()) {
            const auto r = m_inputRect;
            if (r && lx >= r->x && lx < r->x + r->width && ly >= r->y && ly < r->y + r->height) {
                return {true, true}; // 칸 안 — 그대로
            }
            finishInput(std::nullopt); // 바깥을 눌렀다 — 취소하고 보통 누르기로
        }
        if (const auto r = popupRect(); r && lx >= r->x && lx < r->x + r->width && ly >= r->y && ly < r->y + r->height) {
            const auto row = static_cast<usize>(std::max(0.0, std::floor((ly - r->y - 2) / lineHeight())));
            const usize index = popupFirst() + std::min(row, kPopupRows - 1);
            if (m_popupPick && index < m_popup->labels.size()) {
                m_popupPick(index);
            }
            return {true, true};
        }
        if (lx < gutterWidth()) { // 줄 번호 칸 = 그 줄 고르기 (왼쪽 끝 = 중단점, 오른쪽 끝 ▾ / ▸ = 접기 · 펴기)
            const CodePos at = posAt(textLeft(), ly);
            if (lx < kBreakW && m_breakpointToggle && static_cast<usize>(std::max(0.0, std::floor((ly + m_scrollY) / lineHeight()))) < rowCount()) {
                m_breakpointToggle(at.line);
                return {true, true};
            }
            if (lx >= gutterWidth() - kFoldW && (folded(at.line) || foldable(at.line))) {
                folded(at.line) ? (void)unfoldAt(at.line) : (void)foldAt(at.line);
                return {true, true};
            }
            m_buffer.setSelection({{at.line, 0}, at.line + 1 < m_buffer.lineCount() ? CodePos{at.line + 1, 0}
                                                                                   : CodePos{at.line, m_buffer.line(at.line).size()}});
            m_wantX.reset();
            return {true, true};
        }
        if (has(p->modifiers, gui::KeyModifiers::alt)) { // Alt+누르기 = 커서 더하기 (ADR-0238)
            const CodePos at = posAt(lx, ly);
            m_buffer.addSelection({at, at});
            m_wantX.reset();
            return {true, true};
        }
        m_buffer.moveTo(posAt(lx, ly), has(p->modifiers, gui::KeyModifiers::shift));
        m_wantX.reset();
        (void)m_host->input().capturePointer(p->pointer, m_handle);
        m_dragging = true;
        return {true, true};
    }
    case gui::PointerAction::move:
        if (m_dragging) {
            m_buffer.moveTo(posAt(lx, ly), true);
            revealCaret(); // 칸 밖으로 끌면 따라 스크롤
            return {true, true};
        }
        {
            // hover — 글 위일 때만 (줄 번호 칸 · 줄 끝 너머 · 문서 끝 아래는 아니다)
            m_hoverPos.reset();
            const double row = std::floor((ly + m_scrollY) / lineHeight());
            if (lx >= gutterWidth() && row >= 0.0 && static_cast<usize>(row) < rowCount()) {
                const CodePos at = posAt(lx, ly);
                const double x = lx - textLeft() + m_scrollX;
                if (x <= xOf({at.line, m_buffer.line(at.line).size()}) + m_em * 0.3) {
                    m_hoverPos = at;
                }
            }
        }
        return {};
    case gui::PointerAction::up:
        if (m_dragging) {
            m_dragging = false;
            (void)m_host->input().releasePointer(p->pointer);
            return {true, true};
        }
        return {};
    case gui::PointerAction::cancel:
        m_dragging = false;
        return {};
    }
    return {};
}

// ---- 그리기 ----

void CodeEditor::paint(const uihost::UiHost& host, const gui::LayoutBox& box, bool focused, const services::StudioColors& c,
                       uihost::PaintList& out) {
    m_bounds = box.bounds;
    clampScroll();
    if (host.pointerHit() != std::optional<gui::ComponentHandle>(m_handle)) {
        m_hoverPos.reset(); // 포인터가 편집기를 떠났다
    }
    const double w = box.bounds.width;
    const double h = box.bounds.height;
    const double lh = lineHeight();
    const double gutter = gutterWidth();
    const double left = textLeft() - m_scrollX;
    const double textY = (lh - m_em * 1.25) / 2;
    const auto measure = [&](std::string_view s) { return host.text().measure(s, m_em).width; };
    std::vector<gui::DrawCommand> d;
    d.push_back(gui::FillRect{{0, 0, w, h}, rc(c.background)});
    const usize firstRow = static_cast<usize>(std::max(0.0, std::floor(m_scrollY / lh)));
    const usize pastRow = std::min(rowCount(), firstRow + visibleLineCount() + 2);
    const CodeSelection sel = m_buffer.selection();
    const std::vector<CodeSelection> allSels = m_buffer.selections();
    m_linesPainted = pastRow > firstRow ? pastRow - firstRow : 0;
    for (usize row = firstRow; row < pastRow; ++row) {
        const usize i = lineAtRow(row);
        const double y = static_cast<double>(row) * lh - m_scrollY;
        const std::string_view line = m_buffer.line(i);
        if (folded(i)) { // 접힌 줄 — 글 뒤에 "⋯" 칸
            const double fx = left + measure(line) + m_em * 0.5;
            d.push_back(gui::FillRect{{fx, y + 3, measure("⋯") + 10, lh - 6}, rc(c.elevated)});
            d.push_back(gui::DrawText{{fx + 5, y + textY, measure("⋯") + m_em, m_em * 1.25}, 1, m_em, "⋯", rc(c.muted)});
        }
        if (m_currentLine == i) {
            d.push_back(gui::FillRect{{gutter, y, fit(w - gutter), lh}, rc(c.warning, 46)});
        } else if (i == sel.caret.line && sel.empty()) {
            d.push_back(gui::FillRect{{gutter, y, fit(w - gutter), lh}, rc(c.elevated)});
        }
        if (m_find.open && !m_find.query.empty()) {
            // 그 줄의 일치 (지금 고른 것은 선택이 칠한다)
            const std::vector<CodeRange>& all = findMatches();
            auto it = std::ranges::lower_bound(all, i, {}, &CodeRange::line);
            for (; it != all.end() && it->line == i; ++it) {
                const double x0 = measure(line.substr(0, it->begin));
                const double x1 = measure(line.substr(0, it->end));
                d.push_back(gui::FillRect{{left + x0, y + 1, fit(x1 - x0), lh - 2}, rc(c.warning, 70)});
            }
        }
        for (const CodeSelection& s : allSels) { // 주 선택 + 더한 것 (ADR-0238)
            const CodePos b = s.begin();
            const CodePos e = s.end();
            if (s.empty() || i < b.line || i > e.line) {
                continue;
            }
            const double x0 = i == b.line ? measure(line.substr(0, b.byte)) : 0.0;
            const double x1 = i == e.line ? measure(line.substr(0, e.byte)) : measure(line) + m_em * 0.4; // 줄 끝 = 줄바꿈 칸
            d.push_back(gui::FillRect{{left + x0, y, fit(x1 - x0), lh}, rc(c.accent, focused ? 90 : 50)});
        }
        m_spans.clear();
        if (m_highlighter != nullptr && !line.empty()) {
            m_highlighter->spans(m_buffer, i, m_spans);
        }
        if (m_spans.empty()) {
            if (!line.empty()) {
                d.push_back(gui::DrawText{{left, y + textY, measure(line) + m_em, m_em * 1.25}, 1, m_em, std::string(line), rc(c.text)});
            }
        } else {
            // 구간 사이의 빈 곳은 Text — 구간은 차례대로라고 믿지 않고 이어 붙인다
            usize at = 0;
            const auto draw = [&](usize b, usize e, CodeTokenKind kind) {
                if (e <= b) {
                    return;
                }
                const std::string_view part = line.substr(b, e - b);
                const double x = measure(line.substr(0, b));
                d.push_back(gui::DrawText{{left + x, y + textY, measure(part) + m_em, m_em * 1.25}, 1, m_em, std::string(part),
                                          rc(tokenColor(kind, c))});
            };
            for (const CodeSpan& s : m_spans) {
                const usize b = std::clamp(s.begin, at, line.size());
                const usize e = std::clamp(s.end, b, line.size());
                draw(at, b, CodeTokenKind::Text);
                draw(b, e, s.kind);
                at = e;
            }
            draw(at, line.size(), CodeTokenKind::Text);
        }
        for (const CodeMark& m : m_marks) {
            if (i < m.begin.line || i > m.end.line) {
                continue;
            }
            const usize b = i == m.begin.line ? std::min(m.begin.byte, line.size()) : 0;
            const usize e = i == m.end.line ? std::min(m.end.byte, line.size()) : line.size();
            const double x0 = measure(line.substr(0, b));
            const double x1 = e > b ? measure(line.substr(0, e)) : x0 + m_em * 0.6; // 빈 구간 (줄 끝 오류) 도 보이게
            const services::Rgba8 col = m.kind == CodeMark::Kind::Error ? c.error : m.kind == CodeMark::Kind::Warning ? c.warning : c.accent;
            d.push_back(gui::FillRect{{left + x0, y + lh - 3, fit(x1 - x0), 2}, rc(col)});
        }
    }
    if (focused) {
        for (const CodeSelection& s : allSels) { // 커서마다
            const gui::LayoutRect r = caretRectAt(s.caret);
            if (r.y + r.height > 0 && r.y < h && r.x >= gutter) {
                d.push_back(gui::FillRect{r, rc(c.text)});
            }
        }
    }
    // 줄 번호 칸은 글 위에 (가로 스크롤한 글이 칸 아래로 숨는다)
    d.push_back(gui::FillRect{{0, 0, gutter, h}, rc(c.surface)});
    d.push_back(gui::FillRect{{gutter - 1, 0, 1, h}, rc(c.border)});
    for (usize row = firstRow; row < pastRow; ++row) {
        const usize i = lineAtRow(row);
        const double y = static_cast<double>(row) * lh - m_scrollY;
        if (folded(i) || foldable(i)) { // 접기 표시 (줄 번호 칸 오른쪽 끝)
            d.push_back(gui::DrawText{{gutter - kFoldW + 1, y + textY, kFoldW, m_em * 1.25}, 1, m_em * 0.85, folded(i) ? "▸" : "▾",
                                      folded(i) ? rc(c.accent) : rc(c.muted)});
        }
        if (std::ranges::find(m_breakpoints, i) != m_breakpoints.end()) {
            d.push_back(gui::FillRect{{4, y + (lh - 8) / 2, 8, 8}, rc(c.error)});
        }
        if (m_currentLine == i) {
            d.push_back(gui::FillRect{{2, y + 2, 3, fit(lh - 4)}, rc(c.warning)});
        }
        const std::string num = std::format("{}", i + 1);
        const double nw = measure(num);
        d.push_back(gui::DrawText{{gutter - kGutterPad - kFoldW - nw, y + textY, nw + m_em, m_em * 1.25}, 1, m_em, num,
                                  i == sel.caret.line ? rc(c.text) : rc(c.muted)});
    }
    if (const auto r = popupRect()) {
        // 떠 있는 목록 — 테두리 · 바탕 · 고른 줄 · 이름 | 서명 (흐리게)
        d.push_back(gui::FillRect{{r->x - 1, r->y - 1, r->width + 2, r->height + 2}, rc(c.border)});
        d.push_back(gui::FillRect{*r, rc(c.elevated)});
        const usize popFirst = popupFirst();
        const usize popPast = std::min(m_popup->labels.size(), popFirst + kPopupRows);
        for (usize i = popFirst; i < popPast; ++i) {
            const double y = r->y + 2 + static_cast<double>(i - popFirst) * lh;
            if (i == m_popup->selected) {
                d.push_back(gui::FillRect{{r->x, y, r->width, lh}, rc(c.header)});
                d.push_back(gui::FillRect{{r->x, y, 2, lh}, rc(c.accent)});
            }
            const std::string& label = m_popup->labels[i];
            const double lw = measure(label);
            d.push_back(gui::DrawText{{r->x + 8, y + textY, lw + m_em, m_em * 1.25}, 1, m_em, label, rc(c.text)});
            if (i < m_popup->details.size() && !m_popup->details[i].empty()) {
                // 서명은 이름 뒤 남은 폭만큼 (넘치면 바이트 경계 앞에서 자르고 …)
                std::string detail = m_popup->details[i];
                const double room = r->width - lw - 32;
                while (detail.size() > 1 && measure(detail) > room) {
                    usize cut = detail.size() - 1;
                    while (cut > 0 && (static_cast<unsigned char>(detail[cut]) & 0xC0) == 0x80) {
                        --cut;
                    }
                    detail.resize(cut);
                }
                if (detail.size() < m_popup->details[i].size()) {
                    detail += "…";
                }
                if (room > m_em) {
                    d.push_back(gui::DrawText{{r->x + 8 + lw + 16, y + textY, room, m_em * 1.25}, 1, m_em * 0.92, detail, rc(c.muted)});
                }
            }
        }
    }
    m_findRect.reset();
    if (m_find.open) {
        // 찾기 줄 — 오른쪽 위: [찾기 칸] n / m · Aa, (바꾸기 칸), 안내 · 알림
        const double rowH = lh + 6;
        const double bw = std::min(400.0, std::max(160.0, w - gutter - 16));
        const double rows = m_find.replace ? 3 : 2;
        const double bh = rows * rowH + 6;
        const double bx = std::max(gutter + 4, w - bw - 8);
        const double by = 4;
        m_findRect = gui::LayoutRect{bx, by, bw, bh};
        d.push_back(gui::FillRect{{bx - 1, by - 1, bw + 2, bh + 2}, rc(c.border)});
        d.push_back(gui::FillRect{{bx, by, bw, bh}, rc(c.elevated)});
        const std::vector<CodeRange>& all = findMatches();
        const std::optional<usize> cur = currentMatch();
        const std::string count = m_find.query.empty() ? std::string()
                                  : all.empty()        ? std::string("없음")
                                  : cur                ? std::format("{} / {}", *cur + 1, all.size())
                                                       : std::format("? / {}", all.size());
        const double countW = measure("9999 / 9999") + 8;
        const double labelW = measure("바꾸기") + 10;
        const auto fieldRow = [&](double ry, const std::string& label, const std::string& text, usize index) {
            d.push_back(gui::DrawText{{bx + 6, ry + 3 + textY, labelW, m_em * 1.25}, 1, m_em * 0.92, label, rc(c.muted)});
            const double fx = bx + 6 + labelW;
            const double fw = fit(bw - 12 - labelW - (index == 0 ? countW + 28 : 0));
            const bool on = m_find.field == index;
            d.push_back(gui::FillRect{{fx, ry + 2, fw, lh + 2}, rc(c.background)});
            d.push_back(gui::FillRect{{fx, ry + lh + 3, fw, 1}, on ? rc(c.accent) : rc(c.border)});
            const double tw = measure(text);
            if (on && m_find.all[index] && !text.empty()) {
                d.push_back(gui::FillRect{{fx + 4, ry + 3, std::min(tw, fw - 8), lh}, rc(c.accent, 90)});
            }
            d.push_back(gui::DrawText{{fx + 4, ry + 3 + textY, fw - 8, m_em * 1.25}, 1, m_em, text, rc(c.text)});
            if (on && focused) {
                d.push_back(gui::FillRect{{fx + 4 + std::min(tw, fw - 8), ry + 4, 1.5, lh - 2}, rc(c.text)});
            }
            return fx + fw;
        };
        const double afterQuery = fieldRow(by + 3, "찾기", m_find.query, 0);
        d.push_back(gui::DrawText{{afterQuery + 6, by + 6 + textY, countW, m_em * 1.25}, 1, m_em * 0.92, count,
                                  all.empty() && !m_find.query.empty() ? rc(c.error) : rc(c.muted)});
        d.push_back(gui::DrawText{{afterQuery + 6 + countW, by + 6 + textY, 24, m_em * 1.25}, 1, m_em * 0.92, "Aa",
                                  m_find.caseSensitive ? rc(c.accent) : rc(c.muted)});
        if (m_find.replace) {
            (void)fieldRow(by + 3 + rowH, "바꾸기", m_find.replacement, 1);
        }
        const std::string hint = !m_find.note.empty() ? m_find.note
                                 : m_find.replace     ? std::string("Enter 바꾸고 다음 · Ctrl+Enter 모두 · Tab 칸 · Alt+C 대소문자 · Esc")
                                                      : std::string("Enter · ↓ 다음 · Shift+Enter · ↑ 이전 · Alt+C 대소문자 · Esc");
        d.push_back(gui::DrawText{{bx + 8, by + 3 + (rows - 1) * rowH + textY, bw - 16, m_em * 1.25}, 1, m_em * 0.85, hint,
                                  m_find.note.empty() ? rc(c.muted) : rc(c.success)});
    }
    m_inputRect.reset();
    if (inputOpen()) {
        // 떠 있는 입력 칸 — 그 글자 줄 아래 (모자라면 위), 안내 글 + 글 (모두 골랐으면 강조) + 끝 캐럿
        const double labelW = measure(m_inputLabel);
        const double textW = measure(m_inputText);
        const double iw = std::min(std::max(220.0, std::max(labelW, textW) + 32), std::max(120.0, w - 16));
        const double ih = 2 * lh + 10;
        double ix = textLeft() + xOf(m_inputAnchor) - m_scrollX;
        const double lineTop = topOf(m_inputAnchor.line);
        double iy = lineTop + lh + 2;
        if (iy + ih > h && lineTop - ih - 2 >= 0) {
            iy = lineTop - ih - 2;
        }
        ix = std::clamp(ix, 0.0, std::max(0.0, w - iw));
        m_inputRect = gui::LayoutRect{ix, iy, iw, ih};
        d.push_back(gui::FillRect{{ix - 1, iy - 1, iw + 2, ih + 2}, rc(c.accent)});
        d.push_back(gui::FillRect{{ix, iy, iw, ih}, rc(c.elevated)});
        d.push_back(gui::DrawText{{ix + 8, iy + 4 + textY, iw - 16, m_em * 1.25}, 1, m_em * 0.92, m_inputLabel, rc(c.muted)});
        const double fy = iy + 4 + lh;
        d.push_back(gui::FillRect{{ix + 6, fy, iw - 12, lh + 2}, rc(c.background)});
        if (m_inputAll && !m_inputText.empty()) {
            d.push_back(gui::FillRect{{ix + 8, fy + 1, textW, lh}, rc(c.accent, 90)});
        }
        d.push_back(gui::DrawText{{ix + 8, fy + 1 + textY, iw - 16, m_em * 1.25}, 1, m_em, m_inputText, rc(c.text)});
        if (focused) {
            d.push_back(gui::FillRect{{ix + 8 + textW, fy + 2, 1.5, lh - 2}, rc(c.text)});
        }
    }
    m_tipRect.reset();
    if (m_tip && !m_tip->lines.empty()) {
        // 떠 있는 설명 — 폭 (최대 480) 에 맞춰 낱말 단위로 감는다. 넘치는 낱말은 UTF-8 경계에서 자른다
        const double maxW = std::max(120.0, std::min(480.0, w - 16));
        const double pad = 8;
        struct Wrapped {
            std::string text;
            CodeTip::Line::Tone tone;
        };
        std::vector<Wrapped> wrapped;
        double widest = 0;
        for (const CodeTip::Line& line : m_tip->lines) {
            std::string_view rest = line.text;
            do {
                usize take = rest.size();
                if (measure(rest) > maxW - 2 * pad) {
                    // 가장 긴 앞부분 — 빈칸에서 끊는다 (없으면 글자 경계)
                    usize lo = 0;
                    for (usize i = 1; i <= rest.size(); ++i) {
                        if (i < rest.size() && (static_cast<unsigned char>(rest[i]) & 0xC0) == 0x80) {
                            continue;
                        }
                        if (measure(rest.substr(0, i)) > maxW - 2 * pad) {
                            break;
                        }
                        lo = i;
                    }
                    take = std::max<usize>(lo, 1);
                    const usize space = rest.substr(0, take).rfind(' ');
                    if (space != std::string_view::npos && space > 0 && take < rest.size()) {
                        take = space + 1;
                    }
                }
                std::string piece(rest.substr(0, take));
                while (!piece.empty() && piece.back() == ' ') {
                    piece.pop_back();
                }
                widest = std::max(widest, measure(piece));
                wrapped.push_back({std::move(piece), line.tone});
                rest.remove_prefix(take);
            } while (!rest.empty());
        }
        const double tw = std::min(maxW, widest + 2 * pad);
        const double th = static_cast<double>(wrapped.size()) * lh + 2 * 4;
        double tx = textLeft() + xOf(m_tip->anchor) - m_scrollX;
        const double lineTop = topOf(m_tip->anchor.line);
        double ty = m_tip->above ? lineTop - th - 2 : lineTop + lh + 2;
        if (m_tip->above && ty < 0) {
            ty = lineTop + lh + 2; // 위가 모자라면 아래
        } else if (!m_tip->above && ty + th > h && lineTop - th - 2 >= 0) {
            ty = lineTop - th - 2;
        }
        tx = std::clamp(tx, 0.0, std::max(0.0, w - tw));
        m_tipRect = gui::LayoutRect{tx, ty, tw, th};
        d.push_back(gui::FillRect{{tx - 1, ty - 1, tw + 2, th + 2}, rc(c.border)});
        d.push_back(gui::FillRect{{tx, ty, tw, th}, rc(c.elevated)});
        for (usize i = 0; i < wrapped.size(); ++i) {
            const Wrapped& l = wrapped[i];
            const services::Rgba8 col = l.tone == CodeTip::Line::Tone::Error     ? c.error
                                        : l.tone == CodeTip::Line::Tone::Warning ? c.warning
                                        : l.tone == CodeTip::Line::Tone::Muted   ? c.muted
                                                                                 : c.text;
            d.push_back(gui::DrawText{{tx + pad, ty + 4 + static_cast<double>(i) * lh + textY, tw - 2 * pad + m_em, m_em * 1.25}, 1, m_em,
                                      l.text, rc(col)});
        }
    }
    out.add(m_handle, std::move(d), true);
}

} // namespace sbx::editor::gui
