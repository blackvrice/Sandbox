# GenesyraScript — 스크립트 언어 + 게임 API 표 (v0.3, ADR-0056 · 0057, ADR-0301).
# 언어 (컴파일러 · 검증기 · VM · 디버그 · SDK 생성기) 는 Semantoryta 바이너리 패키지 (Semantoryta::SandboxScriptLanguage — 헤더
# <semantoryta/sbs/…>, semantoryta.lock.json). 이 저장소는 게임 API 표 (script/profile — 호스트 함수 · 콜백 · 엔진 컴포넌트) 만 갖고
# 시작할 때 Semantoryta 에 등록한다. 의존: Foundation · Semantoryta 만. ECS · 그래픽 · OS 를 모른다 (docs/01-ARCHITECTURE.md 2장).
# 바인딩은 core/script. 편집기 쪽 언어 도구는 아래 GenesyraScriptTools.
set(SBX_SEMANTORYTA_MODE "PACKAGE" CACHE STRING "Semantoryta 연결 방식 (PACKAGE · SYSTEM · SOURCE)")
set_property(CACHE SBX_SEMANTORYTA_MODE PROPERTY STRINGS PACKAGE SYSTEM SOURCE)
set(SBX_SEMANTORYTA_SOURCE_DIR "${PROJECT_SOURCE_DIR}/../Semantoryta" CACHE PATH "Semantoryta 체크아웃 (SOURCE 모드)")

# 두 잠금 파일의 Axiontela 는 같아야 한다 — Semantoryta 패키지는 그 판으로 빌드됐고, 한 프로세스에 Axiontela 는 하나다
file(READ "${PROJECT_SOURCE_DIR}/axiontela.lock.json" _sbx_ax_lock)
file(READ "${PROJECT_SOURCE_DIR}/semantoryta.lock.json" _sbx_sm_lock)
string(JSON _sbx_ax_a GET "${_sbx_ax_lock}" sdks Axiontela)
string(JSON _sbx_ax_s GET "${_sbx_sm_lock}" sdks Axiontela)
string(JSON _sbx_ax_same EQUAL "${_sbx_ax_a}" "${_sbx_ax_s}")
if(NOT _sbx_ax_same)
    message(FATAL_ERROR "semantoryta.lock.json 의 sdks.Axiontela 가 axiontela.lock.json 과 다릅니다 — 둘을 같이 올립니다 (ADR-0301)")
endif()
include("${PROJECT_SOURCE_DIR}/cmake/SemantorytaDependency.cmake")
semantoryta_dependency(
    MODE ${SBX_SEMANTORYTA_MODE}
    LOCKFILE "${PROJECT_SOURCE_DIR}/semantoryta.lock.json"
    SOURCE_DIR "${SBX_SEMANTORYTA_SOURCE_DIR}"
    COMPONENTS SandboxScript)

# 패키지에는 Debug · Release 만 — RelWithDebInfo · MinSizeRel 은 Release lib (/MD) 로 (foundation/CMakeLists.txt 와 같은 이유)
get_property(_sbx_semantoryta_targets DIRECTORY PROPERTY IMPORTED_TARGETS)
foreach(_t IN LISTS _sbx_semantoryta_targets)
    if(_t MATCHES "^(Semantoryta|Axiontela)::")
        set_target_properties(${_t} PROPERTIES MAP_IMPORTED_CONFIG_RELWITHDEBINFO Release MAP_IMPORTED_CONFIG_MINSIZEREL Release)
    endif()
endforeach()

# 게임 API 표 — 정적 초기화로 등록되므로 통째로 링크한다 (안 쓰이는 개체 파일로 보고 링커가 버리지 않게)
add_library(GenesyraScriptProfile STATIC
    GenesyraScript.hpp
    profile/GenesyraApiProfile.cpp
)
target_include_directories(GenesyraScriptProfile PUBLIC "${PROJECT_SOURCE_DIR}")
target_link_libraries(GenesyraScriptProfile
    PUBLIC
        Semantoryta::SandboxScriptLanguage
    PRIVATE
        sbx_warnings)

add_library(GenesyraScript INTERFACE)
add_library(Genesyra::Script ALIAS GenesyraScript)
target_link_libraries(GenesyraScript
    INTERFACE
        GenesyraFoundation
        Semantoryta::SandboxScriptLanguage
        "$<LINK_LIBRARY:WHOLE_ARCHIVE,GenesyraScriptProfile>"
        sbx_simulation_flags)     # 숫자 리터럴 · VM 의 부동소수 규칙 — 04 4.6 (Semantoryta 패키지도 같은 규칙으로 빌드)

# GenesyraScriptTools — 언어 도구 (APP-B-03, ADR-0268): 언어 서비스 (완성 · hover · 이름 바꾸기 · 빠른 고침) · 작업 공간 색인 · 내장 멤버 표 ·
# 프로그램 캐시 · 서식. 제작 프로그램 (Studio · IDE — Editor Services 를 거쳐) 과 시험만 쓴다. 게임 런타임 (GenesyraServer · GenesyraClient ·
# 게임 층 · Core · Network) 은 링크하지 않는다 (루트 CMakeLists 의 sbx_forbid_link, script/tools 는 include 검사 — check_includes)
add_library(GenesyraScriptTools STATIC
    tools/LanguageService.hpp
    tools/LanguageService.cpp
    tools/MemberCatalog.hpp
    tools/MemberCatalog.cpp
    tools/ProgramCache.hpp
    tools/ProgramCache.cpp
    tools/LanguageIndex.hpp
    tools/LanguageIndex.cpp
    tools/Formatter.hpp
    tools/Formatter.cpp
)
target_link_libraries(GenesyraScriptTools
    PUBLIC
        GenesyraScript
    PRIVATE
        sbx_warnings
        sbx_strict_conversions)
