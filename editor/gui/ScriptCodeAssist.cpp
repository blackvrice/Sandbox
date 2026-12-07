#include "editor/gui/ScriptCodeAssist.hpp"

#include <algorithm>
#include <format>
#include <utility>

#include "foundation/text/TextPosition.hpp"

namespace sbx::editor::gui {

namespace {

constexpr gui::KeyCode kF2 = 0x71;
constexpr gui::KeyCode kF12 = 0x7B;
constexpr gui::KeyCode kPeriod = 0xBE; // uihost::toGuiKey (VK_OEM_PERIOD)
constexpr gui::KeyCode kTab = 0x09;

// 이름 글자 — 완성 · 이름 바꾸기와 같다 (ASCII 이름 · '$' · 비 ASCII 바이트)
bool nameChar(char c) noexcept {
    return static_cast<unsigned char>(c) >= 0x80 || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
           c == '_' || c == '$';
}

bool primary(gui::KeyModifiers m) noexcept { // Ctrl (macOS 는 Cmd 도)
    return m == gui::KeyModifiers::control || m == gui::KeyModifiers::meta;
}

std::string previewOf(std::string_view text, u32 line) {
    std::string preview(text::lineAt(text, line));
    const usize first = preview.find_first_not_of(" \t");
    return first == std::string::npos ? std::string() : preview.substr(first);
}

} // namespace

void ScriptCodeAssist::attach(CodeEditor& editor, Hooks hooks) {
    m_editor = &editor;
    m_hooks = std::move(hooks);
    m_editor->setPopupHandlers([this](const gui::KeyEvent& k) { return popupKeys(k); },
                               [this](usize index) {
                                   if (m_popupMode == PopupMode::QuickFix) {
                                       applyQuickFix(index);
                                       return;
                                   }
                                   if (!m_assist.completionOpen() || index >= m_assist.completionItems().size()) {
                                       return;
                                   }
                                   m_assist.moveSelection(static_cast<i32>(index) - static_cast<i32>(m_assist.selected()));
                                   acceptCompletion();
                               });
}

void ScriptCodeAssist::setEnabled(bool enabled) {
    if (m_enabled == enabled) {
        return;
    }
    m_enabled = enabled;
    reset();
}

void ScriptCodeAssist::reset() {
    m_assist.reset();
    m_textRevision.reset();
    m_completionWanted = false;
    m_navWanted = Nav::None;
    m_renameWanted.reset();
    m_hoverAt.reset();
    m_hoverWanted.reset();
    m_hoverForSignature = false;
    m_signatureParen.reset();
    m_signatureInfo.reset();
    m_fixes.clear();
    m_popupMode = PopupMode::None;
    if (m_editor != nullptr) {
        m_editor->setMarks({});
        m_editor->setPopup(std::nullopt);
        m_editor->setTip(std::nullopt);
    }
}

const std::string& ScriptCodeAssist::text() {
    const u64 rev = m_editor->buffer().revision();
    if (m_textRevision != rev) {
        m_text = m_editor->text();
        m_textRevision = rev;
    }
    return m_text;
}

CodePos ScriptCodeAssist::posOf(usize offset) {
    // 편집기 줄은 "\n" 으로 나뉘고 줄 끝 CR 은 없다 (CR 을 가리키면 줄 끝으로 — clamp)
    const std::string& t = text();
    offset = std::min(offset, t.size());
    usize line = 0;
    usize start = 0;
    for (usize i = 0; i < offset; ++i) {
        if (t[i] == '\n') {
            ++line;
            start = i + 1;
        }
    }
    return m_editor->buffer().clamp({line, offset - start});
}

usize ScriptCodeAssist::offsetOf(CodePos pos) {
    const std::string& t = text();
    usize start = 0;
    for (usize line = 0; line < pos.line; ++line) {
        const usize nl = t.find('\n', start);
        if (nl == std::string::npos) {
            return t.size();
        }
        start = nl + 1;
    }
    usize end = t.find('\n', start);
    end = end == std::string::npos ? t.size() : end;
    if (end > start && t[end - 1] == '\r') {
        --end;
    }
    return std::min(start + pos.byte, end);
}

void ScriptCodeAssist::moveTo(usize offset) {
    m_editor->buffer().moveTo(posOf(offset), false);
    m_editor->revealCaret();
}

void ScriptCodeAssist::say(std::string message) const {
    if (m_hooks.message) {
        m_hooks.message(std::move(message));
    }
}

void ScriptCodeAssist::changed() {
    if (!m_enabled) {
        return;
    }
    m_assist.edited(m_now); // 입력이 멈추면 다시 검사 (밑줄은 그때까지 옛 자리)
    if (m_popupMode == PopupMode::QuickFix) {
        m_fixes.clear(); // 고쳤다 — 빠른 수정 자리가 어긋난다
    }
    // 한 묶음으로 온 글자 (붙여 친 IME · 빠른 입력) 는 마지막 글자로 본다
    const char last = m_editor->lastTyped().empty() ? '\0' : m_editor->lastTyped().back();
    if (last == '(') {
        const usize caret = caretOffset();
        const usize paren = caret > 0 ? caret - 1 : 0;
        const std::string& t = text();
        closeSignature();
        if (paren > 0 && paren < t.size() && t[paren] == '(' && nameChar(t[paren - 1])) {
            m_signatureParen = paren;
            m_signatureLine = m_editor->buffer().selection().caret.line;
            m_hoverWanted = paren - 1;
            m_hoverForSignature = true;
        }
    } else if (last == ')') {
        closeSignature();
    }
    if (last == '.' && writable()) {
        m_completionWanted = true; // 멤버 완성
    } else if (m_assist.completionOpen() && m_assist.refreshCompletion(text(), caretOffset())) {
        m_completionWanted = true; // 접두가 처음보다 짧다 — 다시 묻는다
    }
    updatePopup();
}

bool ScriptCodeAssist::key(const gui::KeyEvent& k) {
    if (!m_enabled || k.action != gui::KeyAction::down) {
        return false;
    }
    const gui::KeyModifiers m = k.chord.modifiers;
    const auto act = [this](Action a) {
        request(a);
        return true;
    };
    if (primary(m) && k.chord.key == gui::space_key) {
        return act(Action::Complete);
    }
    if (k.chord.key == kF12 && m == gui::KeyModifiers::none) {
        return act(Action::Definition);
    }
    if (k.chord.key == kF12 && m == gui::KeyModifiers::shift) {
        return act(Action::References);
    }
    if (primary(m) && k.chord.key == kPeriod) {
        return act(Action::QuickFix);
    }
    if (k.chord.key == kF2 && m == gui::KeyModifiers::none) {
        return act(Action::Rename);
    }
    if (k.chord.key == gui::escape_key && m == gui::KeyModifiers::none && m_signatureParen) {
        closeSignature(); // 서명만 닫는다 (완성 목록이 열려 있으면 그쪽이 먼저 받는다)
        m_editor->setTip(std::nullopt);
        return true;
    }
    return false;
}

void ScriptCodeAssist::request(Action action) {
    if (!m_enabled || m_editor == nullptr) {
        return;
    }
    const auto nav = [this](Nav n) {
        m_navWanted = n;
        m_navAt = caretOffset();
    };
    switch (action) {
    case Action::Complete:
        m_completionWanted = writable(); // 읽기 전용이면 넣을 곳이 없다
        return;
    case Action::Definition:
        nav(Nav::Definition);
        return;
    case Action::References:
        nav(Nav::References);
        return;
    case Action::QuickFix:
        if (writable()) {
            nav(Nav::QuickFix);
        } else {
            say("Ctrl+. — 읽기 전용 문서는 고치지 않는다");
        }
        return;
    case Action::Rename:
        startRename();
        return;
    }
}

bool ScriptCodeAssist::frame(f64 now, bool focused) {
    m_now = now;
    if (!m_enabled || m_editor == nullptr) {
        return false;
    }
    if (m_renameWanted) {
        const std::string name = std::move(*m_renameWanted);
        m_renameWanted.reset();
        rename(m_renameOffset, name);
    }
    if (m_navWanted != Nav::None) {
        const Nav n = m_navWanted;
        m_navWanted = Nav::None;
        runNav(n);
    }
    if (m_completionWanted) {
        m_completionWanted = false;
        if (const std::optional<ScriptWorkspace> ws = m_hooks.workspace ? m_hooks.workspace(text()) : std::nullopt) {
            m_fixes.clear();
            m_assist.openCompletion(*ws, caretOffset());
        }
        updatePopup();
    }
    // 완성이 열린 동안 — 편집기가 포커스를 잃으면 닫고, 아니면 글 · 커서로 다시 거른다
    if (m_assist.completionOpen()) {
        if (!focused) {
            m_assist.closeCompletion();
        } else if (m_assist.refreshCompletion(text(), caretOffset())) {
            if (const std::optional<ScriptWorkspace> ws = m_hooks.workspace ? m_hooks.workspace(text()) : std::nullopt) {
                m_assist.openCompletion(*ws, caretOffset());
            }
        }
        updatePopup();
    }
    updateTip(focused);
    if (m_hoverWanted) {
        answerHover();
        updateTip(focused);
    }
    if (!m_assist.analysisDue(now)) {
        return false;
    }
    const u64 version = m_assist.version();
    std::vector<ScriptMark> marks;
    if (const std::optional<ScriptWorkspace> ws = m_hooks.workspace ? m_hooks.workspace(text()) : std::nullopt) {
        marks = analyzeScript(*ws);
        ++m_analyses;
    }
    if (m_assist.analyzed(version, std::move(marks))) {
        showMarks();
        return true;
    }
    return false;
}

void ScriptCodeAssist::showMarks() {
    std::vector<CodeMark> out;
    for (const ScriptMark& m : m_assist.marks()) {
        out.push_back({m.error ? CodeMark::Kind::Error : CodeMark::Kind::Warning, posOf(m.begin), posOf(m.end)});
    }
    m_editor->setMarks(std::move(out));
}

void ScriptCodeAssist::runNav(Nav nav) {
    const usize at = m_navAt.value_or(caretOffset());
    const std::optional<ScriptWorkspace> ws = m_hooks.workspace ? m_hooks.workspace(text()) : std::nullopt;
    if (!ws) {
        say("이 파일은 팩의 스크립트가 아니어서 (팩을 읽지 못했다) 색인을 쓸 수 없다");
        return;
    }
    switch (nav) {
    case Nav::Definition: {
        const std::optional<script::SourceRange> def = script::findDefinition(ws->query(at));
        if (!def) {
            say("F12 — 정의를 찾지 못했다 (이름 위에서)");
        } else if (def->file == ws->file) {
            moveTo(def->begin);
        } else if (m_hooks.navigate) {
            m_hooks.navigate(*ws, def->file, def->begin);
        }
        return;
    }
    case Nav::References: {
        std::string of;
        std::vector<ScriptRefLine> refs;
        for (const script::SourceRange& r : script::findReferences(ws->query(at))) {
            const std::string& fileText = ws->files[r.file].text;
            if (of.empty()) {
                of = fileText.substr(r.begin, r.end - r.begin);
            }
            const u32 line = text::lineColAt(fileText, r.begin).line;
            refs.push_back({r.file, ws->files[r.file].path, r.begin, line, previewOf(fileText, line)});
        }
        if (refs.empty()) {
            say("Shift+F12 — 참조를 찾지 못했다 (이름 위에서)");
        }
        if (m_hooks.references) {
            m_hooks.references(std::move(of), std::move(refs));
        }
        return;
    }
    case Nav::QuickFix: {
        std::vector<script::QuickFix> fixes = script::quickFixes(ws->query(at));
        std::erase_if(fixes, [&](const script::QuickFix& f) { // 이 파일만 고치는 것 (콘텐츠 패널과 같다)
            return std::ranges::any_of(f.edits, [&](const script::FileEdit& e) { return e.file != ws->file; });
        });
        m_fixes = std::move(fixes);
        m_fixSelected = 0;
        if (m_fixes.empty()) {
            say("Ctrl+. — 이 자리에는 빠른 수정이 없다");
            return;
        }
        m_assist.closeCompletion();
        m_popupMode = PopupMode::QuickFix;
        updatePopup();
        return;
    }
    case Nav::None:
        return;
    }
}

void ScriptCodeAssist::answerHover() {
    const usize at = *m_hoverWanted;
    std::optional<script::HoverInfo> info;
    std::string t = text();
    if (m_hoverForSignature) {
        // 치는 중인 호출은 아직 닫히지 않았다 — 캐럿에 ')' 를 넣은 글로 묻는다 (물은 자리는 '(' 앞이라 같다). 자동으로 닫은 ')' 가 이미
        // 캐럿 뒤에 있으면 (ADR-0233) 넣지 않는다
        if (const usize c = std::min(caretOffset(), t.size()); c >= t.size() || t[c] != ')') {
            t.insert(c, ")");
        }
    }
    if (const std::optional<ScriptWorkspace> ws = m_hooks.workspace ? m_hooks.workspace(t) : std::nullopt) {
        info = script::hover(ws->query(at));
    }
    m_hoverWanted.reset();
    if (m_hoverForSignature) {
        m_hoverForSignature = false;
        if (!info) {
            closeSignature(); // 이름이 아니다 — 서명 없음
        } else {
            m_signatureInfo = std::move(info);
        }
        return;
    }
    m_assist.storeHover(at, std::move(info));
}

void ScriptCodeAssist::closeSignature() {
    m_signatureParen.reset();
    m_signatureInfo.reset();
    if (m_hoverForSignature) {
        m_hoverWanted.reset();
        m_hoverForSignature = false;
    }
}

void ScriptCodeAssist::updateTip(bool focused) {
    using Tone = CodeTip::Line::Tone;
    // 서명 — 캐럿이 같은 줄 · '(' 뒤에 있는 동안 (편집기가 포커스를 잃으면 닫는다)
    if (m_signatureParen) {
        const CodePos caret = m_editor->buffer().selection().caret;
        if (!focused || caret.line != m_signatureLine || caretOffset() <= *m_signatureParen) {
            closeSignature();
        }
    }
    if (m_signatureParen && m_signatureInfo) {
        CodeTip tip;
        tip.anchor = posOf(*m_signatureParen);
        tip.above = true;
        tip.lines.push_back({m_signatureInfo->title, Tone::Text});
        if (!m_signatureInfo->doc.empty()) {
            tip.lines.push_back({m_signatureInfo->doc, Tone::Muted});
        }
        m_editor->setTip(std::move(tip));
        return;
    }
    // hover — 글 위에 멈춘 마우스 (목록이 열린 동안은 없다)
    const std::optional<CodePos> at = m_editor->hoverPos();
    if (!at || m_popupMode != PopupMode::None) {
        m_hoverAt.reset();
        m_editor->setTip(std::nullopt);
        return;
    }
    if (at != m_hoverAt) {
        m_hoverAt = at;
        m_hoverSince = m_now;
        m_editor->setTip(std::nullopt);
        return;
    }
    if (m_now - m_hoverSince < kHoverDelay) {
        return;
    }
    const usize offset = offsetOf(*at);
    const ScriptMark* mark = m_assist.marksStale() ? nullptr : m_assist.markAt(offset);
    const std::optional<script::HoverInfo>* info = m_assist.cachedHover(offset);
    if (info == nullptr && !m_hoverWanted) {
        m_hoverWanted = offset; // 이 frame 에 묻는다 (frame 이 answerHover)
        m_hoverForSignature = false;
    }
    CodeTip tip;
    tip.anchor = *at;
    if (mark != nullptr) {
        std::string_view t = mark->text;
        while (!t.empty()) {
            const usize nl = t.find('\n');
            tip.lines.push_back({std::string(t.substr(0, nl)), mark->error ? Tone::Error : Tone::Warning});
            t = nl == std::string_view::npos ? std::string_view() : t.substr(nl + 1);
        }
    }
    if (info != nullptr && info->has_value()) {
        tip.lines.push_back({(*info)->title, Tone::Text});
        if (!(*info)->doc.empty()) {
            tip.lines.push_back({(*info)->doc, Tone::Muted});
        }
    }
    if (tip.lines.empty()) {
        m_editor->setTip(std::nullopt);
    } else {
        m_editor->setTip(std::move(tip));
    }
}

void ScriptCodeAssist::updatePopup() {
    if (m_popupMode == PopupMode::QuickFix) {
        if (!m_fixes.empty()) {
            CodePopup p; // 빠른 수정 — 캐럿 자리에
            p.anchor = m_editor->buffer().selection().caret;
            for (const script::QuickFix& f : m_fixes) {
                p.labels.push_back(f.title);
                p.details.emplace_back();
            }
            p.selected = std::min(m_fixSelected, m_fixes.size() - 1);
            m_editor->setPopup(std::move(p));
            return;
        }
        m_popupMode = PopupMode::None;
    }
    if (!m_assist.completionOpen() || m_assist.completionItems().empty()) {
        m_popupMode = PopupMode::None;
        m_editor->setPopup(std::nullopt);
        return;
    }
    m_popupMode = PopupMode::Completion;
    CodePopup p;
    p.anchor = posOf(m_assist.completionAnchor());
    for (const script::CompletionItem& c : m_assist.completionItems()) {
        p.labels.push_back(c.label);
        p.details.push_back(c.detail);
    }
    p.selected = m_assist.selected();
    m_editor->setPopup(std::move(p));
}

void ScriptCodeAssist::acceptCompletion() {
    if (const std::optional<TextReplace> r = m_assist.acceptCompletion(text(), caretOffset())) {
        const CodePos b = posOf(r->begin);
        const CodePos e = posOf(r->end);
        m_editor->replace(b, e, r->text); // 편집기 Changed → changed()
    }
    updatePopup();
}

bool ScriptCodeAssist::popupKeys(const gui::KeyEvent& k) {
    if (k.action != gui::KeyAction::down) {
        return false;
    }
    if (m_popupMode == PopupMode::QuickFix && k.chord.modifiers == gui::KeyModifiers::none) {
        switch (k.chord.key) {
        case gui::up_key:
        case gui::down_key: // 끝에서 돌아간다 (완성과 같다)
            m_fixSelected = (m_fixSelected + (k.chord.key == gui::up_key ? m_fixes.size() - 1 : 1)) % m_fixes.size();
            updatePopup();
            return true;
        case gui::enter_key:
        case kTab:
            applyQuickFix(m_fixSelected);
            return true;
        case gui::escape_key:
            m_fixes.clear();
            updatePopup();
            return true;
        default:
            m_fixes.clear(); // 다른 키 — 목록을 닫고 편집기로
            updatePopup();
            return false;
        }
    }
    if (!m_assist.completionOpen() || k.chord.modifiers != gui::KeyModifiers::none) {
        return false;
    }
    switch (k.chord.key) {
    case gui::up_key:
    case gui::down_key:
        m_assist.moveSelection(k.chord.key == gui::up_key ? -1 : 1);
        updatePopup();
        return true;
    case gui::enter_key:
    case kTab:
        acceptCompletion();
        return true;
    case gui::escape_key:
        m_assist.closeCompletion();
        updatePopup();
        return true;
    default:
        return false; // 글자 · 지우기는 편집기로 — 고친 뒤 다시 거른다
    }
}

void ScriptCodeAssist::applyQuickFix(usize index) {
    if (index >= m_fixes.size()) {
        return;
    }
    // 이 파일의 편집만 (runNav 가 거른다) — 뒤에서부터 넣어 앞 자리가 그대로이게
    std::vector<script::FileEdit> edits = m_fixes[index].edits;
    std::ranges::sort(edits, [](const script::FileEdit& a, const script::FileEdit& b) { return a.begin > b.begin; });
    m_fixes.clear();
    m_popupMode = PopupMode::None;
    m_editor->setPopup(std::nullopt);
    for (const script::FileEdit& e : edits) {
        if (e.begin <= e.end && e.end <= text().size()) {
            const CodePos b = posOf(e.begin);
            const CodePos en = posOf(e.end);
            m_editor->replace(b, en, e.text);
        }
    }
}

void ScriptCodeAssist::startRename() {
    if (!writable()) {
        say("F2 — 읽기 전용 문서는 이름을 바꾸지 않는다");
        return;
    }
    const std::string& t = text();
    const usize caret = caretOffset();
    usize b = caret;
    while (b > 0 && nameChar(t[b - 1])) {
        --b;
    }
    usize e = caret;
    while (e < t.size() && nameChar(t[e])) {
        ++e;
    }
    if (b == e) {
        say("F2 — 이름 위에서 (바꿀 이름에 캐럿을 두십시오)");
        return;
    }
    m_renameOffset = caret;
    const std::string old = t.substr(b, e - b);
    m_editor->openInput(posOf(b), old, "새 이름 — Enter 바꾸기 · Esc 그만", [this, old](std::optional<std::string> name) {
        if (name && !name->empty() && *name != old) {
            m_renameWanted = *name;
        }
    });
}

void ScriptCodeAssist::rename(usize offset, const std::string& newName) {
    const std::optional<ScriptWorkspace> ws = m_hooks.workspace ? m_hooks.workspace(text()) : std::nullopt;
    if (!ws) {
        say("이 파일은 팩의 스크립트가 아니어서 이름을 바꿀 수 없다");
        return;
    }
    const script::RenameResult r = script::renameSymbol(ws->query(offset), newName);
    if (!r.ok()) {
        say("F2 — " + r.error);
        return;
    }
    std::vector<script::FileEdit> here;
    std::map<usize, std::vector<script::FileEdit>> byFile;
    for (const script::FileEdit& e : r.edits) {
        if (e.file == ws->file) {
            here.push_back(e);
        } else {
            byFile[e.file].push_back(e);
        }
    }
    std::map<usize, std::string> others;
    for (auto& [file, edits] : byFile) {
        std::string t = ws->files[file].text; // 작업 공간의 글 = 저장 안 한 글 · 디스크
        std::ranges::sort(edits, [](const script::FileEdit& a, const script::FileEdit& b) { return a.begin > b.begin; });
        for (const script::FileEdit& e : edits) {
            t.replace(e.begin, e.end - e.begin, e.text);
        }
        others[file] = std::move(t);
    }
    if (!others.empty() && (!m_hooks.renameOthers || !m_hooks.renameOthers(*ws, others))) {
        return; // 다른 파일을 바꿀 수 없다 — 이 파일도 그대로 (반쯤 바꾼 이름을 남기지 않는다)
    }
    usize hereCount = 0;
    if (!here.empty()) {
        // 이 파일 — 걸친 구역 하나를 바꾼 글로 (한 되돌리기 단계). 캐럿은 바꾼 이름 자리로 옮겨 간다
        std::ranges::sort(here, [](const script::FileEdit& a, const script::FileEdit& b) { return a.begin < b.begin; });
        const usize rb = here.front().begin;
        usize re = rb;
        for (const script::FileEdit& e : here) {
            re = std::max(re, e.end);
        }
        const std::string& t = text();
        if (re <= t.size()) {
            std::string region = t.substr(rb, re - rb);
            for (auto it = here.rbegin(); it != here.rend(); ++it) {
                region.replace(it->begin - rb, it->end - it->begin, it->text);
            }
            // 캐럿 — 앞 편집만큼 밀리고, 바꾼 이름 안이면 새 이름 안의 같은 자리 (넘치면 끝)
            i64 delta = 0;
            std::optional<usize> inside;
            for (const script::FileEdit& e : here) {
                if (e.begin <= offset && offset <= e.end) {
                    inside = static_cast<usize>(static_cast<i64>(e.begin) + delta) + std::min(offset - e.begin, e.text.size());
                    break;
                }
                if (e.end > offset) {
                    break;
                }
                delta += static_cast<i64>(e.text.size()) - static_cast<i64>(e.end - e.begin);
            }
            const usize caret = inside ? *inside : static_cast<usize>(static_cast<i64>(offset) + delta);
            const CodePos b = posOf(rb);
            const CodePos e = posOf(re);
            m_editor->replace(b, e, region); // 편집기 Changed → changed()
            moveTo(caret);
            hereCount = here.size();
        }
    }
    say(std::format("'{}' 로 바꿨다 — 이 파일 {} 곳{}", newName, hereCount,
                    others.empty() ? std::string() : std::format(" · 다른 파일 {} 개 (저장하지 않은 채 열림)", others.size())));
}

} // namespace sbx::editor::gui
