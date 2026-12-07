# GenesyraClient — 앱 상태기계 + 창 루프. Phase 6: Platform. Phase 7A: + Render (Clear). Phase 8A: + Core,
# presentation/(복제 월드 → RenderWorld). Phase 10B: + Network (NetworkSession — 로컬 서버 · 원격 서버).
# Phase 12A: + Editor (툴 · "편집" 패널).
# 의존 계획: Editor + Network + Render + Platform + Core (docs/01-ARCHITECTURE.md 2장).
# 실행 파일 둘 (IDE-P13-01 · ADR-0241, APP-C-02 조각 2 · ADR-0263 — main 이 따로):
#   GenesyraClient — 게임 (Player — main.cpp: GameLaunch + PlayerApplication). 링크 = GenesyraClientGame 만 (제작 코드 없음 — 루트의 sbx_forbid_link)
#   GenesyraStudio — 제작 도구 (studio/main.cpp: GameLaunch + Studio 서비스 + StudioApplication). 링크 = GenesyraStudioApp
# APP-B-01 (ADR-0248): 게임 런타임 — 정적 라이브러리 GenesyraClientRuntime. 월드 세션 (NetworkSession — 로컬 · 원격 서버의 복제본) ·
#   presentation/ (복제 월드 → RenderWorld · 소리 · 게임 UI 층) · 입력 기본값 · 플레이 키 · 사용자 설정 · 배포 소식 · 세션 글자.
#   Editor · StudioGui · EditorServices · IdeGui 를 링크하지 않는다 (루트의 sbx_forbid_link — configure 가 막는다). 편집 통로 (IEditorHost) 는
#   Studio 쪽 (studio/EditChannel — ADR-0247). ImGui 헤더도 쓰지 않는다 (check_includes) — 게임 UI 를 ImGui 로 그리는 것 (ui/GameUiImGui) 은
#   아직 앱 쪽.
add_library(GenesyraClientRuntime STATIC
    AppStates.hpp # 상태 기계 · 구간 시간 (APP-B-02 조각 3, ADR-0251)
    AppStates.cpp
    WorldControls.hpp # 월드 입력 — 카메라 · 박스 선택 · 게임 키 (APP-B-02 조각 4, ADR-0252)
    WorldControls.cpp
    WorldStep.hpp # 월드 진행 · 세션 흐름 (APP-B-02 조각 5, ADR-0257)
    WorldStep.cpp
    GameWorldFrame.hpp # 게임의 월드 프레임 — 게임 키 · 월드 입력 차례 · RenderWorld · 구간 시간 (APP-B-02 조각 6, ADR-0258)
    GameWorldFrame.cpp
    ReplayViewer.hpp # 리플레이 뷰어 --replay · --replay-seek (APP-C-02 조각 1, ADR-0262)
    ReplayViewer.cpp
    WorldSession.hpp
    NetworkSession.hpp
    NetworkSession.cpp
    SessionFormat.hpp
    SessionFormat.cpp
    DefaultInput.hpp
    DefaultInput.cpp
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
    PlayKeys.hpp
    PlayKeys.cpp
    UserSettings.hpp
    UserSettings.cpp
    ReleaseFeed.hpp
    ReleaseFeed.cpp
)
target_link_libraries(GenesyraClientRuntime PUBLIC GenesyraNetwork GenesyraRender GenesyraPlatform GenesyraCore GenesyraGameUI GenesyraProcess
                                           PRIVATE sbx_warnings)

