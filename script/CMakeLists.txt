# SandboxScript — SandboxScript 언어 컴파일러 · VM · Host API 표 (v0.3, ADR-0056 · 0057).
# 의존: Foundation 만. ECS · 그래픽 · OS 를 모른다 (docs/01-ARCHITECTURE.md 2장). 바인딩은 core/script [계획 M2].
add_library(SandboxScript STATIC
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
    lang/LanguageService.hpp
    lang/LanguageService.cpp
    lang/MemberCatalog.hpp
    lang/MemberCatalog.cpp
    lang/ProgramCache.hpp
    lang/ProgramCache.cpp
    lang/LanguageIndex.hpp
    lang/LanguageIndex.cpp
    lang/Formatter.hpp
    lang/Formatter.cpp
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
add_library(Sandbox::Script ALIAS SandboxScript)

target_link_libraries(SandboxScript
    PUBLIC
        SandboxFoundation
        sbx_simulation_flags      # 숫자 리터럴 · (M2) VM 의 부동소수 규칙 — 04 4.6
    PRIVATE
        sbx_warnings
        sbx_strict_conversions)
