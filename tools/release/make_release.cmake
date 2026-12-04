# 배포 묶음 (v0.5 M1-T4 — docs/20-CREATOR-ALPHA.md 7.7 · docs/15-BUILD.md). 빌드한 실행 파일과 데이터 폴더를 한 폴더에
# 모아 zip 둘 (실행 · 기호) 과 SHA256SUMS.txt 를 만든다. 실행 파일은 옆의 content/ · assets/ 를 먼저 찾는다 (io::dataDir).
#
# 묶음 종류 COMPONENT (APP-F-01, ADR-0264 — 기본 full):
#   full     sandbox-<버전>-<플랫폼>.zip          있는 실행 파일 전부 (Hub · Client · Studio · IDE · Server · sbx · sandbox) + content assets samples sdk docs
#   hub      sandbox-hub-<버전>-<플랫폼>.zip      SandboxHub                                  (데이터 없음 — 옆의 프로그램을 찾아 띄운다)
#   client   sandbox-client-…                     SandboxClient                               content assets
#   server   sandbox-server-…                     SandboxServer                               content
#   studio   sandbox-studio-…                     SandboxStudio + SandboxClient · SandboxServer (테스트 세션 — ADR-0241)
#                                                                                             content assets samples sdk docs
#   ide      sandbox-ide-…                        SandboxIDE                                  content assets samples sdk docs
#   sdk      sandbox-sdk-…                        sbx · sandbox (SDK + CLI)                    content assets samples sdk docs
#
#   zip 안의 폴더는 종류와 상관없이 sandbox-<버전>-<플랫폼>/ — 같은 곳에 여러 묶음을 풀면 한 설치로 합쳐진다 (겹치는 파일은 같은 바이트).
#   안내 파일은 full 이 BUILD.txt, 나머지는 BUILD-<종류>.txt (합쳐도 덮어쓰지 않는다).
#   sandbox[-<종류>]-<버전>-<플랫폼>-symbols.zip   PDB (Windows — 충돌 보고 콜스택의 기호 · 덤프 열기, M1-T2)
#   SHA256SUMS.txt                                 "<sha256>  <파일>" (sha256sum -c 형식) — 같은 OUT 의 다른 묶음 줄은 남긴다
#
#   cmake -DSOURCE=<저장소> -DOUT=<폴더> -DVERSION=<x.y.z> -DPLATFORM=<windows-x64 …> -DCONFIG=<구성> [-DCOMPONENT=<종류>]
#         -DCOMMIT=<커밋> -DTOOLCHAIN=<…> [-DSERVER=<exe>] [-DSBX=<exe>] [-DCLIENT=<exe>] [-DSTUDIO=<exe>] [-DIDE=<exe>] [-DCLI=<sandbox>]
#         [-DHUB=<exe>] [-DSYMBOLS=OFF] -P make_release.cmake
#   SYMBOLS=OFF 면 기호 zip 을 만들지 않는다 (시험 — Debug PDB 는 GB 단위)
# 빌드에서는 타깃 sbx_release (full) · sbx_release_<종류> · sbx_release_components (tools/release/CMakeLists.txt) 가 부른다.
cmake_minimum_required(VERSION 3.28) # 스크립트 모드 정책 — if(IN_LIST)
foreach(v SOURCE OUT VERSION PLATFORM)
    if(NOT DEFINED ${v} OR "${${v}}" STREQUAL "")
        message(FATAL_ERROR "${v} 가 필요합니다")
    endif()
endforeach()
if(NOT DEFINED COMPONENT OR COMPONENT STREQUAL "")
    set(COMPONENT full)
endif()

# 종류마다: 꼭 있어야 하는 실행 파일 (변수 이름) · 있으면 넣는 것 · 데이터 폴더. 실행 파일 차례는 묶음 안의 차례 (런처 · 게임 · 제작 · 서버 · 도구)
set(_order HUB CLIENT STUDIO IDE SERVER SBX CLI)
if(COMPONENT STREQUAL "full")
    set(_required SERVER SBX)
    set(_optional HUB CLIENT STUDIO IDE CLI) # Hub · Studio · IDE · sandbox 는 있으면 — ADR-0246 · 0241 · 0240 · 0245
    set(_data content assets samples sdk docs)
elseif(COMPONENT STREQUAL "hub")
    set(_required HUB)
    set(_data "")
elseif(COMPONENT STREQUAL "client")
    set(_required CLIENT)
    set(_data content assets)
elseif(COMPONENT STREQUAL "server")
    set(_required SERVER)
    set(_data content)
elseif(COMPONENT STREQUAL "studio")
    set(_required STUDIO CLIENT SERVER) # 테스트 세션은 옆의 SandboxClient · SandboxServer 를 띄운다 (ADR-0241)
    set(_data content assets samples sdk docs)
