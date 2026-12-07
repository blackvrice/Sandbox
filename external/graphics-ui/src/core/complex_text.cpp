#include <graphics-ui/core/complex_text.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace graphics_ui::core {
namespace {

enum class BidiClass : std::uint8_t {
    l = 0,   // 강 좌->우 (Latin, Hangul, Han 등)
    r,       // 강 우->좌 (Hebrew 등)
    al,      // 아랍 문자
    en,      // 유럽 숫자 (0-9)
    an,      // 아랍-인도 숫자
    ws_on,   // 공백 및 중립 구두점
};

bool decodeNextUtf8(std::string_view text, std::size_t& offset, char32_t& out_cp) noexcept {
    if (offset >= text.size()) {
        return false;
    }
    const auto b0 = static_cast<unsigned char>(text[offset]);
    if (b0 < 0x80u) {
        out_cp = static_cast<char32_t>(b0);
        offset += 1;
        return true;
    }
    if ((b0 & 0xE0u) == 0xC0u) {
        if (offset + 1 >= text.size()) return false;
        const auto b1 = static_cast<unsigned char>(text[offset + 1]);
        if ((b1 & 0xC0u) != 0x80u) return false;
        const char32_t cp = ((static_cast<char32_t>(b0 & 0x1Fu)) << 6) | static_cast<char32_t>(b1 & 0x3Fu);
        if (cp < 0x80u) return false;
        out_cp = cp;
        offset += 2;
        return true;
    }
    if ((b0 & 0xF0u) == 0xE0u) {
        if (offset + 2 >= text.size()) return false;
        const auto b1 = static_cast<unsigned char>(text[offset + 1]);
        const auto b2 = static_cast<unsigned char>(text[offset + 2]);
        if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u) return false;
        const char32_t cp = (static_cast<char32_t>(b0 & 0x0Fu) << 12) |
                            (static_cast<char32_t>(b1 & 0x3Fu) << 6) |
                            static_cast<char32_t>(b2 & 0x3Fu);
        if (cp < 0x800u || (cp >= 0xD800u && cp <= 0xDFFFu)) return false;
        out_cp = cp;
        offset += 3;
        return true;
    }
    if ((b0 & 0xF8u) == 0xF0u) {
        if (offset + 3 >= text.size()) return false;
        const auto b1 = static_cast<unsigned char>(text[offset + 1]);
        const auto b2 = static_cast<unsigned char>(text[offset + 2]);
        const auto b3 = static_cast<unsigned char>(text[offset + 3]);
        if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u || (b3 & 0xC0u) != 0x80u) return false;
        const char32_t cp = (static_cast<char32_t>(b0 & 0x07u) << 18) |
                            (static_cast<char32_t>(b1 & 0x3Fu) << 12) |
                            (static_cast<char32_t>(b2 & 0x3Fu) << 6) |
                            static_cast<char32_t>(b3 & 0x3Fu);
        if (cp < 0x10000u || cp > 0x10FFFFu) return false;
        out_cp = cp;
        offset += 4;
        return true;
    }
    return false;
}

bool isArabicCodepoint(char32_t cp) noexcept {
    return (cp >= 0x0600u && cp <= 0x06FFu) ||
           (cp >= 0x0750u && cp <= 0x077Fu) ||
           (cp >= 0x08A0u && cp <= 0x08FFu) ||
           (cp >= 0xFB50u && cp <= 0xFDFFu) ||
           (cp >= 0xFE70u && cp <= 0xFEFFu);
}

bool isHebrewCodepoint(char32_t cp) noexcept {
    return (cp >= 0x0590u && cp <= 0x05FFu) ||
           (cp >= 0xFB1Du && cp <= 0xFB4Fu);
}

bool isArabicRightJoiningOnly(char32_t cp) noexcept {
    // 아랍어 알리프/달/랄/와우 등은 오른쪽과만 연결되고 왼쪽과는 연결되지 않는다.
    switch (cp) {
    case 0x0622u: case 0x0623u: case 0x0624u: case 0x0625u: case 0x0627u:
    case 0x0629u: case 0x062Fu: case 0x0630u: case 0x0631u: case 0x0632u:
    case 0x0648u: case 0x0649u:
        return true;
    default:
        return false;
    }
}

