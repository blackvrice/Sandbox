// 코드 편집 컨트롤 (UI-R5-01, ADR-0202) — CodeBuffer (줄 버퍼 · 그래핌 경계 · 되돌리기) 와 CodeEditor (GraphicsUI 컴포넌트 하나 —
// 키 · 확정 글자 · 누르기 · 끌기 · 클립보드 · 가상 그리기). 창 · GPU 없이 (헤드리스 UiHost + 어림 글자 측정).

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <format>
#include <span>
#include <string>
#include <vector>

#include "editor/gui/CodeBuffer.hpp"
#include "editor/gui/CodeEditor.hpp"
#include "editor/gui/GuiSyntaxHighlighter.hpp"
#include "editor/gui/SyntaxHighlighter.hpp"
#include "editor/services/SyntaxTokens.hpp"
#include <semantoryta/sbs/lang/Lexer.hpp>
#include "script/GenesyraScript.hpp"
#include "platform/common/PlatformEvent.hpp"

using namespace sbx;
using namespace sbx::platform;
using editor::gui::CodeBuffer;
using editor::gui::CodeEditor;
using editor::gui::CodePos;
using editor::gui::CodeSelection;
namespace gui = graphics_ui::core;

namespace {

// 편집기 하나만 있는 화면 — 뿌리 (세로) · 편집기 (화면 전부)
class EditorScreen final : public uihost::IUiScreen {
public:
    CodeEditor ed{13.0};
    int changes = 0;
    std::vector<gui::KeyCode> hooked;
    std::string typedSeen; // 마지막 Changed 때의 lastTyped
    gui::ComponentHandle root, node;

    Expected<void> mount(uihost::UiHost& host) override {
        const std::array<gui::ComponentSpec, 2> specs{{{std::nullopt, 1, 0, true}, {0, 2, 1, true}}};
        if (auto r = host.tree().commit(specs); !r) {
            return std::unexpected(uihost::toError(r.error(), "트리 게시"));
        }
        auto snap = host.tree().snapshot();
        if (!snap || snap->components.size() != specs.size()) {
            return makeError(ErrorCode::Unknown, "트리를 읽지 못했다");
        }
        root = snap->components[0].handle;
        node = snap->components[1].handle;
        if (auto r = ed.mount(host, node,
                              [this] {
                                  ++changes;
                                  typedSeen = ed.lastTyped();
                              },
                              [this](const gui::KeyEvent& k) {
                                  hooked.push_back(k.chord.key);
                                  return true;
                              });
            !r) {
            return r;
        }
        (void)host.input().setFocus(node);
        return {};
    }
    Expected<void> layout(uihost::UiHost& host, const gui::ComponentSnapshot&, std::vector<gui::LayoutNode>& out) override {
        const gui::LayoutSize vp = host.viewport();
        gui::LayoutNode r;
        r.component = root;
        r.style.kind = gui::LayoutKind::column;
        out.push_back(r);
        gui::LayoutNode e;
        e.component = node;
        e.style.preferred_width = vp.width;
        e.style.preferred_height = vp.height;
        out.push_back(e);
        return {};
    }
    Expected<void> paint(uihost::UiHost& host, const gui::LayoutFrame& frame, uihost::PaintList& out) override {
        const auto focus = host.input().focus();
        for (const gui::LayoutBox& b : frame.boxes()) {
            if (b.component == node) {
                ed.paint(host, b, focus && *focus == node, editor::services::studioColors(editor::services::StudioTheme::Dark), out);
            }
        }
        return {};
    }
};

// "if" 를 키워드로 — 부른 줄 수를 센다
class IfHighlighter final : public editor::gui::ICodeHighlighter {
public:
    usize calls = 0;
    void spans(const CodeBuffer& b, usize line, std::vector<editor::gui::CodeSpan>& out) override {
        ++calls;
        const std::string_view s = b.line(line);
        for (usize at = s.find("if"); at != std::string_view::npos; at = s.find("if", at + 2)) {
            out.push_back({at, at + 2, editor::gui::CodeTokenKind::Keyword});
        }
    }
};

struct Fixture {
    uihost::ApproxTextMeasure text;
    std::unique_ptr<uihost::UiHost> host;
    EditorScreen screen;
    std::string clipboard;

    explicit Fixture(std::string_view doc = {}, gui::LayoutSize vp = {800, 420}) {
        auto h = uihost::UiHost::create(text);
        REQUIRE(h);
        host = std::move(*h);
        host->setClipboard({[this] { return clipboard; }, [this](std::string_view t) { clipboard = std::string(t); }});
        screen.ed.setText(doc);
        REQUIRE(host->setScreen(&screen));
        REQUIRE(host->frame(vp));
    }
    ~Fixture() { (void)host->setScreen(nullptr); }
    void feed(std::span<const PlatformEvent> events) {
        host->feed(events);
        REQUIRE(host->frame(host->viewport()));
    }
    void feed(PlatformEvent e) {
        const std::array one{e};
        feed(one);
    }
    void type(std::u32string_view s) {
        std::vector<PlatformEvent> out;
        for (const char32_t c : s) {
            out.push_back(TextInput{c});
        }
        feed(out);
    }
    void key(Key k, u8 mods = 0) { feed(KeyDown{k, 0, Modifiers{mods}, false}); }
    gui::LayoutRect box() const {
        for (const gui::LayoutBox& b : host->lastLayout()->boxes()) {
            if (b.component == screen.node) {
                return b.bounds;
            }
        }
        FAIL("편집기 상자가 없다");
        return {};
    }
    // 그 줄 · 글자 수 (ASCII) 의 화면 자리
    Vec2 at(usize line, usize column) const {
        const gui::LayoutRect b = box();
        const CodeEditor& ed = screen.ed;
        const double x = b.x + ed.gutterWidth() + 6.0 + static_cast<double>(column) * 13.0 * 0.55 + 1.0;
        const double y = b.y + (static_cast<double>(line) + 0.5) * ed.lineHeight() - ed.scrollY();
        return {static_cast<f32>(x), static_cast<f32>(y)};
    }
    const CodeSelection& sel() const { return screen.ed.buffer().selection(); }
};

std::string lines(usize n) {
    std::string s;
    for (usize i = 0; i < n; ++i) {
        s += std::format("line {}\n", i);
    }
    return s;
}

} // namespace

