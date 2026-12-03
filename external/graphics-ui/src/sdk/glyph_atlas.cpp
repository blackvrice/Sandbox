#include "glyph_atlas.hpp"

#include <utility>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dwrite_3.h>
#include <wrl/client.h>
#undef DrawText // Win32 macro collides with the portable command type.

#include <algorithm>
#include <cmath>
#include <exception>
#include <limits>
#include <map>
#include <tuple>
#endif

namespace graphics_ui::sdk::detail {
namespace {
Error unavailable() {
    return {ErrorCode::unsupported_capability, "The glyph atlas requires Windows DirectWrite"};
}
} // namespace

#ifdef _WIN32
namespace {
using Microsoft::WRL::ComPtr;
constexpr std::uint32_t page_edge = 256, page_limit = 32;
constexpr float max_text_coordinate = 1048576;

struct TextFailure { Error error; };

void check(HRESULT status, const char* operation) {
    if (SUCCEEDED(status)) return;
    auto code = ErrorCode::backend_failure;
    if (status == E_OUTOFMEMORY) code = ErrorCode::out_of_memory;
    if (status == E_INVALIDARG) code = ErrorCode::invalid_argument;
    throw TextFailure{{code, operation, status}};
}

std::wstring utf16(std::string_view text) {
    if (text.empty()) return {};
    if (text.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
        throw TextFailure{{ErrorCode::limit_exceeded, "UTF-8 input exceeds the DirectWrite conversion limit"}};
    const auto bytes = static_cast<int>(text.size());
    const auto units = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), bytes, nullptr, 0);
    if (!units) throw TextFailure{{ErrorCode::invalid_argument, "Invalid UTF-8 text or font family", GetLastError()}};
    std::wstring converted(units, L'\0');
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), bytes, converted.data(), units) != units)
        throw TextFailure{{ErrorCode::backend_failure, "UTF-8 conversion failed", GetLastError()}};
    return converted;
}

float physical(double logical, double scale) {
    const double value = logical * scale;
    if (!std::isfinite(value) || std::abs(value) > max_text_coordinate)
        throw TextFailure{{ErrorCode::limit_exceeded, "Text coordinates exceed the rasterizer range"}};
    return static_cast<float>(value);
}

struct GlyphKey {
    std::size_t face;
    float em;
    UINT16 glyph;
    DWRITE_MEASURING_MODE measuring;

    bool operator<(const GlyphKey& other) const noexcept {
        return std::tie(face, em, glyph, measuring) < std::tie(other.face, other.em, other.glyph, other.measuring);
    }
};

struct Entry {
    int bearing_x{}, bearing_y{};
    std::uint32_t x{}, y{}, width{}, height{};
};
} // namespace

struct GlyphAtlas::Impl {
    struct LayoutRenderer;

    std::size_t faceIndex(IDWriteFontFace& face) {
        ComPtr<IDWriteFontFace3> advanced;
        check(face.QueryInterface(IID_PPV_ARGS(advanced.GetAddressOf())), "Read DirectWrite glyph face");
        ComPtr<IDWriteFontFaceReference> reference;
        check(advanced->GetFontFaceReference(&reference), "Read DirectWrite face reference");
        const auto found = std::ranges::find_if(faces, [&](const auto& entry) { return entry->Equals(reference.Get()); });
        if (found != faces.end()) return static_cast<std::size_t>(found - faces.begin());
        faces.push_back(std::move(reference));
        return faces.size() - 1;
    }

    Entry store(const RECT& bounds, std::span<const std::uint8_t> coverage) {
        const auto width = static_cast<std::uint32_t>(bounds.right - bounds.left);
        const auto height = static_cast<std::uint32_t>(bounds.bottom - bounds.top);
        auto next_x = x, next_y = y, next_row_height = row_height, next_page = page;
        if (next_x + width >= page_edge) {
            next_x = 1;
            next_y += next_row_height + 1;
            next_row_height = 0;
        }
        if (next_y + height >= page_edge) {
            ++next_page;
            next_x = next_y = 1;
            next_row_height = 0;
        }
        if (next_page == page_limit)
            throw TextFailure{{ErrorCode::limit_exceeded, "Glyph atlas reached its page limit; reset it before retrying"}};
        const auto pixel_count = std::size_t(next_page + 1) * page_edge * page_edge;
        if (pixels.size() < pixel_count) pixels.resize(pixel_count, {0, 0, 0, 0});
        const auto atlas_y = next_page * page_edge + next_y;
        for (std::uint32_t row = 0; row < height; ++row)
            for (std::uint32_t col = 0; col < width; ++col)
                pixels[std::size_t(atlas_y + row) * page_edge + next_x + col] =
                    {255, 255, 255, coverage[std::size_t(row) * width + col]};
        x = next_x + width + 1;
        y = next_y;
        row_height = std::max(next_row_height, height);
        page = next_page;
        ++revision;
        return {static_cast<int>(bounds.left), static_cast<int>(bounds.top), next_x, atlas_y, width, height};
    }

