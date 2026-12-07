#pragma once

#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/text.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace graphics_ui::core {

// 문단 및 런의 텍스트 방향을 정의한다.
enum class TextDirection : std::uint8_t {
    auto_detect = 0,
    ltr,
    rtl,
};

// 주요 스크립트 및 컬러 이모지 분류를 나타낸다.
enum class ScriptKind : std::uint8_t {
    common = 0,
    latin,
    hangul,
    han,
    hiragana_katakana,
    arabic,
    hebrew,
    devanagari,
    thai,
    emoji,
};

// 아랍어 등 필기체 연결형(joining form)을 표현한다.
enum class JoiningForm : std::uint8_t {
    none = 0,
    isolated,
    initial,
    medial,
    final_form,
};

// BiDi 해석으로 분리된 단일 방향 런을 나타낸다.
struct BidiRun {
    std::size_t begin{};         // 논리 UTF-8 시작 바이트 오프셋.
    std::size_t end{};           // 논리 UTF-8 끝 바이트 오프셋(half-open).
    std::uint8_t level{};        // 짝수=LTR, 홀수=RTL 임베딩 레벨.
    TextDirection direction{TextDirection::ltr};
    ScriptKind script{ScriptKind::common};
    std::size_t visual_order{};  // 0부터 시작하는 시각적 배치 순서.
    bool operator==(const BidiRun&) const = default;
};

// 확장 그래핌 클러스터 단위의 셰이핑 결과를 담는다.
struct ShapedCluster {
    std::size_t byte_begin{};    // 논리 UTF-8 시작 바이트.
    std::size_t byte_end{};      // 논리 UTF-8 끝 바이트.
    std::size_t logical_index{}; // 논리 클러스터 인덱스.
    std::size_t visual_index{};  // 시각적 좌->우 순서 인덱스.
    double x_offset{};           // 시각적 시작 X 좌표(논리 px).
    double advance{};            // 클러스터 전진 폭(논리 px).
    bool is_rtl{};               // RTL 런 소속 여부.
    bool is_color_emoji{};       // 컬러 이모지 표현 여부.
    bool mirrored{};             // RTL 문맥에서 괄호 미러링 대상 여부.
    ScriptKind script{ScriptKind::common};
    JoiningForm joining{JoiningForm::none};
    std::uint32_t scalar_count{};
    bool operator==(const ShapedCluster&) const = default;
};

// 컬러 이모지 래스터화 결과(RGBA8 직선 알파)를 표현한다.
struct ColorGlyphBitmap {
    std::uint32_t width{};
    std::uint32_t height{};
    std::vector<std::uint8_t> rgba_pixels;
    bool operator==(const ColorGlyphBitmap&) const = default;
};

// 단일 줄에 대한 복합 스크립트 및 컬러 이모지 셰이핑 결과다.
struct ComplexTextLine {
    std::string utf8;
    TextDirection base_direction{TextDirection::ltr};
    double em_size{};
    double total_advance{};
    bool has_rtl{};
    bool has_color_emoji{};
    std::vector<BidiRun> runs;
    std::vector<ShapedCluster> clusters; // 시각적 좌->우 순서로 정렬됨.
    bool operator==(const ComplexTextLine&) const = default;
};

// 히트 테스트 결과를 논리 UTF-8 바이트 오프셋과 경계 정보로 반환한다.
struct ComplexTextHit {
    std::size_t byte_offset{};
    std::size_t cluster_visual_index{};
    bool trailing{};
    bool inside{};
    bool operator==(const ComplexTextHit&) const = default;
};

// 코드포인트의 스크립트 분류 및 이모지 기본 표현 여부를 판별한다.
[[nodiscard]] ScriptKind classifyScript(char32_t codepoint) noexcept;
[[nodiscard]] bool isEmojiPresentationCodepoint(char32_t codepoint) noexcept;
[[nodiscard]] bool isColorEmojiCluster(std::string_view grapheme_utf8) noexcept;

// UAX #9 P2/P3 규칙에 따라 첫 강방향 문자 기준으로 문단 기본 방향을 결정한다.
[[nodiscard]] Result<TextDirection> detectBaseDirection(std::string_view utf8);

// UTF-8 문자열을 BiDi 방향 런과 시각적 순서로 분해한다.
[[nodiscard]] Result<std::vector<BidiRun>> resolveBidiRuns(
    std::string_view utf8,
    TextDirection base_direction = TextDirection::auto_detect);

// 복합 스크립트(LTR/RTL/아랍어 연결형/데바나가리·태국어 결합/컬러 이모지)를 셰이핑한다.
[[nodiscard]] Result<ComplexTextLine> shapeComplexText(
    std::string_view utf8,
    double em_size,
    TextDirection base_direction = TextDirection::auto_detect);

// 시각적 X 좌표를 논리 UTF-8 바이트 오프셋으로 역매핑한다.
[[nodiscard]] ComplexTextHit hitTestComplexText(const ComplexTextLine& line, double x) noexcept;

// 논리 UTF-8 바이트 오프셋에 대응하는 시각적 캐럿 X 좌표를 계산한다.
[[nodiscard]] Result<double> caretXForOffset(const ComplexTextLine& line, std::size_t byte_offset) noexcept;

// OS 폰트 없이도 결정적 RGBA8 컬러 이모지 비트맵을 생성하는 포터블 폴백 래스터라이저다.
[[nodiscard]] Result<ColorGlyphBitmap> rasterizeFallbackColorEmoji(
    std::string_view cluster_utf8,
    std::uint32_t size_px);

} // namespace graphics_ui::core
