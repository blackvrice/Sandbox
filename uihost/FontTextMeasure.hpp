#pragma once
// 글꼴 파일로 글자 크기 재기 (ADR-0285) — ImGui 없이 GraphicsUI 화면을 배치한다 (GenesyraIDE · GenesyraHub 의 frame, 뒤에 Studio · 게임 UI).
//
// 무엇을 재나: ImGui 의 CalcTextSizeA 와 같은 값 — 지금까지 배치를 ImGui 글꼴로 쟀고 (GuiImGuiTextMeasure), GPU 층의 글자 크기 (em 배율 —
// ADR-0282) 도 그 기준에 맞췄다. 그래서 같은 규칙:
//   크기 = 줄 높이 (ImGui · stb_truetype 의 ScaleForPixelHeight — hhea ascender − descender = 크기)
//   너비 = Σ 글자의 hmtx advance × 크기 / (그 글꼴의 ascender − descender) — 사슬에서 그 글자가 처음 있는 글꼴의 값 (ImGui MergeMode
//          와 같다: 합친 글꼴은 제 세로 단위로 줄인다), 반올림 없음 (PixelSnapH 끔)
//   '\n' = 다음 줄 (높이 += 크기), '\r' 무시, '\t' = 공백 × 4, 사슬 어디에도 없는 글자 = U+FFFD → '?' → ' ' 의 처음 있는 것 (ImGui 의
//          대체 글자), 그것도 없으면 크기 × 0.4. 높이 = 줄 수 × 크기 (끝 '\n' 뒤 빈 줄은 세지 않는다 — ImGui 와 같다)
// 커닝 · 합자 · 글자 모양 바꾸기 (shaping) 는 하지 않는다 — ImGui 도 하지 않는다. GPU 층의 DirectWrite 는 커닝을 할 수 있어 몇 픽셀 다를 수
// 있다 (ADR-0282 와 같은 조건).
// 형식: TrueType · OpenType (glyf · CFF 둘 다 — hmtx · cmap 만 읽는다) · 모음 (.ttc — 첫 글꼴). cmap 은 형식 4 · 12 (유니코드 표).
// 스레드: 읽기만 하는 measure 는 여러 스레드에서 불러도 된다 (addFont 는 처음에만).

#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "foundation/types/Error.hpp"
#include "foundation/types/Types.hpp"
#include "uihost/UiHost.hpp"

namespace sbx::uihost {

// 글꼴 하나의 표 (가로 advance · 문자 → 글리프 · 세로 단위)
class TrueTypeFont {
public:
    // 파일 바이트 (모음이면 첫 글꼴). 표가 없거나 깨졌으면 InvalidArgument
    [[nodiscard]] static Expected<TrueTypeFont> parse(std::vector<std::byte> bytes);
    [[nodiscard]] static Expected<TrueTypeFont> load(const std::filesystem::path& file);

    [[nodiscard]] std::optional<u32> glyph(char32_t cp) const noexcept; // 없으면 nullopt (글리프 0 = .notdef 도 없음으로)
    [[nodiscard]] u32 advance(u32 glyph) const noexcept;                // 글꼴 단위
    [[nodiscard]] i32 lineUnits() const noexcept { return m_ascender - m_descender; }
    [[nodiscard]] u16 unitsPerEm() const noexcept { return m_unitsPerEm; }
    [[nodiscard]] u32 glyphCount() const noexcept { return m_glyphs; }

private:
    std::vector<std::byte> m_bytes;
    usize m_hmtx = 0;
    u32 m_hmetrics = 0; // hhea.numberOfHMetrics
    u32 m_glyphs = 0;   // maxp.numGlyphs
    usize m_cmap = 0;   // 고른 부분 표의 자리
    u16 m_cmapFormat = 0;
    u16 m_unitsPerEm = 0;
    i32 m_ascender = 0;
    i32 m_descender = 0;
};

class FontTextMeasure final : public ITextMeasure {
public:
    // 사슬 — 첫째가 바탕, 뒤는 바탕에 없는 글자 (ImGui 의 합친 글꼴과 같은 차례)
    Expected<void> addFont(const std::filesystem::path& file);
    void addFont(TrueTypeFont font);
    [[nodiscard]] usize fonts() const noexcept { return m_fonts.size(); }

    // 글꼴이 없으면 ApproxTextMeasure 와 같은 어림
    [[nodiscard]] gui::LayoutSize measure(std::string_view utf8, double emSize) const override;
    // 글자 하나의 너비 (크기 1 — 곱하면 그 크기)
    [[nodiscard]] double advance(char32_t cp) const;
    // 사슬의 어느 글꼴에 그 글자가 있는가 (게임 UI 의 글자 덮기 — GlyphCoverage, ADR-0288). 글꼴이 없으면 ASCII 만
    [[nodiscard]] bool hasGlyph(char32_t cp) const;

private:
    [[nodiscard]] std::optional<double> find(char32_t cp) const;
    std::vector<TrueTypeFont> m_fonts;
    double m_fallback = 0.4; // 대체 글자 너비 (크기 1) — addFont 가 다시 정한다
    double m_tab = 0.0;      // 공백 × 4 (크기 1)
};

} // namespace sbx::uihost