bool isArabicDualJoining(char32_t cp) noexcept {
    return (cp >= 0x0621u && cp <= 0x064Au) && cp != 0x0621u && !isArabicRightJoiningOnly(cp);
}

bool isMirroredBracket(char32_t cp) noexcept {
    switch (cp) {
    case U'(': case U')': case U'[': case U']': case U'{': case U'}':
    case U'<': case U'>': case 0x00ABu: case 0x00BBu:
        return true;
    default:
        return false;
    }
}

BidiClass classifyBidi(char32_t cp) noexcept {
    if (cp >= U'0' && cp <= U'9') {
        return BidiClass::en;
    }
    if ((cp >= 0x0660u && cp <= 0x0669u) || (cp >= 0x06F0u && cp <= 0x06F9u)) {
        return BidiClass::an;
    }
    if (isArabicCodepoint(cp)) {
        return BidiClass::al;
    }
    if (isHebrewCodepoint(cp)) {
        return BidiClass::r;
    }
    if (cp <= 0x20u || (cp >= 0x21u && cp <= 0x2Fu) || (cp >= 0x3Au && cp <= 0x40u) ||
        (cp >= 0x5Bu && cp <= 0x60u) || (cp >= 0x7Bu && cp <= 0x7Fu) ||
        cp == 0x200Du || cp == 0xFE0Fu || cp == 0xFE0Eu) {
        return BidiClass::ws_on;
    }
    return BidiClass::l;
}

double estimateClusterAdvance(std::string_view cluster, ScriptKind script, bool is_emoji, double em_size) noexcept {
    if (is_emoji) {
        return em_size * 1.15;
    }
    if (cluster.size() == 1) {
        const char ch = cluster[0];
        if (ch == ' ') return em_size * 0.32;
        if (ch == '\t') return em_size * 1.28;
        if (ch == 'i' || ch == 'l' || ch == 'I' || ch == '.' || ch == ',' || ch == ':') {
            return em_size * 0.34;
        }
        return em_size * 0.58;
    }
    switch (script) {
    case ScriptKind::hangul:
    case ScriptKind::han:
    case ScriptKind::hiragana_katakana:
        return em_size * 0.96;
    case ScriptKind::arabic:
    case ScriptKind::hebrew:
        return em_size * 0.64;
    case ScriptKind::devanagari:
    case ScriptKind::thai:
        return em_size * 0.72;
    default:
        return em_size * 0.62;
    }
}

struct ClusterMeta {
    std::size_t begin{};
    std::size_t end{};
    char32_t first_cp{};
    std::uint32_t scalar_count{};
    ScriptKind script{ScriptKind::common};
    BidiClass bidi{BidiClass::ws_on};
    std::uint8_t level{};
    bool is_emoji{};
    bool mirrored{};
    JoiningForm joining{JoiningForm::none};
};

} // namespace

ScriptKind classifyScript(char32_t cp) noexcept {
    if (isEmojiPresentationCodepoint(cp) || (cp >= 0x1F1E6u && cp <= 0x1F1FFu)) {
        return ScriptKind::emoji;
    }
    if ((cp >= 0xAC00u && cp <= 0xD7AFu) || (cp >= 0x1100u && cp <= 0x11FFu) ||
        (cp >= 0x3130u && cp <= 0x318Fu)) {
        return ScriptKind::hangul;
    }
    if ((cp >= 0x4E00u && cp <= 0x9FFFu) || (cp >= 0x3400u && cp <= 0x4DBFu)) {
        return ScriptKind::han;
    }
    if ((cp >= 0x3040u && cp <= 0x30FFu)) {
        return ScriptKind::hiragana_katakana;
    }
    if (isArabicCodepoint(cp)) {
        return ScriptKind::arabic;
    }
    if (isHebrewCodepoint(cp)) {
        return ScriptKind::hebrew;
    }
    if (cp >= 0x0900u && cp <= 0x097Fu) {
        return ScriptKind::devanagari;
    }
    if (cp >= 0x0E00u && cp <= 0x0E7Fu) {
        return ScriptKind::thai;
    }
    if ((cp >= U'A' && cp <= U'Z') || (cp >= U'a' && cp <= U'z') ||
        (cp >= 0x00C0u && cp <= 0x024Fu)) {
        return ScriptKind::latin;
    }
    return ScriptKind::common;
}

