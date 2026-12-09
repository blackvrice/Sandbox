# SandboxCore — ECS · 시뮬레이션 · 월드 · 콘텐츠 · 명령 · 직렬화 · 리플레이.
# 의존: Foundation 과 nlohmann/json 만. 그래픽·OS·네트워크를 모른다 (docs/01-ARCHITECTURE.md 2장).
add_library(SandboxCore STATIC
    simulation/SimConstants.hpp
    simulation/SimConstants.cpp
    simulation/SimVersion.hpp
    simulation/SimulationClock.hpp
    simulation/EventStream.hpp
    simulation/Intent.hpp
    simulation/System.hpp
    simulation/SystemScheduler.hpp
    simulation/SystemScheduler.cpp
    simulation/SimulationWorld.hpp
    simulation/ScriptStructural.hpp
    simulation/SimulationWorld.cpp
    simulation/SimulationTriggers.cpp
    simulation/SimulationScripts.cpp
    simulation/SimulationContacts.cpp

    ecs/EntityId.hpp
    ecs/EntityManager.hpp
    ecs/EntityManager.cpp
    ecs/Component.hpp
    ecs/Component.cpp
    ecs/Reflection.hpp
    ecs/ComponentPool.hpp
    ecs/ComponentPool.cpp
    ecs/DynamicComponent.hpp
    ecs/DynamicComponent.cpp
    ecs/View.hpp
    ecs/Registry.hpp
    ecs/Registry.cpp
    ecs/EntityCommandBuffer.hpp
    ecs/EntityCommandBuffer.cpp
    ecs/ComponentCatalog.hpp
    ecs/ComponentCatalog.cpp

    serialization/FieldCodec.hpp
    serialization/BinaryCodec.hpp
    serialization/HashVisitor.hpp
    serialization/JsonVisitor.hpp
    serialization/FieldAccess.hpp

    components/core/Transform.hpp
    components/core/Velocity.hpp
    components/core/Identity.hpp
    components/core/Lifetime.hpp
    components/life/Age.hpp
    components/life/Life.hpp
    components/core/Tags.hpp
    components/core/Movement.hpp
    components/ai/Ai.hpp
    components/debug/RandomWalk.hpp
    components/game/CameraStart.hpp
    components/game/GameOwner.hpp
    components/game/GameScore.hpp
    components/game/GameSession.hpp
    components/game/SpawnPoint.hpp
    components/RegisterCoreComponents.hpp
    components/RegisterCoreComponents.cpp

    random/CounterRng.hpp
    random/RandomService.hpp

    world/ChunkCoord.hpp
    world/Terrain.hpp
    world/WorldGrid.hpp
    world/WorldGrid.cpp
    world/SpatialIndex.hpp
    world/SpatialIndex.cpp

    content/TagSet.hpp
    content/ContentDatabase.hpp
    content/ContentDatabase.cpp
    content/ContentModel.hpp
    content/PackManifest.hpp
    content/PackManifest.cpp
    content/ScriptPrograms.hpp
    content/ContentLoader.hpp
    content/ContentLoader.cpp
    content/ContentOverlay.hpp
    content/ContentOverlay.cpp
    content/PrefabDiff.cpp

    command/SimCommand.hpp
    command/EditChannel.hpp
    command/CommandQueue.hpp
    command/CommandQueue.cpp
    command/CommandJson.hpp
    command/CommandJson.cpp

    systems/MovementSystem.hpp
    systems/MovementSystem.cpp
    systems/LifecycleSystem.hpp
    systems/LifecycleSystem.cpp
    systems/RandomWalkSystem.hpp
    systems/RandomWalkSystem.cpp
    systems/AiCommon.hpp
    systems/AiSystems.hpp
    systems/SensorSystem.cpp
    systems/BehaviorSystem.cpp
    systems/PathSystems.cpp
    systems/InteractionSystems.cpp
    systems/CollisionSystem.cpp
    systems/DefaultSystems.cpp

    path/PathGrid.hpp
    path/PathGrid.cpp
    path/Pathfinder.hpp
    path/Pathfinder.cpp
    path/PathfindingService.hpp
    path/PathfindingService.cpp

    replay/WorldHash.hpp
    replay/WorldHash.cpp
    replay/Replay.hpp
    replay/Replay.cpp

    version/ProgramVersion.hpp # --version-json (APP-F-02, ADR-0265)
    version/ProgramVersion.cpp

    persist/ChunkFile.hpp
    persist/ChunkFile.cpp
    persist/Migration.hpp
    persist/Migration.cpp
    persist/WorldSave.hpp
    persist/WorldSave.cpp

    scenarios/Scenario.hpp
    scenarios/Scenario.cpp
    scenarios/RandomWalkScenario.hpp
    scenarios/RandomWalkScenario.cpp
    scenarios/EcoLifecycleScenario.hpp
    scenarios/EcoLifecycleScenario.cpp
    scenarios/EditSessionScenario.hpp
    scenarios/EditSessionScenario.cpp
    scenarios/EcosystemScenario.hpp
    scenarios/EcosystemScenario.cpp
    scenarios/WorldSource.hpp
    scenarios/WorldSource.cpp
    scenarios/SaveMigration.hpp
    scenarios/SaveMigration.cpp
    scenarios/PlayScript.hpp
    scenarios/PlayScript.cpp

    project/GameProject.hpp
    project/GameProject.cpp
    project/ProjectTemplate.cpp
    project/Diagnostics.hpp
    project/Diagnostics.cpp
    project/ExportProfile.hpp
    project/ExportProfile.cpp
    asset/AssetDatabase.hpp
    asset/AssetDatabase.cpp
    asset/AssetRefs.cpp
    asset/AssetGroups.hpp
    asset/AssetGroups.cpp

    game/GameRules.hpp
    game/GameRules.cpp
    package/GamePackage.hpp
    package/GamePackage.cpp
    package/PackSource.hpp
    package/PackSource.cpp
    package/GitSource.hpp
    package/GitSource.cpp
    package/Resolve.hpp
    package/Resolve.cpp
    package/Lockfile.hpp
    package/Lockfile.cpp
    package/Install.hpp
    package/Install.cpp
    package/PackTemplate.hpp
    package/PackTemplate.cpp
    trigger/TriggerSchema.hpp
    trigger/TriggerSchema.cpp
    trigger/TriggerCompiler.hpp
    trigger/TriggerCompiler.cpp

    script/ScriptHost.hpp
    script/ScriptHost.cpp
    script/EngineComponentAccess.hpp
    script/EngineComponentAccess.cpp
    script/ScriptComponents.hpp
    script/ScriptComponents.cpp
    script/ScriptSystemAdapter.hpp
    script/ScriptSystemAdapter.cpp
    script/ScriptDebugSession.hpp
    script/ScriptDebugSession.cpp
    script/ScriptValues.hpp
    script/ScriptClock.hpp
    script/ClientScriptHost.hpp
    script/ClientScriptHost.cpp
    script/ClientScriptSystems.hpp
    script/ClientScriptSystems.cpp
)
add_library(Sandbox::Core ALIAS SandboxCore)

