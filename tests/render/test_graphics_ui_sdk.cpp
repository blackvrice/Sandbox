// GUI-UP-01 (ADR-0256) GPU 시험: GraphicsUI 의 SdkRenderer 가 Genesyra 의 렌더 장치 (GraphicsSDK — EXTERNAL 모드, 한 프로세스 한 SDK)
// 위에서 DisplayList 를 Genesyra 가 만든 RGBA8 텍스처에 그린다 — 채운 사각형 · 글자 · 배율 · 지우기 색, 그 뒤 Genesyra RHI 가 같은 텍스처를
// 읽는다 (상태 추적 · 같은 큐 순서). D3D12 (WARP) 에서만 — Metal 은 create 가 Unsupported (업스트림이 외부 장치를 거절), Vulkan 은
// 미검증 (ADR-0282 — 사용자 결정, 업스트림 검증 뒤) 이라 결과만 남긴다.
#include <doctest/doctest.h>

#include <array>
#include <memory>

#include "apps/shell/GraphicsUiSdkRenderer.hpp"
#include "tests/render/RenderTestEnv.hpp"
#include "uihost/UiHost.hpp"

using namespace sbx;
using sbx::rendertest::device;
using sbx::rendertest::readback;

namespace {

namespace gui = graphics_ui::core;

constexpr u32 kW = 320, kH = 200;
constexpr gui::RenderColor kClear{20, 40, 200, 255};
constexpr gui::RenderColor kPanel{200, 30, 30, 255};
constexpr gui::RenderColor kInner{30, 200, 60, 255};

// 루트 하나 (160 × 100 UI) — 빨간 바탕, 안에 초록 사각형 (20, 20, 40 × 30), 흰 글자 "UI" (글꼴 1)
struct Panel final : uihost::IUiScreen {
    gui::ComponentHandle root;
    Expected<void> mount(uihost::UiHost& host) override {
        const std::array<gui::ComponentSpec, 1> specs{{{std::nullopt, 1, 0, true}}};
        if (!host.tree().commit(specs)) {
            return makeError(ErrorCode::Unknown, "commit");
        }
        root = host.tree().snapshot()->components[0].handle;
        return {};
    }
    Expected<void> layout(uihost::UiHost&, const gui::ComponentSnapshot&, std::vector<gui::LayoutNode>& out) override {
        gui::LayoutNode r;
        r.component = root;
        r.style.preferred_width = 160;
        r.style.preferred_height = 100;
        out.push_back(r);
        return {};
    }
    Expected<void> paint(uihost::UiHost&, const gui::LayoutFrame&, uihost::PaintList& out) override {
        gui::DrawText text;
        text.bounds = {80, 20, 70, 40};
        text.font = 1;
        text.em_size = 24;
        text.utf8 = "UI";
        text.color = {255, 255, 255, 255};
        out.add(root, {gui::FillRect{{0, 0, 160, 100}, kPanel}, gui::FillRect{{20, 20, 40, 30}, kInner}, text});
        return {};
    }
};

bool near(const u8* px, gui::RenderColor c, int tol = 3) {
    const auto d = [tol](u8 a, u8 b) { return (a > b ? a - b : b - a) <= tol; };
    return d(px[0], c.red) && d(px[1], c.green) && d(px[2], c.blue);
}

} // namespace

