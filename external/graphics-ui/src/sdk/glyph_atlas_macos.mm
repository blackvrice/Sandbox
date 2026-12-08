// P11-06 / P33-03: macOS CoreText + CoreGraphics 기반 실제 GlyphAtlas 래스터라이저다.
// Windows DirectWrite(glyph_atlas.cpp) 및 Linux PangoFT2(glyph_atlas_linux.cpp)와 동일한
// GlyphAtlas 계약을 구현하며, CoreText 폰트 폴백·한글·복합문자·Retina DPI 스케일링을 지원한다.

#include "glyph_atlas.hpp"

#if defined(__APPLE__)

#import <CoreGraphics/CoreGraphics.h>
#import <CoreText/CoreText.h>
#import <Foundation/Foundation.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace graphics_ui::sdk::detail {
namespace {

constexpr std::uint32_t kAtlasWidth = 1024;
constexpr std::uint32_t kAtlasHeight = 1024;
constexpr std::uint32_t kGlyphPad = 1;

struct GlyphCacheKey {
    std::uintptr_t font_ptr{};
    std::uint16_t glyph_id{};
    std::uint32_t scaled_px_x16{};
    bool operator==(const GlyphCacheKey&) const = default;
};

struct GlyphCacheKeyHash {
    std::size_t operator()(const GlyphCacheKey& k) const noexcept {
        std::size_t h = std::hash<std::uintptr_t>{}(k.font_ptr);
        h ^= std::hash<std::uint16_t>{}(k.glyph_id) + 0x9e3779b9u + (h << 6) + (h >> 2);
        h ^= std::hash<std::uint32_t>{}(k.scaled_px_x16) + 0x9e3779b9u + (h << 6) + (h >> 2);
        return h;
    }
};

struct CachedGlyph {
    std::uint32_t atlas_x{};
    std::uint32_t atlas_y{};
    std::uint32_t width{};
    std::uint32_t height{};
    int bearing_x{};
    int bearing_y{};
};

} // namespace

struct GlyphAtlas::Impl {
    std::unordered_map<core::FontId, std::string> registered_fonts;
    std::unordered_map<GlyphCacheKey, CachedGlyph, GlyphCacheKeyHash> cache;
    std::vector<std::byte> atlas_rgba; // kAtlasWidth * kAtlasHeight * 4 (RGBA8, alpha = coverage)
    std::uint32_t cursor_x{kGlyphPad};
    std::uint32_t cursor_y{kGlyphPad};
    std::uint32_t shelf_h{0};
    std::uint64_t revision{1};
    GlyphAtlasStatistics stats{};

    Impl() : atlas_rgba(static_cast<std::size_t>(kAtlasWidth) * kAtlasHeight * 4u, std::byte{0}) {
        stats.pages = 1;
    }

    bool packBitmap(std::uint32_t w, std::uint32_t h, const std::vector<std::uint8_t>& alpha_buf,
                    std::uint32_t& out_x, std::uint32_t& out_y) {
        if (w == 0 || h == 0) {
            out_x = 0;
            out_y = 0;
            return true;
        }
        if (cursor_x + w + kGlyphPad > kAtlasWidth) {
            cursor_x = kGlyphPad;
            cursor_y += shelf_h + kGlyphPad;
            shelf_h = 0;
        }
        if (cursor_y + h + kGlyphPad > kAtlasHeight) {
            return false;
        }
        out_x = cursor_x;
        out_y = cursor_y;
        cursor_x += w + kGlyphPad;
        shelf_h = std::max(shelf_h, h);

        for (std::uint32_t row = 0; row < h; ++row) {
            for (std::uint32_t col = 0; col < w; ++col) {
                const std::uint8_t a = alpha_buf[static_cast<std::size_t>(row) * w + col];
                const std::size_t dst = (static_cast<std::size_t>(out_y + row) * kAtlasWidth + (out_x + col)) * 4u;
                atlas_rgba[dst + 0] = std::byte{255};
                atlas_rgba[dst + 1] = std::byte{255};
                atlas_rgba[dst + 2] = std::byte{255};
                atlas_rgba[dst + 3] = static_cast<std::byte>(a);
            }
        }
        ++revision;
        ++stats.texture_uploads;
        return true;
    }