    Entry rasterize(IDWriteFontFace* face, const GlyphKey& key) {
        RECT bounds{};
        ComPtr<IDWriteGlyphRunAnalysis> analysis;
        constexpr auto texture = DWRITE_TEXTURE_ALIASED_1x1;
        if (key.glyph == 0) {
            const auto width = static_cast<LONG>(std::max(3L, std::lround(key.em * 0.5)));
            const auto height = static_cast<LONG>(std::max(3L, std::lround(key.em * 0.75)));
            bounds = {0, -height, width, 0};
        } else {
            // Rasterize a single glyph at an integer origin. The layout supplies its final position.
            const DWRITE_GLYPH_RUN glyph{face, key.em, 1, &key.glyph, nullptr, nullptr, FALSE, 0};
            check(static_cast<IDWriteFactory&>(*factory.Get()).CreateGlyphRunAnalysis(
                      &glyph, 1.0f, nullptr, DWRITE_RENDERING_MODE_ALIASED, key.measuring, 0, 0, &analysis),
                  "Create DirectWrite glyph analysis");
            check(analysis->GetAlphaTextureBounds(texture, &bounds), "Read DirectWrite glyph bounds");
        }
        const auto width = std::int64_t(bounds.right) - bounds.left;
        const auto height = std::int64_t(bounds.bottom) - bounds.top;
        if (width <= 0 || height <= 0) return {};
        if (width > page_edge - 2 || height > page_edge - 2)
            throw TextFailure{{ErrorCode::limit_exceeded, "Glyph bitmap exceeds one atlas page"}};
        std::vector<std::uint8_t> coverage(static_cast<std::size_t>(width * height));
        if (analysis) {
            check(analysis->CreateAlphaTexture(texture, &bounds, coverage.data(), static_cast<UINT32>(coverage.size())),
                  "Rasterize DirectWrite glyph");
            if (std::ranges::none_of(coverage, [](auto alpha) { return alpha != 0; })) return {};
        } else {
            for (std::int64_t row = 0; row < height; ++row)
                for (std::int64_t col = 0; col < width; ++col)
                    if (row == 0 || col == 0 || row == height - 1 || col == width - 1)
                        coverage[static_cast<std::size_t>(row * width + col)] = 255;
        }
        return store(bounds, coverage);
    }

    void appendRun(std::vector<GlyphQuad>& result, const DWRITE_GLYPH_RUN& run,
                   DWRITE_MEASURING_MODE mode, D2D1_POINT_2F baseline, core::RenderColor color) {
        if (run.glyphCount == 0 || color.alpha == 0) return;
        if (run.isSideways) throw TextFailure{{ErrorCode::unsupported_command, "Vertical glyph layout is unsupported"}};
        const auto face = faceIndex(*run.fontFace);
        std::vector<D2D1_POINT_2F> origins(run.glyphCount);
        check(factory->ComputeGlyphOrigins(&run, mode, baseline, nullptr, origins.data()), "Position DirectWrite glyphs");
        for (UINT32 index = 0; index < run.glyphCount; ++index) {
            const auto glyph = run.glyphIndices[index];
            const GlyphKey key{face, run.fontEmSize, glyph, mode};
            auto [cached, inserted] = entries.try_emplace(key);
            if (inserted) {
                try {
                    cached->second = rasterize(run.fontFace, key);
                    ++statistics.rasterizations;
                } catch (...) {
                    entries.erase(cached);
                    throw;
                }
            } else {
                ++statistics.cache_hits;
            }
            if (glyph == 0) ++statistics.missing_glyphs;
            const auto& entry = cached->second;
            if (entry.width == 0) continue;
            const auto left = static_cast<int>(std::lround(physical(origins[index].x, 1))) + entry.bearing_x;
            const auto top = static_cast<int>(std::lround(physical(origins[index].y, 1))) + entry.bearing_y;
            result.push_back({left, top, entry.x, entry.y, entry.width, entry.height, color});
        }
    }

    ComPtr<IDWriteFactory4> factory;
    std::map<core::FontId, std::wstring> names;
    std::vector<ComPtr<IDWriteFontFaceReference>> faces;
    std::map<GlyphKey, Entry> entries;
    std::vector<core::RenderColor> pixels;
    std::uint32_t x = 1, y = 1, row_height{}, page{};
    std::uint64_t revision{};
    GlyphAtlasStatistics statistics;
};

