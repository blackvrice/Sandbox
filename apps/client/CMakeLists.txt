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
#   Studio 쪽 (studio/EditChannel — ADR-0247). 게임 UI 그리기 (ui/GameUiGraphics — GraphicsUI 명령, ADR-0288) 는 게임 앱 층.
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
# 2D 스프라이트 애니메이션 계산 (시트 칸 · 프레임 · 반복 · 끝 · 전이 선택) 은 Kinetoryta 애니메이션 SDK 바이너리 패키지 (ADR-0298).
# <kinetoryta/…> 는 presentation/Animation 에서만 (tools/check_includes.py). Animation.hpp 가 Kinetoryta 타입 (SpriteSheet ·
# SpriteClip · SpriteTransition) 을 들고 있어 PUBLIC 으로 잇는다 (단위 시험이 같은 헤더를 쓴다).
#   SBX_KINETORYTA_MODE  PACKAGE (기본 — kinetoryta.lock.json 의 판 · SHA-256, 캐시 KINETORYTA_CACHE_DIR) · SYSTEM · SOURCE
# 잠금 파일에는 Windows x64 패키지만 — Linux · macOS 는 SOURCE 로 (Dynamoryta 와 같다).
set(SBX_KINETORYTA_MODE "PACKAGE" CACHE STRING "Kinetoryta 연결 방식 (PACKAGE · SYSTEM · SOURCE)")
set_property(CACHE SBX_KINETORYTA_MODE PROPERTY STRINGS PACKAGE SYSTEM SOURCE)
set(SBX_KINETORYTA_SOURCE_DIR "${PROJECT_SOURCE_DIR}/../Kinetoryta" CACHE PATH "Kinetoryta 체크아웃 (SOURCE 모드)")
set(KINETORYTA_INSTALL OFF CACHE BOOL "" FORCE) # SOURCE 모드 — 배포물에 Kinetoryta 헤더 · lib 를 설치하지 않는다 (정적 링크)

# 두 잠금 파일의 Axiontela 는 같아야 한다 — Kinetoryta 패키지는 그 판으로 빌드됐고, 한 프로세스에 Axiontela 는 하나다
file(READ "${PROJECT_SOURCE_DIR}/axiontela.lock.json" _sbx_ax_lock)
file(READ "${PROJECT_SOURCE_DIR}/kinetoryta.lock.json" _sbx_ki_lock)
string(JSON _sbx_ax_a GET "${_sbx_ax_lock}" sdks Axiontela)
string(JSON _sbx_ax_k GET "${_sbx_ki_lock}" sdks Axiontela)
string(JSON _sbx_ax_same EQUAL "${_sbx_ax_a}" "${_sbx_ax_k}")
if(NOT _sbx_ax_same)
    message(FATAL_ERROR "kinetoryta.lock.json 의 sdks.Axiontela 가 axiontela.lock.json 과 다릅니다 — 둘을 같이 올립니다 (ADR-0298)")
endif()
include("${PROJECT_SOURCE_DIR}/cmake/KinetorytaDependency.cmake")
kinetoryta_dependency(
    MODE ${SBX_KINETORYTA_MODE}
    LOCKFILE "${PROJECT_SOURCE_DIR}/kinetoryta.lock.json"
    SOURCE_DIR "${SBX_KINETORYTA_SOURCE_DIR}"
    COMPONENTS Sprite)

# 패키지에는 Debug · Release 만 — RelWithDebInfo · MinSizeRel 은 Release lib (/MD) 로 (foundation/CMakeLists.txt 와 같은 이유)
get_property(_sbx_kinetoryta_targets DIRECTORY PROPERTY IMPORTED_TARGETS)
foreach(_t IN LISTS _sbx_kinetoryta_targets)
    if(_t MATCHES "^(Kinetoryta|Axiontela)::")
        set_target_properties(${_t} PROPERTIES MAP_IMPORTED_CONFIG_RELWITHDEBINFO Release MAP_IMPORTED_CONFIG_MINSIZEREL Release)
    endif()
endforeach()

