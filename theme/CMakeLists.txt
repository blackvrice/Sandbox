# 프로그램들이 같이 쓰는 모양 (APP-B-02, ADR-0249) — Studio · IDE · Hub · Client (Player 화면) 이 같은 색을 쓴다.
#   GenesyraDesignTokens  디자인 토큰 (색의 정본 — design_tokens.json → DesignTokens.cpp, tools/gen_studio_tokens.py). Foundation 만 —
#                        UI 기술과 무관 (GraphicsUI 화면 · GXML 변수가 같은 값). 서버 · 도구 전용 구성에도 만든다 (Studio 서비스가 쓴다)
#   (ImGui 테마 · 위젯 GenesyraImGuiTheme 은 지웠다 — UI-R10-03, ADR-0289)
add_library(GenesyraDesignTokens STATIC
    DesignTokens.hpp
    DesignTokens.cpp
)
add_library(Genesyra::DesignTokens ALIAS GenesyraDesignTokens)
target_link_libraries(GenesyraDesignTokens PUBLIC GenesyraFoundation PRIVATE sbx_warnings)

