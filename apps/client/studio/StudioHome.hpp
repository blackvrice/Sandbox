#pragma once
// Studio 홈의 상태 (v0.8 M6-T1 → UI-2 — docs/29-STUDIO-UI.md 4장, ADR-0111 · ADR-0118): 새 프로젝트 · 열기 폼의 값, 홈이 고른 일
// (StudioHomeAction), 홈이 보는 것 (StudioHomeView). 그리기는 GraphicsUI 홈 (editor/gui/StudioHomeScreen — UI-R1) — 예전 ImGui
// 홈 · 복구 창은 지웠다 (UI-R10-01, ADR-0287). 일은 Studio 앱이 명령 표 · ProjectService · AutosaveService 로 한다 (25 S2).

#include <array>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "editor/services/AutosaveService.hpp"
#include "editor/services/ProjectHome.hpp"
#include "editor/services/ProjectService.hpp"

namespace sbx::client {

struct StudioHomeState {
    enum class Page : u8 { Projects, NewProject, Examples };
    Page page = Page::Projects;
    int newStep = 0; // 새 프로젝트 단계 0 템플릿 · 1 이름 · 2 위치
    std::array<char, 512> newDir{};
    std::array<char, 128> newGameId{};
    std::array<char, 128> newName{};
    int templateIndex = 0;
    std::array<char, 512> openDir{};
    std::array<char, 128> search{};
    int exampleIndex = -1;              // 복사하려고 고른 예제
    std::array<char, 512> exampleDir{}; // 복사할 곳
    std::string message;                // 마지막 결과 · 오류 (화면 아래)
    bool failed = false;
    bool openPopup = false;    // 다음 프레임에 "프로젝트 열기" 창을 연다
    bool examplePopup = false; // 다음 프레임에 "예제 복사" 창을 연다
};

struct StudioHomeAction {
    enum class Kind : u8 { NewProject, OpenProject, OpenRecent, ForgetRecent, CopyExample, Quit, Density };
    Kind kind = Kind::NewProject;
    std::filesystem::path dir;  // OpenRecent · ForgetRecent · CopyExample (예제)
    std::filesystem::path dest; // CopyExample (복사할 곳)
    bool compact = false;       // Density
};

// 홈이 보는 것 (Application 이 채운다)
struct StudioHomeView {
    const editor::services::ProjectService* projects = nullptr;
    const editor::services::AutosaveService* autosave = nullptr; // 없으면 복구 표시 없음
    std::string version;                                         // 엔진 판
    bool compact = false;                                        // 지금 간격
};

// 폼의 값 (앞뒤 빈칸 뺀 것)
[[nodiscard]] editor::services::NewProjectRequest newProjectRequest(const StudioHomeState& state,
                                                                    const editor::services::ProjectService& projects);
[[nodiscard]] std::filesystem::path openProjectDir(const StudioHomeState& state);
// 새 프로젝트 · 열기 단추를 누를 수 있는가 (명령의 when) — 폴더가 있고 gameId 가 꼴에 맞는다
[[nodiscard]] bool canCreate(const StudioHomeState& state);
[[nodiscard]] bool canOpen(const StudioHomeState& state);

// 검색 · 제안 · 시각 표시 — UI 와 무관한 도우미는 editor/services/ProjectHome (UI-R2-01 — GraphicsUI 홈과 같이 쓴다)
using editor::services::displayTime;
using editor::services::filterRecent;
using editor::services::suggestGameId;
using editor::services::suggestProjectDir;

} // namespace sbx::client
