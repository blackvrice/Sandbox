// 위반 2: imgui — 앱 셸 (apps/ 아래 — 다른 금지 헤더는 되는 곳) 에서도 ImGui 헤더 · 지운 ImGui 층은 안 된다 (UI-R10-03, ADR-0289)
#include <imgui.h>
#include "apps/shell/ImGuiLayer.hpp"
#include "apps/shell/GuiWindowHost.hpp"
