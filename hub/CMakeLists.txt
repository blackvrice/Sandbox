# GenesyraHub 라이브러리 (APP-E-01, ADR-0246).
# GenesyraHubServices — Hub 의 데이터 · 행동 (UI 없음): 프로그램 찾기 · 판, Studio · IDE 최근 프로젝트 (그 프로그램과 같은 코드로 읽기만),
#   게임 라이브러리 (player.json), 띄운 서버 (servers/), 다른 프로그램 띄우기 (주입한 launcher). 시험이 헤드리스로 쓴다.
# GenesyraHubGui — GraphicsUI 화면 (HubScreen). GUI 스택이 있을 때만 (서버 · 도구 전용 구성에는 없다 — APP-C-03).
add_library(GenesyraHubServices STATIC
    services/HubService.hpp
    services/HubService.cpp
)
add_library(Genesyra::HubServices ALIAS GenesyraHubServices)
target_link_libraries(GenesyraHubServices PUBLIC GenesyraAppServices GenesyraIdeServices GenesyraEditorServices GenesyraProcess
                      PRIVATE sbx_warnings)

if(SBX_BUILD_AUTHORING_GUI) # 화면은 GuiKit 위 — 게임만 구성 (ADR-0266) 에는 없다
add_library(GenesyraHubGui STATIC
    gui/HubScreen.hpp
    gui/HubScreen.cpp
)
add_library(Genesyra::HubGui ALIAS GenesyraHubGui)
target_link_libraries(GenesyraHubGui PUBLIC GenesyraHubServices GenesyraGuiKit GenesyraUiHost PRIVATE sbx_warnings)
endif()
