# GenesyraEditorServices — UI 를 모르는 Studio 서비스 (v0.8 ST-06-1 — docs/25-STUDIO-ARCHITECTURE.md 2 · 3장, ADR-0089 3 · ADR-0108).
# Core 만 (+ Foundation · Script) — render · platform · ImGui · Network 를 모른다 (루트의 링크 경계 · tools/check_includes 가 검사한다).
add_library(GenesyraEditorServices STATIC
    services/CommandService.hpp
    services/CommandService.cpp
    services/UndoService.hpp
    services/UndoService.cpp
    services/HierarchyService.hpp
    services/HierarchyService.cpp
    services/DataForm.hpp
    services/DataForm.cpp
    services/DocumentService.hpp
    services/DocumentService.cpp
    services/IdeLink.hpp
    services/IdeLink.cpp
    services/ProjectService.hpp
    services/ProjectService.cpp
    services/ProjectFiles.hpp
    services/ProjectFiles.cpp
    services/AssetBrowse.hpp
    services/AssetBrowse.cpp
    services/BuildService.hpp
    services/BuildService.cpp
    services/AutosaveService.hpp
    services/AutosaveService.cpp
    services/StudioSettings.hpp
    services/StudioSettings.cpp
    services/LayoutService.hpp
    services/LayoutService.cpp
    services/TestService.hpp
    services/TestService.cpp
    services/ScriptAssist.hpp
    services/ScriptAssist.cpp
    services/ScriptDebugService.hpp
    services/ScriptDebugService.cpp
    services/UiDesignService.hpp
    services/UiDesignService.cpp
    services/PrefabIds.hpp
    services/PrefabIds.cpp
    services/TriggerNodes.hpp
    services/TriggerNodes.cpp
    services/SyntaxTokens.hpp
    services/SyntaxTokens.cpp
    services/ProjectHome.hpp
    services/ProjectHome.cpp
    services/StudioTokens.hpp # → theme/DesignTokens (옛 이름 — ADR-0249)
)
add_library(Genesyra::EditorServices ALIAS GenesyraEditorServices)
# GenesyraScriptTools — 스크립트 도움 (ScriptAssist — 완성 · 서식 · 색인, ADR-0268). 게임 런타임은 이것을 모른다
target_link_libraries(GenesyraEditorServices PUBLIC GenesyraCore GenesyraScriptTools GenesyraDesignTokens PRIVATE sbx_warnings)

# 아래 (GraphicsUI 컨트롤 · Studio 화면 · ImGui 편집기) 는 제작 화면 스택이 있을 때만 — 서버 · 도구 전용 구성 (APP-C-03) 과 게임만 구성
# (APP-G-01, ADR-0266) 은 Editor Services 만
if(SBX_BUILD_AUTHORING_GUI)
# GenesyraStudioGui — GraphicsUI 로 그리는 Studio 화면 (editor/gui — UI-R2-01, ADR-0175). Editor Services (데이터 · 행동) ·
# uihost (GraphicsUI 호스트 · 입력) 위. ImGui · Render · 나머지 editor/ (ImGui 패널) 를 모른다 — check_includes · sbx_forbid_link.
# GenesyraGuiKit — Studio 화면 · GenesyraIDE 가 같이 쓰는 GraphicsUI 컨트롤 (ADR-0217, IDE-P1-01): Dock 작업 공간 (메뉴 바 · 아래 띠) ·
# 코드 편집 컨트롤 · 구문 색 · 한 줄 글 칸 · 패널 도우미 · 스크립트 편집 도움 (ScriptCodeAssist — ADR-0219) · 스크립트 디버거 패널 (DebuggerPanel — ADR-0223) · 명령 팔레트 (CommandPalette — ADR-0227). 파일은 editor/gui 그대로 (Studio 패널을 include 하지 않는다)
add_library(GenesyraGuiKit STATIC
    gui/PanelKit.hpp
    gui/TextField.hpp
    gui/TextField.cpp
    gui/CodeBuffer.hpp
    gui/CodeBuffer.cpp
    gui/CodeEditor.hpp
    gui/CodeEditor.cpp
    gui/SyntaxHighlighter.hpp
    gui/SyntaxHighlighter.cpp
    gui/GuiSyntaxHighlighter.hpp
    gui/GuiSyntaxHighlighter.cpp
    gui/DockWorkspace.hpp
    gui/DockWorkspace.cpp
    gui/ScriptCodeAssist.hpp
    gui/ScriptCodeAssist.cpp
    gui/DebuggerPanel.hpp
    gui/DebuggerPanel.cpp
    gui/CommandPalette.hpp
    gui/CommandPalette.cpp
    gui/SettingsForm.hpp
    gui/SettingsForm.cpp
    gui/Toolbar.hpp
    gui/Toolbar.cpp
)
add_library(Genesyra::GuiKit ALIAS GenesyraGuiKit)
target_link_libraries(GenesyraGuiKit PUBLIC GenesyraEditorServices GenesyraUiHost PRIVATE sbx_warnings)

