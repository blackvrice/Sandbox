# 배포 묶음 타깃 (v0.5 M1-T4): cmake --build --preset <구성> --target sbx_release → <빌드>/release/<구성>/ 에
# genesyra-<버전>-<플랫폼>.zip · -symbols.zip · SHA256SUMS.txt (make_release.cmake). 프로그램별 묶음은 sbx_release_<종류> ·
# sbx_release_components (APP-F-01, ADR-0264 — genesyra-<종류>-<버전>-<플랫폼>.zip)
string(TOLOWER "${CMAKE_SYSTEM_NAME}" _sbx_os)
if(_sbx_os STREQUAL "darwin")
    set(_sbx_os "macos")
endif()
string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" _sbx_cpu)
if(_sbx_cpu MATCHES "^(amd64|x86_64|x64)$")
    set(_sbx_cpu "x64")
elseif(_sbx_cpu MATCHES "^(arm64|aarch64)$")
    set(_sbx_cpu "arm64")
endif()
if(APPLE AND CMAKE_OSX_ARCHITECTURES)
    set(_sbx_cpu "${CMAKE_OSX_ARCHITECTURES}")
endif()

set(_sbx_release_client "")
set(_sbx_release_deps GenesyraServer sbx)
if(TARGET GenesyraClient)
    set(_sbx_release_client "-DCLIENT=$<TARGET_FILE:GenesyraClient>")
    list(APPEND _sbx_release_deps GenesyraClient)
endif()
set(_sbx_release_ide "")
if(TARGET GenesyraIDE) # IDE-P15-01 (ADR-0240)
    set(_sbx_release_ide "-DIDE=$<TARGET_FILE:GenesyraIDE>")
    list(APPEND _sbx_release_deps GenesyraIDE)
endif()
if(TARGET GenesyraHub) # APP-E-01 (ADR-0246)
    list(APPEND _sbx_release_ide "-DHUB=$<TARGET_FILE:GenesyraHub>")
    list(APPEND _sbx_release_deps GenesyraHub)
endif()
if(TARGET GenesyraStudio) # IDE-P13-01 (ADR-0241)
    list(APPEND _sbx_release_ide "-DSTUDIO=$<TARGET_FILE:GenesyraStudio>")
    list(APPEND _sbx_release_deps GenesyraStudio)
endif()
if(TARGET genesyra) # 플랫폼 명령줄 (APP-E-03, ADR-0245)
    list(APPEND _sbx_release_ide "-DCLI=$<TARGET_FILE:genesyra>")
    list(APPEND _sbx_release_deps genesyra)
endif()

set(_sbx_release_common "-DSOURCE=${PROJECT_SOURCE_DIR}" "-DOUT=${CMAKE_BINARY_DIR}/release/$<CONFIG>"
    "-DVERSION=${PROJECT_VERSION}" "-DPLATFORM=${_sbx_os}-${_sbx_cpu}" "-DCONFIG=$<CONFIG>"
    "-DCOMMIT=${SBX_GIT_COMMIT}" "-DTOOLCHAIN=${SBX_TOOLCHAIN_KEY}" "-DTEST_HOOKS=${SBX_ENABLE_TEST_HOOKS}")
add_custom_target(sbx_release
    COMMAND "${CMAKE_COMMAND}" ${_sbx_release_common} -DCOMPONENT=full
            "-DSERVER=$<TARGET_FILE:GenesyraServer>" "-DSBX=$<TARGET_FILE:sbx>" ${_sbx_release_client} ${_sbx_release_ide}
            -P "${CMAKE_CURRENT_SOURCE_DIR}/make_release.cmake"
    DEPENDS ${_sbx_release_deps}
    COMMENT "배포 묶음 (zip · 기호 · SHA-256)"
    VERBATIM)

# 프로그램별 묶음 (APP-F-01, ADR-0264): sbx_release_<종류> — 그 프로그램이 쓰는 실행 파일 · 데이터만. 만들 수 있는 것 (타깃이 있는 것) 만
# 타깃을 만든다. sbx_release_components 는 전부 (같은 폴더 — SHA256SUMS.txt 는 묶음마다 줄을 더한다)
set(_sbx_component_commands "")
set(_sbx_component_deps "")
function(_sbx_release_component component)
    set(args "")
    set(deps "")
    foreach(pair IN LISTS ARGN) # "<변수>=<타깃>"
        string(REPLACE "=" ";" kv "${pair}")
        list(GET kv 0 var)
        list(GET kv 1 tgt)
        if(NOT TARGET ${tgt})
            return() # 이 구성에 없는 프로그램 — 그 묶음은 만들지 않는다
        endif()
        list(APPEND args "-D${var}=$<TARGET_FILE:${tgt}>")
        list(APPEND deps ${tgt})
    endforeach()
    set(cmd "${CMAKE_COMMAND}" ${_sbx_release_common} -DCOMPONENT=${component} ${args}
            -P "${CMAKE_CURRENT_SOURCE_DIR}/make_release.cmake")
    add_custom_target(sbx_release_${component} COMMAND ${cmd} DEPENDS ${deps} COMMENT "배포 묶음 ${component}" VERBATIM)
    set(_sbx_component_commands ${_sbx_component_commands} COMMAND ${cmd} PARENT_SCOPE)
    set(_sbx_component_deps ${_sbx_component_deps} ${deps} PARENT_SCOPE)
endfunction()
_sbx_release_component(hub HUB=GenesyraHub)
_sbx_release_component(client CLIENT=GenesyraClient)
_sbx_release_component(server SERVER=GenesyraServer)
_sbx_release_component(studio STUDIO=GenesyraStudio CLIENT=GenesyraClient SERVER=GenesyraServer)
_sbx_release_component(ide IDE=GenesyraIDE)
_sbx_release_component(sdk SBX=sbx CLI=genesyra)
# 한 타깃의 명령들은 차례대로 돈다 (같은 SHA256SUMS.txt 를 고친다 — 병렬이면 줄을 잃는다)
list(REMOVE_DUPLICATES _sbx_component_deps)
add_custom_target(sbx_release_components ${_sbx_component_commands} DEPENDS ${_sbx_component_deps}
                  COMMENT "프로그램별 배포 묶음 (APP-F-01)" VERBATIM)
