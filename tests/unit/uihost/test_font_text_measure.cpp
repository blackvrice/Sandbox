// ADR-0285: 글꼴 파일로 글자 크기 재기 (ImGui 없이) — 만든 작은 글꼴 (cmap 형식 4 · 12 · hmtx · maxp · head · hhea) 로 글리프 찾기 ·
// advance · ImGui 와 같은 규칙 (크기 = 줄 높이, 사슬의 처음 글꼴, 줄 바꿈 · 탭 · 대체 글자 · 끝 줄) 을 본다. 실제 글꼴과 ImGui 의 값이
// 같은지는 unit_client (test_font_fallback — ImGui 가 있는 쪽) 가 본다.
#include <doctest/doctest.h>

#include <cstddef>
#include <utility>
#include <vector>

#include "uihost/FontTextMeasure.hpp"

using namespace sbx;
using sbx::uihost::FontTextMeasure;
using sbx::uihost::TrueTypeFont;

namespace {

struct Bytes {
    std::vector<std::byte> b;
    usize size() const { return b.size(); }
    void u16v(u32 v) {
        b.push_back(static_cast<std::byte>((v >> 8) & 0xFF));
        b.push_back(static_cast<std::byte>(v & 0xFF));
    }
    void u32v(u32 v) {
        u16v(v >> 16);
        u16v(v & 0xFFFF);
    }
    void zeros(usize n) { b.insert(b.end(), n, std::byte{0}); }
    void append(const Bytes& o) { b.insert(b.end(), o.b.begin(), o.b.end()); }
};

struct Map {
    char32_t first, last;
    u32 glyph; // first 의 글리프 (차례로 늘어난다)
};

// 형식 4 (BMP) 또는 12 의 유니코드 cmap 하나 — 형식 4 는 첫 칸을 glyphIdArray (idRangeOffset) 로, 나머지는 idDelta 로
Bytes cmapTable(int format, const std::vector<Map>& maps) {
    Bytes sub;
    if (format == 12) {
        sub.u16v(12);
        sub.u16v(0);
        sub.u32v(static_cast<u32>(16 + maps.size() * 12));
        sub.u32v(0);
        sub.u32v(static_cast<u32>(maps.size()));
        for (const Map& m : maps) {
            sub.u32v(m.first);
            sub.u32v(m.last);
            sub.u32v(m.glyph);
        }
    } else {
        std::vector<Map> segs = maps;
        segs.push_back({0xFFFF, 0xFFFF, 0}); // 끝 칸
        const u32 segX2 = static_cast<u32>(segs.size() * 2);
        const usize arrayCount = maps.front().last - maps.front().first + 1;
        sub.u16v(4);
        sub.u16v(static_cast<u32>(16 + segs.size() * 8 + arrayCount * 2));
        sub.u16v(0);
        sub.u16v(segX2);
        sub.zeros(6); // searchRange · entrySelector · rangeShift (읽지 않는다)
        for (const Map& m : segs) {
            sub.u16v(m.last);
        }
        sub.u16v(0); // reservedPad
        for (const Map& m : segs) {
            sub.u16v(m.first);
        }
        for (usize i = 0; i < segs.size(); ++i) {
            const Map& m = segs[i];
            sub.u16v(i == 0 ? 0 : (i + 1 == segs.size() ? 1 : static_cast<u32>((m.glyph - m.first) & 0xFFFF)));
        }
        for (usize i = 0; i < segs.size(); ++i) { // 첫 칸만 glyphIdArray — 자기 자리에서 배열까지의 바이트
            sub.u16v(i == 0 ? static_cast<u32>((segs.size() - i) * 2) : 0);
        }
        for (usize k = 0; k < arrayCount; ++k) {
            sub.u16v(maps.front().glyph + static_cast<u32>(k));
        }
    }
    Bytes t;
    t.u16v(0);
    t.u16v(1);
    t.u16v(3);
    t.u16v(format == 12 ? 10 : 1);
    t.u32v(12);
    t.append(sub);
    return t;
}

// 글리프 수 = advances 크기 + extra (뒤의 것은 마지막 advance — hmtx 규칙)
std::vector<std::byte> makeFont(int format, i32 asc, i32 desc, const std::vector<u32>& advances, u32 extra,
                                const std::vector<Map>& maps, bool collection = false) {
    Bytes head, hhea, hmtx, maxp;
    head.zeros(18);
    head.u16v(1000);
    head.zeros(54 - 20);
    hhea.zeros(4);
    hhea.u16v(static_cast<u32>(static_cast<u16>(asc)));
    hhea.u16v(static_cast<u32>(static_cast<u16>(desc)));
    hhea.zeros(34 - 8);
    hhea.u16v(static_cast<u32>(advances.size()));
    for (const u32 a : advances) {
        hmtx.u16v(a);
        hmtx.u16v(0);
    }
    maxp.u32v(0x00005000);
    maxp.u16v(static_cast<u32>(advances.size() + extra));
    const Bytes cmap = cmapTable(format, maps);
    const std::vector<std::pair<const char*, const Bytes*>> tables{
        {"cmap", &cmap}, {"head", &head}, {"hhea", &hhea}, {"hmtx", &hmtx}, {"maxp", &maxp}};
    const usize base = collection ? 16 : 0; // 모음 머리 ('ttcf' · 판 · 수 · 첫 글꼴 자리)
    Bytes out;
    if (collection) {
        out.u32v(0x74746366u);
        out.u32v(0x00010000);
        out.u32v(1);
        out.u32v(static_cast<u32>(base));
    }
    out.u32v(0x00010000);
    out.u16v(static_cast<u32>(tables.size()));
    out.zeros(6);
    usize offset = base + 12 + tables.size() * 16;
    for (const auto& [name, t] : tables) {
        out.u32v((static_cast<u32>(name[0]) << 24) | (static_cast<u32>(name[1]) << 16) | (static_cast<u32>(name[2]) << 8) |
                 static_cast<u32>(name[3]));
        out.u32v(0);
        out.u32v(static_cast<u32>(offset));
        out.u32v(static_cast<u32>(t->size()));
        offset += t->size();
    }
    for (const auto& [name, t] : tables) {
        out.append(*t);
    }
    return out.b;
}

// 글꼴 A (형식 4, 줄 1000 단위): ' ' → 3 (배열), 'A' 'B' → 1 2 (delta). advance 0:500 · 1:600 · 2:250 (3 = 끝 뒤 → 250)
std::vector<std::byte> fontA(bool collection = false) {
    return makeFont(4, 800, -200, {500, 600, 250}, 1, {{U' ', U' ', 3}, {U'A', U'B', 1}}, collection);
}
// 글꼴 B (형식 12, 줄 2000 단위): '가' '각' → 1 2, '?' → 3, 'A' → 4 (A 가 먼저라 쓰이지 않는다)
std::vector<std::byte> fontB() {
    return makeFont(12, 1500, -500, {100, 1000, 400, 200, 2000}, 0, {{U'?', U'?', 3}, {U'A', U'A', 4}, {0xAC00, 0xAC01, 1}});
}

} // namespace

