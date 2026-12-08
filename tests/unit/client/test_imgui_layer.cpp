// Phase 8C ImGuiLayer (이벤트 → ImGuiIO · 수정자 · 커서 · 클립보드 · IME 켜기 · 헤드리스 텍스처) — GenesyraIDE · Hub 의 대체 길만 쓴다
// (UI-R10-02 에 지운다). 게임 앱의 UI (입력 가로채기 I1 · F1) 는 test_game_app_ui (ADR-0288). docs/06-RENDERING.md 10장, ADR-0023.
#include <doctest/doctest.h>

#include <set>
#include <string>

#include <imgui.h>

#include "apps/shell/ImGuiLayer.hpp"
#include "platform/common/HeadlessWindow.hpp"

using namespace sbx;
using namespace sbx::appshell;
using namespace sbx::platform;

namespace {

// 한 프레임: 이벤트 → NewFrame → ui() → Render (렌더러 없음)
template <class F>
void uiFrame(ImGuiLayer& layer, HeadlessWindow& window, F&& ui) {
    PlatformEventQueue q;
    window.pollEvents(q);
    layer.feed(q);
    layer.beginFrame(1.0 / 60.0);
    ui();
    (void)layer.endFrame(CursorShape::Arrow);
    layer.acknowledgeTextures();
}

} // namespace

