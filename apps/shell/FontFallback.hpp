#pragma once
// 폰트 대체 (v0.7 M4-T2 (2) — ADR-0083 4, docs/20-CREATOR-ALPHA.md 5장). 사슬 고르기 · 글자 덮기 · 글꼴 파일 재기
// (loadUiTextFonts 가 사슬의 파일로 FontTextMeasure 를 만들고, 게임 UI 그리기가 GlyphCoverage 로 글자를 덮는다 — ADR-0288).
//
//   사슬   --font → client.json "fonts" (차례대로) → OS 기본 묶음 (묶음마다 처음 있는 파일 — 한국어 · 라틴 · 기호).
//          없는 파일은 건너뛴다 (--font · 설정의 것이면 경고), 같은 파일은 한 번. 첫 파일이 바탕, 나머지는 합친다 —
//          글자가 바탕에 없으면 다음 파일에서 (ImGui MergeMode)
//   덮기   사슬 어디에도 없는 글자는 대체 글자 (□ U+25A1 — 그것도 없으면 '?') 로 그리고, 처음 보는 코드 포인트만
//          takeMissing 에 (앱이 경고 한 번). 결과는 코드 포인트마다 캐시한다

#include <cstddef>
#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "foundation/types/Types.hpp"
#include "uihost/FontTextMeasure.hpp"

namespace sbx::appshell {

inline constexpr char32_t kMissingGlyph = 0x25A1; // □
inline constexpr usize kMaxSettingsFonts = 8;     // client.json fonts

using FontGroup = std::vector<std::filesystem::path>; // 서로 대신하는 파일 (처음 있는 것 하나)

// 이 OS 의 기본 묶음 (한국어 · 라틴 · 기호 — 있는지는 보지 않는다)
[[nodiscard]] std::vector<FontGroup> defaultFontGroups();

struct FontChain {
    std::vector<std::filesystem::path> files; // 첫째 = 바탕, 나머지 = 합칠 대체
    std::vector<std::string> warnings;        // 없는 --font · 설정 폰트
};

[[nodiscard]] FontChain buildFontChain(const std::filesystem::path& font,
                                       std::span<const std::filesystem::path> settingsFonts,
                                       std::span<const FontGroup> osGroups,
                                       const std::function<bool(const std::filesystem::path&)>& exists);

class GlyphCoverage {
public:
    // has = 사슬에 그 글자가 있는가 (ImGui — ImFont::IsGlyphInFont). replacement = 없는 글자 자리
    GlyphCoverage(std::function<bool(char32_t)> has, char32_t replacement)
        : m_has(std::move(has)), m_replacement(replacement) {}

    // 없는 글자를 대체 글자로 바꾼 글 (모두 있으면 그대로)
    [[nodiscard]] std::string cover(std::string_view text);
    // 새로 본 없는 코드 포인트 (차례대로) — 꺼내면 비운다
    [[nodiscard]] std::vector<char32_t> takeMissing();
    [[nodiscard]] char32_t replacement() const noexcept { return m_replacement; }

private:
    [[nodiscard]] bool has(char32_t cp);
    std::function<bool(char32_t)> m_has;
    char32_t m_replacement;
    std::unordered_map<char32_t, bool> m_cache;
    std::vector<char32_t> m_newMissing;
};

// "U+25A1 '□'" (경고 문장)
[[nodiscard]] std::string describeCodepoint(char32_t cp);

// GraphicsUI GPU 층 (UI-R1-10, ADR-0282) 의 글꼴 후보 (차례대로 — 처음 등록되는 것) — 시스템 글꼴 가족 이름 (GraphicsUI
// SdkRenderer::registerFont — 그 OS 의 글리프 공급자가 찾는 이름) 과 그 파일 (크기 기준 — readFontVerticalMetrics). 첫째 = 기본 묶음의
// 한국어 칸 (ImGui 사슬의 바탕과 같은 글꼴), 그 뒤 = 한국어 글꼴이 없는 기계 (서버판 Windows 등) 의 라틴 글꼴
struct SystemUiFont {
    std::string family;
    FontGroup files; // 처음 있는 것 하나
};
[[nodiscard]] std::vector<SystemUiFont> systemUiFonts();

// 글꼴 파일의 세로 단위 (TrueType · OpenType · 모음 .ttc 의 첫 글꼴): head.unitsPerEm · hhea.ascender · hhea.descender.
// 왜: ImGui (stb_truetype) 의 글꼴 크기는 "ascender − descender = 크기" (ScaleForPixelHeight), DirectWrite · CoreText 의 크기는
// em. 같은 글자 크기로 그리려면 em = 크기 × unitsPerEm / (ascender − descender) — pixelHeightToEm
struct FontVerticalMetrics {
    u16 unitsPerEm = 0;
    i16 ascender = 0;
    i16 descender = 0; // 보통 음수
};
[[nodiscard]] std::optional<FontVerticalMetrics> readFontVerticalMetrics(std::span<const std::byte> file);
[[nodiscard]] std::optional<FontVerticalMetrics> readFontVerticalMetrics(const std::filesystem::path& file);
// 글꼴 파일의 가족 이름 (name 표 — 첫 글꼴): 이름 16 (typographic family) 이 있으면 그것, 아니면 1 (family). Windows 표 (플랫폼 3 —
// UTF-16BE, 영어 0x0409 먼저) → Mac Roman (플랫폼 1 — ASCII 만). GPU 층이 설정 폰트를 시스템 가족으로 등록할 때 (SdkRenderer 는 이름만 받는다)
[[nodiscard]] std::optional<std::string> readFontFamilyName(std::span<const std::byte> file);
[[nodiscard]] std::optional<std::string> readFontFamilyName(const std::filesystem::path& file);
// 줄 높이 크기 1 의 em (Genesyra 의 글자 크기 = ascender − descender — FontTextMeasure) — 표가 이상하면 (단위 0 · 높이 0 이하) 1
[[nodiscard]] double pixelHeightToEm(const FontVerticalMetrics& m) noexcept;

// GraphicsUI 화면을 잴 글꼴 (ADR-0285) — 사슬 (--font → 설정 폰트 → OS 묶음) 을 uihost::FontTextMeasure 로.
// 읽지 못한 파일은 건너뛴다 (warnings), 하나도 없으면 measure 는 어림 (ApproxTextMeasure) — name 이 그렇다고 말한다
struct UiTextFonts {
    uihost::FontTextMeasure measure;
    std::vector<std::filesystem::path> files; // 읽은 파일 (사슬 차례 — 첫째 = 바탕)
    std::string name; // "malgun.ttf + segoeui.ttf + seguisym.ttf"
    std::vector<std::string> warnings;
};
[[nodiscard]] UiTextFonts loadUiTextFonts(const std::filesystem::path& font, std::span<const std::filesystem::path> settingsFonts);

} // namespace sbx::appshell
