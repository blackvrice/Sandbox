#include "apps/client/ui/ScriptPanel.hpp"

#include <imgui.h>

namespace sbx::client {

namespace {

// 표 하나 — 시스템마다 한 줄
void profileTable(const char* name, const std::vector<ScriptProfileRow>& rows) {
    constexpr ImGuiTableFlags kFlags =
        ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_ScrollX;
    if (!ImGui::BeginTable(name, 10, kFlags)) {
        return;
    }
    for (const char* h : {"시스템", "호출/초", "연료/호출", "ms/초", "ms/호출", "최대 ms", "최대 연료", "트랩",
                          "예산 · 건너뜀", "상태"}) {
        ImGui::TableSetupColumn(h);
    }
    ImGui::TableHeadersRow();
    for (const ScriptProfileRow& r : rows) {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(r.id.c_str());
        ImGui::TableNextColumn();
        ImGui::Text("%.1f", r.callsPerSecond);
        ImGui::TableNextColumn();
        ImGui::Text("%.0f", r.fuelPerCall);
        ImGui::TableNextColumn();
        ImGui::Text("%.3f", r.msPerSecond);
        ImGui::TableNextColumn();
        ImGui::Text("%.4f", r.msPerCall);
        ImGui::TableNextColumn();
        ImGui::Text("%.3f", r.maxMs);
        ImGui::TableNextColumn();
        ImGui::Text("%llu", static_cast<unsigned long long>(r.maxFuel));
        ImGui::TableNextColumn();
        ImGui::Text("%llu", static_cast<unsigned long long>(r.traps));
        ImGui::TableNextColumn();
        ImGui::Text("%llu · %llu", static_cast<unsigned long long>(r.budget), static_cast<unsigned long long>(r.cut));
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(r.disabled ? "꺼짐" : "켜짐");
    }
    ImGui::EndTable();
}

} // namespace

namespace {

// 함수 표 (v0.9 M6-T4): 자리 · 호출 · 자기 연료 · 몫 · 연료/호출 — 누적 (연료는 결정적 — 시계 아님)
void functionTable(const char* id, const std::vector<ScriptFunctionProfileRow>& rows) {
    if (rows.empty()) {
        return;
    }
    if (ImGui::BeginTable(id, 5,
                          ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingFixedFit)) {
        ImGui::TableSetupColumn("함수 (파일:줄:열)", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("호출");
        ImGui::TableSetupColumn("자기 연료");
        ImGui::TableSetupColumn("몫");
        ImGui::TableSetupColumn("연료/호출");
        ImGui::TableHeadersRow();
        for (const ScriptFunctionProfileRow& r : rows) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(r.site.c_str());
            ImGui::TableNextColumn();
            ImGui::Text("%llu", static_cast<unsigned long long>(r.calls));
            ImGui::TableNextColumn();
            ImGui::Text("%llu", static_cast<unsigned long long>(r.fuel));
            ImGui::TableNextColumn();
            ImGui::Text("%.1f %%", r.share * 100.0);
            ImGui::TableNextColumn();
            ImGui::Text("%.1f", r.calls > 0 ? static_cast<f64>(r.fuel) / static_cast<f64>(r.calls) : 0.0);
        }
        ImGui::EndTable();
    }
}

} // namespace

void drawScriptProfilePanel(const ScriptProfileInfo& info) {
    ImGui::SetNextWindowPos({10, 300}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize({640, 0}, ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("스크립트 프로파일")) {
        ImGui::End();
        return;
    }
    if (!info.server.empty() || info.serverOmitted > 0) {
        ImGui::TextUnformatted("서버 (최근 통계 창 — 서버 시계)");
        profileTable("##server", info.server);
        if (info.serverOmitted > 0) {
            ImGui::Text("… 표 상한으로 빠진 시스템 %u", info.serverOmitted);
        }
        if (!info.serverFunctions.empty()) {
            ImGui::TextUnformatted("서버 함수 — 자기 연료 상위 (누적)");
            functionTable("##server-fn", info.serverFunctions);
        }
    }
    if (!info.engine.empty()) { // v0.12 RT-06-11 — 단계 프로파일
        ImGui::TextUnformatted("엔진 시스템 (단계 · 최근 통계 창 — 서버 시계)");
        if (ImGui::BeginTable("##engine", 5,
                              ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingFixedFit)) {
            ImGui::TableSetupColumn("시스템", ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn("단계");
            ImGui::TableSetupColumn("ms/틱");
            ImGui::TableSetupColumn("최대 ms");
            ImGui::TableSetupColumn("몫");
            ImGui::TableHeadersRow();
            for (const EngineProfileRow& r : info.engine) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(r.name.c_str());
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(r.stage.c_str());
                ImGui::TableNextColumn();
                ImGui::Text("%.3f", r.msPerCall);
                ImGui::TableNextColumn();
                ImGui::Text("%.3f", r.maxMs);
                ImGui::TableNextColumn();
                ImGui::Text("%.1f %%", r.share * 100.0);
            }
            ImGui::EndTable();
        }
    }
    if (!info.client.empty()) {
        ImGui::TextUnformatted("클라이언트 (최근 1 초)");
        profileTable("##client", info.client);
        if (!info.clientFunctions.empty()) {
            ImGui::TextUnformatted("클라이언트 함수 — 자기 연료 상위 (누적)");
            functionTable("##client-fn", info.clientFunctions);
        }
    }
    ImGui::End();
}

} // namespace sbx::client