TEST_SUITE("client") {

    TEST_CASE("imgui keys: every physical key except language keys maps to a distinct ImGuiKey, cursors map") {
        std::set<int> seen;
        for (usize i = 1; i < kKeyCount; ++i) {
            const Key k = static_cast<Key>(i);
            const int g = toImGuiKey(k);
            if (k == Key::Lang1 || k == Key::Lang2) {
                CHECK(g == ImGuiKey_None);
                continue;
            }
            INFO(keyName(k));
            CHECK(g != ImGuiKey_None);
            CHECK(seen.insert(g).second);
        }
        CHECK(toImGuiKey(Key::Unknown) == ImGuiKey_None);
        CHECK(toImGuiKey(Key::A) == ImGuiKey_A);
        CHECK(toImGuiKey(Key::Digit7) == ImGuiKey_7);
        CHECK(toImGuiKey(Key::F12) == ImGuiKey_F12);
        CHECK(toImGuiKey(Key::Kp5) == ImGuiKey_Keypad5);
        CHECK(fromImGuiCursor(ImGuiMouseCursor_TextInput) == CursorShape::TextInput);
        CHECK(fromImGuiCursor(ImGuiMouseCursor_ResizeNWSE) == CursorShape::ResizeNWSE);
        CHECK(fromImGuiCursor(ImGuiMouseCursor_Hand) == CursorShape::Hand);
        CHECK(fromImGuiCursor(ImGuiMouseCursor_None) == CursorShape::Hidden);
        CHECK(fromImGuiCursor(ImGuiMouseCursor_Arrow) == CursorShape::Arrow);
    }

    TEST_CASE("imgui layer: events reach ImGuiIO, modifiers, wheel, characters, display size, clipboard") {
        HeadlessWindow window(WindowDesc{.width = 800, .height = 600}, 1.5f);
        ImGuiLayer layer(window);
        // ImGui 는 한 프레임에 같은 장치의 상태 변화를 하나씩 풀어 준다(trickle) — 이 시험은 한 프레임에 다 보려고 끈다
        layer.io().ConfigInputTrickleEventQueue = false;
        window.inject(MouseMove{{100, 50}, {0, 0}});
        window.inject(MouseButtonDown{MouseButton::Right, {100, 50}});
        window.inject(MouseWheel{{0, 2}});
        window.inject(KeyDown{Key::LeftShift, 0, {}, false});
        window.inject(KeyDown{Key::A, 0, {}, false});
        window.inject(TextInput{U'한'});
        PlatformEventQueue q;
        window.pollEvents(q);
        layer.feed(q);
        layer.beginFrame(1.0 / 60.0);
        const ImGuiIO& io = layer.io();
        CHECK(io.MousePos.x == 100.f);
        CHECK(io.MousePos.y == 50.f);
        CHECK(io.MouseDown[1]);
        CHECK(io.MouseWheel == 2.f);
        CHECK(io.KeyShift);
        CHECK(ImGui::IsKeyDown(ImGuiKey_A));
        CHECK(io.DisplaySize.x == 800.f);
        CHECK(io.DisplayFramebufferScale.x == doctest::Approx(1.5f)); // 프레임버퍼 = 논리 × 1.5
        REQUIRE(io.InputQueueCharacters.Size == 1);
        CHECK(io.InputQueueCharacters[0] == static_cast<ImWchar>(U'한'));
        // 클립보드는 창으로
        ImGui::SetClipboardText("붙여넣기");
        CHECK(window.clipboardText() == "붙여넣기");
        window.setClipboardText("복사");
        CHECK(std::string(ImGui::GetClipboardText()) == "복사");
        (void)layer.endFrame(CursorShape::Arrow);
        layer.acknowledgeTextures();
        // Shift 를 떼면 수정자도 풀린다
        window.inject(KeyUp{Key::LeftShift, 0, {}});
        uiFrame(layer, window, [] {});
        CHECK_FALSE(layer.io().KeyShift);
        CHECK_FALSE(layer.fontName().empty());
    }

    TEST_CASE("imgui layer: hovering a window captures the mouse, a text field turns IME on and off") {
        HeadlessWindow window;
        ImGuiLayer layer(window);
        const auto panel = [] {
            ImGui::SetNextWindowPos({10, 10});
            ImGui::SetNextWindowSize({200, 100});
            ImGui::Begin("panel");
            ImGui::TextUnformatted("x");
            ImGui::End();
        };
        window.inject(MouseMove{{50, 50}, {0, 0}});
        uiFrame(layer, window, panel);
        uiFrame(layer, window, panel); // 창이 생긴 다음 프레임부터 그 위를 안다
        CHECK(layer.wantMouse());
        window.inject(MouseMove{{700, 500}, {0, 0}});
        uiFrame(layer, window, panel);
        CHECK_FALSE(layer.wantMouse());

        // 글자 칸에 포커스 → WantTextInput → 창의 글자 입력(IME)을 켠다, 나오면 끈다
        static char buf[32] = "";
        bool focus = true;
        const auto textField = [&] {
            ImGui::SetNextWindowPos({10, 10});
            ImGui::Begin("edit");
            if (focus) {
                ImGui::SetKeyboardFocusHere();
            }
            ImGui::InputText("name", buf, sizeof(buf));
            ImGui::End();
        };
        CHECK_FALSE(window.textInputActive());
        uiFrame(layer, window, textField);
        focus = false;
        for (int i = 0; i < 5 && !layer.wantText();
             ++i) { // 포커스 요청 → 다음 프레임에 활성 → 그다음 NewFrame 이 알린다
            uiFrame(layer, window, textField);
        }
        uiFrame(layer, window, textField);
        CHECK(layer.wantText());
        CHECK(window.textInputActive());
        CHECK(layer.wantKeyboard());
        // IME 자리 (v0.9 NG-05): 글자 칸의 커서가 창으로 — 조합 · 후보 창이 그 자리에 (창 "edit" 는 (10, 10) 부터)
        CHECK(window.textInputAreaUpdates() > 0);
        CHECK(window.textInputArea()[0] > 10.f);
        CHECK(window.textInputArea()[0] < 300.f);
        CHECK(window.textInputArea()[1] > 10.f);
        CHECK(window.textInputArea()[1] < 100.f);
        CHECK(window.textInputArea()[2] > 0.f);
        window.inject(KeyDown{Key::Escape, 0, {}, false}); // 글자 칸에서 나온다
        uiFrame(layer, window, textField);
        window.inject(KeyUp{Key::Escape, 0, {}});
        for (int i = 0; i < 5 && layer.wantText(); ++i) {
            uiFrame(layer, window, textField);
        }
        uiFrame(layer, window, textField);
        CHECK_FALSE(layer.wantText());
        CHECK_FALSE(window.textInputActive());
    }

    TEST_CASE("imgui layer: shown windows = top-level windows that called Begin (APP-C-05)") {
        HeadlessWindow window;
        ImGuiLayer layer(window);
        CHECK(layer.shownWindows().empty());
        uiFrame(layer, window, [] {
            ImGui::TextUnformatted("fallback"); // 기본 창 (Debug##Default) 은 세지 않는다
            ImGui::Begin("통계");
            ImGui::BeginChild("child");
            ImGui::EndChild();
            ImGui::SetTooltip("tip");
            ImGui::End();
            ImGui::Begin("Hidden title##panel");
            ImGui::End();
        });
        uiFrame(layer, window, [] { ImGui::Begin("Later"); ImGui::End(); });
        CHECK(layer.shownWindows() == std::set<std::string>{"Hidden title", "Later", "통계"}); // 처음부터 모은다
    }
}
