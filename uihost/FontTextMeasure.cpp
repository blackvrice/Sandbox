#include "uihost/FontTextMeasure.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <utility>

#include "foundation/text/Utf8.hpp"

namespace sbx::uihost {
namespace {

// 큰 끝 (big-endian) — 글꼴 표는 모두 큰 끝. 범위를 넘으면 0 (parse 가 표 크기를 먼저 본다)
u32 be(std::span<const std::byte> b, usize at, usize n) noexcept {
    if (at > b.size() || n > b.size() - at) {
        return 0;
    }
    u32 v = 0;
    for (usize i = 0; i < n; ++i) {
        v = (v << 8) | static_cast<u32>(std::to_integer<u8>(b[at + i]));
    }
    return v;
}
u16 be16(std::span<const std::byte> b, usize at) noexcept {
    return static_cast<u16>(be(b, at, 2));
}
u32 be32(std::span<const std::byte> b, usize at) noexcept {
    return be(b, at, 4);
}
bool fits(std::span<const std::byte> b, usize at, usize n) noexcept {
    return at <= b.size() && n <= b.size() - at;
}

constexpr u32 tag(char a, char b, char c, char d) noexcept {
    return (static_cast<u32>(static_cast<u8>(a)) << 24) | (static_cast<u32>(static_cast<u8>(b)) << 16) |
           (static_cast<u32>(static_cast<u8>(c)) << 8) | static_cast<u32>(static_cast<u8>(d));
}

Error broken(std::string_view what) {
    return Error{ErrorCode::InvalidArgument, std::string("글꼴 표가 이상하다: ") + std::string(what)};
}

constexpr int kTabSpaces = 4;          // ImGui IM_TABSIZE
constexpr double kNoGlyphAdvance = 0.4; // ImGui — 대체 글자가 하나도 없을 때 크기 × 0.4

} // namespace

Expected<TrueTypeFont> TrueTypeFont::parse(std::vector<std::byte> bytes) {
    TrueTypeFont f;
    f.m_bytes = std::move(bytes);
    const std::span<const std::byte> b(f.m_bytes);
    if (!fits(b, 0, 12)) {
        return std::unexpected(broken("너무 짧다"));
    }
    usize font = 0;
    if (be32(b, 0) == tag('t', 't', 'c', 'f')) { // 모음 — 첫 글꼴
        if (!fits(b, 12, 4)) {
            return std::unexpected(broken("ttc 머리"));
        }
        font = be32(b, 12);
    }
    if (!fits(b, font, 12)) {
        return std::unexpected(broken("표 목록"));
    }
    const u32 count = be16(b, font + 4);
    if (!fits(b, font + 12, static_cast<usize>(count) * 16)) {
        return std::unexpected(broken("표 목록"));
    }
    usize head = 0, hhea = 0, hmtx = 0, maxp = 0, cmap = 0;
    usize hmtxLength = 0, cmapLength = 0;
    for (u32 i = 0; i < count; ++i) {
        const usize r = font + 12 + static_cast<usize>(i) * 16;
        const u32 t = be32(b, r);
        const usize offset = be32(b, r + 8);
        const usize length = be32(b, r + 12);
        if (!fits(b, offset, length)) {
            return std::unexpected(broken("표가 파일 밖"));
        }
        if (t == tag('h', 'e', 'a', 'd')) {
            head = offset;
        } else if (t == tag('h', 'h', 'e', 'a')) {
            hhea = offset;
        } else if (t == tag('h', 'm', 't', 'x')) {
            hmtx = offset;
            hmtxLength = length;
        } else if (t == tag('m', 'a', 'x', 'p')) {
            maxp = offset;
        } else if (t == tag('c', 'm', 'a', 'p')) {
            cmap = offset;
            cmapLength = length;
        }
    }
    if (head == 0 || hhea == 0 || hmtx == 0 || maxp == 0 || cmap == 0 || !fits(b, head, 54) || !fits(b, hhea, 36) ||
        !fits(b, maxp, 6)) {
        return std::unexpected(broken("head · hhea · hmtx · maxp · cmap 가운데 없는 것"));
    }
    f.m_unitsPerEm = be16(b, head + 18);
    f.m_ascender = static_cast<i16>(be16(b, hhea + 4));
    f.m_descender = static_cast<i16>(be16(b, hhea + 6));
    f.m_hmetrics = be16(b, hhea + 34);
    f.m_glyphs = be16(b, maxp + 4);
    f.m_hmtx = hmtx;
    if (f.m_hmetrics == 0 || static_cast<usize>(f.m_hmetrics) * 4 > hmtxLength || f.lineUnits() <= 0) {
        return std::unexpected(broken("hmtx · 세로 단위"));
    }
    // 유니코드 부분 표: (3,10) · (0,4) · (0,6) 형식 12 → (3,1) · (0,3) 형식 4 (stb_truetype 와 같은 뜻)
    const u32 tables = fits(b, cmap, 4) ? be16(b, cmap + 2) : 0;
    usize best = 0;
    u16 bestFormat = 0;
    int bestRank = 0;
    for (u32 i = 0; i < tables && fits(b, cmap + 4 + static_cast<usize>(i) * 8, 8); ++i) {
        const usize r = cmap + 4 + static_cast<usize>(i) * 8;
        const u16 platform = be16(b, r);
        const u16 encoding = be16(b, r + 2);
        const usize sub = cmap + be32(b, r + 4);
        if (sub >= cmap + cmapLength || !fits(b, sub, 2)) {
            continue;
        }
        const u16 format = be16(b, sub);
        const bool unicode = (platform == 0) || (platform == 3 && (encoding == 1 || encoding == 10));
        int rank = 0;
        if (unicode && format == 12) {
            rank = 2;
        } else if (unicode && format == 4) {
            rank = 1;
        }
        if (rank > bestRank) {
            bestRank = rank;
            best = sub;
            bestFormat = format;
        }
    }
    if (bestRank == 0) {
        return std::unexpected(broken("유니코드 cmap (형식 4 · 12) 이 없다"));
    }
    f.m_cmap = best;
    f.m_cmapFormat = bestFormat;
    return f;
}

Expected<TrueTypeFont> TrueTypeFont::load(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        return makeError(ErrorCode::NotFound, "글꼴 파일을 열지 못했다: " + file.generic_string());
    }
    std::vector<char> raw{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    std::vector<std::byte> bytes(raw.size());
    std::transform(raw.begin(), raw.end(), bytes.begin(), [](char c) { return static_cast<std::byte>(c); });
    auto f = parse(std::move(bytes));
    if (!f) {
        return makeError(f.error().code, f.error().message + " (" + file.generic_string() + ")");
    }
    return f;
}

std::optional<u32> TrueTypeFont::glyph(char32_t cp) const noexcept {
    const std::span<const std::byte> b(m_bytes);
    u32 g = 0;
    if (m_cmapFormat == 12) {
        const u32 groups = be32(b, m_cmap + 12);
        u32 lo = 0, hi = groups;
        while (lo < hi) { // 묶음은 시작 순 — 이분 탐색
            const u32 mid = lo + (hi - lo) / 2;
            const usize at = m_cmap + 16 + static_cast<usize>(mid) * 12;
            const u32 start = be32(b, at);
            const u32 end = be32(b, at + 4);
            if (cp < start) {
                hi = mid;
            } else if (cp > end) {
                lo = mid + 1;
            } else {
                g = be32(b, at + 8) + (static_cast<u32>(cp) - start);
                break;
            }
        }
    } else if (m_cmapFormat == 4 && cp <= 0xFFFF) {
        const usize segX2 = be16(b, m_cmap + 6);
        const usize ends = m_cmap + 14;
        const usize starts = ends + segX2 + 2;
        const usize deltas = starts + segX2;
        const usize ranges = deltas + segX2;
        for (usize s = 0; s < segX2; s += 2) { // 끝 순 — 처음으로 끝 ≥ cp 인 칸
            if (be16(b, ends + s) < cp) {
                continue;
            }
            const u16 start = be16(b, starts + s);
            if (start > cp) {
                break;
            }
            const u16 delta = be16(b, deltas + s);
            const u16 range = be16(b, ranges + s);
            if (range == 0) {
                g = static_cast<u16>(cp + delta);
            } else {
                const usize at = ranges + s + range + 2 * (static_cast<usize>(cp) - start);
                const u16 raw = be16(b, at);
                g = raw == 0 ? 0 : static_cast<u16>(raw + delta);
            }
            break;
        }
    }
    if (g == 0 || g >= m_glyphs) {
        return std::nullopt;
    }
    return g;
}

u32 TrueTypeFont::advance(u32 glyph) const noexcept {
    const u32 i = std::min(glyph, m_hmetrics - 1); // 끝 뒤의 글리프는 마지막 advance (hmtx 규칙)
    return be16(std::span<const std::byte>(m_bytes), m_hmtx + static_cast<usize>(i) * 4);
}

Expected<void> FontTextMeasure::addFont(const std::filesystem::path& file) {
    auto f = TrueTypeFont::load(file);
    if (!f) {
        return std::unexpected(f.error());
    }
    addFont(std::move(*f));
    return {};
}

void FontTextMeasure::addFont(TrueTypeFont font) {
    m_fonts.push_back(std::move(font));
    // ImGui 의 대체 글자: U+FFFD → '?' → ' ' 의 처음 있는 것 (사슬 전체에서)
    m_fallback = kNoGlyphAdvance;
    for (const char32_t cp : {char32_t{0xFFFD}, char32_t{'?'}, char32_t{' '}}) {
        if (const auto a = find(cp)) {
            m_fallback = *a;
            break;
        }
    }
    m_tab = find(U' ').value_or(m_fallback) * kTabSpaces;
}

std::optional<double> FontTextMeasure::find(char32_t cp) const {
    for (const TrueTypeFont& f : m_fonts) {
        if (const auto g = f.glyph(cp)) {
            return static_cast<double>(f.advance(*g)) / static_cast<double>(f.lineUnits());
        }
    }
    return std::nullopt;
}

bool FontTextMeasure::hasGlyph(char32_t cp) const {
    return m_fonts.empty() ? cp < 0x80 : find(cp).has_value();
}

double FontTextMeasure::advance(char32_t cp) const {
    if (cp == U'\t') {
        return m_tab;
    }
    return find(cp).value_or(m_fallback);
}

gui::LayoutSize FontTextMeasure::measure(std::string_view utf8, double emSize) const {
    if (m_fonts.empty()) {
        return ApproxTextMeasure{}.measure(utf8, emSize);
    }
    // ImGui ImFontCalcTextSizeEx 와 같은 흐름 (줄 바꿈 · 끝 줄 높이)
    double width = 0.0;
    double height = 0.0;
    double line = 0.0;
    usize pos = 0;
    while (pos < utf8.size()) {
        const char32_t cp = utf8::decodeNext(utf8, pos);
        if (cp == U'\n') {
            width = std::max(width, line);
            height += emSize;
            line = 0.0;
            continue;
        }
        if (cp == U'\r') {
            continue;
        }
        line += advance(cp) * emSize;
    }
    width = std::max(width, line);
    if (line > 0.0 || height == 0.0) {
        height += emSize;
    }
    return {width, height};
}

} // namespace sbx::uihost
