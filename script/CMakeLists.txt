# GenesyraScript — GenesyraScript 언어 컴파일러 · VM · Host API 표 (v0.3, ADR-0056 · 0057).
# 의존: Foundation 만. ECS · 그래픽 · OS 를 모른다 (docs/01-ARCHITECTURE.md 2장). 바인딩은 core/script.
# 게임 런타임 (Server · Client) 이 쓰는 것 — 패키지는 .ts 원본을 싣고 열 때 컴파일한다. 편집기 쪽 언어 도구는 아래 GenesyraScriptTools.
add_library(GenesyraScript STATIC
    lang/Diagnostic.hpp
    lang/Diagnostic.cpp
    lang/DiagnosticHelp.cpp
    lang/Token.hpp
    lang/Lexer.hpp
    lang/Lexer.cpp
    lang/Ast.hpp
    lang/Ast.cpp
    lang/Parser.hpp
    lang/Parser.cpp
    lang/Types.hpp
    lang/Types.cpp
    lang/Checker.hpp
    lang/Checker.cpp
    lang/Codegen.hpp
    lang/Codegen.cpp
    vm/Bytecode.hpp
    vm/Bytecode.cpp
    vm/Verifier.hpp
    vm/Verifier.cpp
    vm/Numbers.hpp
    vm/Numbers.cpp
    vm/Interpreter.hpp
    vm/Interpreter.cpp
    vm/ExecutorKind.hpp
    vm/ScriptExecutor.hpp
    vm/ScriptExecutor.cpp
    vm/Debug.hpp
    vm/Debug.cpp
    vm/Intrinsics.hpp
    api/Callbacks.hpp
    api/HostApi.hpp
    api/HostApi.cpp
    api/MathBuiltins.hpp
    api/ComponentSchema.hpp
    api/ComponentSchema.cpp
    api/EngineComponents.hpp
    api/EngineComponents.cpp
    api/SystemEvents.hpp
    sdk/SdkGenerator.hpp
    sdk/SdkGenerator.cpp
)
add_library(Genesyra::Script ALIAS GenesyraScript)

target_link_libraries(GenesyraScript
    PUBLIC
        GenesyraFoundation
        sbx_simulation_flags      # 숫자 리터럴 · (M2) VM 의 부동소수 규칙 — 04 4.6
    PRIVATE
        sbx_warnings
        sbx_strict_conversions)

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