TEST_SUITE("render.gpu") {

    TEST_CASE("graphics-ui sdk: SdkRenderer draws a DisplayList into a Genesyra texture on the shared GraphicsSDK device (GUI-UP-01)") {
        rhi::IRenderDevice& dev = device();
        auto made = appshell::GraphicsUiSdkRenderer::create(dev);
        if (dev.caps().backend == rhi::BackendType::Metal) {
            // 업스트림의 외부 장치 경로는 D3D12 · Vulkan — Metal 은 업스트림이 거절하면 Unsupported (그 창은 UI 없이 — ADR-0289)
            REQUIRE_FALSE(made);
            CHECK(made.error().code == ErrorCode::Unsupported);
            return;
        }
        if (dev.caps().backend != rhi::BackendType::D3D12) {
            MESSAGE("GraphicsUI SdkRenderer (", rhi::backendName(dev.caps().backend), ", 미검증): ",
                    made ? (*made)->status() : made.error().describe());
            return;
        }
        REQUIRE_MESSAGE(made, (made ? std::string() : made.error().describe()));
        appshell::GraphicsUiSdkRenderer& ui = **made;
        CHECK(ui.status().find("D3D12") != std::string::npos);
        REQUIRE(ui.registerFont(1, "Segoe UI"));

        const uihost::ApproxTextMeasure measure;
        auto host = uihost::UiHost::create(measure);
        REQUIRE(host);
        Panel screen;
        REQUIRE((*host)->setScreen(&screen));
        auto list = (*host)->frame({kW, kH});
        REQUIRE(list);
        REQUIRE(*list != nullptr);

        rhi::TextureDesc td;
        td.width = kW;
        td.height = kH;
        td.format = rhi::Format::RGBA8Unorm;
        td.usage = rhi::TextureUsage::RenderTarget | rhi::TextureUsage::Sampled | rhi::TextureUsage::CopySrc;
        td.debugName = "graphics-ui sdk target";
        const rhi::RhiTexture target = dev.createTexture(td);
        REQUIRE(target.valid());

        // 배율 1 — UI 단위 = 픽셀
        auto frame = ui.render(**list, target, kClear, 1.f);
        REQUIRE_MESSAGE(frame, (frame ? std::string() : frame.error().describe()));
        CHECK(frame->width == kW);
        CHECK(frame->height == kH);
        CHECK(frame->drawCalls >= 1);
        CHECK(frame->submissions >= 1);
        render::Image img = readback(dev, target, rhi::ResourceState::ShaderRead); // 렌더러가 남긴 상태 = Genesyra 추적 상태
        CHECK(near(img.pixel(5, 5), kPanel));
        CHECK(near(img.pixel(40, 35), kInner));
        CHECK(near(img.pixel(300, 180), kClear)); // 패널 밖 = 지우기 색
        CHECK(near(img.pixel(150, 95), kPanel));
        // 글자 칸 (80, 20, 70 × 40) 에 바탕이 아닌 (밝은) 픽셀이 있다 — DirectWrite 글리프
        int bright = 0;
        for (u32 y = 20; y < 60; ++y) {
            for (u32 x = 80; x < 150; ++x) {
                const u8* p = img.pixel(x, y);
                if (p[1] > 150 && p[2] > 150) {
                    ++bright;
                }
            }
        }
        CHECK(bright > 20);

        // 배율 2 — 같은 DisplayList, 두 배 크기 (초록은 40..120 × 40..100)
        frame = ui.render(**list, target, kClear, 2.f);
        REQUIRE(frame);
        img = readback(dev, target, rhi::ResourceState::ShaderRead);
        CHECK(near(img.pixel(100, 90), kInner));
        CHECK(near(img.pixel(30, 30), kPanel));
        CHECK(near(img.pixel(310, 195), kPanel)); // 패널이 320 × 200 을 덮는다
        CHECK(near(img.pixel(130, 90), kPanel));

        // 대상이 RGBA8 이 아니면 거절 (업스트림 외부 타깃 계약) — 텍스처는 건드리지 않는다
        rhi::TextureDesc bgra = td;
        bgra.format = rhi::Format::BGRA8Unorm;
        bgra.debugName = "graphics-ui sdk bgra";
        const rhi::RhiTexture wrong = dev.createTexture(bgra);
        REQUIRE(wrong.valid());
        CHECK_FALSE(ui.render(**list, wrong, kClear, 1.f));

        REQUIRE((*host)->setScreen(nullptr));
        dev.destroy(wrong);
        dev.destroy(target);
    }
}