    const CachedGlyph* rasterizeOrFetch(CTFontRef run_font, CGGlyph glyph, std::uint32_t scaled_px_x16) {
        const GlyphCacheKey key{reinterpret_cast<std::uintptr_t>(run_font), glyph, scaled_px_x16};
        if (const auto it = cache.find(key); it != cache.end()) {
            ++stats.cache_hits;
            return &it->second;
        }

        CGRect bbox = CTFontGetBoundingRectsForGlyphs(run_font, kCTFontOrientationHorizontal, &glyph, nullptr, 1);
        const int min_x = static_cast<int>(std::floor(bbox.origin.x)) - 1;
        const int min_y = static_cast<int>(std::floor(bbox.origin.y)) - 1;
        const int max_x = static_cast<int>(std::ceil(bbox.origin.x + bbox.size.width)) + 1;
        const int max_y = static_cast<int>(std::ceil(bbox.origin.y + bbox.size.height)) + 1;
        const std::uint32_t gw = (max_x > min_x) ? static_cast<std::uint32_t>(max_x - min_x) : 0u;
        const std::uint32_t gh = (max_y > min_y) ? static_cast<std::uint32_t>(max_y - min_y) : 0u;

        CachedGlyph cg{};
        cg.width = gw;
        cg.height = gh;
        cg.bearing_x = min_x;
        cg.bearing_y = max_y;

        if (gw > 0 && gh > 0) {
            std::vector<std::uint8_t> alpha_buf(static_cast<std::size_t>(gw) * gh, 0u);
            CGColorSpaceRef gray = CGColorSpaceCreateDeviceGray();
            CGContextRef ctx = CGBitmapContextCreate(
                alpha_buf.data(), gw, gh, 8, gw, gray, kCGImageAlphaNone);
            CGColorSpaceRelease(gray);
            if (!ctx) return nullptr;

            CGContextSetAllowsAntialiasing(ctx, true);
            CGContextSetShouldAntialias(ctx, true);
            CGContextSetGrayFillColor(ctx, 1.0, 1.0);
            CGPoint pos = CGPointMake(-static_cast<CGFloat>(min_x), -static_cast<CGFloat>(min_y));
            CTFontDrawGlyphs(run_font, &glyph, &pos, 1, ctx);
            CGContextRelease(ctx);

            if (!packBitmap(gw, gh, alpha_buf, cg.atlas_x, cg.atlas_y)) {
                return nullptr;
            }
        }

        ++stats.rasterizations;
        stats.cached_glyphs = cache.size() + 1;
        auto [ins_it, _] = cache.emplace(key, cg);
        return &ins_it->second;
    }
};

GlyphAtlas::GlyphAtlas(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
GlyphAtlas::~GlyphAtlas() = default;

Result<std::unique_ptr<GlyphAtlas>> GlyphAtlas::create() {
    return std::unique_ptr<GlyphAtlas>(new GlyphAtlas(std::make_unique<Impl>()));
}

Result<void> GlyphAtlas::registerFont(core::FontId id, std::string_view family) {
    if (id == 0 || family.empty()) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "Font ID and family name must be non-empty"});
    }
    if (impl_->registered_fonts.contains(id)) {
        return std::unexpected(Error{ErrorCode::invalid_state, "Font ID is immutable after registration"});
    }
    impl_->registered_fonts.emplace(id, std::string(family));
    return {};
}

