#include "apps/client/ui/GamePanel.hpp"

#include <format>

#include <imgui.h>

namespace sbx::client {

std::optional<GameCommand> drawGamePanel(const GameInfo& info, bool* open) {
    const f32 dpi = ImGui::GetStyle().FontScaleDpi;
    ImGui::SetNextWindowPos({488.f * dpi, 160.f * dpi}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize({250.f * dpi, 150.f * dpi}, ImGuiCond_FirstUseEver);
    std::optional<GameCommand> request;
    const std::string line = gameStateLine(info);
    const std::string title = std::format("게임 — {}###game", line);
    if (!ImGui::Begin(title.c_str(), open)) {
        ImGui::End();
        return request;
    }
    ImGui::TextUnformatted(info.modeName.c_str());
    ImGui::TextDisabled("%s · 참가 %u ~ %u%s", info.modeId.c_str(), info.minPlayers, info.maxPlayers,
                        info.autoRestart ? " · 자동 재시작" : "");
    ImGui::Separator();
    ImGui::TextUnformatted(line.c_str());
    if (const std::string score = scoreLine(info); !score.empty()) {
        ImGui::TextUnformatted(score.c_str());
    }
    if (info.state == 3 && info.autoRestart) {
        ImGui::TextDisabled("%s 뒤 자동 재시작", gameClock(info.restartDelayTicks).c_str());
    }

    ImGui::BeginDisabled(!info.canControl);
    ImGui::BeginDisabled(info.state != 0);
    if (ImGui::Button("시작")) {
        request = GameCommand::Start;
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(info.state != 1 && info.state != 2);
    if (ImGui::Button("중단")) {
        request = GameCommand::Abort;
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("재시작")) {
        request = GameCommand::Restart;
    }
    ImGui::EndDisabled();
    if (!info.canControl) {
        ImGui::TextDisabled("시작 · 중단 · 재시작은 admin 부터");
    }
    if (!info.message.empty()) {
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 230.f * dpi);
        ImGui::TextColored({1.f, 0.8f, 0.5f, 1.f}, "%s", info.message.c_str());
        ImGui::PopTextWrapPos();
    }
    ImGui::End();
    return request;
}

} // namespace sbx::client