bool isEmojiPresentationCodepoint(char32_t cp) noexcept {
    return (cp >= 0x1F300u && cp <= 0x1FAFFu) ||
           (cp >= 0x2600u && cp <= 0x26FFu) ||
           (cp >= 0x2700u && cp <= 0x27BFu) ||
           cp == 0x231Au || cp == 0x231Bu || cp == 0x23E9u || cp == 0x23EAu ||
           cp == 0x23F0u || cp == 0x23F3u || cp == 0x2B50u || cp == 0x2B55u;
}

bool isColorEmojiCluster(std::string_view grapheme_utf8) noexcept {
    if (grapheme_utf8.empty()) {
        return false;
    }
    std::size_t off = 0;
    char32_t cp = 0;
    bool has_emoji = false;
    bool has_text_vs = false;
    bool has_emoji_vs = false;
    std::uint32_t regional_count = 0;
    while (decodeNextUtf8(grapheme_utf8, off, cp)) {
        if (cp == 0xFE0Eu) has_text_vs = true;
        if (cp == 0xFE0Fu) has_emoji_vs = true;
        if (cp >= 0x1F1E6u && cp <= 0x1F1FFu) {
            ++regional_count;
        }
        if (isEmojiPresentationCodepoint(cp)) {
            has_emoji = true;
        }
    }
    if (off != grapheme_utf8.size()) {
        return false;
    }
    if (has_text_vs && !has_emoji_vs) {
        return false;
    }
    return has_emoji || regional_count >= 2 || has_emoji_vs;
}

