// UI-R1-10 (ADR-0282 · 0285 · 0289) GPU 시험: GraphicsUI GPU 층 — SdkRenderer 가 그린 텍스처를 창의 타깃에 TextureOverlayPass 로 덮는다
// (Studio · Client · IDE · Hub 의 GraphicsUI 화면이 창에 그려지는 길 — ImGui 없음). 불투명 사각형은 그 색, 투명 영역은 아래 (지운 바탕 ·
// 월드) 가 그대로, 반투명은 곱하지 않은 알파로 섞인다 (작업 공간의 통과 영역). 글자 (DirectWrite 글리프) · 그림 (DrawImage) 도. 크기가
// 바뀌면 텍스처를 다시 만든다. D3D12 (WARP) 에서만 — 그 밖의 백엔드는 미검증 (Vulkan · Metal — 사용자 결정, 업스트림 검증 뒤).
#include <doctest/doctest.h>

#include <array>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

#include "apps/shell/FontFallback.hpp"
#include "apps/shell/GraphicsUiGpuLayer.hpp"
#include "render/renderer/TextureOverlayPass.hpp"
#include "tests/render/RenderTestEnv.hpp"
#include "uihost/DisplayListComposer.hpp"
#include "uihost/GuiImageStore.hpp"

using namespace sbx;
using sbx::rendertest::device;
using sbx::rendertest::readback;
using sbx::rendertest::submitAndWait;

namespace {

namespace gui = graphics_ui::core;

constexpr u32 kW = 320, kH = 200;
constexpr gui::RenderColor kOpaque{200, 30, 30, 255};
constexpr gui::RenderColor kHalf{255, 255, 255, 128};
constexpr rhi::ClearColor kBack{0.f, 0.f, 1.f, 1.f}; // 파랑 — 층 아래 (월드 · 바탕)

bool near(const u8* px, int r, int g, int b, int tol = 6) {
    const auto d = [tol](int a, int e) { return (a > e ? a - e : e - a) <= tol; };
    return d(px[0], r) && d(px[1], g) && d(px[2], b);
}

} // namespace