target_link_libraries(GenesyraClientRuntime PUBLIC GenesyraNetwork GenesyraRender GenesyraPlatform GenesyraCore GenesyraGameUI GenesyraProcess
                                                  Kinetoryta::Sprite
                                           PRIVATE sbx_warnings)

# APP-B-02 (ADR-0250): 게임 앱 층 — 정적 라이브러리 GenesyraClientGame. 런타임 위의 게임 화면: 프레임 렌더러 (월드 + GraphicsUI 층) · Player
#   화면 (게임 열기 · 최근 게임 · 오류 · 알림 — GraphicsUI) · 게임 UI 의 GraphicsUI 그리기 · 키 다시 묶기. 앱 셸 (창 frame · 글꼴) · 디자인
#   토큰 · uihost 는 되고 ImGui 는 없다 (UI-R7-01, ADR-0288),
#   제작 코드 (Editor · Studio 서비스 · 화면) · IDE · 클라이언트 앱은 링크하지 않는다 (루트의 sbx_forbid_link). Application 의 게임 프레임이
#   여기로 온다 — 조각 3 (ADR-0251): 게임 UI 한 프레임 (GameUiFrame) · 키 다시 묶기 진행 (KeyRebinder).
add_library(GenesyraClientGame STATIC
    FrameRenderer.hpp
    ClientRenderer.cpp
    player/PlayerScreens.hpp # Player 화면의 상태 · 행동
    player/PlayerScreen.hpp # Player 화면 (GraphicsUI — 홈 · 오류 · 알림, ADR-0288)
    player/PlayerScreen.cpp
    ui/GameUiGraphics.hpp # 게임 UI · 스크립트 글자 → GraphicsUI 명령 (ADR-0288)
    ui/GameUiGraphics.cpp
    ui/FontFallback.hpp # → apps/shell (이름만 넘기는 헤더 — ADR-0217)
    ui/KeysPanel.hpp
    ui/KeysPanel.cpp # + KeyRebinder (다시 묶기 진행 — ADR-0251)
    ui/GameUiFrame.hpp # 게임 UI 한 프레임 (ADR-0251)
    ui/GameUiFrame.cpp
    ui/ActionPanel.hpp # 쥔 행동 (게임 화면 — ADR-0259 로 앱에서 옮김)
    ui/ActionPanel.cpp
    GameApp.hpp # 게임 앱 — 게임 프레임 루프, Studio 는 IGameAppHost (APP-B-02 조각 7, ADR-0259)
    GameApp.cpp
    player/PlayerApplication.hpp # Player 앱 — GameApp 위의 받는 사람 화면 (APP-C-02 조각 1, ADR-0262)
    player/PlayerApplication.cpp
    ClientOptions.hpp # 명령줄 (GenesyraClient · GenesyraStudio — ADR-0263 으로 앱 라이브러리에서 옮김)
    ClientOptions.cpp
    GameLaunch.hpp # 실행 파일의 준비 · 끝 보고 (옛 main 의 공용 부분 — APP-C-02 조각 2, ADR-0263)
    GameLaunch.cpp
)
target_link_libraries(GenesyraClientGame PUBLIC GenesyraClientRuntime GenesyraAppShell GenesyraDesignTokens GenesyraUiHost GenesyraAppServices
                                               GenesyraRender GenesyraPlatform GenesyraCrash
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
    studio/StudioHome.hpp
    studio/StudioHome.cpp
    ui/StudioPanelState.hpp # 진단 · 월드 · 역할의 상태 · 규칙 (UI 없음 — UI-R10-01, ADR-0287)
    ui/StudioPanelState.cpp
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
)
target_link_libraries(GenesyraStudioApp PUBLIC GenesyraClientGame GenesyraClientRuntime GenesyraDesignTokens GenesyraEditor GenesyraNetwork GenesyraRender GenesyraPlatform GenesyraCore GenesyraGameUI GenesyraUiHost GenesyraAppShell GenesyraStudioGui GenesyraCrash GenesyraProcess GenesyraAppServices sbx_test_hooks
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
