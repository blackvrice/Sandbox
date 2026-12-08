#include "apps/client/studio/StudioShell.hpp"

#include <algorithm>
#include <utility>

namespace sbx::client {

std::string_view workspaceModeName(WorkspaceMode m) noexcept {
    switch (m) {
    case WorkspaceMode::TestPlay:
        return "Game — 테스트 플레이";
    case WorkspaceMode::Replay:
        return "재생 — 리플레이";
    case WorkspaceMode::Recording:
        return "Scene — 편집 (기록 중)";
    case WorkspaceMode::Edit:
        break;
    }
    return "Scene — 편집";
}

bool isPresetLayout(std::string_view name) noexcept {
    return name == "default" || name == "scene" || name == "scripting" || name == "play";
}

namespace {

// 이름 ↔ 칸 (studio.json "windows" — 이름은 바꾸지 않는다: 저장된 파일 호환)
constexpr std::pair<const char*, bool ShellView::*> kWindowNames[] = {
    {"hierarchy", &ShellView::hierarchy}, {"inspector", &ShellView::inspector}, {"tools", &ShellView::tools},
    {"console", &ShellView::console},     {"build", &ShellView::build},         {"test", &ShellView::test},
    {"world", &ShellView::world},         {"game", &ShellView::game},           {"content", &ShellView::content},
    {"debugger", &ShellView::debugger},   {"uiDesigner", &ShellView::uiDesigner}, {"assets", &ShellView::assets},
    {"project", &ShellView::project},
};

} // namespace

ShellView presetView(std::string_view preset) noexcept {
    ShellView v; // scene (기본)
    if (preset == "scripting") {
        v.hierarchy = false;
        v.content = true;
        v.debugger = true;
    } else if (preset == "play") {
        v = ShellView{};
        v.hierarchy = v.inspector = v.tools = v.project = false;
        v.game = v.world = v.test = true;
    }
    return v;
}

std::vector<std::string> openWindowNames(const ShellView& view) {
    std::vector<std::string> out;
    for (const auto& [name, field] : kWindowNames) {
        if (view.*field) {
            out.emplace_back(name);
        }
    }
    return out;
}

void applyWindowNames(ShellView& view, const std::vector<std::string>& names) {
    for (const auto& [name, field] : kWindowNames) {
        view.*field = std::ranges::find(names, std::string_view(name)) != names.end();
    }
}

std::string_view presetFor(std::string_view layoutName) noexcept {
    if (layoutName == "scripting" || layoutName == "play") {
        return layoutName;
    }
    return "scene";
}

std::string chosenProfile(const BuildPanelState& state, const std::vector<std::string>& profiles) {
    if (state.profileIndex <= 0 || static_cast<usize>(state.profileIndex) > profiles.size()) {
        return {};
    }
    return profiles[static_cast<usize>(state.profileIndex) - 1];
}

void applyTestPanel(const TestPanelState& state, editor::services::TestPlan& plan) {
    plan.clients = static_cast<u32>(std::clamp(state.clients, 1, static_cast<int>(editor::services::TestService::kMaxClients)));
    plan.netSim.latencyMs = std::clamp(static_cast<f64>(state.latencyMs), 0.0, 2000.0);
    plan.netSim.jitterMs = std::clamp(static_cast<f64>(state.jitterMs), 0.0, 2000.0);
    plan.netSim.lossRate = std::clamp(static_cast<f64>(state.lossPercent) / 100.0, 0.0, 0.5);
}

} // namespace sbx::client