TEST_SUITE("render.gpu") {

    TEST_CASE("graphics-ui layer: SdkRenderer texture overlaid on the target by TextureOverlayPass — straight alpha · text · images (UI-R1-10, ADR-0285)") {
        rhi::IRenderDevice& dev = device();
        auto made = appshell::GraphicsUiGpuLayer::create(dev);
        if (dev.caps().backend != rhi::BackendType::D3D12) {
            MESSAGE("GraphicsUI GPU 층 (", rhi::backendName(dev.caps().backend), "): ", made ? (*made)->status() : made.error().describe());
            return;
        }
        REQUIRE_MESSAGE(made, (made ? std::string() : made.error().describe()));
        appshell::GraphicsUiGpuLayer& layer = **made;
        MESSAGE(layer.status());
        CHECK(layer.textEmScale() > 0.5);
        CHECK(layer.textEmScale() <= 1.0);
        // 왼쪽 위 불투명 사각형 · 가운데 반투명 흰 사각형 · 나머지는 그리지 않는다 (투명) — 글자 하나 (글꼴 1 이 등록됐다)
        uihost::DisplayListComposer composer;
        composer.setTextEmScale(layer.textEmScale());
        composer.begin({kW, kH});
        gui::DrawText text;
        text.bounds = {200, 150, 100, 30};
        text.font = 1;
        text.em_size = 18;
        text.utf8 = "가A";
        text.color = {255, 255, 0, 255};
        const std::array<gui::RenderCommand, 3> cmds{gui::FillRect{{0, 0, 100, 80}, kOpaque}, gui::FillRect{{120, 60, 60, 60}, kHalf}, text};
        composer.add(cmds);
        auto list = composer.finish();
        REQUIRE(list);

        rhi::TextureDesc td;
        td.width = kW;
        td.height = kH;
        td.usage = rhi::TextureUsage::RenderTarget | rhi::TextureUsage::CopySrc;
        td.debugName = "graphics-ui overlay target";
        const rhi::RhiTexture target = dev.createTexture(td);
        REQUIRE(target.valid());
        render::TextureOverlayPass overlay(dev);
        REQUIRE(overlay.init(rhi::Format::RGBA8Unorm));
        CHECK(overlay.ready());
        CHECK(overlay.init(rhi::Format::RGBA8Unorm)); // 같은 형식 — 아무 일도 하지 않는다
        rhi::ResourceState targetState = rhi::ResourceState::Undefined;
        const auto draw = [&](rhi::RhiTexture texture) {
            submitAndWait(dev, [&](rhi::ICommandList& cl) {
                const rhi::ResourceBarrier toRt{target, targetState, rhi::ResourceState::RenderTarget};
                cl.barrier({&toRt, 1});
                rhi::RenderPassDesc pass; // UiRenderer 와 같다 — 지우는 패스 안에서 덮는다
                pass.colorCount = 1;
                pass.colors[0] = {target, rhi::LoadOp::Clear, rhi::StoreOp::Store, kBack};
                cl.beginRenderPass(pass);
                REQUIRE(overlay.record(cl, texture, kW, kH));
                cl.endRenderPass();
                const rhi::ResourceBarrier toCopy{target, rhi::ResourceState::RenderTarget, rhi::ResourceState::CopySrc};
                cl.barrier({&toCopy, 1});
            });
            targetState = rhi::ResourceState::CopySrc;
            return readback(dev, target, rhi::ResourceState::CopySrc);
        };
        auto frame = layer.render(*list, kW, kH, 1.f);
        REQUIRE_MESSAGE(frame, (frame ? std::string() : frame.error().describe()));
        REQUIRE(frame->target.valid());
        CHECK(frame->width == kW);
        CHECK(frame->height == kH);
        render::Image img = draw(frame->target);
        CHECK(near(img.pixel(10, 10), kOpaque.red, kOpaque.green, kOpaque.blue));
        CHECK(near(img.pixel(300, 20), 0, 0, 255));          // 투명 — 아래 파랑
        CHECK(near(img.pixel(150, 90), 128, 128, 255, 10)); // 흰색 × 0.5 + 파랑 × 0.5 (곱하지 않은 알파)
        int yellow = 0; // 글자 칸에 노란 픽셀 (DirectWrite 글리프)
        for (u32 y = 150; y < 180; ++y) {
            for (u32 x = 200; x < 300; ++x) {
                const u8* p = img.pixel(x, y);
                if (p[0] > 180 && p[1] > 180 && p[2] < 100) {
                    ++yellow;
                }
            }
        }
        CHECK(yellow > 10);

        // 크기가 바뀌면 층이 텍스처를 다시 만든다 — 덮기는 바인드 그룹을 새 텍스처로 (반 크기를 늘려 그린다)
        auto half = layer.render(*list, kW / 2, kH / 2, 0.5f);
        REQUIRE(half);
        CHECK(half->target != frame->target);
        img = draw(half->target);
        CHECK(near(img.pixel(20, 20), kOpaque.red, kOpaque.green, kOpaque.blue));
        CHECK(near(img.pixel(300, 20), 0, 0, 255));

        // 그림 (ADR-0283) — 저장소의 2 × 1 그림 (초록 | 자홍) 을 층의 렌더러에 올려 DrawImage 로 (가장 가까운 픽셀)
        uihost::GuiImageStore store;
        const gui::ImageHandle logical = store.put("thumb", "v1", uihost::GuiPixels{2, 1, {0, 200, 0, 255, 220, 0, 220, 255}});
        REQUIRE(static_cast<bool>(logical));
        layer.syncImages(store);
        CHECK(layer.images() == 1);
        const auto mapped = layer.mapImage(logical);
        REQUIRE(mapped.has_value());
        CHECK_FALSE(layer.mapImage(gui::ImageHandle{logical.owner, 1, logical.value + 1}).has_value());
        composer.setImageMap([&](const gui::ImageHandle& h) { return layer.mapImage(h); });
        composer.begin({kW, kH});
        const std::array<gui::RenderCommand, 1> pic{gui::DrawImage{{20, 100, 80, 40}, logical, {0, 0, 1, 1}, {255, 255, 255, 255}}};
        composer.add(pic);
        auto withImage = composer.finish();
        REQUIRE(withImage);
        CHECK(composer.stats().droppedImages == 0);
        auto pictured = layer.render(*withImage, kW, kH, 1.f);
        REQUIRE_MESSAGE(pictured, (pictured ? std::string() : pictured.error().describe()));
        img = draw(pictured->target);
        CHECK(near(img.pixel(40, 120), 0, 200, 0));   // 왼쪽 반 — 초록
        CHECK(near(img.pixel(80, 120), 220, 0, 220)); // 오른쪽 반 — 자홍
        CHECK(near(img.pixel(10, 10), 0, 0, 255));    // 그림 밖은 투명
        store.remove("thumb");
        layer.syncImages(store);
        CHECK(layer.images() == 0);
        CHECK_FALSE(layer.mapImage(logical).has_value());
        dev.destroy(target);
    }

    TEST_CASE("graphics-ui layer (PR #6 리뷰): useFont — 설치된 가족은 새 FontId 로 그린다, 그리지 못하는 파일은 기본 글꼴 (재기 파일 = 그리는 파일)") {
        rhi::IRenderDevice& dev = device();
        auto made = appshell::GraphicsUiGpuLayer::create(dev);
        if (dev.caps().backend != rhi::BackendType::D3D12 || !made) {
            MESSAGE("GraphicsUI GPU 층 없음 — 건너뛴다");
            return;
        }
        appshell::GraphicsUiGpuLayer& layer = **made;
        const appshell::GpuLayerFont fallback = layer.font();
        CHECK(fallback.id == gui::FontId{1});
        CHECK_FALSE(fallback.family.empty());

        // 빈 경로 · 없는 파일 — 기본 글꼴 그대로 (requested 는 빈 경로만 거짓이 아니다 — 둘 다 요청한 파일로 그리지 않는다)
        CHECK(layer.useFont({}).id == gui::FontId{1});
        const appshell::GpuLayerFont missing = layer.useFont("no/such/font.ttf");
        CHECK_FALSE(missing.requested);
        CHECK(missing.id == gui::FontId{1});
        CHECK(missing.file == fallback.file);

        // 설치되지 않은 가족 (이름 표만 있는 파일) — 등록하지 못한다 → 기본 글꼴, 재기는 기본 글꼴의 파일로
        const std::filesystem::path fake = std::filesystem::temp_directory_path() / "sbx_gpu_layer_fake_font.ttf";
        {
            const std::u16string family = u"Genesyra Not Installed Font";
            std::vector<u8> b(12 + 16 + 6 + 12 + family.size() * 2, 0);
            const auto put = [&b](usize i, u32 v, int n) {
                for (int k = 0; k < n; ++k) {
                    b[i + static_cast<usize>(k)] = static_cast<u8>(v >> (8 * (n - 1 - k)));
                }
            };
            put(0, 0x00010000u, 4);
            put(4, 1, 2);
            put(12, 0x6E616D65u, 4);
            put(20, 28, 4);
            put(30, 1, 2);
            put(32, 18, 2);
            put(34, 3, 2);
            put(36, 1, 2);
            put(38, 0x0409, 2);
            put(40, 1, 2);
            put(42, static_cast<u32>(family.size() * 2), 2);
            for (usize k = 0; k < family.size(); ++k) {
                put(46 + k * 2, static_cast<u32>(family[k]), 2);
            }
            std::ofstream(fake, std::ios::binary).write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
        }
        REQUIRE(appshell::readFontFamilyName(fake) == std::optional<std::string>("Genesyra Not Installed Font"));
        const appshell::GpuLayerFont notInstalled = layer.useFont(fake);
        MESSAGE("설치 안 된 가족: requested=", notInstalled.requested, " id=", notInstalled.id, " ", notInstalled.family);
        CHECK_FALSE(notInstalled.requested);
        CHECK(notInstalled.id == gui::FontId{1});
        CHECK(notInstalled.file == fallback.file);
        std::error_code ec;
        std::filesystem::remove(fake, ec);

        // 설치된 다른 가족 (기본이 아닌 후보 — Windows 의 Segoe UI) — 새 FontId, 같은 가족은 한 번만 등록
        for (const appshell::SystemUiFont& candidate : appshell::systemUiFonts()) {
            if (candidate.family == fallback.family) {
                continue;
            }
            for (const std::filesystem::path& file : candidate.files) {
                if (!std::filesystem::exists(file, ec)) {
                    continue;
                }
                const appshell::GpuLayerFont other = layer.useFont(file);
                CHECK(other.requested);
                CHECK(other.id != gui::FontId{1});
                CHECK(other.family == candidate.family);
                CHECK(other.file == file);
                CHECK(layer.font().id == other.id);
                CHECK(layer.useFont(file).id == other.id); // 다시 — 같은 FontId
                // 그 FontId 로 그린다
                uihost::DisplayListComposer composer;
                composer.setTextEmScale(layer.textEmScale());
                composer.setTextFont(layer.font().id);
                composer.begin({kW, kH});
                gui::DrawText text;
                text.bounds = {10, 10, 200, 30};
                text.font = 1;
                text.em_size = 18;
                text.utf8 = "Aa";
                text.color = {255, 255, 255, 255};
                const std::array<gui::RenderCommand, 1> cmds{text};
                composer.add(cmds);
                auto list = composer.finish();
                REQUIRE(list);
                auto frame = layer.render(*list, kW, kH, 1.f);
                CHECK_MESSAGE(frame, (frame ? std::string() : frame.error().describe()));
                break;
            }
            break;
        }
        // 기본 글꼴의 파일 — 요청한 그대로 (FontId 1)
        if (!fallback.file.empty()) {
            const appshell::GpuLayerFont same = layer.useFont(fallback.file);
            CHECK(same.requested);
            CHECK(same.id == gui::FontId{1});
        }
    }
}
