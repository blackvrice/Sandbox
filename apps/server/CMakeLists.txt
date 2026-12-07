# GenesyraServer — 헤드리스 전용 서버. 의존: Network + Core 만.
# Platform / Render / Editor 를 링크하면 루트의 경계 검사가 구성을 중단한다.
add_executable(GenesyraServer
    main.cpp
    ServerOptions.hpp
    ServerOptions.cpp
)
target_link_libraries(GenesyraServer PRIVATE GenesyraNetwork GenesyraCore GenesyraCrash sbx_test_hooks sbx_warnings)
target_compile_definitions(GenesyraServer PRIVATE SBX_DEFAULT_CONTENT_DIR="${PROJECT_SOURCE_DIR}/content")
