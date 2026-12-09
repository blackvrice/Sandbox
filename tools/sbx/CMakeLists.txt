# sbx — 게임 프로젝트 도구 (v0.2 M1-T4, ADR-0043 — docs/18-PLATFORM.md 5장). Core 만 링크한다.
# 명령 구현은 정적 라이브러리 GenesyraCliCore — sbx 와 플랫폼 명령줄 genesyra (tools/genesyra) 가 같이 쓴다 (APP-E-03, ADR-0245)
add_library(GenesyraCliCore STATIC
    SbxCli.hpp
    SbxCli.cpp
    SbxOptions.hpp
    SbxOptions.cpp
    Process.hpp
    Process.cpp
)
add_library(Genesyra::CliCore ALIAS GenesyraCliCore)
# GenesyraEditorServices — sbx ui 가 UI 디자이너의 모델 (UiDesignService) 을 쓴다 (v0.10 NG-18, ADR-0147 — 화면 · ImGui 없음)
target_link_libraries(GenesyraCliCore PUBLIC GenesyraCore GenesyraEditorServices GenesyraProcess PRIVATE sbx_warnings)
# new --from 의 팩을 찾을 기본 루트 = 저장소의 content/ (--content-root 로 바꾼다)
target_compile_definitions(GenesyraCliCore PRIVATE SBX_DEFAULT_CONTENT_DIR="${PROJECT_SOURCE_DIR}/content"
                                                  SBX_DEFAULT_ASSETS_DIR="${PROJECT_SOURCE_DIR}/assets"
                                                  SBX_DEFAULT_SAMPLES_DIR="${PROJECT_SOURCE_DIR}/samples")

add_executable(sbx main.cpp)
target_link_libraries(sbx PRIVATE GenesyraCliCore sbx_warnings)