struct GlyphAtlas::Impl::LayoutRenderer final : IDWriteTextRenderer {
    LayoutRenderer(Impl& atlas, core::RenderColor color) : atlas(atlas), color(color) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** object) noexcept override {
        if (!object) return E_POINTER;
        *object = nullptr;
        if (iid != __uuidof(IUnknown) && iid != __uuidof(IDWritePixelSnapping) && iid != __uuidof(IDWriteTextRenderer))
            return E_NOINTERFACE;
        *object = static_cast<IDWriteTextRenderer*>(this);
        AddRef();
        return S_OK;
    }
    // TextLayout::Draw is synchronous and owns no references after the callback returns.
    ULONG STDMETHODCALLTYPE AddRef() noexcept override { return ++references; }
    ULONG STDMETHODCALLTYPE Release() noexcept override { return --references; }
    HRESULT STDMETHODCALLTYPE IsPixelSnappingDisabled(void*, BOOL* out) noexcept override { *out = FALSE; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetCurrentTransform(void*, DWRITE_MATRIX* out) noexcept override {
        *out = {1, 0, 0, 1, 0, 0};
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetPixelsPerDip(void*, FLOAT* out) noexcept override { *out = 1; return S_OK; }

    HRESULT STDMETHODCALLTYPE DrawGlyphRun(void*, FLOAT x, FLOAT y, DWRITE_MEASURING_MODE mode,
        const DWRITE_GLYPH_RUN* run, const DWRITE_GLYPH_RUN_DESCRIPTION* description, IUnknown*) noexcept override try {
        constexpr auto formats = DWRITE_GLYPH_IMAGE_FORMATS_TRUETYPE | DWRITE_GLYPH_IMAGE_FORMATS_CFF |
                                 DWRITE_GLYPH_IMAGE_FORMATS_COLR;
        ComPtr<IDWriteColorGlyphRunEnumerator1> layers;
        const auto status = atlas.factory->TranslateColorGlyphRun({x, y}, run, description, formats, mode, nullptr, 0, &layers);
        if (status == DWRITE_E_NOCOLOR) {
            atlas.appendRun(quads, *run, mode, {x, y}, color);
            return S_OK;
        }
        check(status, "Translate DirectWrite color glyph");
        BOOL more{};
        check(layers->MoveNext(&more), "Advance DirectWrite color glyph layers");
        while (more) {
            const DWRITE_COLOR_GLYPH_RUN1* layer{};
            check(layers->GetCurrentRun(&layer), "Read DirectWrite color glyph layer");
            auto tint = color;
            if (layer->paletteIndex != 0xffff) {
                const auto byte = [](float value) { return static_cast<std::uint8_t>(std::lround(value * 255)); };
                tint = {byte(layer->runColor.r), byte(layer->runColor.g), byte(layer->runColor.b),
                        static_cast<std::uint8_t>(std::lround(layer->runColor.a * color.alpha))};
                ++atlas.statistics.color_layers;
            }
            atlas.appendRun(quads, layer->glyphRun, mode, {layer->baselineOriginX, layer->baselineOriginY}, tint);
            check(layers->MoveNext(&more), "Advance DirectWrite color glyph layers");
        }
        return S_OK;
    } catch (...) {
        error = std::current_exception();
        return E_FAIL;
    }
    HRESULT STDMETHODCALLTYPE DrawUnderline(void*, FLOAT, FLOAT, const DWRITE_UNDERLINE*, IUnknown*) noexcept override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE DrawStrikethrough(void*, FLOAT, FLOAT, const DWRITE_STRIKETHROUGH*, IUnknown*) noexcept override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE DrawInlineObject(void*, FLOAT, FLOAT, IDWriteInlineObject*, BOOL, BOOL, IUnknown*) noexcept override { return E_NOTIMPL; }

    Impl& atlas;
    core::RenderColor color;
    ULONG references = 1;
    std::vector<GlyphQuad> quads;
    std::exception_ptr error;
};

Result<std::unique_ptr<GlyphAtlas>> GlyphAtlas::create() {
    try {
        auto impl = std::make_unique<Impl>();
        const auto status = DWriteCreateFactory(DWRITE_FACTORY_TYPE_ISOLATED, __uuidof(IDWriteFactory4),
            reinterpret_cast<IUnknown**>(impl->factory.GetAddressOf()));
        if (status == E_NOINTERFACE) return std::unexpected(unavailable());
        check(status, "Create DirectWrite glyph factory");
        return std::unique_ptr<GlyphAtlas>(new GlyphAtlas(std::move(impl)));
    } catch (TextFailure& failure) {
        return std::unexpected(std::move(failure.error));
    }
}

Result<void> GlyphAtlas::registerFont(core::FontId id, std::string_view family) {
    try {
        auto name = utf16(family);
        if (const auto current = impl_->names.find(id); current != impl_->names.end()) {
            if (current->second == name) return {};
            return std::unexpected(Error{ErrorCode::invalid_state, "Font ID already names a different family"});
        }
        ComPtr<IDWriteFontCollection> collection;
        check(static_cast<IDWriteFactory&>(*impl_->factory.Get()).GetSystemFontCollection(&collection), "Read system font collection");
        UINT32 index{};
        BOOL exists{};
        check(collection->FindFamilyName(name.c_str(), &index, &exists), "Find DirectWrite system font family");
        if (!exists) return std::unexpected(Error{ErrorCode::invalid_argument, "System font family was not found"});
        impl_->names.emplace(id, std::move(name));
        return {};
    } catch (TextFailure& failure) {
        return std::unexpected(std::move(failure.error));
    }
}

Result<std::vector<GlyphQuad>> GlyphAtlas::layout(const core::DrawText& text, double dpi_scale) {
    try {
        const auto found = impl_->names.find(text.font);
        if (found == impl_->names.end())
            return std::unexpected(Error{ErrorCode::unsupported_command, "DisplayList references an unregistered font ID"});
        const auto wide = utf16(text.utf8);
        const auto size = physical(text.em_size, dpi_scale);
        const auto width = physical(text.bounds.width, dpi_scale), height = physical(text.bounds.height, dpi_scale);
        const auto x = physical(text.bounds.x, dpi_scale), y = physical(text.bounds.y, dpi_scale);
        if (size <= 0) return std::unexpected(Error{ErrorCode::limit_exceeded, "Scaled font size is below rasterizer precision"});
        ComPtr<IDWriteTextFormat> format;
        check(impl_->factory->CreateTextFormat(found->second.c_str(), nullptr, DWRITE_FONT_WEIGHT_NORMAL,
                  DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size, L"en-US", &format), "Create DirectWrite text format");
        check(format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP), "Set DirectWrite text wrapping");
        ComPtr<IDWriteTextLayout> layout;
        check(impl_->factory->CreateTextLayout(wide.data(), static_cast<UINT32>(wide.size()), format.Get(), width, height, &layout),
              "Shape DirectWrite text layout");
        Impl::LayoutRenderer renderer(*impl_, text.color);
        const auto status = layout->Draw(nullptr, &renderer, x, y);
        if (renderer.error) std::rethrow_exception(renderer.error);
        check(status, "Render DirectWrite text layout");
        return std::move(renderer.quads);
    } catch (TextFailure& failure) {
        return std::unexpected(std::move(failure.error));
    }
}

