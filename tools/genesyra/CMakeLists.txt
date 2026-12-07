# genesyra — Genesyra 플랫폼 명령줄 (APP-E-03, ADR-0245). sbx 명령은 같은 구현 (GenesyraCliCore), 프로그램 실행 · 서버 시작 / 멈춤은
# 같은 폴더의 실행 파일을 따로 띄운다 (GenesyraProcess). 그래픽 · 창 · 네트워크를 링크하지 않는다 (루트의 sbx_forbid_link)
add_executable(genesyra
    main.cpp
    GenesyraCliOptions.hpp
    GenesyraCliOptions.cpp
)
target_link_libraries(genesyra PRIVATE GenesyraCliCore GenesyraAppServices sbx_warnings) # 서버 기록 · 프로그램 목록 (ADR-0246)
