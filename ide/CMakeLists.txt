# SandboxIDE 의 라이브러리 (ADR-0217, IDE-P1 · P3).
#
# SandboxIdeServices — UI 를 모르는 IDE 서비스 (프로젝트 · 문서 · 파일 형식 · 스크립트 작업 공간 · 사용자 설정 · 새 프로젝트). Editor Services (ProjectFiles · DocumentService) 위.
#   GraphicsUI · Platform · Render · ImGui · Network 를 모른다 (tools/check_includes 의 ide/services 규칙 · sbx_forbid_link).
add_library(SandboxIdeServices STATIC
    services/IdeProject.hpp
    services/IdeProject.cpp
    services/IdeScripts.hpp
    services/IdeScripts.cpp
    services/IdeSettings.hpp
    services/IdeSettings.cpp
    services/IdeRun.hpp
    services/IdeRun.cpp
    services/IdeSearch.hpp
    services/IdeSearch.cpp
    services/IdeGit.hpp
    services/IdeGit.cpp
)
add_library(Sandbox::IdeServices ALIAS SandboxIdeServices)
target_link_libraries(SandboxIdeServices PUBLIC SandboxEditorServices PRIVATE sbx_warnings)

# SandboxIdeGui — IDE 화면 (작업 공간 · 탐색기 · 편집기 · 출력 · 문제 · 상태 표시줄). 공용 GraphicsUI 컨트롤 (SandboxGuiKit) · uihost 위.
#   Studio 화면 (SandboxStudioGui) · ImGui · Render 를 모른다.
if(SBX_BUILD_AUTHORING_GUI) # 서버 · 도구 전용 (APP-C-03) · 게임만 구성 (ADR-0266) 에는 없다 — GuiKit 위
add_library(SandboxIdeGui STATIC
    gui/IdePanels.hpp
    gui/IdePanels.cpp
    gui/IdeWorkspace.hpp
    gui/IdeWorkspace.cpp
)
add_library(Sandbox::IdeGui ALIAS SandboxIdeGui)
target_link_libraries(SandboxIdeGui PUBLIC SandboxIdeServices SandboxGuiKit SandboxUiHost PRIVATE sbx_warnings)
endif()