TextureView GlyphAtlas::texture() const noexcept {
    return {page_edge, static_cast<std::uint32_t>(impl_->pixels.size() / page_edge),
            Format::rgba8_unorm, page_edge * sizeof(core::RenderColor), std::as_bytes(std::span(impl_->pixels))};
}

std::uint64_t GlyphAtlas::revision() const noexcept { return impl_->revision; }

GlyphAtlasStatistics GlyphAtlas::statistics() const noexcept {
    auto current = impl_->statistics;
    current.pages = impl_->pixels.size() / (page_edge * page_edge);
    current.cached_glyphs = impl_->entries.size();
    return current;
}

void GlyphAtlas::reset() noexcept {
    std::vector<core::RenderColor>().swap(impl_->pixels);
    impl_->entries.clear();
    std::vector<ComPtr<IDWriteFontFaceReference>>().swap(impl_->faces);
    impl_->page = impl_->row_height = 0;
    impl_->x = impl_->y = 1;
    impl_->revision = 0;
}

#else
struct GlyphAtlas::Impl {};
Result<std::unique_ptr<GlyphAtlas>> GlyphAtlas::create() { return std::unexpected(unavailable()); }
Result<void> GlyphAtlas::registerFont(core::FontId, std::string_view) { return std::unexpected(unavailable()); }
Result<std::vector<GlyphQuad>> GlyphAtlas::layout(const core::DrawText&, double) { return std::unexpected(unavailable()); }
TextureView GlyphAtlas::texture() const noexcept { return {}; }
std::uint64_t GlyphAtlas::revision() const noexcept { return 0; }
GlyphAtlasStatistics GlyphAtlas::statistics() const noexcept { return {}; }
void GlyphAtlas::reset() noexcept {}
#endif

GlyphAtlas::GlyphAtlas(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
GlyphAtlas::~GlyphAtlas() = default;
} // namespace graphics_ui::sdk::detail
