#pragma once

#include <graphics-ui/sdk/renderer.hpp>

namespace graphics_ui::sdk::detail {

struct GlyphQuad {
    int left{}, top{};
    std::uint32_t atlas_x{}, atlas_y{}, width{}, height{};
    core::RenderColor color;
};

class GlyphAtlas {
public:
    static Result<std::unique_ptr<GlyphAtlas>> create();
    ~GlyphAtlas();
    Result<void> registerFont(core::FontId id, std::string_view family);
    Result<std::vector<GlyphQuad>> layout(const core::DrawText& text, double dpi_scale);
    [[nodiscard]] TextureView texture() const noexcept;
    [[nodiscard]] std::uint64_t revision() const noexcept;
    [[nodiscard]] GlyphAtlasStatistics statistics() const noexcept;
    void reset() noexcept;

private:
    struct Impl;
    explicit GlyphAtlas(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};
} // namespace graphics_ui::sdk::detail