# APP-B-02 (ADR-0250): 게임 앱 층 — 정적 라이브러리 GenesyraClientGame. 런타임 위의 게임 화면: 프레임 렌더러 (월드 + ImGui) · Player 화면
#   (게임 열기 · 최근 게임 · 오류) · 게임 UI 의 ImGui 그리기 · 키 다시 묶기 창. 앱 셸 (창 입력 · 글꼴) · ImGui 테마 · 위젯 · ImGui 는 되고,
#   제작 코드 (Editor · Studio 서비스 · 화면) · IDE · 클라이언트 앱은 링크하지 않는다 (루트의 sbx_forbid_link). Application 의 게임 프레임이
#   여기로 온다 — 조각 3 (ADR-0251): 게임 UI 한 프레임 (GameUiFrame) · 키 다시 묶기 진행 (KeyRebinder).
add_library(GenesyraClientGame STATIC
    FrameRenderer.hpp
    ClientRenderer.cpp
    player/PlayerScreens.hpp
    player/PlayerScreens.cpp
    ui/GameUiImGui.hpp
    ui/GameUiImGui.cpp
    ui/FontFallback.hpp # → apps/shell (이름만 넘기는 헤더 — ADR-0217)
    ui/KeysPanel.hpp
    ui/KeysPanel.cpp # + KeyRebinder (다시 묶기 진행 — ADR-0251)
    ui/GameUiFrame.hpp # 게임 UI 한 프레임 (ADR-0251)
    ui/GameUiFrame.cpp
    ui/ScriptOverlay.hpp # client 스크립트의 개체 위 글자 · 줄 (게임 화면 — ADR-0257)
    ui/ScriptOverlay.cpp
    ui/ActionPanel.hpp # "행동" 창 · 쥔 행동 (게임 화면 — ADR-0259 로 앱에서 옮김)
    ui/ActionPanel.cpp
    GameApp.hpp # 게임 앱 — 게임 프레임 루프, Studio 는 IGameAppHost (APP-B-02 조각 7, ADR-0259)
    GameApp.cpp
    ui/NoticesPanel.hpp # "알림" 창 (Player · Studio — ADR-0262)
    ui/NoticesPanel.cpp
    player/PlayerApplication.hpp # Player 앱 — GameApp 위의 받는 사람 화면 (APP-C-02 조각 1, ADR-0262)
    player/PlayerApplication.cpp
    ClientOptions.hpp # 명령줄 (GenesyraClient · GenesyraStudio — ADR-0263 으로 앱 라이브러리에서 옮김)
    ClientOptions.cpp
    GameLaunch.hpp # 실행 파일의 준비 · 끝 보고 (옛 main 의 공용 부분 — APP-C-02 조각 2, ADR-0263)
    GameLaunch.cpp
)
target_link_libraries(GenesyraClientGame PUBLIC GenesyraClientRuntime GenesyraAppShell GenesyraImGuiTheme GenesyraAppServices GenesyraRender
                                               GenesyraPlatform GenesyraCrash sbx_imgui
                                        PRIVATE sbx_warnings)
# 배포 묶음이 아니면 저장소의 content/ · assets/ · samples/ (io::dataDir — v0.5 M1-T4)
target_compile_definitions(GenesyraClientGame PUBLIC SBX_DEFAULT_CONTENT_DIR="${PROJECT_SOURCE_DIR}/content"
                                                    SBX_DEFAULT_ASSETS_DIR="${PROJECT_SOURCE_DIR}/assets"
                                                    SBX_DEFAULT_SAMPLES_DIR="${PROJECT_SOURCE_DIR}/samples")

# APP-B-02 조각 8 (ADR-0260): Studio 앱 — 정적 라이브러리 GenesyraStudioApp. 게임 앱 GameApp (GenesyraClientGame) 위의 Studio:
#   StudioApplication (IGameAppHost — 셸 · 패널 · 명령 · 홈 · 빌드 · 테스트 세션 · 자동 저장 · GraphicsUI 작업 공간) 과 Studio 쪽 창 ·
#   모델. 제작 코드 (Editor · EditorServices · StudioGui) 는 여기서부터. 게임 층 · 런타임은 이것을 링크하지 않는다 (sbx_forbid_link).
if(SBX_BUILD_STUDIO) # 게임만 구성 (APP-G-01, ADR-0266) 에는 Studio 앱 · 실행 파일이 없다
add_library(GenesyraStudioApp STATIC
    studio/StudioApplication.hpp
    Application.hpp # 옛 이름 → studio/StudioApplication (시험이 쓴다 — ADR-0260)
    studio/StudioApplication.cpp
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
    studio/EditChannel.hpp
    studio/EditChannel.cpp
    ui/ScriptPanel.hpp
    ui/ScriptPanel.cpp
)
target_link_libraries(GenesyraStudioApp PUBLIC GenesyraClientGame GenesyraClientRuntime GenesyraImGuiTheme GenesyraEditor GenesyraNetwork GenesyraRender GenesyraPlatform GenesyraCore GenesyraGameUI GenesyraUiHost GenesyraAppShell GenesyraStudioGui GenesyraCrash GenesyraProcess GenesyraAppServices sbx_imgui sbx_test_hooks
                                        PRIVATE sbx_warnings)

add_executable(GenesyraStudio studio/main.cpp)
target_link_libraries(GenesyraStudio PRIVATE GenesyraStudioApp sbx_warnings)
endif() # SBX_BUILD_STUDIO

add_executable(GenesyraClient main.cpp)
target_link_libraries(GenesyraClient PRIVATE GenesyraClientGame sbx_warnings)
foreach(_sbx_app GenesyraClient GenesyraStudio)
    if(NOT TARGET ${_sbx_app})
        continue()
    endif()
    if(WIN32)
        # GUI 서브시스템 (콘솔 창 없음) + main 진입점 (docs/07-PLATFORM.md 6.1). 로그는 --console.
        set_target_properties(${_sbx_app} PROPERTIES WIN32_EXECUTABLE ON)
        if(MSVC)
            target_link_options(${_sbx_app} PRIVATE /ENTRY:mainCRTStartup)
            # Per-Monitor DPI v2. MSVC 링커가 .manifest 소스를 실행 파일에 넣는다 (둘이 같은 매니페스트). MinGW 는 런타임에 같은 설정을 한다.
            target_sources(${_sbx_app} PRIVATE GenesyraClient.manifest)
        endif()
    endif()
endforeach()
