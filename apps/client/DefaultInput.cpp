#include "apps/client/DefaultInput.hpp"

#include <array>

namespace sbx::client {

std::string_view defaultInputJson() noexcept {
    // app.* 는 앱 (종료 · 취소 — Esc: 선택 해제 · 편집기 취소 · 쥔 행동 놓기), camera.* · editor.* · sim.* 는 월드 보기 · 편집기 (Phase 8·12). Phase 6 의 debug.* 시험 액션은 지웠다
    // (ADR-0216 — 옛 사용자 바인딩은 migrateLegacyBindings 가 뺀다. debug.escape 는 제품이 쓰던 취소라 app.cancel 로 이름만 바꿨다).
    // view.* 는 8B 오버레이 (격자 · 선택한 개체의 감지 반경 · 경로). editor.tool.* 는 12A 툴 — 숫자 1 ~ 5 (WASD 가
    // 카메라라서 10-EDITOR 9장 원안의 Q W E B X 대신, ADR-0028).
    // 키 이름은 물리 위치다 (AZERTY 에서도 W 자리).
    return R"json({
  "format": "sandbox.input",
  "version": 1,
  "actions": {
    "app.quit": ["Ctrl+Q"],
    "app.cancel": ["Escape"],
    "camera.pan.up": ["W", "Up"],
    "camera.pan.down": ["S", "Down"],
    "camera.pan.left": ["A", "Left"],
    "camera.pan.right": ["D", "Right"],
    "camera.drag": ["MouseMiddle"],
    "camera.reset": ["Home"],
    "editor.select": ["MouseLeft"],
    "editor.tool.select": ["Digit1"],
    "editor.tool.move": ["Digit2"],
    "editor.tool.place": ["Digit3"],
    "editor.tool.terrain": ["Digit4"],
    "editor.tool.erase": ["Digit5"],
    "editor.select_add": ["Shift+MouseLeft"],
    "editor.context": ["MouseRight"],
    "editor.delete": ["Delete"],
    "editor.undo": ["Ctrl+Z"],
    "editor.redo": ["Ctrl+Y", "Ctrl+Shift+Z"],
    "editor.save": ["Ctrl+S"],
    "editor.focus": ["F"],
    "sim.toggle_pause": ["Space"],
    "sim.step": ["Period"],
    "sim.speed_up": ["Equal", "KpAdd"],
    "sim.speed_down": ["Minus", "KpSubtract"],
    "view.grid": ["G"],
    "view.details": ["V"],
    "view.panels": ["F1"]
  }
}
)json";
}

std::vector<std::string> migrateLegacyBindings(platform::ActionMap& actions) {
    // Phase 6 의 빈 창 시험 액션 (ADR-0216). 읽는 코드가 없다 — 남아 있으면 "키" 창 · 겹침 경고에만 보인다
    static constexpr std::array<std::string_view, 6> kLegacy{"debug.text_input", "debug.capture_mouse", "debug.cycle_cursor",
                                                             "debug.copy_text",  "debug.paste_text",    "debug.erase_char"};
    std::vector<std::string> removed;
    // debug.escape 는 제품이 쓰던 취소 — 사용자가 다시 묶었으면 그 바인딩을 app.cancel 로 옮긴다
    if (const auto id = actions.find("debug.escape")) {
        const auto keys = actions.bindings(*id);
        actions.set("app.cancel", std::vector<platform::Binding>(keys.begin(), keys.end()));
        actions.remove("debug.escape");
        removed.emplace_back("debug.escape");
    }
    for (const std::string_view name : kLegacy) {
        if (actions.remove(name)) {
            removed.emplace_back(name);
        }
    }
    return removed;
}

} // namespace sbx::client