target_link_libraries(SandboxCore
    PUBLIC  SandboxFoundation
            SandboxScript             # 스크립트 컴파일러 · VM (v0.3 — core/script 가 Host 바인딩, ADR-0056 9)
            SandboxGameUI             # 게임 UI 문서 검사 (v0.7 M3-T1 — 프로젝트 검사가 부른다, ADR-0079)
            sbx_nlohmann_json         # JsonVisitor 가 헤더 템플릿이라 소비자도 json 헤더가 필요하다
            sbx_simulation_flags      # 헤더 템플릿을 쓰는 소비자에게도 FP 규칙이 걸려야 한다
    PRIVATE sbx_warnings
            sbx_strict_conversions)

# --- Serivexa 이전 (feature/serivexa-integration) --------------------------------------------------------------
# SBX_USE_SERIVEXA=ON: 컴포넌트 바이너리 와이어 (core/serialization/BinaryCodec.hpp 의 binaryWrite · binaryRead) 를
# Serivexa (https://github.com/blackvrice/Serivexa) 의 Genesyra legacy 코덱으로 처리한다 — 바이트 · 수용/거절이 같다
# (Serivexa 오라클 테스트 + tests/unit/network/test_serivexa_binary.cpp). 옛 ByteWriter/ByteReader 는 OFF 경로와 비교
# 테스트를 위해 남겨 둔다. Serivexa 는 Axiontela 0.1.0 위에 있으므로 SBX_USE_AXIONTELA=ON 이 필요하다.
option(SBX_USE_SERIVEXA "컴포넌트 바이너리 직렬화를 Serivexa 로" OFF)
set(SBX_SERIVEXA_MODE "PACKAGE" CACHE STRING "Serivexa 연결 방식 (PACKAGE · SYSTEM · SOURCE)")
set_property(CACHE SBX_SERIVEXA_MODE PROPERTY STRINGS PACKAGE SYSTEM SOURCE)
set(SBX_SERIVEXA_SOURCE_DIR "${PROJECT_SOURCE_DIR}/../Serivexa" CACHE PATH "Serivexa 체크아웃 (SOURCE 모드)")

if(SBX_USE_SERIVEXA)
    if(NOT SBX_USE_AXIONTELA)
        message(FATAL_ERROR "SBX_USE_SERIVEXA=ON needs SBX_USE_AXIONTELA=ON (Serivexa is built on Axiontela 0.1.0)")
    endif()
    include("${PROJECT_SOURCE_DIR}/cmake/SerivexaDependency.cmake")
    # 같은 잠금 파일 (sdks.Axiontela · sdks.Serivexa) — Axiontela 는 foundation 에서 이미 연결됐다
    serivexa_dependency(
        MODE ${SBX_SERIVEXA_MODE}
        LOCKFILE "${PROJECT_SOURCE_DIR}/axiontela.lock.json"
        SOURCE_DIR "${SBX_SERIVEXA_SOURCE_DIR}"
        COMPONENTS Binary)
    target_link_libraries(SandboxCore PUBLIC Serivexa::Binary) # BinaryCodec 이 헤더 템플릿이라 소비자도 필요
    target_compile_definitions(SandboxCore PUBLIC SBX_USE_SERIVEXA=1)
else()
    target_compile_definitions(SandboxCore PUBLIC SBX_USE_SERIVEXA=0)
endif()
