# GenesyraCore — ECS · 시뮬레이션 · 월드 · 콘텐츠 · 명령 · 직렬화 · 리플레이.
# 의존: Foundation 과 nlohmann/json 만. 그래픽·OS·네트워크를 모른다 (docs/01-ARCHITECTURE.md 2장).
add_library(GenesyraCore STATIC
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
    ecs/Component.hpp
    ecs/Reflection.hpp
    ecs/ComponentPool.hpp
    ecs/DynamicComponent.hpp
    ecs/DynamicComponent.cpp
    ecs/View.hpp
    ecs/Registry.hpp
    ecs/EntityCommandBuffer.hpp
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
add_library(Genesyra::Core ALIAS GenesyraCore)

# 컴포넌트 바이너리 와이어 (core/serialization/BinaryCodec.hpp — 복제 · 세이브의 컴포넌트 값) 는 Serivexa 직렬화 SDK 바이너리
# 패키지의 Genesyra legacy 코덱 (ADR-0294). BinaryCodec 이 헤더 템플릿이라 Serivexa::Binary 는 PUBLIC (소비자도 헤더가 필요하다) —
# <serivexa/…> 를 include 하는 곳은 core/serialization 뿐 (check_includes.py).
#   SBX_SERIVEXA_MODE  PACKAGE (기본 — serivexa.lock.json 의 판 · SHA-256 으로 GitHub Release 를 받는다, 캐시 SERIVEXA_CACHE_DIR)
#                      SYSTEM (설치된 SDK — Serivexa_DIR · CMAKE_PREFIX_PATH) · SOURCE (Serivexa 체크아웃 — SDK 를 고치며 시험할 때만)
# 잠금 파일에는 Windows x64 패키지만 둔다 — Linux · macOS 는 SOURCE 로 (ADR-0279 · 0294).
set(SBX_SERIVEXA_MODE "PACKAGE" CACHE STRING "Serivexa 연결 방식 (PACKAGE · SYSTEM · SOURCE)")
set_property(CACHE SBX_SERIVEXA_MODE PROPERTY STRINGS PACKAGE SYSTEM SOURCE)
set(SBX_SERIVEXA_SOURCE_DIR "${PROJECT_SOURCE_DIR}/../Serivexa" CACHE PATH "Serivexa 체크아웃 (SOURCE 모드)")

# 두 잠금 파일의 Axiontela 는 같아야 한다 — Serivexa 패키지는 그 판으로 빌드됐고 (manifest dependencies — EXACT), 한 프로세스에
# Axiontela 는 하나다 (network/CMakeLists.txt 의 Nexoryta 와 같은 규칙)
file(READ "${PROJECT_SOURCE_DIR}/axiontela.lock.json" _sbx_ax_lock)
file(READ "${PROJECT_SOURCE_DIR}/serivexa.lock.json" _sbx_sx_lock)
string(JSON _sbx_ax_a GET "${_sbx_ax_lock}" sdks Axiontela)
string(JSON _sbx_ax_b GET "${_sbx_sx_lock}" sdks Axiontela)
string(JSON _sbx_ax_same EQUAL "${_sbx_ax_a}" "${_sbx_ax_b}")
if(NOT _sbx_ax_same)
    message(FATAL_ERROR "serivexa.lock.json 의 sdks.Axiontela 가 axiontela.lock.json 과 다릅니다 — 둘을 같이 올립니다 (ADR-0294)")
endif()

include("${PROJECT_SOURCE_DIR}/cmake/SerivexaDependency.cmake")
serivexa_dependency(
    MODE ${SBX_SERIVEXA_MODE}
    LOCKFILE "${PROJECT_SOURCE_DIR}/serivexa.lock.json"
    SOURCE_DIR "${SBX_SERIVEXA_SOURCE_DIR}"
    COMPONENTS Binary)

# 2D 원 충돌 · 지형 밀어내기 · 원 스윕 · 속도 명령의 계산은 Dynamoryta 물리 SDK 바이너리 패키지 (ADR-0296). <dynamoryta/…> 는
# CollisionSystem · ScriptHost (sweep · overlap) · SimulationWorld (applyPhysicsCommands) 의 .cpp 에서만 — PRIVATE.
#   SBX_DYNAMORYTA_MODE  PACKAGE (기본 — dynamoryta.lock.json 의 판 · SHA-256, 캐시 DYNAMORYTA_CACHE_DIR) · SYSTEM · SOURCE
# 잠금 파일에는 Windows x64 패키지만 — Linux · macOS 는 SOURCE 로 (Serivexa 와 같다).
set(SBX_DYNAMORYTA_MODE "PACKAGE" CACHE STRING "Dynamoryta 연결 방식 (PACKAGE · SYSTEM · SOURCE)")
set_property(CACHE SBX_DYNAMORYTA_MODE PROPERTY STRINGS PACKAGE SYSTEM SOURCE)
set(SBX_DYNAMORYTA_SOURCE_DIR "${PROJECT_SOURCE_DIR}/../Dynamoryta" CACHE PATH "Dynamoryta 체크아웃 (SOURCE 모드)")
file(READ "${PROJECT_SOURCE_DIR}/dynamoryta.lock.json" _sbx_dy_lock)
string(JSON _sbx_ax_c GET "${_sbx_dy_lock}" sdks Axiontela)
string(JSON _sbx_ax_same EQUAL "${_sbx_ax_a}" "${_sbx_ax_c}")
if(NOT _sbx_ax_same)
    message(FATAL_ERROR "dynamoryta.lock.json 의 sdks.Axiontela 가 axiontela.lock.json 과 다릅니다 — 둘을 같이 올립니다 (ADR-0296)")
endif()
include("${PROJECT_SOURCE_DIR}/cmake/DynamorytaDependency.cmake")
dynamoryta_dependency(
    MODE ${SBX_DYNAMORYTA_MODE}
    LOCKFILE "${PROJECT_SOURCE_DIR}/dynamoryta.lock.json"
    SOURCE_DIR "${SBX_DYNAMORYTA_SOURCE_DIR}"
    COMPONENTS Physics)

# 패키지에는 Debug · Release 만 — RelWithDebInfo · MinSizeRel 은 Release lib (/MD) 로 (foundation/CMakeLists.txt 와 같은 이유)
get_property(_sbx_serivexa_targets DIRECTORY PROPERTY IMPORTED_TARGETS)
foreach(_t IN LISTS _sbx_serivexa_targets)
    if(_t MATCHES "^(Serivexa|Dynamoryta|Axiontela)::")
        set_target_properties(${_t} PROPERTIES MAP_IMPORTED_CONFIG_RELWITHDEBINFO Release MAP_IMPORTED_CONFIG_MINSIZEREL Release)
    endif()
endforeach()

# ECS 는 Cytoryta ECS SDK 바이너리 패키지 (ADR-0295). core/ecs 의 헤더는 sbx::ecs 이름만 잇는 전달 층이고, 구현 (엔티티 ·
# 풀 · World · 쿼리 · 명령 버퍼) 은 Cytoryta 안에 있다. 게임 전용 (ComponentCatalog · DynamicComponent · SystemScheduler ·
# WorldHash) 만 여기 남는다.
#   SBX_CYTORYTA_MODE  PACKAGE (기본 — cytoryta.lock.json 의 판 · SHA-256, 캐시 CYTORYTA_CACHE_DIR)
#                      SYSTEM (설치된 SDK — Cytoryta_DIR · CMAKE_PREFIX_PATH) · SOURCE (Cytoryta 체크아웃 — SDK 를 고치며 시험할 때만)
# Cytoryta 패키지는 Windows x64 만 나와 있다 — Linux · macOS 는 SOURCE 로.
set(SBX_CYTORYTA_MODE "PACKAGE" CACHE STRING "Cytoryta 연결 방식 (PACKAGE · SYSTEM · SOURCE)")
set_property(CACHE SBX_CYTORYTA_MODE PROPERTY STRINGS PACKAGE SYSTEM SOURCE)
set(SBX_CYTORYTA_SOURCE_DIR "${PROJECT_SOURCE_DIR}/../Cytoryta" CACHE PATH "Cytoryta 체크아웃 (SOURCE 모드)")

# 두 잠금 파일의 Axiontela 는 같아야 한다 — Cytoryta 패키지는 그 판으로 빌드됐고, 한 프로세스에 Axiontela 는 하나다
file(READ "${PROJECT_SOURCE_DIR}/axiontela.lock.json" _sbx_ax_lock)
file(READ "${PROJECT_SOURCE_DIR}/cytoryta.lock.json" _sbx_cy_lock)
string(JSON _sbx_ax_a GET "${_sbx_ax_lock}" sdks Axiontela)
string(JSON _sbx_ax_b GET "${_sbx_cy_lock}" sdks Axiontela)
string(JSON _sbx_ax_same EQUAL "${_sbx_ax_a}" "${_sbx_ax_b}")
if(NOT _sbx_ax_same)
    message(FATAL_ERROR "cytoryta.lock.json 의 sdks.Axiontela 가 axiontela.lock.json 과 다릅니다 — 둘을 같이 올립니다 (ADR-0295)")
endif()

include("${PROJECT_SOURCE_DIR}/cmake/CytorytaDependency.cmake")
cytoryta_dependency(
    MODE ${SBX_CYTORYTA_MODE}
    LOCKFILE "${PROJECT_SOURCE_DIR}/cytoryta.lock.json"
    SOURCE_DIR "${SBX_CYTORYTA_SOURCE_DIR}"
    COMPONENTS World Command)

# 패키지에는 Debug · Release 만 — RelWithDebInfo · MinSizeRel 은 Release lib (/MD) 로 (foundation/CMakeLists.txt 와 같은 이유)
get_property(_sbx_cytoryta_targets DIRECTORY PROPERTY IMPORTED_TARGETS)
foreach(_t IN LISTS _sbx_cytoryta_targets)
    if(_t MATCHES "^(Cytoryta|Axiontela)::")
        set_target_properties(${_t} PROPERTIES MAP_IMPORTED_CONFIG_RELWITHDEBINFO Release MAP_IMPORTED_CONFIG_MINSIZEREL Release)
    endif()
endforeach()

# 에셋 DB 의 훑기 엔진 (core/asset/AssetDatabase.cpp — 폴더 걷기 · 해시 · 사이드카 짝짓기 · id 충돌) 은 Thesoryta 에셋 SDK
# 바이너리 패키지 (ADR-0296). sbx::asset 헤더는 그대로이고 Thesoryta 는 그 .cpp 안에서만 보인다 (PRIVATE —
# check_includes.py 가 <thesoryta/…> 를 core/asset 으로 막는다).
#   SBX_THESORYTA_MODE  PACKAGE (기본 — thesoryta.lock.json 의 판 · SHA-256 으로 GitHub Release 를 받는다, 캐시 THESORYTA_CACHE_DIR)
#                       SYSTEM (설치된 SDK — Thesoryta_DIR · CMAKE_PREFIX_PATH) · SOURCE (Thesoryta 체크아웃 — SDK 를 고치며 시험할 때만)
# 잠금 파일에는 Windows x64 패키지만 둔다 — Linux · macOS 는 SOURCE 로 (ADR-0279 · 0295).
set(SBX_THESORYTA_MODE "PACKAGE" CACHE STRING "Thesoryta 연결 방식 (PACKAGE · SYSTEM · SOURCE)")
set_property(CACHE SBX_THESORYTA_MODE PROPERTY STRINGS PACKAGE SYSTEM SOURCE)
set(SBX_THESORYTA_SOURCE_DIR "${PROJECT_SOURCE_DIR}/../Thesoryta" CACHE PATH "Thesoryta 체크아웃 (SOURCE 모드)")
set(THESORYTA_INSTALL OFF CACHE BOOL "" FORCE) # 배포물에 Thesoryta 헤더 · lib 를 설치하지 않는다 (정적 링크)

file(READ "${PROJECT_SOURCE_DIR}/thesoryta.lock.json" _sbx_th_lock)
string(JSON _sbx_ax_c GET "${_sbx_th_lock}" sdks Axiontela)
string(JSON _sbx_ax_same2 EQUAL "${_sbx_ax_a}" "${_sbx_ax_c}")
if(NOT _sbx_ax_same2)
    message(FATAL_ERROR "thesoryta.lock.json 의 sdks.Axiontela 가 axiontela.lock.json 과 다릅니다 — 둘을 같이 올립니다 (ADR-0296)")
endif()

include("${PROJECT_SOURCE_DIR}/cmake/ThesorytaDependency.cmake")
thesoryta_dependency(
    MODE ${SBX_THESORYTA_MODE}
    LOCKFILE "${PROJECT_SOURCE_DIR}/thesoryta.lock.json"
    SOURCE_DIR "${SBX_THESORYTA_SOURCE_DIR}"
    COMPONENTS Registry)

get_property(_sbx_thesoryta_targets DIRECTORY PROPERTY IMPORTED_TARGETS)
foreach(_t IN LISTS _sbx_thesoryta_targets)
    if(_t MATCHES "^(Thesoryta|Axiontela)::")
        set_target_properties(${_t} PROPERTIES MAP_IMPORTED_CONFIG_RELWITHDEBINFO Release MAP_IMPORTED_CONFIG_MINSIZEREL Release)
    endif()
endforeach()

# ai.behavior FSM 의 상태 수명 (시작 · 전이 고르기 · onEnter/onExit 순서) 은 Cognoryta 의사결정 SDK 바이너리 패키지 (ADR-0299).
# <cognoryta/…> 는 core/systems/BehaviorSystem.cpp 에서만 — PRIVATE. 조건 · 행동 노드 · 감지 · 경로는 엔진에 남는다.
#   SBX_COGNORYTA_MODE  PACKAGE (기본 — cognoryta.lock.json 의 판 · SHA-256, 캐시 COGNORYTA_CACHE_DIR) · SYSTEM · SOURCE
# 잠금 파일에는 Windows x64 패키지만 — Linux · macOS 는 SOURCE 로 (Dynamoryta 와 같다).
set(SBX_COGNORYTA_MODE "PACKAGE" CACHE STRING "Cognoryta 연결 방식 (PACKAGE · SYSTEM · SOURCE)")
set_property(CACHE SBX_COGNORYTA_MODE PROPERTY STRINGS PACKAGE SYSTEM SOURCE)
set(SBX_COGNORYTA_SOURCE_DIR "${PROJECT_SOURCE_DIR}/../Cognoryta" CACHE PATH "Cognoryta 체크아웃 (SOURCE 모드)")
set(COGNORYTA_INSTALL OFF CACHE BOOL "" FORCE) # SOURCE 모드 — 배포물에 Cognoryta 헤더 · lib 를 설치하지 않는다 (정적 링크)
file(READ "${PROJECT_SOURCE_DIR}/cognoryta.lock.json" _sbx_co_lock)
string(JSON _sbx_ax_co GET "${_sbx_co_lock}" sdks Axiontela)
string(JSON _sbx_ax_same EQUAL "${_sbx_ax_a}" "${_sbx_ax_co}")
if(NOT _sbx_ax_same)
    message(FATAL_ERROR "cognoryta.lock.json 의 sdks.Axiontela 가 axiontela.lock.json 과 다릅니다 — 둘을 같이 올립니다 (ADR-0299)")
endif()
include("${PROJECT_SOURCE_DIR}/cmake/CognorytaDependency.cmake")
cognoryta_dependency(
    MODE ${SBX_COGNORYTA_MODE}
    LOCKFILE "${PROJECT_SOURCE_DIR}/cognoryta.lock.json"
    SOURCE_DIR "${SBX_COGNORYTA_SOURCE_DIR}"
    COMPONENTS StateMachine)

get_property(_sbx_cognoryta_targets DIRECTORY PROPERTY IMPORTED_TARGETS)
foreach(_t IN LISTS _sbx_cognoryta_targets)
    if(_t MATCHES "^(Cognoryta|Axiontela)::")
        set_target_properties(${_t} PROPERTIES MAP_IMPORTED_CONFIG_RELWITHDEBINFO Release MAP_IMPORTED_CONFIG_MINSIZEREL Release)
    endif()
endforeach()

# 격자 A* 의 탐색 (열린 집합 · 확장 · 부분 경로 후보) 은 Navoryta 내비게이션 SDK 바이너리 패키지의 searchPath (ADR-0300).
# <navoryta/…> 는 core/path/Pathfinder.cpp 에서만 — PRIVATE. 지형 스냅샷 · 간선 비용 · 직선 검사 · 경유점 · 경로 Job 은 엔진에 남는다.
#   SBX_NAVORYTA_MODE  PACKAGE (기본 — navoryta.lock.json 의 판 · SHA-256, 캐시 NAVORYTA_CACHE_DIR) · SYSTEM · SOURCE
# 잠금 파일에는 Windows x64 패키지만 — Linux · macOS 는 SOURCE 로 (Dynamoryta 와 같다).
set(SBX_NAVORYTA_MODE "PACKAGE" CACHE STRING "Navoryta 연결 방식 (PACKAGE · SYSTEM · SOURCE)")
set_property(CACHE SBX_NAVORYTA_MODE PROPERTY STRINGS PACKAGE SYSTEM SOURCE)
set(SBX_NAVORYTA_SOURCE_DIR "${PROJECT_SOURCE_DIR}/../Navoryta" CACHE PATH "Navoryta 체크아웃 (SOURCE 모드)")
set(NAVORYTA_INSTALL OFF CACHE BOOL "" FORCE) # SOURCE 모드 — 배포물에 Navoryta 헤더 · lib 를 설치하지 않는다 (정적 링크)
file(READ "${PROJECT_SOURCE_DIR}/navoryta.lock.json" _sbx_na_lock)
string(JSON _sbx_ax_na GET "${_sbx_na_lock}" sdks Axiontela)
string(JSON _sbx_ax_same EQUAL "${_sbx_ax_a}" "${_sbx_ax_na}")
if(NOT _sbx_ax_same)
    message(FATAL_ERROR "navoryta.lock.json 의 sdks.Axiontela 가 axiontela.lock.json 과 다릅니다 — 둘을 같이 올립니다 (ADR-0300)")
endif()
include("${PROJECT_SOURCE_DIR}/cmake/NavorytaDependency.cmake")
navoryta_dependency(
    MODE ${SBX_NAVORYTA_MODE}
    LOCKFILE "${PROJECT_SOURCE_DIR}/navoryta.lock.json"
    SOURCE_DIR "${SBX_NAVORYTA_SOURCE_DIR}"
    COMPONENTS Pathfinding)

get_property(_sbx_navoryta_targets DIRECTORY PROPERTY IMPORTED_TARGETS)
foreach(_t IN LISTS _sbx_navoryta_targets)
    if(_t MATCHES "^(Navoryta|Axiontela)::")
        set_target_properties(${_t} PROPERTIES MAP_IMPORTED_CONFIG_RELWITHDEBINFO Release MAP_IMPORTED_CONFIG_MINSIZEREL Release)
    endif()
endforeach()

target_link_libraries(GenesyraCore
    PUBLIC  GenesyraFoundation
            Cytoryta::World            # ECS (ADR-0295) — 헤더 템플릿을 쓰는 소비자도 Cytoryta 헤더가 필요하다
            Cytoryta::Command
            Serivexa::Binary           # BinaryCodec.hpp 가 헤더 템플릿 — 소비자도 serivexa 헤더가 필요하다 (ADR-0294)
            GenesyraScript             # 스크립트 컴파일러 · VM (v0.3 — core/script 가 Host 바인딩, ADR-0056 9)
            GenesyraGameUI             # 게임 UI 문서 검사 (v0.7 M3-T1 — 프로젝트 검사가 부른다, ADR-0079)
            sbx_nlohmann_json         # JsonVisitor 가 헤더 템플릿이라 소비자도 json 헤더가 필요하다
            sbx_simulation_flags      # 헤더 템플릿을 쓰는 소비자에게도 FP 규칙이 걸려야 한다
    PRIVATE Thesoryta::Registry        # 에셋 DB 훑기 엔진 (core/asset — ADR-0296)
    PRIVATE Dynamoryta::Physics        # 원 충돌 · 스윕 · 속도 명령 계산 — .cpp 에서만 (ADR-0296)
    PRIVATE Cognoryta::StateMachine    # ai.behavior FSM 상태 수명 — BehaviorSystem.cpp 에서만 (ADR-0299)
    PRIVATE Navoryta::Pathfinding      # 격자 A* 탐색 — core/path/Pathfinder.cpp 에서만 (ADR-0300)
            sbx_warnings
            sbx_strict_conversions)
