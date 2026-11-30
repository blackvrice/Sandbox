# SandboxClient — 앱 상태기계 + 창 루프. Phase 6: Platform. Phase 7A: + Render (Clear). Phase 8A: + Core,
# presentation/(복제 월드 → RenderWorld). Phase 10B: + Network (NetworkSession — 로컬 서버 · 원격 서버).
# Phase 12A: + Editor (툴 · "편집" 패널).
# 의존 계획: Editor + Network + Render + Platform + Core (docs/01-ARCHITECTURE.md 2장).
add_executable(SandboxClient
    main.cpp
    Application.hpp
    Application.cpp
    ClientOptions.hpp
    ClientOptions.cpp
    DefaultInput.hpp
    DefaultInput.cpp
    FrameRenderer.hpp
    ClientRenderer.cpp
    WorldSession.hpp
    NetworkSession.hpp
    NetworkSession.cpp
    presentation/SpriteExtraction.hpp
    presentation/SpriteExtraction.cpp
    presentation/SelectionOverlay.hpp
    presentation/SelectionOverlay.cpp
    presentation/ScriptDraws.hpp
    presentation/ScriptDraws.cpp
    presentation/PackSounds.hpp
    presentation/PackSounds.cpp
    presentation/Animation.hpp
    presentation/Animation.cpp
    presentation/PackMaterials.hpp
    presentation/PackMaterials.cpp
    presentation/GameUiLayer.hpp
    presentation/GameUiLayer.cpp
    ui/GameUiImGui.hpp
    ui/GameUiImGui.cpp
    ui/FontFallback.hpp # → apps/shell (이름만 넘기는 헤더 — ADR-0217)
    ui/KeysPanel.hpp
    ui/KeysPanel.cpp
    ui/ImGuiLayer.hpp # → apps/shell
    ui/DebugPanels.hpp
    ui/DebugPanels.cpp
    ui/PlayersPanel.hpp
    ui/PlayersPanel.cpp
    ui/WorldPanel.hpp
    ui/WorldPanel.cpp
    ui/GamePanel.hpp
    ui/GamePanel.cpp
    studio/StudioHome.hpp
    studio/StudioHome.cpp
    ui/GraphicsUiImGuiBridge.hpp # → apps/shell
    ui/GuiStatsModel.hpp
    ui/GuiStatsModel.cpp
    ui/GuiInspectorModel.hpp
    ui/GuiInspectorModel.cpp
    ui/GuiContentModel.hpp
    ui/GuiContentModel.cpp
    ui/GuiToolModel.hpp
    ui/GuiToolModel.cpp
    studio/ProcessLauncher.hpp
    studio/ProcessLauncher.cpp
    studio/StudioShell.hpp
    studio/StudioShell.cpp
    player/PlayerLibrary.hpp
    player/PlayerLibrary.cpp
    player/PlayerScreens.hpp
    player/PlayerScreens.cpp
    ui/ScriptPanel.hpp
    ui/ScriptPanel.cpp
    ui/ActionPanel.hpp
    ui/ActionPanel.cpp
    PlayKeys.hpp
    PlayKeys.cpp
    UserSettings.hpp
    UserSettings.cpp
    ReleaseFeed.hpp
    ReleaseFeed.cpp
)
target_link_libraries(SandboxClient PRIVATE SandboxEditor SandboxNetwork SandboxRender SandboxPlatform SandboxCore SandboxGameUI SandboxUiHost SandboxAppShell SandboxStudioGui SandboxCrash SandboxProcess sbx_imgui sbx_test_hooks sbx_warnings)
target_compile_definitions(SandboxClient PRIVATE SBX_DEFAULT_CONTENT_DIR="${PROJECT_SOURCE_DIR}/content"
                                                 SBX_DEFAULT_ASSETS_DIR="${PROJECT_SOURCE_DIR}/assets"
                                                 SBX_DEFAULT_SAMPLES_DIR="${PROJECT_SOURCE_DIR}/samples")

if(WIN32)
    # GUI 서브시스템 (콘솔 창 없음) + main 진입점 (docs/07-PLATFORM.md 6.1). 로그는 --console.
    set_target_properties(SandboxClient PROPERTIES WIN32_EXECUTABLE ON)
    if(MSVC)
        target_link_options(SandboxClient PRIVATE /ENTRY:mainCRTStartup)
        # Per-Monitor DPI v2. MSVC 링커가 .manifest 소스를 실행 파일에 넣는다. MinGW 는 런타임에 같은 설정을 한다.
        target_sources(SandboxClient PRIVATE SandboxClient.manifest)
    endif()
endif()