Result<std::vector<GlyphQuad>> GlyphAtlas::layout(const core::DrawText& text, double dpi_scale) {
    if (text.utf8.empty()) return std::vector<GlyphQuad>{};
    const auto font_it = impl_->registered_fonts.find(text.font);
    if (font_it == impl_->registered_fonts.end()) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "Unregistered font ID"});
    }
    if (text.em_size <= 0.0 || dpi_scale <= 0.0) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid em_size or dpi_scale"});
    }

    @autoreleasepool {
        const CGFloat px_size = static_cast<CGFloat>(text.em_size * dpi_scale);
        const std::uint32_t px_x16 = static_cast<std::uint32_t>(std::lround(px_size * 16.0));
        NSString* family_ns = [[NSString alloc] initWithBytes:font_it->second.data()
                                                       length:font_it->second.size()
                                                     encoding:NSUTF8StringEncoding];
        CTFontRef base_font = CTFontCreateWithName((__bridge CFStringRef)family_ns, px_size, nullptr);
        if (!base_font) {
            base_font = CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, px_size, nullptr);
        }
        if (!base_font) {
            return std::unexpected(Error{ErrorCode::backend_failure, "CoreText font creation failed"});
        }

        NSString* text_ns = [[NSString alloc] initWithBytes:text.utf8.data()
                                                     length:text.utf8.size()
                                                   encoding:NSUTF8StringEncoding];
        if (!text_ns) {
            CFRelease(base_font);
            return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid UTF-8 text"});
        }

        NSDictionary* attrs = @{
            (NSString*)kCTFontAttributeName: (__bridge id)base_font
        };
        NSAttributedString* attr_str = [[NSAttributedString alloc] initWithString:text_ns attributes:attrs];
        CTLineRef line = CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)attr_str);

        CGFloat ascent = 0.0, descent = 0.0, leading = 0.0;
        CTLineGetTypographicBounds(line, &ascent, &descent, &leading);
        const double origin_x = text.bounds.x * dpi_scale;
        const double baseline_y = text.bounds.y * dpi_scale + static_cast<double>(ascent);

        std::vector<GlyphQuad> quads;
        CFArrayRef runs = CTLineGetGlyphRuns(line);
        const CFIndex run_count = CFArrayGetCount(runs);
        for (CFIndex r = 0; r < run_count; ++r) {
            CTRunRef run = static_cast<CTRunRef>(CFArrayGetValueAtIndex(runs, r));
            const CFIndex count = CTRunGetGlyphCount(run);
            if (count <= 0) continue;

            CFDictionaryRef run_attrs = CTRunGetAttributes(run);
            CTFontRef run_font = static_cast<CTFontRef>(CFDictionaryGetValue(run_attrs, kCTFontAttributeName));
            if (!run_font) run_font = base_font;

            std::vector<CGGlyph> glyphs(static_cast<std::size_t>(count));
            std::vector<CGPoint> positions(static_cast<std::size_t>(count));
            CTRunGetGlyphs(run, CFRangeMake(0, count), glyphs.data());
            CTRunGetPositions(run, CFRangeMake(0, count), positions.data());

            for (CFIndex i = 0; i < count; ++i) {
                const CGGlyph g = glyphs[static_cast<std::size_t>(i)];
                if (g == 0) {
                    ++impl_->stats.missing_glyphs;
                }
                const CachedGlyph* cg = impl_->rasterizeOrFetch(run_font, g, px_x16);
                if (!cg) {
                    CFRelease(line);
                    CFRelease(base_font);
                    return std::unexpected(Error{ErrorCode::limit_exceeded, "CoreText glyph atlas full"});
                }
                if (cg->width == 0 || cg->height == 0) continue;

                GlyphQuad q{};
                q.left = static_cast<int>(std::lround(origin_x + positions[static_cast<std::size_t>(i)].x)) + cg->bearing_x;
                q.top = static_cast<int>(std::lround(baseline_y - positions[static_cast<std::size_t>(i)].y)) - cg->bearing_y;
                q.atlas_x = cg->atlas_x;
                q.atlas_y = cg->atlas_y;
                q.width = cg->width;
                q.height = cg->height;
                q.color = text.color;
                quads.push_back(q);
            }
        }

        CFRelease(line);
        CFRelease(base_font);
        return quads;
    }
}

TextureView GlyphAtlas::texture() const noexcept {
    return TextureView{
        kAtlasWidth,
        kAtlasHeight,
        Format::rgba8_unorm,
        static_cast<std::size_t>(kAtlasWidth) * 4u,
        impl_->atlas_rgba,
    };
}

std::uint64_t GlyphAtlas::revision() const noexcept { return impl_->revision; }
GlyphAtlasStatistics GlyphAtlas::statistics() const noexcept { return impl_->stats; }

void GlyphAtlas::reset() noexcept {
    impl_->cache.clear();
    std::fill(impl_->atlas_rgba.begin(), impl_->atlas_rgba.end(), std::byte{0});
    impl_->cursor_x = kGlyphPad;
    impl_->cursor_y = kGlyphPad;
    impl_->shelf_h = 0;
    impl_->stats.cached_glyphs = 0;
    ++impl_->revision;
}

} // namespace graphics_ui::sdk::detail

#endif // defined(__APPLE__)