Result<TextDirection> detectBaseDirection(std::string_view utf8) {
    std::size_t off = 0;
    char32_t cp = 0;
    while (off < utf8.size()) {
        if (!decodeNextUtf8(utf8, off, cp)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        const BidiClass bc = classifyBidi(cp);
        if (bc == BidiClass::r || bc == BidiClass::al) {
            return TextDirection::rtl;
        }
        if (bc == BidiClass::l) {
            return TextDirection::ltr;
        }
    }
    return TextDirection::ltr;
}

static Result<std::vector<ClusterMeta>> analyzeClusters(
    std::string_view utf8,
    TextDirection requested_base,
    TextDirection& resolved_base) {
    auto bounds = textBoundaries(utf8);
    if (!bounds) {
        return std::unexpected(bounds.error());
    }
    if (requested_base == TextDirection::auto_detect) {
        auto detected = detectBaseDirection(utf8);
        if (!detected) {
            return std::unexpected(detected.error());
        }
        resolved_base = detected.value();
    } else {
        resolved_base = requested_base;
    }

    const std::uint8_t base_level = (resolved_base == TextDirection::rtl) ? 1u : 0u;
    const auto& g = bounds.value().graphemes;
    std::vector<ClusterMeta> clusters;
    if (g.size() < 2) {
        return std::move(clusters);
    }
    clusters.reserve(g.size() - 1);

    for (std::size_t i = 0; i + 1 < g.size(); ++i) {
        ClusterMeta meta{};
        meta.begin = g[i];
        meta.end = g[i + 1];
        const std::string_view slice = utf8.substr(meta.begin, meta.end - meta.begin);
        std::size_t off = 0;
        char32_t cp = 0;
        bool first = true;
        ScriptKind dominant = ScriptKind::common;
        while (decodeNextUtf8(slice, off, cp)) {
            if (first) {
                meta.first_cp = cp;
                first = false;
            }
            ++meta.scalar_count;
            const ScriptKind sk = classifyScript(cp);
            if (dominant == ScriptKind::common && sk != ScriptKind::common) {
                dominant = sk;
            }
        }
        meta.is_emoji = isColorEmojiCluster(slice);
        meta.script = meta.is_emoji ? ScriptKind::emoji : dominant;
        meta.bidi = meta.is_emoji ? BidiClass::ws_on : classifyBidi(meta.first_cp);
        meta.level = base_level;
        clusters.push_back(meta);
    }

    // 1단계: 강방향 및 숫자 임베딩 레벨 결정 (간소화된 UAX #9 W/N/I 규칙).
    BidiClass last_strong = (resolved_base == TextDirection::rtl) ? BidiClass::r : BidiClass::l;
    for (auto& c : clusters) {
        switch (c.bidi) {
        case BidiClass::l:
            c.level = (base_level == 0u) ? 0u : 2u;
            last_strong = BidiClass::l;
            break;
        case BidiClass::r:
        case BidiClass::al:
            c.level = 1u;
            last_strong = c.bidi;
            break;
        case BidiClass::en:
            // 아랍 문맥의 숫자와 일반 LTR 숫자는 모두 좌->우(짝수 레벨 2 또는 0)로 배치된다.
            c.level = (base_level == 0u && last_strong == BidiClass::l) ? 0u : 2u;
            break;
        case BidiClass::an:
            c.level = 2u;
            break;
        case BidiClass::ws_on:
            c.level = base_level;
            break;
        }
    }

    // 2단계: 중립 문자(공백·구두점)는 양쪽 강방향이 같을 때 그 방향을 따른다.
    for (std::size_t i = 0; i < clusters.size(); ++i) {
        if (clusters[i].bidi != BidiClass::ws_on) {
            continue;
        }
        std::size_t j = i;
        while (j < clusters.size() && clusters[j].bidi == BidiClass::ws_on) {
            ++j;
        }
        const std::uint8_t prev_level = (i > 0) ? clusters[i - 1].level : base_level;
        const std::uint8_t next_level = (j < clusters.size()) ? clusters[j].level : base_level;
        const std::uint8_t chosen = (prev_level == next_level) ? prev_level : base_level;
        for (std::size_t k = i; k < j; ++k) {
            clusters[k].level = chosen;
        }
        i = j - 1;
    }

    // 3단계: RTL 레벨의 괄호 미러링 및 아랍어 문맥 연결형 결정.
    for (std::size_t i = 0; i < clusters.size(); ++i) {
        auto& c = clusters[i];
        if ((c.level & 1u) != 0u && isMirroredBracket(c.first_cp)) {
            c.mirrored = true;
        }
        if (c.script == ScriptKind::arabic) {
            const bool can_join_prev = (i > 0 && clusters[i - 1].script == ScriptKind::arabic &&
                                        isArabicDualJoining(clusters[i - 1].first_cp));
            const bool can_join_next = (i + 1 < clusters.size() && clusters[i + 1].script == ScriptKind::arabic &&
                                        (isArabicDualJoining(clusters[i + 1].first_cp) ||
                                         isArabicRightJoiningOnly(clusters[i + 1].first_cp)));
            if (isArabicDualJoining(c.first_cp)) {
                if (can_join_prev && can_join_next) c.joining = JoiningForm::medial;
                else if (can_join_prev) c.joining = JoiningForm::final_form;
                else if (can_join_next) c.joining = JoiningForm::initial;
                else c.joining = JoiningForm::isolated;
            } else if (isArabicRightJoiningOnly(c.first_cp)) {
                c.joining = can_join_prev ? JoiningForm::final_form : JoiningForm::isolated;
            }
        }
    }

    return std::move(clusters);
}

Result<std::vector<BidiRun>> resolveBidiRuns(std::string_view utf8, TextDirection base_direction) {
    TextDirection resolved_base = TextDirection::ltr;
    auto clusters_res = analyzeClusters(utf8, base_direction, resolved_base);
    if (!clusters_res) {
        return std::unexpected(clusters_res.error());
    }
    const auto& clusters = clusters_res.value();
    std::vector<BidiRun> runs;
    if (clusters.empty()) {
        return std::move(runs);
    }

    // 연속된 동일 레벨·스크립트 구간을 논리 런으로 묶는다.
    std::size_t start = 0;
    while (start < clusters.size()) {
        std::size_t end = start + 1;
        while (end < clusters.size() && clusters[end].level == clusters[start].level) {
            ++end;
        }
        ScriptKind run_script = ScriptKind::common;
        for (std::size_t k = start; k < end; ++k) {
            if (clusters[k].script != ScriptKind::common) {
                run_script = clusters[k].script;
                break;
            }
        }
        BidiRun run{};
        run.begin = clusters[start].begin;
        run.end = clusters[end - 1].end;
        run.level = clusters[start].level;
        run.direction = ((run.level & 1u) != 0u) ? TextDirection::rtl : TextDirection::ltr;
        run.script = run_script;
        runs.push_back(run);
        start = end;
    }

    // UAX #9 L2: 최고 레벨부터 최하 홀수 레벨까지 연속 구간을 뒤집어 시각적 순서를 산출한다.
    std::vector<std::size_t> visual_indices(runs.size());
    for (std::size_t i = 0; i < runs.size(); ++i) {
        visual_indices[i] = i;
    }
    std::uint8_t max_level = 0;
    for (const auto& r : runs) {
        max_level = std::max(max_level, r.level);
    }
    for (int lvl = static_cast<int>(max_level); lvl >= 1; --lvl) {
        std::size_t i = 0;
        while (i < visual_indices.size()) {
            if (runs[visual_indices[i]].level < static_cast<std::uint8_t>(lvl)) {
                ++i;
                continue;
            }
            std::size_t j = i;
            while (j < visual_indices.size() && runs[visual_indices[j]].level >= static_cast<std::uint8_t>(lvl)) {
                ++j;
            }
            std::reverse(visual_indices.begin() + static_cast<std::ptrdiff_t>(i),
                         visual_indices.begin() + static_cast<std::ptrdiff_t>(j));
            i = j;
        }
    }
    for (std::size_t vis = 0; vis < visual_indices.size(); ++vis) {
        runs[visual_indices[vis]].visual_order = vis;
    }
    return std::move(runs);
}

Result<ComplexTextLine> shapeComplexText(
    std::string_view utf8,
    double em_size,
    TextDirection base_direction) {
    if (!std::isfinite(em_size) || em_size <= 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    TextDirection resolved_base = TextDirection::ltr;
    auto clusters_res = analyzeClusters(utf8, base_direction, resolved_base);
    if (!clusters_res) {
        return std::unexpected(clusters_res.error());
    }
    auto runs_res = resolveBidiRuns(utf8, resolved_base);
    if (!runs_res) {
        return std::unexpected(runs_res.error());
    }

    const auto& metas = clusters_res.value();
    auto runs = std::move(runs_res.value());

    ComplexTextLine line{};
    line.utf8 = std::string(utf8);
    line.base_direction = resolved_base;
    line.em_size = em_size;
    line.runs = runs;

    // 시각적 런 순서대로 클러스터를 재배열한다(RTL 런 내부는 역순).
    std::vector<std::size_t> run_order(runs.size());
    for (std::size_t i = 0; i < runs.size(); ++i) {
        run_order[runs[i].visual_order] = i;
    }

    double cursor_x = 0.0;
    std::size_t visual_idx = 0;
    for (const std::size_t run_idx : run_order) {
        const auto& run = runs[run_idx];
        std::vector<std::size_t> member_indices;
        for (std::size_t i = 0; i < metas.size(); ++i) {
            if (metas[i].begin >= run.begin && metas[i].end <= run.end) {
                member_indices.push_back(i);
            }
        }
        if (run.direction == TextDirection::rtl) {
            std::reverse(member_indices.begin(), member_indices.end());
            line.has_rtl = true;
        }
        for (const std::size_t logical_idx : member_indices) {
            const auto& m = metas[logical_idx];
            const std::string_view slice = utf8.substr(m.begin, m.end - m.begin);
            ShapedCluster sc{};
            sc.byte_begin = m.begin;
            sc.byte_end = m.end;
            sc.logical_index = logical_idx;
            sc.visual_index = visual_idx++;
            sc.x_offset = cursor_x;
            sc.advance = estimateClusterAdvance(slice, m.script, m.is_emoji, em_size);
            sc.is_rtl = (run.direction == TextDirection::rtl);
            sc.is_color_emoji = m.is_emoji;
            sc.mirrored = m.mirrored;
            sc.script = m.script;
            sc.joining = m.joining;
            sc.scalar_count = m.scalar_count;
            if (sc.is_color_emoji) {
                line.has_color_emoji = true;
            }
            cursor_x += sc.advance;
            line.clusters.push_back(sc);
        }
    }
    line.total_advance = cursor_x;
    return std::move(line);
}

ComplexTextHit hitTestComplexText(const ComplexTextLine& line, double x) noexcept {
    ComplexTextHit hit{};
    if (line.clusters.empty()) {
        return hit;
    }
    if (x <= 0.0) {
        const auto& first = line.clusters.front();
        hit.cluster_visual_index = 0;
        hit.inside = (x >= 0.0);
        hit.trailing = first.is_rtl;
        hit.byte_offset = first.is_rtl ? first.byte_end : first.byte_begin;
        return hit;
    }
    for (std::size_t i = 0; i < line.clusters.size(); ++i) {
        const auto& c = line.clusters[i];
        if (x < c.x_offset + c.advance) {
            const bool right_half = (x >= c.x_offset + c.advance * 0.5);
            hit.cluster_visual_index = i;
            hit.inside = true;
            if (!c.is_rtl) {
                hit.trailing = right_half;
                hit.byte_offset = right_half ? c.byte_end : c.byte_begin;
            } else {
                // RTL 클러스터에서는 왼쪽 절반이 논리적 끝(trailing), 오른쪽 절반이 논리적 시작이다.
                hit.trailing = !right_half;
                hit.byte_offset = right_half ? c.byte_begin : c.byte_end;
            }
            return hit;
        }
    }
    const auto& last = line.clusters.back();
    hit.cluster_visual_index = line.clusters.size() - 1;
    hit.inside = false;
    hit.trailing = !last.is_rtl;
    hit.byte_offset = last.is_rtl ? last.byte_begin : last.byte_end;
    return hit;
}

Result<double> caretXForOffset(const ComplexTextLine& line, std::size_t byte_offset) noexcept {
    if (byte_offset > line.utf8.size()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (line.clusters.empty()) {
        return 0.0;
    }
    for (const auto& c : line.clusters) {
        if (byte_offset == c.byte_begin) {
            return c.is_rtl ? (c.x_offset + c.advance) : c.x_offset;
        }
        if (byte_offset > c.byte_begin && byte_offset < c.byte_end) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
    }
    // 문장 끝 오프셋(utf8.size())은 마지막 논리 클러스터의 trailing 엣지에 배치한다.
    const ShapedCluster* last_logical = &line.clusters.front();
    for (const auto& c : line.clusters) {
        if (c.logical_index > last_logical->logical_index) {
            last_logical = &c;
        }
    }
    return last_logical->is_rtl ? last_logical->x_offset
                                                      : (last_logical->x_offset + last_logical->advance);
}

Result<ColorGlyphBitmap> rasterizeFallbackColorEmoji(std::string_view cluster_utf8, std::uint32_t size_px) {
    if (cluster_utf8.empty() || size_px < 4u || size_px > 256u) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!isColorEmojiCluster(cluster_utf8)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    // 클러스터 바이트에서 결정적 2색 팔레트(배경 원 + 하이라이트 코어)를 파생한다.
    std::uint32_t hash = 2166136261u;
    for (const unsigned char b : cluster_utf8) {
        hash ^= b;
        hash *= 16777619u;
    }
    const std::uint8_t base_r = static_cast<std::uint8_t>(140u + (hash & 0x7Fu));
    const std::uint8_t base_g = static_cast<std::uint8_t>(110u + ((hash >> 8) & 0x7Fu));
    const std::uint8_t base_b = static_cast<std::uint8_t>(60u + ((hash >> 16) & 0x7Fu));

    ColorGlyphBitmap bmp{};
    bmp.width = size_px;
    bmp.height = size_px;
    bmp.rgba_pixels.assign(static_cast<std::size_t>(size_px) * size_px * 4u, 0u);

    const double half = static_cast<double>(size_px) * 0.5;
    const double outer_r = half * 0.88;
    const double inner_r = half * 0.36;

    for (std::uint32_t y = 0; y < size_px; ++y) {
        for (std::uint32_t x = 0; x < size_px; ++x) {
            const double dx = (static_cast<double>(x) + 0.5) - half;
            const double dy = (static_cast<double>(y) + 0.5) - half;
            const double dist = std::hypot(dx, dy);
            if (dist > outer_r) {
                continue;
            }
            const std::size_t idx = (static_cast<std::size_t>(y) * size_px + x) * 4u;
            if (dist <= inner_r) {
                // 내부 강조 코어(다색 글리프 검증용 별도 채널 색상).
                bmp.rgba_pixels[idx + 0] = 255u;
                bmp.rgba_pixels[idx + 1] = 244u;
                bmp.rgba_pixels[idx + 2] = 214u;
                bmp.rgba_pixels[idx + 3] = 255u;
            } else {
                bmp.rgba_pixels[idx + 0] = base_r;
                bmp.rgba_pixels[idx + 1] = base_g;
                bmp.rgba_pixels[idx + 2] = base_b;
                bmp.rgba_pixels[idx + 3] = 255u;
            }
        }
    }
    return std::move(bmp);
}

} // namespace graphics_ui::core