add_library(GenesyraStudioGui STATIC
    gui/StudioHomeScreen.hpp
    gui/StudioHomeScreen.cpp
    gui/StudioSettingsScreen.hpp
    gui/StudioSettingsScreen.cpp
    gui/UiPaintRenderer.hpp
    gui/StudioPanels.hpp
    gui/StudioPanels.cpp
    gui/StatusBar.hpp
    gui/StatusBar.cpp
    gui/StudioWorkspace.hpp
    gui/GamePanel.hpp
    gui/GamePanel.cpp
    gui/GameUiDesignerPanel.hpp
    gui/GameUiDesignerPanel.cpp
    gui/KeyBindingsPanel.hpp
    gui/KeyBindingsPanel.cpp
    gui/HierarchyPanel.hpp
    gui/HierarchyPanel.cpp
    gui/ProjectExplorerPanel.hpp
    gui/ProjectExplorerPanel.cpp
    gui/AssetBrowserPanel.hpp
    gui/AssetBrowserPanel.cpp
    gui/InspectorPanel.hpp
    gui/InspectorPanel.cpp
    gui/ContentPanel.hpp
    gui/ContentPanel.cpp
    gui/RunPanels.hpp
    gui/RunPanels.cpp
    gui/ToolPanel.hpp
    gui/ToolPanel.cpp
    gui/WorldPanel.hpp
    gui/WorldPanel.cpp
    gui/StudioWorkspace.cpp
)
add_library(Genesyra::StudioGui ALIAS GenesyraStudioGui)
target_link_libraries(GenesyraStudioGui PUBLIC GenesyraGuiKit GenesyraEditorServices GenesyraUiHost PRIVATE sbx_warnings)
# GXML · GCSS 화면 → 빌드 때 C++ (UI-R2-02, ADR-0175 — cmake/SbxGxml.cmake). Python ≥ 3.11 이 없으면 빠진다 (create → Unsupported)
sbx_gxml_core(GenesyraStudioGui NAME studio_settings
    MARKUP "${CMAKE_CURRENT_SOURCE_DIR}/gui/gxml/studio_settings.gxml"
    STYLE "${CMAKE_CURRENT_SOURCE_DIR}/gui/gxml/studio_settings.gcss"
    MODEL "${CMAKE_CURRENT_SOURCE_DIR}/gui/gxml/studio_settings.model.json"
    THEMES) # 테마마다 변형 — 색은 theme/design_tokens.json 의 토큰 (UI-R2-03, ADR-0176)

# GenesyraEditor — 툴 · 선택 · 패널 · 편집 명령 빌더 (Phase 12, docs/10-EDITOR.md, ADR-0028).
# Core + Render 위. Network 를 모른다 (ICommandSink · IEditorHost 로 분리 — 경계 규칙이 검사한다).
add_library(GenesyraEditor STATIC
    SpriteDrop.hpp
    PrefabFromEntity.hpp
    PrefabFromEntity.cpp
    SpriteDrop.cpp
    ui/UiDesignerPanel.hpp
    ui/UiDesignerPanel.cpp
    ui/AssetBrowserPanel.hpp
    ui/AssetBrowserPanel.cpp
    ui/ProjectExplorerPanel.hpp
    ui/ProjectExplorerPanel.cpp
    EditorHost.hpp
    Editor.hpp
    Editor.cpp
    Undo.hpp
    Undo.cpp
    ContentItems.hpp
    ContentItems.cpp
    PackGroups.hpp
    PackGroups.cpp
    ui/EditorPanel.hpp
    ui/EditorPanel.cpp
    ui/InspectorPanel.hpp
    ui/InspectorPanel.cpp
    ui/ContentPanel.hpp
    ui/ContentPanel.cpp
    ui/ScriptEditor.hpp
    ui/ScriptEditor.cpp
    ui/ScriptDebugPanel.hpp
    ui/ScriptDebugPanel.cpp
    ui/TriggerForm.hpp
    ui/TriggerForm.cpp
    ui/TriggerCanvas.hpp
    ui/TriggerCanvas.cpp
    ui/BuildPanel.hpp
    ui/BuildPanel.cpp
    ui/LayoutPanel.hpp
    ui/LayoutPanel.cpp
    ui/TestPanel.hpp
    ui/TestPanel.cpp
    ui/StudioTheme.hpp # → theme/imgui (옛 이름 — ADR-0249)
    ui/StudioWidgets.hpp
    ui/ConsolePanel.hpp
    ui/ConsolePanel.cpp
    ui/CommandPalette.hpp
    ui/CommandPalette.cpp
)
target_link_libraries(GenesyraEditor PUBLIC GenesyraCore GenesyraRender GenesyraEditorServices GenesyraImGuiTheme PRIVATE sbx_imgui sbx_warnings)
endif() # SBX_BUILD_AUTHORING_GUI
