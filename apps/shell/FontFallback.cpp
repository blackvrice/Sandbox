#include "apps/shell/FontFallback.hpp"

#include <algorithm>
#include <format>
#include <fstream>
#include <iterator>
#include <system_error>

#include "foundation/text/Utf8.hpp"

namespace sbx::appshell {

std::vector<FontGroup> defaultFontGroups() {
#ifdef _WIN32
    // 맑은 고딕 (한국어 + 기본 라틴) · Segoe UI (라틴 확장 · 그리스 · 키릴) · Segoe UI Symbol (기호 · □)
    return {{"C:/Windows/Fonts/malgun.ttf"}, {"C:/Windows/Fonts/segoeui.ttf"}, {"C:/Windows/Fonts/seguisym.ttf"}};
#elif defined(__linux__)
    return {{"/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
             "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc",
             "/usr/share/fonts/google-noto-cjk/NotoSansCJK-Regular.ttc",
             "/usr/share/fonts/truetype/nanum/NanumGothic.ttf", "/usr/share/fonts/nanum/NanumGothic.ttf"},
            {"/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", "/usr/share/fonts/dejavu/DejaVuSans.ttf"},
            {"/usr/share/fonts/truetype/noto/NotoSansSymbols2-Regular.ttf",
             "/usr/share/fonts/noto/NotoSansSymbols2-Regular.ttf"}};
#elif defined(__APPLE__)
    return {{"/System/Library/Fonts/AppleSDGothicNeo.ttc", "/Library/Fonts/NanumGothic.ttf",
             "/System/Library/Fonts/Supplemental/AppleGothic.ttf"},
            {"/System/Library/Fonts/Helvetica.ttc"},
            {"/System/Library/Fonts/Apple Symbols.ttf"}};
#else
    return {};
#endif
}

FontChain buildFontChain(const std::filesystem::path& font, std::span<const std::filesystem::path> settingsFonts,
                         std::span<const FontGroup> osGroups,
                         const std::function<bool(const std::filesystem::path&)>& exists) {
    FontChain chain;
    const auto add = [&](const std::filesystem::path& p) {
        if (std::find(chain.files.begin(), chain.files.end(), p) == chain.files.end()) {
            chain.files.push_back(p);
        }
    };
    if (!font.empty()) {
        if (exists(font)) {
            add(font);
        } else {
            chain.warnings.push_back(std::format("UI 폰트 '{}' 이 없다 — 다른 폰트로", font.generic_string()));
        }
    }
    for (usize i = 0; i < settingsFonts.size() && i < kMaxSettingsFonts; ++i) {
        if (exists(settingsFonts[i])) {
            add(settingsFonts[i]);
        } else {
            chain.warnings.push_back(
                std::format("client.json fonts 의 '{}' 이 없다 — 건너뛴다", settingsFonts[i].generic_string()));
        }
    }
    for (const FontGroup& g : osGroups) {
        const auto found = std::find_if(g.begin(), g.end(), exists);
        if (found != g.end()) {
            add(*found);
        }
    }
    return chain;
}

bool GlyphCoverage::has(char32_t cp) {
    if (cp < 0x20 || cp == m_replacement) {
        return true; // 제어 글자는 그리지 않는다 — 덮지 않는다
    }
    const auto it = m_cache.find(cp);
    if (it != m_cache.end()) {
        return it->second;
    }
    const bool found = m_has(cp);
    m_cache.emplace(cp, found);
    if (!found) {
        m_newMissing.push_back(cp);
    }
    return found;
}

std::string GlyphCoverage::cover(std::string_view text) {
    // 대부분은 모두 있다 — 바뀔 때만 새 글을 만든다
    usize pos = 0;
    bool all = true;
    while (pos < text.size()) {
        if (!has(utf8::decodeNext(text, pos))) {
            all = false;
        }
    }
    if (all) {
        return std::string(text);
    }
    std::string out;
    out.reserve(text.size());
    pos = 0;
    while (pos < text.size()) {
        const char32_t cp = utf8::decodeNext(text, pos);
        utf8::append(out, has(cp) ? cp : m_replacement);
    }
    return out;
}

std::vector<char32_t> GlyphCoverage::takeMissing() {
    std::vector<char32_t> out;
    out.swap(m_newMissing);
    return out;
}

std::string describeCodepoint(char32_t cp) {
    std::string glyph;
    utf8::append(glyph, cp);
    return std::format("U+{:04X} '{}'", static_cast<u32>(cp), glyph);
}

std::vector<SystemUiFont> systemUiFonts() {
    std::vector<FontGroup> groups = defaultFontGroups();
    const auto group = [&groups](usize i) { return i < groups.size() ? groups[i] : FontGroup{}; };
#ifdef _WIN32
    return {{"Malgun Gothic", group(0)}, {"Segoe UI", group(1)}};
#elif defined(__APPLE__)
    return {{"Apple SD Gothic Neo", group(0)}, {"Helvetica", group(1)}};
#else
    return {{"Noto Sans CJK KR", group(0)}, {"DejaVu Sans", group(1)}};
#endif
}

namespace {

// 큰 끝 (big-endian) 정수 — 글꼴 표는 모두 큰 끝
std::optional<u32> be(std::span<const std::byte> b, usize at, usize n) {
    if (at > b.size() || n > b.size() - at) {
        return std::nullopt;
    }
    u32 v = 0;
    for (usize i = 0; i < n; ++i) {
        v = (v << 8) | static_cast<u32>(std::to_integer<u8>(b[at + i]));
    }
    return v;
}

// 첫 글꼴 (모음 'ttcf' 면 그 첫째) 의 표 하나의 자리
std::optional<u32> tableOffset(std::span<const std::byte> file, u32 wanted) {
    usize font = 0; // 표 목록 (offset table) 의 자리
    const auto tag = be(file, 0, 4);
    if (!tag) {
        return std::nullopt;
    }
    if (*tag == 0x74746366u) { // 'ttcf' — 모음의 첫 글꼴
        const auto first = be(file, 12, 4);
        if (!first) {
            return std::nullopt;
        }
        font = *first;
    }
    const auto count = be(file, font + 4, 2);
    if (!count) {
        return std::nullopt;
    }
    for (u32 i = 0; i < *count; ++i) {
        const usize record = font + 12 + static_cast<usize>(i) * 16;
        const auto t = be(file, record, 4);
        const auto offset = be(file, record + 8, 4);
        if (!t || !offset) {
            return std::nullopt;
        }
        if (*t == wanted) {
            return offset;
        }
    }
    return std::nullopt;
}

std::vector<char> readAll(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        return {};
    }
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

} // namespace

std::optional<FontVerticalMetrics> readFontVerticalMetrics(std::span<const std::byte> file) {
    const auto head = tableOffset(file, 0x68656164u); // 'head'
    const auto hhea = tableOffset(file, 0x68686561u); // 'hhea'
    if (!head || !hhea) {
        return std::nullopt;
    }
    const auto upem = be(file, *head + 18, 2);
    const auto asc = be(file, *hhea + 4, 2);
    const auto desc = be(file, *hhea + 6, 2);
    if (!upem || !asc || !desc) {
        return std::nullopt;
    }
    return FontVerticalMetrics{static_cast<u16>(*upem), static_cast<i16>(static_cast<u16>(*asc)), static_cast<i16>(static_cast<u16>(*desc))};
}

std::optional<FontVerticalMetrics> readFontVerticalMetrics(const std::filesystem::path& file) {
    const std::vector<char> bytes = readAll(file);
    return readFontVerticalMetrics(std::as_bytes(std::span(bytes)));
}

std::optional<std::string> readFontFamilyName(std::span<const std::byte> file) {
    const auto table = tableOffset(file, 0x6E616D65u); // 'name'
    if (!table) {
        return std::nullopt;
    }
    const auto count = be(file, *table + 2, 2);
    const auto storage = be(file, *table + 4, 2);
    if (!count || !storage) {
        return std::nullopt;
    }
    // 점수: 이름 16 > 1, Windows 영어 > Windows 다른 말 > Mac Roman. 같은 점수면 앞의 것
    std::optional<std::string> best;
    int bestScore = 0;
    for (u32 i = 0; i < *count; ++i) {
        const usize r = *table + 6 + static_cast<usize>(i) * 12;
        const auto platform = be(file, r, 2);
        const auto encoding = be(file, r + 2, 2);
        const auto language = be(file, r + 4, 2);
        const auto nameId = be(file, r + 6, 2);
        const auto length = be(file, r + 8, 2);
        const auto offset = be(file, r + 10, 2);
        if (!platform || !encoding || !language || !nameId || !length || !offset) {
            return best;
        }
        if (*nameId != 16 && *nameId != 1) {
            continue;
        }
        const bool windows = *platform == 3 && (*encoding == 1 || *encoding == 10);
        const bool mac = *platform == 1 && *encoding == 0;
        if (!windows && !mac) {
            continue;
        }
        const int score = (*nameId == 16 ? 10 : 0) + (windows ? (*language == 0x0409 ? 3 : 2) : 1);
        if (score <= bestScore) {
            continue;
        }
        const usize at = *table + *storage + *offset;
        if (at > file.size() || *length > file.size() - at) {
            continue;
        }
        std::string name;
        if (windows) { // UTF-16BE (대리 쌍 포함)
            for (usize k = 0; k + 1 < *length; k += 2) {
                u32 cp = *be(file, at + k, 2);
                if (cp >= 0xD800 && cp < 0xDC00 && k + 3 < *length) {
                    const u32 lo = *be(file, at + k + 2, 2);
                    if (lo >= 0xDC00 && lo < 0xE000) {
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                        k += 2;
                    }
                }
                utf8::append(name, static_cast<char32_t>(cp));
            }
        } else {
            for (usize k = 0; k < *length; ++k) {
                const u8 c = std::to_integer<u8>(file[at + k]);
                if (c < 0x80) {
                    name.push_back(static_cast<char>(c));
                }
            }
        }
        if (!name.empty()) {
            best = std::move(name);
            bestScore = score;
        }
    }
    return best;
}

std::optional<std::string> readFontFamilyName(const std::filesystem::path& file) {
    const std::vector<char> bytes = readAll(file);
    return readFontFamilyName(std::as_bytes(std::span(bytes)));
}

UiTextFonts loadUiTextFonts(const std::filesystem::path& font, std::span<const std::filesystem::path> settingsFonts) {
    UiTextFonts out;
    const std::vector<FontGroup> groups = defaultFontGroups();
    const FontChain chain = buildFontChain(font, settingsFonts, groups, [](const std::filesystem::path& p) {
        std::error_code ec;
        return std::filesystem::is_regular_file(p, ec);
    });
    out.warnings = chain.warnings;
    for (const std::filesystem::path& p : chain.files) {
        if (auto r = out.measure.addFont(p); !r) {
            out.warnings.push_back(std::format("UI 폰트 '{}' 을 읽지 못했다 — 건너뛴다 ({})", p.generic_string(), r.error().message));
            continue;
        }
        out.files.push_back(p);
        out.name += (out.name.empty() ? "" : " + ") + p.filename().generic_string();
    }
    if (out.name.empty()) {
        out.name = "어림 (글꼴 없음 — --font 로 지정)";
    }
    return out;
}

double pixelHeightToEm(const FontVerticalMetrics& m) noexcept {
    const int height = static_cast<int>(m.ascender) - static_cast<int>(m.descender);
    if (m.unitsPerEm == 0 || height <= 0) {
        return 1.0;
    }
    return static_cast<double>(m.unitsPerEm) / static_cast<double>(height);
}

} // namespace sbx::appshell
