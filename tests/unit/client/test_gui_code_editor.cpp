// 코드 편집 컨트롤 (UI-R5-01, ADR-0202) — CodeBuffer (줄 버퍼 · 그래핌 경계 · 되돌리기) 와 CodeEditor (GraphicsUI 컴포넌트 하나 —
// 키 · 확정 글자 · 누르기 · 끌기 · 클립보드 · 가상 그리기). 창 · GPU 없이 (헤드리스 UiHost + 어림 글자 측정).

#include <doctest/doctest.h>

#include <array>
#include <format>
#include <span>
#include <string>
#include <vector>

#include "editor/gui/CodeBuffer.hpp"
#include "editor/gui/CodeEditor.hpp"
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
        if (auto r = ed.mount(host, node, [this] { ++changes; },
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
}