elseif(COMPONENT STREQUAL "ide")
    set(_required IDE)
    set(_data content assets samples sdk docs)
elseif(COMPONENT STREQUAL "sdk")
    set(_required SBX CLI)
    set(_data content assets samples sdk docs)
else()
    message(FATAL_ERROR "COMPONENT 는 full · hub · client · server · studio · ide · sdk 중 하나 — '${COMPONENT}'")
endif()
foreach(v IN LISTS _required)
    if(NOT DEFINED ${v} OR "${${v}}" STREQUAL "")
        message(FATAL_ERROR "${COMPONENT} 묶음에는 ${v} 가 필요합니다")
    endif()
endforeach()
set(exes "")
foreach(v IN LISTS _order)
    if(v IN_LIST _required OR (v IN_LIST _optional AND DEFINED ${v} AND NOT "${${v}}" STREQUAL ""))
        list(APPEND exes "${${v}}")
    endif()
endforeach()

set(name "sandbox-${VERSION}-${PLATFORM}") # zip 안의 폴더 — 모든 종류가 같다
if(COMPONENT STREQUAL "full")
    set(zipStem "${name}")
    set(buildFile "BUILD.txt")
else()
    set(zipStem "sandbox-${COMPONENT}-${VERSION}-${PLATFORM}")
    set(buildFile "BUILD-${COMPONENT}.txt")
endif()
set(work "${OUT}/.stage-${COMPONENT}") # 종류마다 따로 모은다 (같은 OUT 에 여러 묶음)
set(stage "${work}/${name}")
set(symbols "${work}/${zipStem}-symbols")
file(REMOVE_RECURSE "${work}" "${OUT}/${zipStem}.zip" "${OUT}/${zipStem}-symbols.zip")
file(MAKE_DIRECTORY "${stage}" "${symbols}")

# 실행 파일 (+ 옆의 PDB 는 기호 묶음으로)
set(haveSymbols FALSE)
set(programs "")
foreach(exe IN LISTS exes)
    if(NOT EXISTS "${exe}")
        message(FATAL_ERROR "실행 파일이 없다: ${exe}")
    endif()
    file(COPY "${exe}" DESTINATION "${stage}")
    get_filename_component(dir "${exe}" DIRECTORY)
    get_filename_component(stem "${exe}" NAME_WE)
    list(APPEND programs "${stem}")
    if((NOT DEFINED SYMBOLS OR SYMBOLS) AND EXISTS "${dir}/${stem}.pdb")
        file(COPY "${dir}/${stem}.pdb" DESTINATION "${symbols}")
        set(haveSymbols TRUE)
    endif()
endforeach()

# 데이터 · 문서 — 설치한 패키지 (.sandbox — 잠금에서 다시 만든다) · 빌드 산출물 · 세이브는 넣지 않는다
foreach(d IN LISTS _data)
    file(COPY "${SOURCE}/${d}" DESTINATION "${stage}"
         PATTERN ".sandbox" EXCLUDE PATTERN "build" EXCLUDE PATTERN "*-saves" EXCLUDE)
endforeach()
file(COPY "${SOURCE}/README.md" DESTINATION "${stage}")
string(TIMESTAMP built "%Y-%m-%dT%H:%M:%SZ" UTC)
# 시험 훅 (ADR-0216): 켜진 구성의 묶음은 --crash-test · --abort-after-autosaves 를 받는다 — 묶음에 적고 알린다 (배포 구성은 OFF)
if(TEST_HOOKS)
    set(_sbx_test_hooks "on (시험 구성 — 배포에는 -D SBX_ENABLE_TEST_HOOKS=OFF)")
    message(WARNING "sbx_release: 시험 훅이 켜진 구성이다 (SBX_ENABLE_TEST_HOOKS) — 배포 묶음은 OFF 구성에서 만든다 (ADR-0216)")
else()
    set(_sbx_test_hooks "off")
endif()
list(JOIN programs " · " programsText)
set(guide "")
if("SandboxClient" IN_LIST programs AND "samples" IN_LIST _data)
    string(APPEND guide "실행: SandboxClient --world samples/rabbit_guard\n")
elseif("SandboxClient" IN_LIST programs)
    string(APPEND guide "실행: SandboxClient <게임.sbpkg>  ·  SandboxClient --world ecosystem_small (내장 시나리오)\n")
endif()
if("SandboxServer" IN_LIST programs AND "samples" IN_LIST _data)
    string(APPEND guide "서버: SandboxServer --world samples/rabbit_guard --start-game\n")
elseif("SandboxServer" IN_LIST programs)
    string(APPEND guide "서버: SandboxServer --world <게임.sbpkg | 프로젝트> --start-game  ·  SandboxServer --world ecosystem_small (내장 시나리오)\n")