TEST_SUITE("client") {
    TEST_CASE("code buffer (UI-R5-01): 줄 · CRLF 왕복 · 여러 줄 넣기 · 선택 바꾸기 · 되돌리기 · 다시") {
        CodeBuffer b("a\r\nbc\r\n");
        CHECK(b.crlf());
        CHECK(b.lineCount() == 3);
        CHECK(b.line(1) == "bc");
        CHECK(b.text() == "a\r\nbc\r\n");
        CodeBuffer e;
        CHECK(e.lineCount() == 1);
        CHECK(e.text().empty());

        b.moveTo({1, 1}, false);
        b.insert("X\nY", false);
        CHECK(b.text() == "a\r\nbX\r\nYc\r\n");
        CHECK(b.selection().caret == CodePos{2, 1});
        // 선택을 바꾸기 (여러 줄에 걸친 선택)
        b.setSelection({{0, 1}, {2, 1}});
        CHECK(b.selectedText() == "\nbX\nY");
        b.insert("-", false);
        CHECK(b.text() == "a-c\r\n");
        CHECK(b.lineCount() == 2);
        REQUIRE(b.undo());
        CHECK(b.text() == "a\r\nbX\r\nYc\r\n");
        CHECK(b.selection() == CodeSelection{{0, 1}, {2, 1}}); // 되돌리면 그때의 선택
        REQUIRE(b.undo());
        CHECK(b.text() == "a\r\nbc\r\n");
        REQUIRE(b.redo());
        REQUIRE(b.redo());
        CHECK(b.text() == "a-c\r\n");
        CHECK_FALSE(b.redo());
        const u64 rev = b.revision();
        b.insert("z");
        CHECK(b.revision() > rev);
        CHECK_FALSE(b.canRedo()); // 새 편집은 다시 하기를 지운다
    }

    TEST_CASE("code buffer (UI-R5-01): 이어 치기 · 이어 지우기는 한 단계, 옮기면 끊긴다, 상한 1000") {
        CodeBuffer b;
        for (const char* c : {"a", "b", "c"}) {
            b.insert(c);
        }
        CHECK(b.undoDepth() == 1);
        b.moveLeft(false);
        b.insert("d"); // 옮긴 뒤 — 새 단계
        CHECK(b.text() == "abdc");
        CHECK(b.undoDepth() == 2);
        b.moveDocEnd(false);
        b.eraseBack();
        b.eraseBack();
        CHECK(b.text() == "ab");
        CHECK(b.undoDepth() == 3);
        REQUIRE(b.undo());
        CHECK(b.text() == "abdc");
        b.moveDocStart(false);
        b.eraseForward();
        b.eraseForward();
        CHECK(b.text() == "dc");
        CHECK(b.undoDepth() == 3);
        REQUIRE(b.undo());
        CHECK(b.text() == "abdc");
        // 붙여넣기 (typed = false) 는 합치지 않는다
        b.moveDocEnd(false);
        b.insert("x", false);
        b.insert("y", false);
        CHECK(b.undoDepth() == 4);
        for (int i = 0; i < 1100; ++i) {
            b.insert("\n", false);
        }
        CHECK(b.undoDepth() == CodeBuffer::kUndoLimit);
    }

    TEST_CASE("code buffer (UI-R5-01): 그래핌 — 결합 문자 · 한글 · ZWJ 이모지는 한 글자, 낱말 옮기기 · 지우기") {
        // "e" + U+0301 (결합 예음) · "한" · 👨‍👩‍👧 (ZWJ 묶음)
        const std::string family = "\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x91\xA7";
        CodeBuffer b("e\xCC\x81\xED\x95\x9C" + family + "z");
        b.moveRight(false);
        CHECK(b.selection().caret.byte == 3); // e + 결합 문자
        b.moveRight(false);
        CHECK(b.selection().caret.byte == 6); // 한
        b.moveRight(false);
        CHECK(b.selection().caret.byte == 6 + family.size());
        b.eraseBack();
        CHECK(b.line(0) == "e\xCC\x81\xED\x95\x9Cz");
        b.moveTo({0, 2}, false); // 결합 문자 가운데 → 앞 경계
        CHECK(b.selection().caret.byte == 0);

        CodeBuffer w("  foo.bar(baz)  qux");
        w.moveDocEnd(false);
        w.moveLeft(false, true);
        CHECK(w.selection().caret.byte == 16); // qux 앞
        w.moveLeft(false, true);
        CHECK(w.selection().caret.byte == 13); // ")" 앞 (빈칸을 건너 기호 묶음)
        w.moveLeft(false, true);
        CHECK(w.selection().caret.byte == 10); // baz
        w.eraseBack(true);
        CHECK(w.line(0) == "  foo.barbaz)  qux");
        w.moveDocStart(false);
        w.moveRight(false, true);
        CHECK(w.selection().caret.byte == 2); // 빈칸 다음
        w.moveRight(false, true);
        CHECK(w.selection().caret.byte == 5); // foo 뒤
        // Home = 빈칸 뒤 ↔ 줄 처음
        w.moveHome(false);
        CHECK(w.selection().caret.byte == 2);
        w.moveHome(false);
        CHECK(w.selection().caret.byte == 0);
        // 줄 처음에서 지우기 = 줄 잇기
        CodeBuffer j("ab\ncd");
        j.moveTo({1, 0}, false);
        j.eraseBack();
        CHECK(j.text() == "abcd");
        j.eraseForward();
        CHECK(j.text() == "abd");
    }

    TEST_CASE("code buffer (UI-R5-01): Enter 는 들여쓰기를 잇고, Tab · Shift+Tab 은 한 줄 · 여러 줄") {
        CodeBuffer b("    if x then");
        b.moveDocEnd(false);
        b.newline();
        CHECK(b.text() == "    if x then\n    ");
        CHECK(b.selection().caret == CodePos{1, 4});
        b.insert("y");
        b.moveHome(false);
        b.indent();
        CHECK(b.line(1) == "        y");
        b.unindent();
        CHECK(b.line(1) == "    y");
        b.moveTo({0, 1}, false);
        b.indent(); // 다음 탭 칸까지 (1 → 4)
        CHECK(b.line(0) == "       if x then");
        REQUIRE(b.undo());
        // 여러 줄 — 고른 줄 전부, 한 단계, 선택이 따라간다 (끝이 줄 처음이면 그 줄은 빼고)
        CodeBuffer m("a\n\nb\nc");
        m.setSelection({{0, 0}, {3, 0}});
        m.indent();
        CHECK(m.text() == "    a\n\n    b\nc"); // 빈 줄은 그대로
        CHECK(m.selection() == CodeSelection{{0, 4}, {3, 0}});
        m.unindent();
        CHECK(m.text() == "a\n\nb\nc");
        REQUIRE(m.undo());
        REQUIRE(m.undo());
        CHECK(m.text() == "a\n\nb\nc");
        CHECK(m.undoDepth() == 0);
    }

    TEST_CASE("code buffer (UI-R5-01): 10 만 줄 — 가운데 넣기 · 줄 잇기 · 되돌리기") {
        CodeBuffer b(lines(100000));
        CHECK(b.lineCount() == 100001);
        b.moveTo({50000, 4}, false);
        b.insert("\nX\nY", false);
        CHECK(b.lineCount() == 100003);
        CHECK(b.line(50001) == "X");
        CHECK(b.line(50002) == "Y 50000");
        b.setSelection({{10, 0}, {90000, 0}});
        b.eraseBack();
        CHECK(b.lineCount() == 100003 - 89990);
        REQUIRE(b.undo());
        REQUIRE(b.undo());
        CHECK(b.lineCount() == 100001);
        CHECK(b.text() == lines(100000));
    }

    TEST_CASE("code editor (UI-R5-01): 확정 글자 · Enter · 화살표 · Shift 선택 · 복사 · 붙여넣기 · 되돌리기 · 화면 키") {
        Fixture f;
        CodeEditor& ed = f.screen.ed;
        f.type(U"  local a = 1");
        CHECK(ed.text() == "  local a = 1");
        CHECK(f.screen.changes > 0);
        f.key(Key::Enter);
        f.type(U"b");
        CHECK(ed.text() == "  local a = 1\n  b");
        f.key(Key::Up);
        CHECK(f.sel().caret == CodePos{0, 3}); // x 를 기억해 위 줄의 같은 자리
        f.key(Key::End, Modifiers::kShift);
        CHECK(ed.buffer().selectedText() == "ocal a = 1");
        f.key(Key::C, Modifiers::kCtrl);
        CHECK(f.clipboard == "ocal a = 1");
        f.key(Key::End, Modifiers::kCtrl);
        f.key(Key::V, Modifiers::kCtrl);
        CHECK(ed.text() == "  local a = 1\n  bocal a = 1");
        f.key(Key::Z, Modifiers::kCtrl);
        CHECK(ed.text() == "  local a = 1\n  b");
        f.key(Key::Y, Modifiers::kCtrl);
        CHECK(ed.text() == "  local a = 1\n  bocal a = 1");
        f.key(Key::Z, Modifiers::kCtrl | Modifiers::kShift); // 다시 할 것 없음
        f.key(Key::A, Modifiers::kCtrl);
        f.key(Key::X, Modifiers::kCtrl);
        CHECK(ed.text().empty());
        CHECK(f.clipboard == "  local a = 1\n  bocal a = 1");
        // Tab 은 빈칸, Backspace (Ctrl = 낱말)
        f.key(Key::Tab);
        f.type(U"foo bar");
        CHECK(ed.text() == "    foo bar");
        f.key(Key::Backspace, Modifiers::kCtrl);
        CHECK(ed.text() == "    foo ");
        // 화면 키 — Esc · F5 · Ctrl+S 는 KeyHook, 글자 키는 편집기가 먹는다
        f.key(Key::Escape);
        f.key(Key::F5);
        f.key(Key::S, Modifiers::kCtrl);
        f.key(Key::Q);
        CHECK(f.screen.hooked == std::vector<gui::KeyCode>{gui::escape_key, 0x74, 'S'});
        // 호스트는 글자 대상에 포커스가 있다고 안다 (앱 단축키를 막는다)
        CHECK(f.host->textFocused());
    }

    TEST_CASE("code editor (UI-R5-01): 누르기 = 캐럿, Shift+누르기 · 끌기 = 선택, 줄 번호 칸 = 줄, 보기만") {
        Fixture f("alpha\nbeta gamma\ndelta");
        CodeEditor& ed = f.screen.ed;
        const Vec2 p = f.at(1, 5);
        f.feed(std::array<PlatformEvent, 3>{MouseMove{p, {}}, MouseButtonDown{MouseButton::Left, p, 1}, MouseButtonUp{MouseButton::Left, p}});
        CHECK(f.sel().caret == CodePos{1, 5});
        CHECK(f.sel().empty());
        const Vec2 q = f.at(2, 2);
        f.feed(KeyDown{Key::LeftShift, 0, Modifiers{Modifiers::kShift}, false});
        f.feed(std::array<PlatformEvent, 3>{MouseMove{q, {}}, MouseButtonDown{MouseButton::Left, q, 1}, MouseButtonUp{MouseButton::Left, q}});
        f.feed(KeyUp{Key::LeftShift, 0, Modifiers{}});
        CHECK(ed.buffer().selectedText() == "gamma\nde");
        // 끌기 — 누른 곳에서 뗀 곳까지
        const Vec2 a = f.at(0, 1);
        const Vec2 z = f.at(1, 4);
        f.feed(std::array<PlatformEvent, 4>{MouseMove{a, {}}, MouseButtonDown{MouseButton::Left, a, 1}, MouseMove{z, {}},
                                            MouseButtonUp{MouseButton::Left, z}});
        CHECK(ed.buffer().selectedText() == "lpha\nbeta");
        // 줄 번호 칸 — 그 줄 전부 (다음 줄 처음까지)
        const gui::LayoutRect b = f.box();
        const Vec2 g{static_cast<f32>(b.x + 6), f.at(1, 0).y};
        f.feed(std::array<PlatformEvent, 3>{MouseMove{g, {}}, MouseButtonDown{MouseButton::Left, g, 1}, MouseButtonUp{MouseButton::Left, g}});
        CHECK(ed.buffer().selectedText() == "beta gamma\n");
        // 보기만 — 고칠 수 없고 복사 · 옮기기는 된다
        ed.setReadOnly(true);
        f.type(U"x");
        f.key(Key::Backspace);
        f.key(Key::V, Modifiers::kCtrl);
        CHECK(ed.text() == "alpha\nbeta gamma\ndelta");
        f.key(Key::C, Modifiers::kCtrl);
        CHECK(f.clipboard == "beta gamma\n");
    }

    TEST_CASE("code editor (UI-R5-01): 10 만 줄 — 보이는 줄만 그린다, Ctrl+End · PgUp · 휠 스크롤, 구문 색 · 표시") {
        Fixture f(lines(100000));
        CodeEditor& ed = f.screen.ed;
        IfHighlighter hl;
        ed.setHighlighter(&hl);
        ed.setMarks({{editor::gui::CodeMark::Kind::Error, {3, 0}, {3, 4}}});
        ed.setBreakpoints({2});
        ed.setCurrentLine(5);
        REQUIRE(f.host->frame(f.host->viewport()));
        const usize visible = ed.visibleLineCount();
        CHECK(visible == 23); // 420 / (13 × 1.4)
        CHECK(ed.linesPainted() <= visible + 2);
        CHECK(hl.calls <= visible + 2);
        f.key(Key::End, Modifiers::kCtrl);
        CHECK(f.sel().caret == CodePos{100000, 0});
        CHECK(ed.firstVisibleLine() + visible >= 100000);
        CHECK(ed.linesPainted() <= visible + 2);
        const usize before = f.sel().caret.line;
        f.key(Key::PageUp);
        CHECK(f.sel().caret.line == before - visible);
        // 휠 — 위로 한 칸 = 세 줄
        const usize top = ed.firstVisibleLine();
        const Vec2 mid = f.at(f.sel().caret.line, 2);
        f.feed(std::array<PlatformEvent, 2>{MouseMove{mid, {}}, MouseWheel{{0.f, 1.f}}});
        CHECK(ed.firstVisibleLine() == top - 3);
        // 한 frame 의 그리기 명령도 화면 높이만큼 (10 만 줄과 무관)
        CHECK(f.host->stats().commands < 400);
    }

    TEST_CASE("syntax tokens (ADR-0203): GenesyraScript 줄 훑기 — 주석 · 문자열 · 템플릿 끼움 · 타입, 줄을 넘는 상태, JSON") {
        using editor::SyntaxClass;
        using editor::SyntaxLanguage;
        const std::string src = "// hi\nconst x: number = 1; /* a\nb */ let s = \"//no\";\nFoo";
        const auto t = editor::syntaxTokens(SyntaxLanguage::GenesyraScript, src);
        const auto text = [&](const editor::SyntaxToken& k) { return src.substr(k.begin, k.end - k.begin); };
        REQUIRE(t.size() == 16);
        CHECK(t[0].cls == SyntaxClass::Comment);
        CHECK(text(t[0]) == "// hi");
        CHECK(t[1].cls == SyntaxClass::Keyword); // const
        CHECK(t[2].cls == SyntaxClass::Name);    // x
        CHECK(t[3].cls == SyntaxClass::Punct);   // :
        CHECK(t[4].cls == SyntaxClass::Type);    // number
        CHECK(t[6].cls == SyntaxClass::Number);
        CHECK(t[8].cls == SyntaxClass::Comment); // 블록 주석 — 줄마다 한 구간
        CHECK(text(t[8]) == "/* a");
        CHECK(t[9].cls == SyntaxClass::Comment);
        CHECK(text(t[9]) == "b */");
        CHECK(t[10].cls == SyntaxClass::Keyword); // let
        CHECK(t[13].cls == SyntaxClass::String);  // 문자열 안의 // 는 주석이 아니다
        CHECK(text(t[13]) == "\"//no\"");
        CHECK(t[14].cls == SyntaxClass::Punct);
        CHECK(t[15].cls == SyntaxClass::Type); // 대문자로 시작하는 이름
        for (usize i = 1; i < t.size(); ++i) {
            CHECK(t[i - 1].end <= t[i].begin); // 차례대로 · 겹치지 않는다
        }

        // 템플릿 — 끼움 안은 코드 (그 안의 { } 깊이를 따라간다), 줄을 넘는 템플릿
        const std::string tpl = "let m = `a ${ {k: 1}.k } b\nc ${n}`; done";
        const auto u = editor::syntaxTokens(SyntaxLanguage::GenesyraScript, tpl);
        const auto utext = [&](const editor::SyntaxToken& k) { return tpl.substr(k.begin, k.end - k.begin); };
        std::vector<std::string> strings;
        for (const auto& k : u) {
            if (k.cls == SyntaxClass::String) {
                strings.push_back(utext(k));
            }
        }
        CHECK(strings == std::vector<std::string>{"`a ${", "} b", "c ${", "}`"});
        CHECK(utext(u.back()) == "done");
        CHECK(u.back().cls == SyntaxClass::Name);
        // 줄 끝 상태
        editor::SyntaxState st;
        editor::syntaxLine(SyntaxLanguage::GenesyraScript, "x = `open ${ f(", st, nullptr);
        CHECK(st.mode == editor::SyntaxState::Mode::Code);
        CHECK(st.braces == std::vector<u16>{0});
        editor::syntaxLine(SyntaxLanguage::GenesyraScript, ") } still", st, nullptr);
        CHECK(st.mode == editor::SyntaxState::Mode::Template);
        CHECK(st.braces.empty());

        // 예약어 = 컴파일러 렉서의 Kw* (같은 수 · 렉서도 예약어로 본다)
        const auto kws = editor::syntaxKeywords();
        CHECK(kws.size() == static_cast<usize>(script::Tok::KwAwait) - static_cast<usize>(script::Tok::KwBreak) + 1);
        for (const std::string_view w : kws) {
            script::DiagnosticList diags;
            const auto toks = script::tokenize(w, "<kw>", diags);
            REQUIRE(!toks.empty());
            CHECK_MESSAGE(script::isKeyword(toks.front().kind), w);
        }

        const std::string json = "{\n  \"id\": \"eco.eat\",\n  \"priority\": -2.5e1,\n  \"on\": [true, null]\n}";
        const auto j = editor::syntaxTokens(SyntaxLanguage::Json, json);
        std::vector<SyntaxClass> classes;
        for (const auto& k : j) {
            classes.push_back(k.cls);
        }
        CHECK(classes == std::vector<SyntaxClass>{SyntaxClass::Punct, SyntaxClass::Name, SyntaxClass::Punct, SyntaxClass::String,
                                                  SyntaxClass::Punct, SyntaxClass::Name, SyntaxClass::Punct, SyntaxClass::Number,
                                                  SyntaxClass::Punct, SyntaxClass::Name, SyntaxClass::Punct, SyntaxClass::Punct,
                                                  SyntaxClass::Keyword, SyntaxClass::Punct, SyntaxClass::Keyword, SyntaxClass::Punct,
                                                  SyntaxClass::Punct});
    }

    TEST_CASE("syntax highlighter (ADR-0203): 줄 처음 상태를 이어 훑고, 편집하면 바뀐 줄 뒤만 다시, CRLF 문서도 같은 자리") {
        using editor::gui::CodeSpan;
        using editor::gui::CodeTokenKind;
        editor::gui::SyntaxHighlighter hl;
        CodeBuffer b("let a = 1; /* one\r\ntwo */ a\r\n");
        std::vector<CodeSpan> s;
        hl.spans(b, 0, s);
        REQUIRE(s.size() == 6);
        CHECK(s[0].kind == CodeTokenKind::Keyword);
        CHECK(s[5].kind == CodeTokenKind::Comment);
        CHECK(s[5].begin == 11);
        CHECK(s[5].end == b.line(0).size()); // 줄 끝까지 (CR 없이)
        s.clear();
        hl.spans(b, 1, s); // 앞 줄의 블록 주석이 이어진다
        REQUIRE(s.size() == 2);
        CHECK(s[0].kind == CodeTokenKind::Comment);
        CHECK(s[0].begin == 0);
        CHECK(s[0].end == 6); // "two */"
        CHECK(s[1].kind == CodeTokenKind::Name);
        CHECK(s[1].begin == 7);
        CHECK(hl.scannedLines() == 1);
        b.moveDocStart(false);
        b.insert("// ");
        s.clear();
        hl.spans(b, 1, s);
        REQUIRE(s.size() == 4); // 블록 주석이 줄 주석 안으로 — 둘째 줄은 코드 (two · "*" · "/" · a)
        CHECK(s[0].kind == CodeTokenKind::Name);
        CHECK(hl.scannedLines() == 2); // 0 줄만 다시 훑었다

        // 큰 문서 — 아래쪽 편집은 위 줄의 상태를 버리지 않는다
        std::string big;
        for (int i = 0; i < 20000; ++i) {
            big += std::format("const v{} = {}; // c\n", i, i);
        }
        CodeBuffer d(big);
        editor::gui::SyntaxHighlighter h3;
        s.clear();
        h3.spans(d, 19000, s);
        CHECK(h3.scannedLines() == 19000);
        CHECK(h3.validStates() == 19001);
        d.moveTo({18990, 0}, false);
        d.insert("x");
        s.clear();
        h3.spans(d, 19000, s);
        CHECK(h3.scannedLines() == 19000 + 10); // 18990 줄부터만
        s.clear();
        h3.spans(d, 100, s);
        CHECK(h3.scannedLines() == 19010);

        // 편집기에 걸면 보이는 줄만 묻는다
        Fixture f("let a = 1;\nlet b = `x\ny`;");
        editor::gui::SyntaxHighlighter h2;
        f.screen.ed.setHighlighter(&h2);
        REQUIRE(f.host->frame(f.host->viewport()));
        const u64 scanned = h2.scannedLines();
        REQUIRE(f.host->frame(f.host->viewport()));
        CHECK(h2.scannedLines() == scanned); // 바뀐 것이 없으면 다시 훑지 않는다
        CHECK(h2.validStates() == 3);
    }

    TEST_CASE("code editor popup (ADR-0205): 떠 있는 목록 — 글자 아래 (칸 끝이면 위), 열린 동안 키는 목록이 먼저, 줄 누르기, 바깥 편집 · lastTyped") {
        Fixture f("ab\ncd");
        CodeEditor& ed = f.screen.ed;
        std::vector<gui::KeyCode> popupKeys;
        std::vector<usize> picked;
        ed.setPopupHandlers(
            [&](const gui::KeyEvent& k) {
                const bool mine = k.chord.key == gui::up_key || k.chord.key == gui::down_key || k.chord.key == gui::enter_key ||
                                  k.chord.key == gui::escape_key;
                if (mine) {
                    popupKeys.push_back(k.chord.key);
                }
                return mine;
            },
            [&](usize i) { picked.push_back(i); });
        CHECK_FALSE(ed.popupRect());
        editor::gui::CodePopup p;
        p.anchor = {0, 1};
        for (int i = 0; i < 12; ++i) {
            p.labels.push_back(std::format("item{}", i));
            p.details.push_back("(x: number): void");
        }
        ed.setPopup(p);
        REQUIRE(f.host->frame(f.host->viewport()));
        const auto r = ed.popupRect();
        REQUIRE(r);
        CHECK(r->y == doctest::Approx(ed.lineHeight())); // 0 줄 아래
        CHECK(r->height == doctest::Approx(CodeEditor::kPopupRows * ed.lineHeight() + 4));
        CHECK(r->x == doctest::Approx(ed.gutterWidth() + 6 + 13.0 * 0.55)); // "a" 뒤
        // 열린 동안 ↑↓ · Enter · Esc 는 목록이 먼저 — 캐럿 · 글은 그대로
        f.key(Key::Down);
        f.key(Key::Enter);
        CHECK(popupKeys == std::vector<gui::KeyCode>{gui::down_key, gui::enter_key});
        CHECK(ed.text() == "ab\ncd");
        CHECK(f.sel().caret == CodePos{0, 0});
        f.type(U"x"); // 글자는 편집기로
        CHECK(ed.text() == "xab\ncd");
        // 줄 누르기 — 보이는 셋째 줄 = 2
        const gui::LayoutRect b = f.box();
        const auto rowAt = [&](usize visibleRow) {
            const auto pr = ed.popupRect();
            REQUIRE(pr);
            return Vec2{static_cast<f32>(b.x + pr->x + 20),
                        static_cast<f32>(b.y + pr->y + 2 + (static_cast<double>(visibleRow) + 0.5) * ed.lineHeight())};
        };
        const auto click = [&](Vec2 v) {
            f.feed(std::array<PlatformEvent, 3>{MouseMove{v, {}}, MouseButtonDown{MouseButton::Left, v, 1}, MouseButtonUp{MouseButton::Left, v}});
        };
        click(rowAt(2));
        CHECK(picked == std::vector<usize>{2});
        // 고른 것이 보이게 — 11 이면 4 ~ 11 이 보인다
        p.selected = 11;
        ed.setPopup(p);
        REQUIRE(f.host->frame(f.host->viewport()));
        click(rowAt(0));
        CHECK(picked.back() == 4);
        // 닫으면 키는 편집기로
        ed.setPopup(std::nullopt);
        f.key(Key::Down);
        CHECK(popupKeys.size() == 2);
        CHECK(f.sel().caret.line == 1);

        // 바깥 편집 — 한 단계 · Changed, lastTyped 는 확정 글자만
        const int before = f.screen.changes;
        ed.replace({1, 0}, {1, 2}, "zz");
        CHECK(ed.text() == "xab\nzz");
        CHECK(f.screen.changes == before + 1);
        CHECK(f.screen.typedSeen.empty());
        f.type(U".");
        CHECK(f.screen.typedSeen == ".");
        CHECK(ed.lastTyped().empty()); // Changed 가 끝나면 비운다
        f.key(Key::Z, Modifiers::kCtrl);
        f.key(Key::Z, Modifiers::kCtrl);
        CHECK(ed.text() == "xab\ncd");

        // 칸 아래가 모자라면 글자 줄 위로
        Fixture g(lines(40), {800, 200});
        CodeEditor& e2 = g.screen.ed;
        editor::gui::CodePopup q;
        q.anchor = {8, 0};
        q.labels = {"a", "b", "c", "d"};
        e2.setPopup(q);
        REQUIRE(g.host->frame(g.host->viewport()));
        const auto r2 = e2.popupRect();
        REQUIRE(r2);
        CHECK(r2->y + r2->height <= 8 * e2.lineHeight() + 0.01); // 8 줄 위에서 끝난다
    }

    TEST_CASE("code editor tip (ADR-0206): 떠 있는 설명 — 낱말 단위로 감기 · 위 / 아래 자리, hoverPos 는 글 위에서만") {
        Fixture f("alpha beta\nx\n\nlast line here");
        CodeEditor& ed = f.screen.ed;
        // hover 자리 — 글 위 · 줄 끝 너머 아님 · 줄 번호 칸 아님 · 문서 끝 아래 아님
        const auto move = [&](Vec2 v) { f.feed(std::array<PlatformEvent, 1>{MouseMove{v, {}}}); };
        move(f.at(0, 7));
        REQUIRE(ed.hoverPos());
        CHECK(*ed.hoverPos() == CodePos{0, 7});
        move(f.at(1, 6)); // "x" 줄 끝 너머
        CHECK_FALSE(ed.hoverPos());
        move({static_cast<f32>(f.box().x + 4), f.at(0, 0).y}); // 줄 번호 칸
        CHECK_FALSE(ed.hoverPos());
        move(f.at(10, 1)); // 문서 끝 아래
        CHECK_FALSE(ed.hoverPos());
        move(f.at(3, 2));
        CHECK(ed.hoverPos() == std::optional<CodePos>(CodePos{3, 2}));

        // 아래 (hover) — 긴 줄은 최대 폭 안으로 감는다
        editor::gui::CodeTip tip;
        tip.anchor = {0, 6};
        tip.lines.push_back({"read(e: Entity, c: ComponentRef<T>): T | null", editor::gui::CodeTip::Line::Tone::Text});
        std::string doc;
        for (int i = 0; i < 30; ++i) {
            doc += "word ";
        }
        tip.lines.push_back({doc, editor::gui::CodeTip::Line::Tone::Muted});
        ed.setTip(tip);
        REQUIRE(f.host->frame(f.host->viewport()));
        auto r = ed.tipRect();
        REQUIRE(r);
        CHECK(r->width <= 480.0 + 0.01);
        CHECK(r->y == doctest::Approx(ed.lineHeight() + 2)); // 0 줄 아래
        CHECK(r->height > 3 * ed.lineHeight());             // 설명이 여러 줄로 감겼다
        // 위 (서명) — 첫 줄이면 위가 모자라 아래로, 아래 줄이면 그 줄 위
        tip.above = true;
        ed.setTip(tip);
        REQUIRE(f.host->frame(f.host->viewport()));
        r = ed.tipRect();
        REQUIRE(r);
        CHECK(r->y >= ed.lineHeight());
        tip.anchor = {3, 0};
        tip.lines.resize(1);
        ed.setTip(tip);
        REQUIRE(f.host->frame(f.host->viewport()));
        r = ed.tipRect();
        REQUIRE(r);
        CHECK(r->y + r->height <= 3 * ed.lineHeight() + 0.01);
        ed.setTip(std::nullopt);
        REQUIRE(f.host->frame(f.host->viewport()));
        CHECK_FALSE(ed.tipRect());
    }

    TEST_CASE("code editor input (ADR-0208): 떠 있는 입력 칸 — 처음 글은 골라져 치면 바뀜, Backspace · Enter · Esc · 바깥 누르기, 문서는 그대로") {
        Fixture f("let alpha = 1\nalpha + 2");
        CodeEditor& ed = f.screen.ed;
        std::vector<std::optional<std::string>> done;
        const auto open = [&] {
            ed.openInput({0, 4}, "alpha", "새 이름", [&](std::optional<std::string> t) { done.push_back(std::move(t)); });
            REQUIRE(f.host->frame(f.host->viewport()));
        };
        open();
        REQUIRE(ed.inputOpen());
        const auto r = ed.inputRect();
        REQUIRE(r);
        CHECK(r->y == doctest::Approx(ed.lineHeight() + 2)); // 0 줄 아래
        // 치면 골라진 글이 바뀐다, 다음 글자는 이어진다 — 문서 · 캐럿은 그대로
        f.type(U"bet");
        CHECK(ed.inputText() == "bet");
        f.type(U"a");
        CHECK(ed.inputText() == "beta");
        f.key(Key::Backspace);
        CHECK(ed.inputText() == "bet");
        f.key(Key::Left); // 다른 키는 칸이 먹는다
        f.key(Key::Q, Modifiers::kCtrl);
        CHECK(ed.text() == "let alpha = 1\nalpha + 2");
        CHECK(f.sel().caret == CodePos{0, 0});
        CHECK(f.screen.hooked.empty());
        f.key(Key::Enter);
        CHECK_FALSE(ed.inputOpen());
        REQUIRE(done.size() == 1);
        CHECK(done[0] == std::optional<std::string>("bet"));
        // Esc = 취소 · Ctrl+A 뒤 Backspace = 비우기
        open();
        f.key(Key::A, Modifiers::kCtrl);
        f.key(Key::Backspace);
        CHECK(ed.inputText().empty());
        f.key(Key::Escape);
        REQUIRE(done.size() == 2);
        CHECK_FALSE(done[1].has_value());
        // 바깥을 누르면 취소 · 보통 누르기 (캐럿)
        open();
        const Vec2 p = f.at(1, 3);
        f.feed(std::array<PlatformEvent, 3>{MouseMove{p, {}}, MouseButtonDown{MouseButton::Left, p, 1}, MouseButtonUp{MouseButton::Left, p}});
        CHECK_FALSE(ed.inputOpen());
        REQUIRE(done.size() == 3);
        CHECK_FALSE(done[2].has_value());
        CHECK(f.sel().caret == CodePos{1, 3});
        // 다시 열면 앞 칸은 취소
        open();
        open();
        CHECK(done.size() == 4);
        CHECK(ed.inputOpen());
        ed.cancelInput();
        CHECK(done.size() == 5);
    }

    TEST_CASE("code buffer find (ADR-0209): findAll — 대소문자 · 겹치지 않음 · 줄바꿈 없음 · 상한, replaceRanges 는 한 되돌리기 단계") {
        CodeBuffer b("aaa Foo foo\nfoofoo\n\nFOO");
        const auto all = b.findAll("foo", false);
        REQUIRE(all.size() == 5);
        CHECK(all[0] == editor::gui::CodeRange{0, 4, 7});
        CHECK(all[2] == editor::gui::CodeRange{1, 0, 3});
        CHECK(all[3] == editor::gui::CodeRange{1, 3, 6});
        CHECK(all[4] == editor::gui::CodeRange{3, 0, 3});
        CHECK(b.findAll("foo", true).size() == 3);
        CHECK(b.findAll("aa", true).size() == 1); // "aaa" — 겹치지 않게
        CHECK(b.findAll("o\nf", false).empty());
        CHECK(b.findAll("", false).empty());
        CHECK(b.findAll("o", false, 4).size() == 4);
        const usize depth = b.undoDepth();
        CHECK(b.replaceRanges(all, "바") == 5);
        CHECK(b.text() == "aaa 바 바\n바바\n\n바");
        CHECK(b.undoDepth() == depth + 1);
        CHECK(b.selection().caret == CodePos{3, 3}); // 마지막 바꾼 곳 끝
        REQUIRE(b.undo());
        CHECK(b.text() == "aaa Foo foo\nfoofoo\n\nFOO");
        CHECK(b.replaceRanges({}, "x") == 0);

        CodeBuffer big(lines(100000));
        CHECK(big.findAll("line 9999", true).size() == 11); // 9999 · 99990 ~ 99999
    }

    TEST_CASE("code editor find (ADR-0209): Ctrl+F 찾기 줄 — 치는 대로 고르기 · 다음 · 이전 · 돌아가기 · 대소문자 · Esc · F3, Ctrl+H 바꾸기 · 모두") {
        Fixture f("foo bar foo\nFoo baz\nqux foo");
        CodeEditor& ed = f.screen.ed;
        const auto selected = [&] {
            const CodeSelection& s = ed.buffer().selection();
            return editor::gui::CodeRange{s.begin().line, s.begin().byte, s.end().byte};
        };
        f.key(Key::F, Modifiers::kCtrl);
        REQUIRE(ed.findOpen());
        CHECK_FALSE(ed.replaceOpen());
        REQUIRE(ed.findRect());
        f.type(U"foo");
        CHECK(ed.findQuery() == "foo");
        CHECK(ed.text() == "foo bar foo\nFoo baz\nqux foo"); // 글자는 줄로 — 문서는 그대로
        CHECK(selected() == editor::gui::CodeRange{0, 0, 3});
        CHECK(ed.findMatches().size() == 4); // 대소문자 무시 (Foo 포함)
        CHECK(ed.currentMatch() == std::optional<usize>(0));
        f.key(Key::Enter);
        CHECK(selected() == editor::gui::CodeRange{0, 8, 11});
        f.key(Key::Down);
        CHECK(selected() == editor::gui::CodeRange{1, 0, 3});
        f.key(Key::Enter, Modifiers::kShift);
        CHECK(selected() == editor::gui::CodeRange{0, 8, 11});
        f.key(Key::Up);
        f.key(Key::Up); // 처음 — 끝으로
        CHECK(selected() == editor::gui::CodeRange{2, 4, 7});
        f.key(Key::Down); // 끝 — 처음으로
        CHECK(selected() == editor::gui::CodeRange{0, 0, 3});
        f.key(Key::C, Modifiers::kAlt);
        CHECK(ed.findCaseSensitive());
        CHECK(ed.findMatches().size() == 3);
        f.key(Key::Backspace); // 골라진 글이 아니다 — 한 글자
        CHECK(ed.findQuery() == "fo");
        f.type(U"o");
        // Esc — 닫고 고른 일치는 남는다, F3 은 닫힌 뒤에도
        f.key(Key::Escape);
        CHECK_FALSE(ed.findOpen());
        CHECK(selected() == editor::gui::CodeRange{0, 0, 3});
        f.key(Key::F3);
        CHECK(selected() == editor::gui::CodeRange{0, 8, 11});
        f.key(Key::F3, Modifiers::kShift);
        CHECK(selected() == editor::gui::CodeRange{0, 0, 3});
        f.key(Key::Right); // 닫힌 뒤 키는 문서로
        CHECK(f.sel().empty());

        // Ctrl+H — 고른 한 줄 글이 찾을 말, 바꾸기 칸에 포커스: Enter = 하나 바꾸고 다음, Ctrl+Enter = 모두 (한 단계)
        f.key(Key::Left);
        f.key(Key::Left);
        f.key(Key::Left);
        f.key(Key::Right, Modifiers::kShift);
        f.key(Key::Right, Modifiers::kShift);
        f.key(Key::Right, Modifiers::kShift);
        REQUIRE(ed.buffer().selectedText() == "foo");
        f.key(Key::H, Modifiers::kCtrl);
        REQUIRE(ed.replaceOpen());
        CHECK(ed.findQuery() == "foo");
        CHECK(ed.findCaseSensitive()); // 앞에서 켠 대소문자는 남는다
        f.type(U"X");
        CHECK(ed.replaceText() == "X");
        f.key(Key::Enter);
        CHECK(ed.text() == "X bar foo\nFoo baz\nqux foo");
        CHECK(selected() == editor::gui::CodeRange{0, 6, 9}); // 다음 일치
        const usize depth = ed.buffer().undoDepth();
        f.key(Key::Enter, Modifiers::kCtrl);
        CHECK(ed.text() == "X bar X\nFoo baz\nqux X"); // 대소문자 — Foo 는 그대로
        CHECK(ed.findNote() == "2 곳을 바꿨다");
        CHECK(ed.buffer().undoDepth() == depth + 1);
        CHECK(f.screen.changes > 0);
        // Tab — 칸 바꾸기, 줄 밖 누르기 = 닫기
        f.key(Key::Tab);
        f.type(U"q");
        CHECK(ed.findQuery() == "q"); // 찾기 칸 (골라진 글이 바뀌었다)
        const Vec2 p = f.at(2, 1);
        f.feed(std::array<PlatformEvent, 3>{MouseMove{p, {}}, MouseButtonDown{MouseButton::Left, p, 1}, MouseButtonUp{MouseButton::Left, p}});
        CHECK_FALSE(ed.findOpen());
        CHECK(f.sel().caret == CodePos{2, 1});
        f.key(Key::Z, Modifiers::kCtrl);
        f.key(Key::Z, Modifiers::kCtrl);
        CHECK(ed.text() == "foo bar foo\nFoo baz\nqux foo");
        // 보기만 — 바꾸기 칸은 열리지 않는다
        ed.setReadOnly(true);
        f.key(Key::H, Modifiers::kCtrl);
        CHECK(ed.findOpen());
        CHECK_FALSE(ed.replaceOpen());
        f.key(Key::Escape);
    }

    TEST_CASE("code editor fold (ADR-0210): 들여쓰기 접기 — 범위 · 행 · 줄 번호 칸 누르기 · Ctrl+Shift+[ ] · 위아래 · 편집 뒤 옮기기 · 캐럿이 들어가면 펴기") {
        const std::string doc = "function a() {\n    let x = 1\n    if (x) {\n        x = 2\n    }\n\n    return x\n}\nconst b = 2";
        Fixture f(doc);
        CodeEditor& ed = f.screen.ed;
        CHECK(ed.foldable(0));
        CHECK(ed.foldEnd(0) == std::optional<usize>(6)); // 끝 쪽 빈 줄 · 닫는 } 는 보인다
        CHECK(ed.foldable(2));
        CHECK(ed.foldEnd(2) == std::optional<usize>(3));
        CHECK_FALSE(ed.foldable(1));
        CHECK_FALSE(ed.foldable(5)); // 빈 줄
        CHECK_FALSE(ed.foldable(8));
        CHECK(ed.rowCount() == 9);

        REQUIRE(ed.foldAt(0));
        REQUIRE(f.host->frame(f.host->viewport()));
        CHECK(ed.folded(0));
        CHECK(ed.rowCount() == 3);
        CHECK(ed.lineAtRow(1) == 7);
        CHECK(ed.rowOf(3) == 0); // 숨은 줄 = 접은 줄의 행
        CHECK(ed.linesPainted() == 3);
        // 줄 번호 칸의 ▸ 를 누르면 편다
        const gui::LayoutRect b = f.box();
        const auto marker = [&](usize line) {
            return Vec2{static_cast<f32>(b.x + ed.gutterWidth() - 6),
                        static_cast<f32>(b.y + (static_cast<double>(ed.rowOf(line)) + 0.5) * ed.lineHeight() - ed.scrollY())};
        };
        const auto click = [&](Vec2 v) {
            f.feed(std::array<PlatformEvent, 3>{MouseMove{v, {}}, MouseButtonDown{MouseButton::Left, v, 1}, MouseButtonUp{MouseButton::Left, v}});
        };
        click(marker(0));
        CHECK_FALSE(ed.folded(0));
        CHECK(ed.rowCount() == 9);
        click(marker(2)); // ▾ 를 누르면 접는다
        CHECK(ed.folded(2));
        CHECK(ed.rowCount() == 8);
        click(marker(2));
        CHECK(ed.rowCount() == 9);

        // Ctrl+Shift+[ — 캐럿을 품은 가장 안쪽, 이미 접혔으면 그 바깥 / Ctrl+Shift+] — 그 줄의 접힘
        ed.buffer().moveTo({3, 4}, false);
        f.key(Key::LeftBracket, Modifiers::kCtrl | Modifiers::kShift);
        CHECK(ed.folded(2));
        CHECK(f.sel().caret == CodePos{2, 12}); // 숨은 캐럿은 접은 줄 끝으로
        f.key(Key::LeftBracket, Modifiers::kCtrl | Modifiers::kShift);
        CHECK(ed.folded(0));
        CHECK(ed.rowCount() == 3);
        CHECK(f.sel().caret == CodePos{0, 14});
        f.key(Key::RightBracket, Modifiers::kCtrl | Modifiers::kShift); // 캐럿 줄 (0) 의 접힘을 편다 — 안쪽 2 는 그대로
        CHECK_FALSE(ed.folded(0));
        CHECK(ed.folded(2));
        CHECK(ed.rowCount() == 8);
        // 위아래는 숨은 줄을 건너뛴다
        ed.buffer().moveTo({2, 0}, false);
        f.key(Key::Down);
        CHECK(f.sel().caret.line == 4);
        f.key(Key::Up);
        CHECK(f.sel().caret.line == 2);

        // 위 줄을 고치면 접은 줄이 따라간다 (줄 수 차) — 되돌려도
        ed.buffer().moveTo({0, 14}, false);
        f.key(Key::Enter);
        CHECK(ed.folded(3));
        CHECK_FALSE(ed.folded(2));
        f.key(Key::Z, Modifiers::kCtrl);
        CHECK(ed.folded(2));
        // 캐럿이 접힌 안으로 가면 편다
        ed.buffer().moveTo({3, 2}, false);
        ed.revealCaret();
        CHECK_FALSE(ed.folded(2));
        // 더는 접을 수 없게 되면 편다 — 안쪽 줄을 지운다
        REQUIRE(ed.foldAt(2));
        ed.replace({3, 0}, {4, 0}, "");
        CHECK_FALSE(ed.foldable(2));
        CHECK(ed.foldedLines().empty());
        CHECK(ed.rowCount() == ed.buffer().lineCount());
        // 접을 곳이 없는 자리 · 모두 펴기
        CHECK_FALSE(ed.foldAt(7));
        REQUIRE(ed.foldAt(0));
        ed.unfoldAll();
        CHECK(ed.foldedLines().empty());

        // 큰 문서 — 5 만 줄 블록을 접으면 그리는 줄 · 행이 셋
        std::string big = "block {\n";
        for (int i = 0; i < 50000; ++i) {
            big += "    x\n";
        }
        big += "}\n";
        Fixture g(big);
        REQUIRE(g.screen.ed.foldAt(0));
        REQUIRE(g.host->frame(g.host->viewport()));
        CHECK(g.screen.ed.rowCount() == 3);
        CHECK(g.screen.ed.linesPainted() == 3);
        g.key(Key::End, Modifiers::kCtrl);
        CHECK(g.sel().caret.line == 50002);
        CHECK(g.screen.ed.folded(0));
    }

    TEST_CASE("code buffer assign (IDE-P5-03, ADR-0231): 바깥에서 바뀐 글 — 다른 줄만 한 되돌리기 단계, 캐럿은 따라간다, 같으면 그대로") {
        CodeBuffer b("one\ntwo\nthree\nfour\n");
        b.moveTo({3, 2}, false); // fo|ur
        b.insert("x");
        const usize depth = b.undoDepth();
        CHECK_FALSE(b.assign("one\ntwo\nthree\nfoxur\n")); // 같은 글 — 기록 그대로
        CHECK(b.undoDepth() == depth);
        // 가운데 한 줄이 두 줄로 — 뒤의 캐럿은 한 줄 아래로, 한 단계
        REQUIRE(b.assign("one\nTWO\n2b\nthree\nfoxur\n"));
        CHECK(b.text() == "one\nTWO\n2b\nthree\nfoxur\n");
        CHECK(b.selection().caret == CodePos{4, 3});
        CHECK(b.undoDepth() == depth + 1);
        REQUIRE(b.undo());
        CHECK(b.text() == "one\ntwo\nthree\nfoxur\n");
        CHECK(b.selection().caret == CodePos{3, 3});
        REQUIRE(b.undo()); // 그 앞의 치기도 그대로 남았다
        CHECK(b.text() == "one\ntwo\nthree\nfour\n");
        REQUIRE(b.redo());
        REQUIRE(b.redo());
        CHECK(b.selection().caret == CodePos{4, 3});
        // 캐럿이 바뀐 구역 안이면 같은 줄 · 칸 (없으면 맞춘다), 앞이면 그대로 (선택 양 끝)
        b.setSelection({{0, 1}, {2, 2}}); // o|ne … 2b|
        REQUIRE(b.assign("one\nTWO\nX\nfoxur\n")); // "2b" · "three" 두 줄이 "X" 한 줄로
        CHECK(b.selection() == CodeSelection{{0, 1}, {2, 1}});
        REQUIRE(b.assign("one\nTWO\nthree\nfoxur\n"));
        b.setSelection({{2, 3}, {2, 3}}); // thr|ee
        REQUIRE(b.assign("one\nTWO\nthree!\nfoxur\n"));
        CHECK(b.selection().caret == CodePos{2, 3}); // 자기 줄이 바뀌어도 그 칸
        // 같은 줄 안 · 줄 끝 바뀜 (끝 줄바꿈 없음) · 머리만 · 꼬리만
        CodeBuffer c("abc");
        c.moveTo({0, 3}, false);
        REQUIRE(c.assign("xabc"));
        CHECK(c.text() == "xabc");
        CHECK(c.selection().caret == CodePos{0, 4});
        REQUIRE(c.assign("xabc\nend"));
        CHECK(c.lineCount() == 2);
        REQUIRE(c.undo());
        REQUIRE(c.undo());
        CHECK(c.text() == "abc");
        // CRLF 글은 CRLF 로 돌려준다
        CodeBuffer d("a\r\nb\r\n");
        REQUIRE(d.assign("a\r\nB\r\n"));
        CHECK(d.crlf());
        CHECK(d.text() == "a\r\nB\r\n");
        // 한글 줄 — 줄 단위로 넓혀 그래핌 가운데를 자르지 않는다
        CodeBuffer k("가나다\n");
        REQUIRE(k.assign("가나라\n"));
        CHECK(k.text() == "가나라\n");
        REQUIRE(k.undo());
        CHECK(k.text() == "가나다\n");
    }

    TEST_CASE("code editor view (IDE-P5-03, ADR-0231): 문서마다 상태 — 꺼내고 다시 실으면 되돌리기 · 캐럿 · 스크롤 · 접기 그대로, 편집 번호는 앞으로만") {
        Fixture f("function a() {\n    let x = 1\n}\n" + lines(200));
        CodeEditor& ed = f.screen.ed;
        f.type(U"// A"); // 첫 줄 앞에 — 한 단계
        ed.buffer().moveTo({1, 4}, false);
        REQUIRE(ed.foldAt(0));
        ed.scrollToLine(100);
        const double scroll = ed.scrollY();
        REQUIRE(scroll > 0.0);
        const std::string textA = ed.text();
        const CodeSelection selA = f.sel();
        const u64 revA = ed.buffer().revision();

        editor::gui::CodeEditorView a = ed.takeView();
        CHECK(a.buffer.text() == textA);
        CHECK(a.folded == std::vector<usize>{0});
        CHECK(ed.text().empty()); // 빈 문서
        CHECK(ed.buffer().revision() > revA);
        // 다른 문서를 싣고 고친다
        ed.setText("other\n");
        f.type(U"B");
        CHECK(ed.buffer().canUndo());
        editor::gui::CodeEditorView b = ed.takeView();
        const u64 revB = b.buffer.revision();

        ed.restoreView(std::move(a));
        REQUIRE(f.host->frame(f.host->viewport()));
        CHECK(ed.text() == textA);
        CHECK(f.sel() == selA);
        CHECK(ed.scrollY() == doctest::Approx(scroll));
        CHECK(ed.folded(0));
        CHECK(ed.buffer().revision() > revB); // 캐시가 앞 문서의 번호로 맞다고 보지 않는다
        const std::optional<usize> changed = ed.buffer().firstChangedSince(revB); // nullopt · 0 = 전부
        CHECK((!changed || *changed == 0));
        f.key(Key::Z, Modifiers::kCtrl); // 이 문서의 치기를 되돌린다
        CHECK(ed.text() == "function a() {\n    let x = 1\n}\n" + lines(200));
        // 다시 B — 그 문서의 되돌리기
        (void)ed.takeView();
        ed.restoreView(std::move(b));
        CHECK(ed.text() == "Bother\n");
        f.key(Key::Z, Modifiers::kCtrl);
        CHECK(ed.text() == "other\n");
        // 접은 줄이 그사이 없어졌으면 버린다
        editor::gui::CodeEditorView gone;
        gone.buffer.setText("flat\n");
        gone.folded = {0, 7};
        ed.restoreView(std::move(gone));
        CHECK(ed.foldedLines().empty());
    }

    TEST_CASE("code buffer lines · pairs (IDE-P5-04, ADR-0233): 줄 옮기기 · 한 벌 더 · 줄 주석 · 짝 넣기 · 감싸기 · 짝 지우기 · 블록 Enter — "
              "모두 한 되돌리기 단계") {
        // 줄 옮기기 — 선택도 같이, 끝이면 false
        CodeBuffer b("a\nb\nc\nd");
        b.moveTo({1, 1}, false);
        REQUIRE(b.moveLines(true));
        CHECK(b.text() == "a\nc\nb\nd");
        CHECK(b.selection().caret == CodePos{2, 1});
        REQUIRE(b.moveLines(true));
        CHECK(b.text() == "a\nc\nd\nb");
        CHECK_FALSE(b.moveLines(true));
        CHECK(b.undoDepth() == 2);
        REQUIRE(b.undo());
        CHECK(b.text() == "a\nc\nb\nd");
        CHECK(b.selection().caret == CodePos{2, 1});
        REQUIRE(b.undo());
        CHECK(b.text() == "a\nb\nc\nd");
        // 여러 줄 (끝이 줄 처음이면 그 줄은 빼고)
        b.setSelection({{1, 0}, {3, 0}}); // b · c
        REQUIRE(b.moveLines(false));
        CHECK(b.text() == "b\nc\na\nd");
        CHECK(b.selection() == CodeSelection{{0, 0}, {2, 0}});
        CHECK_FALSE(b.moveLines(false));
        // 끝이 마지막 줄 너머가 되면 끝으로
        CodeBuffer t("x\ny\nz");
        t.setSelection({{0, 0}, {2, 0}}); // x · y
        REQUIRE(t.moveLines(true));
        CHECK(t.text() == "z\nx\ny");
        CHECK(t.selection() == CodeSelection{{1, 0}, {2, 1}});

        // 한 벌 더 — 아래면 선택이 새 줄로, 위면 그대로
        CodeBuffer d("  one\ntwo");
        d.moveTo({0, 3}, false);
        d.duplicateLines(true);
        CHECK(d.text() == "  one\n  one\ntwo");
        CHECK(d.selection().caret == CodePos{1, 3});
        d.duplicateLines(false);
        CHECK(d.text() == "  one\n  one\n  one\ntwo");
        CHECK(d.selection().caret == CodePos{1, 3});
        REQUIRE(d.undo());
        CHECK(d.text() == "  one\n  one\ntwo");
        d.setSelection({{0, 0}, {1, 5}});
        d.duplicateLines(true);
        CHECK(d.text() == "  one\n  one\n  one\n  one\ntwo");
        CHECK(d.selection() == CodeSelection{{2, 0}, {3, 5}});

        // 줄 주석 — 가장 얕은 들여쓰기에, 빈 줄은 건너뛴다. 모두 주석이면 뺀다 (뒤 빈칸 하나도). 선택은 글을 따라간다
        const std::string src = "    let a = 1\n\n  b()\n";
        CodeBuffer c(src);
        c.setSelection({{0, 6}, {2, 3}});
        REQUIRE(c.toggleLineComment("//"));
        CHECK(c.text() == "  //   let a = 1\n\n  // b()\n");
        CHECK(c.selection() == CodeSelection{{0, 9}, {2, 6}});
        REQUIRE(c.toggleLineComment("//"));
        CHECK(c.text() == src);
        CHECK(c.selection() == CodeSelection{{0, 6}, {2, 3}});
        CHECK(c.undoDepth() == 2);
        REQUIRE(c.undo());
        CHECK(c.text() == "  //   let a = 1\n\n  // b()\n");
        // 섞이면 모두 주석으로 · 빈칸 없는 주석도 뺀다 · 모두 빈 줄이면 넣는다 · token 이 비면 하지 않는다
        CodeBuffer m("// x\ny");
        m.selectAll();
        REQUIRE(m.toggleLineComment("//"));
        CHECK(m.text() == "// // x\n// y");
        CodeBuffer n("//x");
        REQUIRE(n.toggleLineComment("//"));
        CHECK(n.text() == "x");
        CodeBuffer e;
        REQUIRE(e.toggleLineComment("//"));
        CHECK(e.text() == "// ");
        CHECK(e.selection().caret == CodePos{0, 3});
        CHECK_FALSE(e.toggleLineComment(""));

        // 짝 넣기 · 지우기
        CodeBuffer p("f");
        p.moveTo({0, 1}, false);
        p.insertPair("(", ")");
        CHECK(p.text() == "f()");
        CHECK(p.selection().caret == CodePos{0, 2});
        REQUIRE(p.erasePair());
        CHECK(p.text() == "f");
        CHECK(p.selection().caret == CodePos{0, 1});
        CHECK_FALSE(p.erasePair()); // 줄 끝
        // 감싸기 — 한 줄 (뒤에서 앞으로 고른 것도) · 여러 줄, 선택은 안의 글 그대로
        p.setText("say hi\nthere");
        p.setSelection({{0, 6}, {0, 4}});
        p.insertPair("\"", "\"");
        CHECK(p.text() == "say \"hi\"\nthere");
        CHECK(p.selection() == CodeSelection{{0, 7}, {0, 5}});
        p.setSelection({{0, 4}, {1, 2}});
        p.insertPair("(", ")");
        CHECK(p.text() == "say (\"hi\"\nth)ere");
        CHECK(p.selection() == CodeSelection{{0, 5}, {1, 2}});
        CHECK(p.undoDepth() == 2);

        // 괄호 사이 Enter — 가운데 줄은 한 칸 더, 닫는 글자는 아래 줄. 짝을 주지 않으면 보통 줄바꿈
        CodeBuffer k("  f() {}");
        k.moveTo({0, 7}, false);
        k.newline("()[]{}");
        CHECK(k.text() == "  f() {\n      \n  }");
        CHECK(k.selection().caret == CodePos{1, 6});
        REQUIRE(k.undo());
        CHECK(k.text() == "  f() {}");
        k.moveTo({0, 4}, false);
        k.newline();
        CHECK(k.text() == "  f(\n  ) {}");
    }

    TEST_CASE("code editor lines · pairs (IDE-P5-04, ADR-0233): Alt+↑↓ · Shift+Alt+↑↓ · Ctrl+/ · 짝 자동 닫기 · 덮어 치기 · 짝 지우기 · "
              "감싸기 · 따옴표 · 블록 Enter · 끄기 · 보기만 · 접힘") {
        Fixture f("a\nb\nc");
        CodeEditor& ed = f.screen.ed;
        const auto line = [&ed](usize i) { return std::string(ed.buffer().line(i)); };
        // 편집 도움이 없어도 줄 옮기기 · 한 벌 더는 된다. Ctrl+/ 는 화면으로, 짝은 닫지 않는다
        CHECK(ed.editing() == editor::gui::CodeEditing{});
        f.key(Key::Down, Modifiers::kAlt);
        CHECK(ed.text() == "b\na\nc");
        CHECK(f.sel().caret == CodePos{1, 0});
        f.key(Key::Up, Modifiers::kAlt | Modifiers::kShift);
        CHECK(ed.text() == "b\na\na\nc");
        CHECK(f.sel().caret == CodePos{1, 0});
        f.key(Key::Up, Modifiers::kAlt);
        CHECK(ed.text() == "a\nb\na\nc");
        CHECK(f.sel().caret == CodePos{0, 0});
        f.key(Key::Up, Modifiers::kAlt); // 맨 위 — 그대로
        CHECK(ed.text() == "a\nb\na\nc");
        f.key(Key::Z, Modifiers::kCtrl);
        CHECK(ed.text() == "b\na\na\nc");
        f.key(Key::Slash, Modifiers::kCtrl);
        CHECK(ed.text() == "b\na\na\nc");
        CHECK(f.screen.hooked == std::vector<gui::KeyCode>{0xBF});
        f.type(U"(");
        CHECK(line(1) == "(a");

        // GenesyraScript — 짝 · 줄 주석
        ed.setText("");
        ed.setEditing(editor::gui::codeEditingFor(editor::SyntaxLanguage::GenesyraScript));
        CHECK(ed.editing().lineComment == "//");
        f.type(U"f");
        f.type(U"(");
        CHECK(ed.text() == "f()");
        CHECK(f.sel().caret == CodePos{0, 2});
        CHECK(ed.autoClosed() == std::vector<CodePos>{{0, 2}});
        f.type(U"[");
        f.type(U"1");
        CHECK(ed.text() == "f([1])");
        CHECK(ed.autoClosed() == std::vector<CodePos>{{0, 4}, {0, 5}});
        f.type(U"]"); // 자동으로 닫은 글자는 덮어 친다
        CHECK(ed.text() == "f([1])");
        CHECK(f.sel().caret == CodePos{0, 5});
        f.type(U")");
        CHECK(ed.text() == "f([1])");
        CHECK(f.sel().caret == CodePos{0, 6});
        f.type(U")"); // 자동으로 닫은 것이 아니다 — 넣는다
        CHECK(ed.text() == "f([1]))");
        f.key(Key::Backspace);
        // 한 묶음 (빠른 입력) 도 글자마다 — 따옴표는 '(' 뒤 · ')' 앞에서 닫는다, Backspace 는 짝을 안쪽부터 같이 지운다
        f.key(Key::Enter);
        f.type(U"g(\"");
        CHECK(line(1) == "g(\"\")");
        CHECK(f.sel().caret == CodePos{1, 3});
        f.key(Key::Backspace);
        CHECK(line(1) == "g()");
        f.key(Key::Backspace);
        CHECK(line(1) == "g");
        f.key(Key::Backspace);
        CHECK(line(1).empty());
        // 따옴표는 낱말 바로 뒤에서 닫지 않고, 여는 글자는 낱말 앞에서 닫지 않는다
        f.type(U"it's");
        CHECK(line(1) == "it's");
        f.key(Key::Home);
        f.type(U"(");
        CHECK(line(1) == "(it's");
        // 선택은 감싼다
        f.key(Key::End, Modifiers::kShift);
        f.type(U"[");
        CHECK(line(1) == "([it's]");
        CHECK(ed.buffer().selectedText() == "it's");
        // 괄호 사이 Enter — 블록으로 벌린다 (한 되돌리기 단계)
        ed.setText("  if x ");
        ed.buffer().moveDocEnd(false);
        f.type(U"{");
        CHECK(ed.text() == "  if x {}");
        f.key(Key::Enter);
        CHECK(ed.text() == "  if x {\n      \n  }");
        CHECK(f.sel().caret == CodePos{1, 6});
        f.key(Key::Z, Modifiers::kCtrl);
        CHECK(ed.text() == "  if x {}");
        // Ctrl+/ — 줄 주석 켜기 · 끄기 (한 되돌리기 단계), 화면으로 가지 않는다
        ed.setText("a\n  b");
        f.key(Key::A, Modifiers::kCtrl);
        f.key(Key::Slash, Modifiers::kCtrl);
        CHECK(ed.text() == "// a\n//   b");
        f.key(Key::Slash, Modifiers::kCtrl);
        CHECK(ed.text() == "a\n  b");
        f.key(Key::Z, Modifiers::kCtrl);
        CHECK(ed.text() == "// a\n//   b");
        CHECK(f.screen.hooked == std::vector<gui::KeyCode>{0xBF});

        // JSON — 짝만 (주석 없음 — Ctrl+/ 는 화면으로)
        ed.setEditing(editor::gui::codeEditingFor(editor::SyntaxLanguage::Json));
        CHECK(ed.editing().lineComment.empty());
        ed.setText("");
        f.type(U"{");
        CHECK(ed.text() == "{}");
        f.key(Key::Slash, Modifiers::kCtrl);
        CHECK(f.screen.hooked.size() == 2);
        // 끄면 보통 넣기
        ed.setEditing({});
        ed.setText("");
        f.type(U"(\"");
        CHECK(ed.text() == "(\"");

        // 보기만 — 줄 옮기기 · 주석은 하지 않는다
        ed.setEditing(editor::gui::codeEditingFor(editor::SyntaxLanguage::GenesyraScript));
        ed.setText("a\nb");
        ed.setReadOnly(true);
        f.key(Key::Down, Modifiers::kAlt);
        f.key(Key::Slash, Modifiers::kCtrl);
        f.type(U"(");
        CHECK(ed.text() == "a\nb");
        ed.setReadOnly(false);

        // 접힘 — 이웃 줄이 접힌 안이면 펴고 옮긴다 (접은 줄째 옮기기는 [계획])
        ed.setText("a {\n    b\n}\nc");
        REQUIRE(ed.foldAt(0));
        ed.buffer().moveTo({3, 0}, false);
        f.key(Key::Up, Modifiers::kAlt);
        CHECK(ed.text() == "a {\n    b\nc\n}");
        CHECK(ed.folded(0)); // 이웃 '}' 은 접힌 밖
        f.key(Key::Up, Modifiers::kAlt);
        CHECK(ed.text() == "a {\nc\n    b\n}");
        CHECK_FALSE(ed.folded(0));
        CHECK(f.sel().caret == CodePos{1, 0});
    }

    TEST_CASE("gui syntax adapter (IDE-P6-01, ADR-0236): GraphicsUI TextDocument + SyntaxHighlighter → ICodeHighlighter — 색 · 편집 뒤 일부만 "
              "맞추기 · 문서가 버퍼와 같다 · 언어 바꾸기 · CRLF") {
        using editor::gui::CodeTokenKind;
        using editor::gui::GuiSyntaxHighlighter;
        namespace gcore = graphics_ui::core;
        CodeBuffer b("<Window id=\"main\">\n  <!-- 메모 -->\n  <Button text=\"확인\"/>\n</Window>");
        GuiSyntaxHighlighter h(gcore::SyntaxLanguage::gxml);
        const auto kinds = [&h, &b](usize line) {
            std::vector<editor::gui::CodeSpan> spans;
            h.spans(b, line, spans);
            std::vector<CodeTokenKind> out;
            for (const auto& s : spans) {
                CHECK(s.end <= b.line(line).size());
                out.push_back(s.kind);
            }
            return out;
        };
        const auto has = [](const std::vector<CodeTokenKind>& v, CodeTokenKind k) { return std::ranges::find(v, k) != v.end(); };
        CHECK(has(kinds(0), CodeTokenKind::Keyword)); // 태그 이름
        CHECK(has(kinds(0), CodeTokenKind::Name));    // 특성 이름
        CHECK(has(kinds(0), CodeTokenKind::String));
        CHECK(has(kinds(1), CodeTokenKind::Comment));
        CHECK(h.fullSyncs() == 1);
        (void)kinds(2); // 같은 편집 번호 — 다시 맞추지 않는다
        CHECK(h.fullSyncs() == 1);
        CHECK(h.partialSyncs() == 0);
        // 편집 — 바뀐 첫 줄부터만 (일부 맞추기), 문서 글은 버퍼와 같다
        b.moveTo({2, 2}, false);
        b.insert("<TextBlock text=\"새\"/>\n  ", false);
        CHECK(has(kinds(2), CodeTokenKind::Keyword));
        CHECK(h.partialSyncs() == 1);
        CHECK(h.fullSyncs() == 1);
        std::string joined;
        for (usize l = 0; l < b.lineCount(); ++l) {
            joined += (l > 0 ? "\n" : "") + std::string(b.line(l));
        }
        CHECK(h.documentText() == joined);
        // 여러 편집 · 되돌리기 뒤에도 같다 (한글 · 줄 잇기 · 줄 나누기)
        for (int i = 0; i < 40; ++i) {
            const usize line = static_cast<usize>(i * 7) % b.lineCount();
            b.moveTo({line, static_cast<usize>(i) % (b.line(line).size() + 1)}, false);
            if (i % 3 == 0) {
                b.insert("가<", false);
            } else if (i % 3 == 1) {
                b.eraseBack();
            } else {
                b.newline();
            }
            if (i % 5 == 0) {
                (void)b.undo();
            }
            (void)kinds(0);
        }
        joined.clear();
        for (usize l = 0; l < b.lineCount(); ++l) {
            joined += (l > 0 ? "\n" : "") + std::string(b.line(l));
        }
        CHECK(h.documentText() == joined);
        // 다른 버퍼 · 언어 바꾸기는 처음부터
        CodeBuffer css(".title {\r\n  color: #ffffff;\r\n}\r\n");
        h.setLanguage(gcore::SyntaxLanguage::gcss);
        std::vector<editor::gui::CodeSpan> spans;
        h.spans(css, 1, spans);
        CHECK_FALSE(spans.empty());
        CHECK(h.documentText() == ".title {\n  color: #ffffff;\n}\n"); // CRLF 문서도 "\n" 으로 (줄 기준 바이트가 같다)
        CHECK(h.fullSyncs() == 2);
        CHECK(GuiSyntaxHighlighter::tokenKind(gcore::SyntaxTokenKind::operator_token) == CodeTokenKind::Punct);
        CHECK(GuiSyntaxHighlighter::tokenKind(gcore::SyntaxTokenKind::identifier) == CodeTokenKind::Text);
    }

    TEST_CASE("gui syntax adapter (ADR-0236): 큰 GXML — 처음 맞추기 · 가운데 편집 뒤 보이는 줄 칠하기 시간 (MESSAGE)") {
        using editor::gui::GuiSyntaxHighlighter;
        std::string big;
        for (int i = 0; i < 5000; ++i) {
            big += std::format("  <Button id=\"b{}\" class=\"wide\" text=\"단추 {}\" onClick=\"press_{}\"/> <!-- {} -->\n", i, i, i, i);
        }
        CodeBuffer b(big);
        GuiSyntaxHighlighter h(graphics_ui::core::SyntaxLanguage::gxml);
        std::vector<editor::gui::CodeSpan> spans;
        const auto paint = [&] {
            for (usize l = 2500; l < 2540; ++l) {
                spans.clear();
                h.spans(b, l, spans);
            }
        };
        const auto t0 = std::chrono::steady_clock::now();
        paint();
        const auto t1 = std::chrono::steady_clock::now();
        b.moveTo({2510, 4}, false);
        b.insert("x", true);
        paint();
        const auto t2 = std::chrono::steady_clock::now();
        CHECK_FALSE(spans.empty());
        CHECK(h.partialSyncs() == 1);
        const auto ms = [](auto d) { return std::chrono::duration<double, std::milli>(d).count(); };
        MESSAGE("GraphicsUI 강조기 5000 줄 GXML: 처음 " << ms(t1 - t0) << " ms · 가운데 한 글자 뒤 " << ms(t2 - t1) << " ms (40 줄 칠하기 포함, Debug)");
    }

    TEST_CASE("code buffer multi-cursor (IDE-P5-04, ADR-0238): 더하기 · 합치기 · 치기 · 지우기 · Enter · Tab · 한 되돌리기 단계 · 옮기기 · "
              "다음 같은 글 · 모든 같은 글 · 붙여넣기 나누기 · 줄 단위 일은 하나로") {
        CodeBuffer b("let a = 1\nlet b = 2\nlet c = 3");
        b.moveTo({0, 0}, false);
        b.addSelection({{1, 0}, {1, 0}});
        b.addSelection({{2, 0}, {2, 0}});
        CHECK(b.multi());
        CHECK(b.selection().caret == CodePos{2, 0}); // 새 것이 주 선택
        CHECK(b.selections().size() == 3);
        b.addSelection({{1, 0}, {1, 0}}); // 같은 자리 — 합친다
        CHECK(b.selections().size() == 3);
        // 치기 — 커서마다, 한 되돌리기 단계
        b.insert("const ", true);
        CHECK(b.text() == "const let a = 1\nconst let b = 2\nconst let c = 3");
        CHECK(b.selections() == std::vector<CodeSelection>{{{0, 6}, {0, 6}}, {{1, 6}, {1, 6}}, {{2, 6}, {2, 6}}});
        // 낱말 지우기 (Ctrl+Backspace) — 커서마다
        b.eraseBack(true);
        CHECK(b.text() == "let a = 1\nlet b = 2\nlet c = 3");
        REQUIRE(b.undo());
        CHECK(b.text() == "const let a = 1\nconst let b = 2\nconst let c = 3");
        CHECK(b.selections().size() == 3); // 되돌리면 커서들도
        REQUIRE(b.undo());
        CHECK(b.text() == "let a = 1\nlet b = 2\nlet c = 3");
        CHECK(b.selections().size() == 3);
        REQUIRE(b.redo());
        CHECK(b.text() == "const let a = 1\nconst let b = 2\nconst let c = 3");
        CHECK(b.selections().size() == 3);
        REQUIRE(b.undo());
        // 옮기기 — 커서마다 (End), 끝에 붙이기
        b.forEachSelection([&b] { b.moveEnd(false); });
        CHECK(b.selections() == std::vector<CodeSelection>{{{0, 9}, {0, 9}}, {{1, 9}, {1, 9}}, {{2, 9}, {2, 9}}});
        b.insert(";", true);
        CHECK(b.text() == "let a = 1;\nlet b = 2;\nlet c = 3;");
        // Enter — 커서마다 들여쓰기를 잇는다, Tab — 커서마다 빈칸
        b.newline();
        CHECK(b.lineCount() == 6);
        CHECK(b.line(1).empty());
        CHECK(b.line(5).empty());
        b.indent();
        CHECK(b.line(1) == "    ");
        CHECK(b.line(3) == "    ");
        // Backspace 를 겹치게 — 줄 처음 커서들이 앞 줄과 이어져도 편집이 겹치지 않는다
        b.eraseBack();
        b.eraseBack();
        CHECK(b.text() == "let a = 1;\n  \nlet b = 2;\n  \nlet c = 3;\n  ");
        b.eraseBack(true); // 남은 빈칸
        b.eraseBack();     // 줄 처음 — 앞 줄과 잇는다 (커서마다)
        CHECK(b.text() == "let a = 1;\nlet b = 2;\nlet c = 3;");
        CHECK(b.selections() == std::vector<CodeSelection>{{{0, 10}, {0, 10}}, {{1, 10}, {1, 10}}, {{2, 10}, {2, 10}}});
        // 줄 단위 일 (줄 옮기기) 은 주 커서만 — 더한 것은 버린다
        b.setText("x\ny\nz");
        b.moveTo({0, 0}, false);
        b.addSelection({{2, 0}, {2, 0}});
        REQUIRE(b.moveLines(false));
        CHECK(b.text() == "x\nz\ny");
        CHECK_FALSE(b.multi());
        // 자리 정하기 (moveTo · setSelection · selectAll) 는 하나로
        b.addSelection({{0, 0}, {0, 0}});
        CHECK(b.multi());
        b.moveTo({1, 0}, false);
        CHECK_FALSE(b.multi());

        // 다음 같은 글 (Ctrl+D) — 빈 선택이면 낱말, 다음 곳 · 끝이면 처음부터 · 이미 고른 곳은 건너뛴다
        CodeBuffer d("foo bar foo\nfoo baz");
        d.moveTo({0, 5}, false);
        REQUIRE(d.addNextOccurrence());
        CHECK(d.selection() == CodeSelection{{0, 4}, {0, 7}}); // "bar"
        CHECK_FALSE(d.addNextOccurrence());                   // 다른 "bar" 없음
        d.moveTo({0, 0}, false);
        REQUIRE(d.addNextOccurrence()); // "foo"
        REQUIRE(d.addNextOccurrence());
        CHECK(d.selection() == CodeSelection{{0, 8}, {0, 11}});
        REQUIRE(d.addNextOccurrence());
        CHECK(d.selection() == CodeSelection{{1, 0}, {1, 3}});
        CHECK_FALSE(d.addNextOccurrence()); // 셋 다 골랐다
        d.insert("qux", true);
        CHECK(d.text() == "qux bar qux\nqux baz");
        // 모든 같은 글 (Ctrl+Shift+L)
        d.moveTo({0, 1}, false);
        CHECK(d.selectAllOccurrences() == 3);
        d.eraseBack();
        CHECK(d.text() == " bar \n baz");

        // 붙여넣기 — 줄 수가 커서 수와 같으면 나눈다, 아니면 모두에 같은 글
        CodeBuffer p("a\nb");
        p.moveTo({0, 1}, false);
        p.addSelection({{1, 1}, {1, 1}});
        p.insertEach("1\n2");
        CHECK(p.text() == "a1\nb2");
        p.insertEach("!");
        CHECK(p.text() == "a1!\nb2!");
        p.insertEach("x\ny\nz");
        CHECK(p.text() == "a1!x\ny\nz\nb2!x\ny\nz");
    }

    TEST_CASE("code editor multi-cursor (ADR-0238): Alt+누르기 · Ctrl+Alt+↓ · Ctrl+D · Esc · 커서마다 치기 · 옮기기 · 복사 · 그리기") {
        Fixture f("one\ntwo\nthree");
        CodeEditor& ed = f.screen.ed;
        // Ctrl+Alt+↓ — 아래 줄에 커서 둘 더
        f.key(Key::Down, Modifiers::kCtrl | Modifiers::kAlt);
        f.key(Key::Down, Modifiers::kCtrl | Modifiers::kAlt);
        CHECK(ed.buffer().selections().size() == 3);
        f.type(U">");
        CHECK(ed.text() == ">one\n>two\n>three");
        // 옮기기 — 커서마다
        f.key(Key::End);
        f.type(U"<");
        CHECK(ed.text() == ">one<\n>two<\n>three<");
        // 그리기 — 커서마다 캐럿 (포커스 — 캐럿 사각형 셋)
        REQUIRE(f.host->frame(f.host->viewport()));
        CHECK(ed.buffer().selections().size() == 3);
        // 복사 — 선택들을 줄로 잇는다
        f.key(Key::Home, Modifiers::kShift);
        f.key(Key::C, Modifiers::kCtrl);
        CHECK(f.clipboard == ">one<\n>two<\n>three<");
        // Esc — 하나로 (화면으로 가지 않는다), 다음 Esc 는 화면의 것
        f.key(Key::Escape);
        CHECK_FALSE(ed.buffer().multi());
        CHECK(f.screen.hooked.empty());
        f.key(Key::Escape);
        CHECK(f.screen.hooked == std::vector<gui::KeyCode>{gui::escape_key});
        // Ctrl+Z — 한 단계씩 (치기 둘)
        f.key(Key::Z, Modifiers::kCtrl);
        CHECK(ed.text() == ">one\n>two\n>three");
        f.key(Key::Z, Modifiers::kCtrl);
        CHECK(ed.text() == "one\ntwo\nthree");
        // Alt+누르기 — 그 자리에 커서
        ed.buffer().moveTo({0, 0}, false);
        const Vec2 at = f.at(2, 2);
        // 마우스 이벤트에는 수식 키가 없다 — 호스트는 마지막 키의 수식 키를 쓴다 (Alt 를 누른 채)
        f.feed(std::array<PlatformEvent, 5>{KeyDown{Key::LeftAlt, 0, Modifiers{Modifiers::kAlt}, false}, MouseMove{at, {}},
                                            MouseButtonDown{MouseButton::Left, at, 1}, MouseButtonUp{MouseButton::Left, at},
                                            KeyUp{Key::LeftAlt, 0, Modifiers{}}});
        CHECK(ed.buffer().selections().size() == 2);
        CHECK(ed.buffer().selection().caret.line == 2);
        // Ctrl+D — 낱말 → 다음 같은 글
        ed.setText("val x = val + val");
        f.key(Key::D, Modifiers::kCtrl);
        CHECK(ed.buffer().selectedText() == "val");
        f.key(Key::D, Modifiers::kCtrl);
        f.key(Key::D, Modifiers::kCtrl);
        CHECK(ed.buffer().selections().size() == 3);
        f.type(U"v");
        CHECK(ed.text() == "v x = v + v");
        // 짝 자동 닫기는 커서 하나일 때만
        ed.setEditing(editor::gui::codeEditingFor(editor::SyntaxLanguage::GenesyraScript));
        ed.setText("a\nb");
        f.key(Key::End);
        f.key(Key::Down, Modifiers::kCtrl | Modifiers::kAlt);
        f.key(Key::End);
        f.type(U"(");
        CHECK(ed.text() == "a(\nb(");
    }
}
