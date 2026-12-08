// UI-R1-10 (ADR-0282) GPU 시험: GraphicsUI GPU 층 — SdkRenderer 가 그린 텍스처를 창의 ImGui 렌더러에 외부 텍스처로 걸어, ImGui 배경
// 그리기 목록의 이미지 하나로 UI 패스에서 합성한다 (Studio · IDE · Hub 의 GraphicsUI 화면이 창에 그려지는 길). 불투명 사각형은 그 색,
// 투명 영역은 아래 (지운 바탕) 가 그대로, 반투명은 곱하지 않은 알파로 섞인다 (작업 공간의 통과 영역). 크기가 바뀌면 텍스처를 다시 만든다.
// D3D12 (WARP) 에서만 — 그 밖의 백엔드는 층이 없거나 (Metal) 미검증 (Vulkan — 사용자 결정, 업스트림 검증 뒤).
#include <doctest/doctest.h>

#include <array>
#include <memory>

#include <imgui.h>

#include "apps/shell/GraphicsUiGpuLayer.hpp"
#include "render/imgui/ImGuiRenderer.hpp"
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

    TEST_CASE("graphics-ui layer: SdkRenderer texture composites through the ImGui UI pass with straight alpha (UI-R1-10)") {
        rhi::IRenderDevice& dev = device();
        ImGuiContext* ctx = ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.DisplaySize = {static_cast<float>(kW), static_cast<float>(kH)};
        io.DeltaTime = 1.f / 60.f;
        io.Fonts->AddFontDefaultBitmap();
        auto imgui = std::make_unique<render::ImGuiRenderer>(dev);
        REQUIRE(imgui->init(rhi::Format::RGBA8Unorm, io, ImGui::GetPlatformIO()));

        auto made = appshell::GraphicsUiGpuLayer::create(dev, imgui.get());
        if (dev.caps().backend != rhi::BackendType::D3D12) {
            // Metal = 업스트림이 외부 장치를 거절 (Unsupported), Vulkan = 미검증 — 결과만 남긴다
            MESSAGE("GraphicsUI GPU 층 (", rhi::backendName(dev.caps().backend), "): ",
                    made ? (*made)->status() : made.error().describe());
            made = std::unexpected(Error{ErrorCode::Unsupported, ""});
        } else {
            REQUIRE_MESSAGE(made, (made ? std::string() : made.error().describe()));
        }
        if (made) {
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
            auto frame = layer.render(*list, kW, kH, 1.f);
            REQUIRE_MESSAGE(frame, (frame ? std::string() : frame.error().describe()));
            CHECK(frame->texture != 0);
            CHECK(frame->width == kW);
            CHECK(frame->height == kH);

            rhi::TextureDesc td;
            td.width = kW;
            td.height = kH;
            td.usage = rhi::TextureUsage::RenderTarget | rhi::TextureUsage::CopySrc;
            td.debugName = "graphics-ui layer composite";
            const rhi::RhiTexture target = dev.createTexture(td);
            REQUIRE(target.valid());
            rhi::ResourceState targetState = rhi::ResourceState::Undefined;
            const auto composite = [&](u64 texture) {
                ImGui::NewFrame();
                ImGui::GetBackgroundDrawList()->AddImage(ImTextureRef(static_cast<ImTextureID>(texture)), {0.f, 0.f},
                                                         {static_cast<float>(kW), static_cast<float>(kH)});
                ImGui::Render();
                submitAndWait(dev, [&](rhi::ICommandList& cl) {
                    const rhi::ResourceBarrier toRt{target, targetState, rhi::ResourceState::RenderTarget};
                    cl.barrier({&toRt, 1});
                    rhi::RenderPassDesc clear;
                    clear.colorCount = 1;
                    clear.colors[0] = {target, rhi::LoadOp::Clear, rhi::StoreOp::Store, kBack};
                    cl.beginRenderPass(clear);
                    cl.endRenderPass();
                    imgui->record(cl, target, ImGui::GetDrawData());
                    const rhi::ResourceBarrier toCopy{target, rhi::ResourceState::RenderTarget, rhi::ResourceState::CopySrc};
                    cl.barrier({&toCopy, 1});
                });
                targetState = rhi::ResourceState::CopySrc;
                return readback(dev, target, rhi::ResourceState::CopySrc);
            };
            render::Image img = composite(frame->texture);
            CHECK(near(img.pixel(10, 10), kOpaque.red, kOpaque.green, kOpaque.blue));
            CHECK(near(img.pixel(300, 20), 0, 0, 255)); // 투명 — 아래 파랑이 그대로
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

            // 크기가 바뀌면 다시 만든다 — 160 × 100 픽셀, 배율 0.5 (같은 목록이 반 크기)
            auto half = layer.render(*list, kW / 2, kH / 2, 0.5f);
            REQUIRE(half);
            CHECK(half->width == kW / 2);
            img = composite(half->texture);
            CHECK(near(img.pixel(20, 20), kOpaque.red, kOpaque.green, kOpaque.blue)); // 이미지를 창 전체로 늘려 그린다

            // 그림 (ADR-0283) — 저장소의 2 × 1 그림 (초록 | 자홍) 을 층의 렌더러에 올려 DrawImage 로 (가장 가까운 픽셀)
            uihost::GuiImageStore store;
            const gui::ImageHandle logical =
                store.put("thumb", "v1", uihost::GuiPixels{2, 1, {0, 200, 0, 255, 220, 0, 220, 255}});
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
            img = composite(pictured->texture);
            CHECK(near(img.pixel(40, 120), 0, 200, 0));   // 왼쪽 반 — 초록
            CHECK(near(img.pixel(80, 120), 220, 0, 220)); // 오른쪽 반 — 자홍
            CHECK(near(img.pixel(10, 10), 0, 0, 255));    // 그림 밖은 투명
            store.remove("thumb");
            layer.syncImages(store);
            CHECK(layer.images() == 0);
            CHECK_FALSE(layer.mapImage(logical).has_value());
            dev.destroy(target);
        }
        made = std::unexpected(Error{ErrorCode::Unsupported, ""}); // 층 먼저 (ImGui 렌더러에 건 텍스처를 놓는다)
        imgui->shutdown(ImGui::GetPlatformIO());
        dev.waitIdle();
        imgui.reset();
        ImGui::DestroyContext(ctx);
    }

    TEST_CASE("graphics-ui layer without ImGui: SdkRenderer texture overlaid on the target by TextureOverlayPass (ADR-0285)") {
        rhi::IRenderDevice& dev = device();
        auto made = appshell::GraphicsUiGpuLayer::create(dev, nullptr); // ImGui 없는 창 — GenesyraIDE · GenesyraHub (GuiWindowHost)
        if (dev.caps().backend != rhi::BackendType::D3D12) {
            MESSAGE("GraphicsUI GPU 층 (", rhi::backendName(dev.caps().backend), "): ", made ? (*made)->status() : made.error().describe());
            return;
        }
        REQUIRE_MESSAGE(made, (made ? std::string() : made.error().describe()));
        appshell::GraphicsUiGpuLayer& layer = **made;
        uihost::DisplayListComposer composer;
        composer.setTextEmScale(layer.textEmScale());
        composer.begin({kW, kH});
        const std::array<gui::RenderCommand, 2> cmds{gui::FillRect{{0, 0, 100, 80}, kOpaque}, gui::FillRect{{120, 60, 60, 60}, kHalf}};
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
        CHECK(frame->texture == 0); // ImGui 에 걸지 않았다
        REQUIRE(frame->target.valid());
        render::Image img = draw(frame->target);
        CHECK(near(img.pixel(10, 10), kOpaque.red, kOpaque.green, kOpaque.blue));
        CHECK(near(img.pixel(300, 20), 0, 0, 255));          // 투명 — 아래 파랑
        CHECK(near(img.pixel(150, 90), 128, 128, 255, 10)); // 곱하지 않은 알파 — ImGui 이미지로 놓을 때와 같은 값

        // 크기가 바뀌면 층이 텍스처를 다시 만든다 — 덮기는 바인드 그룹을 새 텍스처로 (반 크기를 늘려 그린다)
        auto half = layer.render(*list, kW / 2, kH / 2, 0.5f);
        REQUIRE(half);
        CHECK(half->target != frame->target);
        img = draw(half->target);
        CHECK(near(img.pixel(20, 20), kOpaque.red, kOpaque.green, kOpaque.blue));
        CHECK(near(img.pixel(300, 20), 0, 0, 255));
        dev.destroy(target);
    }
}