endif()
if("SandboxStudio" IN_LIST programs)
    string(APPEND guide "제작: SandboxStudio --world samples/rabbit_guard (월드 · 콘텐츠 — 테스트 세션은 옆의 SandboxClient · SandboxServer)\n")
endif()
if("SandboxIDE" IN_LIST programs)
    string(APPEND guide "스크립트: SandboxIDE --project samples/rabbit_guard (스크립트 · 데이터)\n")
endif()
if("sbx" IN_LIST programs)
    string(APPEND guide "진단: sbx doctor samples/rabbit_guard  ·  충돌 보고: sbx report\n")
endif()
if("SandboxHub" IN_LIST programs)
    string(APPEND guide "런처: SandboxHub (프로그램 · 최근 프로젝트 · 게임 · 띄운 서버 — 옆의 프로그램을 띄운다)\n")
endif()
if("sandbox" IN_LIST programs)
    string(APPEND guide "명령줄: sandbox version (프로그램 판)  ·  sandbox server start samples/rabbit_guard  ·  sandbox server stop\n")
endif()
if(NOT COMPONENT STREQUAL "full")
    string(APPEND guide "합치기: 다른 sandbox-<종류>-${VERSION}-${PLATFORM}.zip 을 같은 곳에 풀면 같은 폴더 ${name}/ 로 합쳐진다 (Hub · sandbox 가 옆의 프로그램을 찾는다)\n")
endif()
file(WRITE "${stage}/${buildFile}"
    "Sandbox ${VERSION} (${PLATFORM}) — 묶음 ${COMPONENT}\n"
    "programs  ${programsText}\n"
    "commit    ${COMMIT}\n"
    "toolchain ${TOOLCHAIN}\n"
    "config    ${CONFIG}\n"
    "test hooks ${_sbx_test_hooks}\n"
    "built     ${built}\n"
    "\n"
    "${guide}"
    "기호: ${zipStem}-symbols.zip 의 .pdb 를 실행 파일 옆에 두면 충돌 보고의 콜스택에 함수 이름 · 줄이 나온다\n"
    "지원: Windows 10 · 11 x64 (D3D12) — 그 밖은 검증 안 됨 (docs/20-CREATOR-ALPHA.md 7.8)\n")

# zip (cmake -E tar --format=zip — 세 OS 같은 방법)
execute_process(COMMAND "${CMAKE_COMMAND}" -E tar cf "${OUT}/${zipStem}.zip" --format=zip "${name}"
                WORKING_DIRECTORY "${work}" RESULT_VARIABLE rc)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "zip 실패 (${rc})")
endif()
set(outputs "${zipStem}.zip")
if(haveSymbols)
    execute_process(COMMAND "${CMAKE_COMMAND}" -E tar cf "${OUT}/${zipStem}-symbols.zip" --format=zip "${zipStem}-symbols"
                    WORKING_DIRECTORY "${work}" RESULT_VARIABLE rc)
    if(NOT rc EQUAL 0)
        message(FATAL_ERROR "기호 zip 실패 (${rc})")
    endif()
    list(APPEND outputs "${zipStem}-symbols.zip")
endif()
file(REMOVE_RECURSE "${work}")

# SHA256SUMS.txt — 이 묶음의 줄을 새로 쓰고, 같은 OUT 의 다른 묶음 줄은 남긴다 (파일 이름 차례)
set(lines "")
if(EXISTS "${OUT}/SHA256SUMS.txt")
    file(STRINGS "${OUT}/SHA256SUMS.txt" old)
    foreach(l IN LISTS old)
        string(REGEX REPLACE "^[0-9a-f]+  " "" f "${l}")
        if(NOT f IN_LIST outputs AND EXISTS "${OUT}/${f}")
            list(APPEND lines "${l}")
        endif()
    endforeach()
endif()
foreach(f IN LISTS outputs)
    file(SHA256 "${OUT}/${f}" h)
    file(SIZE "${OUT}/${f}" size)
    list(APPEND lines "${h}  ${f}")
    message(STATUS "배포 묶음 (${COMPONENT}): ${OUT}/${f} (${size} 바이트, sha256 ${h})")
endforeach()
# 파일 이름으로 줄 세우기 (해시가 앞이라 이름을 앞에 붙였다 뗀다)
set(keyed "")
foreach(l IN LISTS lines)
    string(REGEX REPLACE "^([0-9a-f]+)  (.*)$" "\\2|\\1" k "${l}")
    list(APPEND keyed "${k}")
endforeach()
list(SORT keyed)
set(sums "")
foreach(k IN LISTS keyed)
    string(REGEX REPLACE "^(.*)\\|([0-9a-f]+)$" "\\2  \\1" l "${k}")
    string(APPEND sums "${l}\n")
endforeach()
file(WRITE "${OUT}/SHA256SUMS.txt" "${sums}")
message(STATUS "SHA256SUMS.txt: ${OUT}/SHA256SUMS.txt")