TEST_SUITE("uihost") {
    TEST_CASE("font text measure: cmap 4 · 12 글리프 · hmtx advance · 모음 (.ttc) · 깨진 글꼴 (ADR-0285)") {
        auto a = TrueTypeFont::parse(fontA());
        REQUIRE(a);
        CHECK(a->lineUnits() == 1000);
        CHECK(a->unitsPerEm() == 1000);
        CHECK(a->glyphCount() == 4);
        CHECK(a->glyph(U'A') == 1u);
        CHECK(a->glyph(U'B') == 2u);
        CHECK(a->glyph(U' ') == 3u);
        CHECK_FALSE(a->glyph(U'C'));
        CHECK_FALSE(a->glyph(0x1F600)); // 형식 4 는 BMP 만
        CHECK(a->advance(1) == 600);
        CHECK(a->advance(3) == 250); // numberOfHMetrics 뒤 = 마지막
        auto b = TrueTypeFont::parse(fontB());
        REQUIRE(b);
        CHECK(b->lineUnits() == 2000);
        CHECK(b->glyph(0xAC00) == 1u);
        CHECK(b->glyph(0xAC01) == 2u);
        CHECK_FALSE(b->glyph(0xAC02));
        CHECK(b->glyph(U'?') == 3u);
        auto c = TrueTypeFont::parse(fontA(true));
        REQUIRE(c);
        CHECK(c->glyph(U'B') == 2u);

        std::vector<std::byte> cut = fontA();
        cut.resize(40);
        CHECK_FALSE(TrueTypeFont::parse(cut));
        CHECK_FALSE(TrueTypeFont::parse({}));
        CHECK_FALSE(TrueTypeFont::load("no/such/font.ttf"));
        // cmap 이 유니코드 표가 아니면 거절
        std::vector<std::byte> noUnicode = fontA();
        noUnicode[12 + 5 * 16 + 4 + 1] = std::byte{9}; // 표 목록 바로 뒤가 cmap — 첫 기록의 platform 을 9 (모른다) 로
        CHECK_FALSE(TrueTypeFont::parse(noUnicode));
    }

    TEST_CASE("font text measure: ImGui 규칙 — 크기 = 줄 높이 · 사슬 · 줄 바꿈 · 탭 · 대체 글자 · 끝 줄 (ADR-0285)") {
        FontTextMeasure none;
        CHECK(none.measure("AB", 10.0).width == uihost::ApproxTextMeasure{}.measure("AB", 10.0).width); // 글꼴 없음 = 어림

        FontTextMeasure m;
        m.addFont(*TrueTypeFont::parse(fontA()));
        CHECK(m.fonts() == 1);
        CHECK(m.measure("AB", 10.0).width == doctest::Approx(8.5)); // (600 + 250) / 1000 × 10
        CHECK(m.measure("AB", 10.0).height == doctest::Approx(10.0));
        CHECK(m.measure("", 10.0).width == 0.0);
        CHECK(m.measure("", 10.0).height == doctest::Approx(10.0));
        CHECK(m.measure("A\tB", 10.0).width == doctest::Approx(6.0 + 10.0 + 2.5)); // 탭 = 공백 (250) × 4
        CHECK(m.measure("A\r\nAB", 10.0).width == doctest::Approx(8.5));
        CHECK(m.measure("A\r\nAB", 10.0).height == doctest::Approx(20.0));
        CHECK(m.measure("AB\n", 10.0).height == doctest::Approx(10.0)); // 끝 '\n' 뒤 빈 줄은 세지 않는다
        CHECK(m.measure("\n\nA", 10.0).height == doctest::Approx(30.0));
        // 대체: A 에는 U+FFFD · '?' 가 없고 ' ' 가 있다 → 공백 너비
        CHECK(m.measure("Z", 10.0).width == doctest::Approx(2.5));
        CHECK(m.measure("가", 10.0).width == doctest::Approx(2.5));

        m.addFont(*TrueTypeFont::parse(fontB()));
        CHECK(m.fonts() == 2);
        CHECK(m.measure("A", 20.0).width == doctest::Approx(12.0));   // 바탕 (A) 이 먼저 — B 의 'A' (2000) 가 아니다
        CHECK(m.measure("가각", 20.0).width == doctest::Approx(14.0)); // B: (1000 + 400) / 2000 × 20
        CHECK(m.advance(0xAC00) == doctest::Approx(0.5));
        // 대체 글자가 이제 '?' (B, 200 / 2000) — 사슬 전체에서 U+FFFD → '?' → ' '
        CHECK(m.measure("Z", 20.0).width == doctest::Approx(2.0));
        CHECK(m.measure("\xFF", 20.0).width == doctest::Approx(2.0)); // 잘못된 UTF-8 = U+FFFD → 없음 → 대체
    }
}
