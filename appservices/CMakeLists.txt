# GenesyraAppServices — 플랫폼 프로그램들이 같이 쓰는 UI 없는 서비스 (APP-E-01, ADR-0246): 게임 라이브러리 (player.json — Client · Hub),
# 띄운 서버의 기록 (servers/ — genesyra · Hub), 설치된 프로그램 찾기 · 판 (Hub · genesyra version). 같은 파일을 같은 코드로 읽어 중복이 없다.
# 의존: Core (패키지 index 읽기) · Process (판 묻기). Network · Platform (창) · Render · Editor · GUI 를 모른다 (루트의 sbx_forbid_link).
# 서버 · 도구 전용 구성에도 만든다 (genesyra 가 쓴다)
add_library(GenesyraAppServices STATIC
    PlayerLibrary.hpp
    PlayerLibrary.cpp
    ServerRegistry.hpp
    ServerRegistry.cpp
    ProgramCatalog.hpp
    ProgramCatalog.cpp
)
add_library(Genesyra::AppServices ALIAS GenesyraAppServices)
target_link_libraries(GenesyraAppServices PUBLIC GenesyraCore GenesyraProcess PRIVATE sbx_warnings)
