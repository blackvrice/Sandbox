# 플랫폼 통합 시나리오 (APP-G-01, 요청 18 장): 프로그램별 묶음 (ADR-0264) 을 한 곳에 푼 새 설치 · 빈 사용자 폴더에서 여섯 프로그램이
# 한 프로젝트를 따라 같이 돈다 — 창 없이 (헤드리스).
#   설치    hub · client · server · studio · ide · sdk 묶음 → 한 폴더 (합쳐진다). 그 폴더는 끝까지 바이트 그대로 (프로그램이 옆에 쓰지 않는다)
#   사용자  APPDATA · LOCALAPPDATA · HOME · XDG_* · TMP 를 빈 새 폴더로, SBX_CONFIG_DIR · SBX_CACHE_DIR · SBX_REPORTS_DIR 는 지운다
#           (처음 쓰는 사람 — 설정 · 캐시 · 보고는 OS 기본 자리, 그 자리가 이 시험 안)
#   흐름    genesyra version (호환) → genesyra create --template board (스크립트 게임) → validate → test (자동 플레이)
#           → Studio 헤드리스로 열기 → Studio 테스트 세션 (Studio 가 묶음의 Server + Client 2 를 따로 띄운다 — 모두 종료 0)
#           → IDE 헤드리스 (스크립트 진단 오류 0) → genesyra package → validate <패키지>
#           → genesyra server start <패키지> (분리 서버) → Client 가 접속 (InWorld) → genesyra server stop
#           → Client 가 패키지를 플레이 (--play — 게임 라이브러리 player.json) → Hub 가 프로그램 7 · 게임 1 을 읽고 호환
#           → Hub 의 "플레이" 가 Client 를 따로 띄우고 Hub 는 먼저 끝난다 → 띄운 Client 가 끝까지 돌아 보고 묶음을 남긴다
#   끝      프로젝트 폴더는 바이트 그대로 (Studio · IDE · 테스트 세션 · 패키지 · 서버가 원본을 고치지 않는다)
#   cmake -DSOURCE=<저장소> -DOUT=<작업 폴더> -DVERSION=<x.y.z> -DPORT=<테스트 세션 포트> -DHUB=<exe> -DCLIENT=<exe> -DSTUDIO=<exe>
#         -DIDE=<exe> -DSERVER=<exe> -DSBX=<exe> -DCLI=<exe> -P platform_e2e.cmake
cmake_minimum_required(VERSION 3.28)
foreach(v SOURCE OUT VERSION PORT HUB CLIENT STUDIO IDE SERVER SBX CLI)
    if(NOT DEFINED ${v} OR "${${v}}" STREQUAL "")
        message(FATAL_ERROR "${v} 가 필요합니다")
    endif()
endforeach()
file(REMOVE_RECURSE "${OUT}")
set(platform "test-x")
set(name "genesyra-${VERSION}-${platform}")
get_filename_component(ext "${SERVER}" EXT)

# ---- 설치: 묶음 여섯을 한 곳에 ----
foreach(c hub client server studio ide sdk)
    execute_process(COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${SOURCE}" "-DOUT=${OUT}/dist" "-DVERSION=${VERSION}" "-DPLATFORM=${platform}"
                            -DCONFIG=test -DCOMMIT=test -DTOOLCHAIN=test "-DCOMPONENT=${c}" -DSYMBOLS=OFF
                            "-DSERVER=${SERVER}" "-DSBX=${SBX}" "-DCLIENT=${CLIENT}" "-DSTUDIO=${STUDIO}" "-DIDE=${IDE}" "-DCLI=${CLI}"
                            "-DHUB=${HUB}" -P "${SOURCE}/tools/release/make_release.cmake"
                    RESULT_VARIABLE rc OUTPUT_VARIABLE o ERROR_VARIABLE e)
    if(NOT rc EQUAL 0)
        message(FATAL_ERROR "make_release ${c} 실패\n${o}${e}")
    endif()
    file(MAKE_DIRECTORY "${OUT}/install")
    execute_process(COMMAND "${CMAKE_COMMAND}" -E tar xf "${OUT}/dist/genesyra-${c}-${VERSION}-${platform}.zip"
                    WORKING_DIRECTORY "${OUT}/install" RESULT_VARIABLE rc)
    if(NOT rc EQUAL 0)
        message(FATAL_ERROR "${c} 묶음을 풀지 못했다")
    endif()
endforeach()
set(bin "${OUT}/install/${name}")
foreach(p GenesyraHub GenesyraClient GenesyraStudio GenesyraIDE GenesyraServer sbx genesyra)
    if(NOT EXISTS "${bin}/${p}${ext}")
        message(FATAL_ERROR "합친 설치에 ${p} 가 없다")
    endif()
endforeach()

# 폴더의 (상대 경로 → sha256) 목록 — 바이트 그대로인지 비교
function(tree_digest dir out)
    file(GLOB_RECURSE files LIST_DIRECTORIES false RELATIVE "${dir}" "${dir}/*")
    list(SORT files)
    set(lines "")
    foreach(f IN LISTS files)
        file(SHA256 "${dir}/${f}" h)
        string(APPEND lines "${h}  ${f}\n")
    endforeach()
    set(${out} "${lines}" PARENT_SCOPE)
endfunction()
tree_digest("${bin}" install0)

# ---- 처음 쓰는 사람: 사용자 폴더를 빈 새 폴더로 ----
set(user "${OUT}/user")
foreach(d roaming local home config cache state tmp)
    file(MAKE_DIRECTORY "${user}/${d}")
endforeach()
set(ENV{APPDATA} "${user}/roaming")
set(ENV{LOCALAPPDATA} "${user}/local")
set(ENV{HOME} "${user}/home")
set(ENV{XDG_CONFIG_HOME} "${user}/config")
set(ENV{XDG_CACHE_HOME} "${user}/cache")
set(ENV{XDG_STATE_HOME} "${user}/state")
set(ENV{TMP} "${user}/tmp")
set(ENV{TEMP} "${user}/tmp")
set(ENV{TMPDIR} "${user}/tmp")
unset(ENV{SBX_CONFIG_DIR})
unset(ENV{SBX_CACHE_DIR})
unset(ENV{SBX_REPORTS_DIR})
# 프로그램이 쓰는 OS 기본 자리 (foundation/io/AppPaths · foundation/diag/Report)
if(WIN32)
    set(cfg "${user}/roaming/sandbox")
    set(reports "${user}/local/sandbox/reports")
elseif(APPLE)
    set(cfg "${user}/home/Library/Application Support/sandbox")
    set(reports "${user}/state/sandbox/reports")
else()
    set(cfg "${user}/config/sandbox")
    set(reports "${user}/state/sandbox/reports")
endif()

set(work "${OUT}/work")
file(MAKE_DIRECTORY "${work}")
set(proj "${work}/MyGame")
set(pkg "${work}/MyGame.sbpkg")
set(serverUp FALSE)

function(run what expect out)
    execute_process(COMMAND ${ARGN} WORKING_DIRECTORY "${work}" RESULT_VARIABLE rc OUTPUT_VARIABLE o ERROR_VARIABLE e TIMEOUT 240)
    message("[${what}] ${ARGN} → ${rc}\n${o}${e}")
    if(NOT rc STREQUAL "${expect}")
        if(serverUp)
            execute_process(COMMAND "${bin}/genesyra${ext}" server stop e2e WORKING_DIRECTORY "${work}" OUTPUT_QUIET ERROR_QUIET TIMEOUT 60)
        endif()
        message(FATAL_ERROR "[${what}] 종료 코드 ${rc} (기대 ${expect})")
    endif()
    set(${out} "${o}${e}" PARENT_SCOPE)
endfunction()
function(expect what text regex)
    if(NOT "${text}" MATCHES "${regex}")
        if(serverUp)
            execute_process(COMMAND "${bin}/genesyra${ext}" server stop e2e WORKING_DIRECTORY "${work}" OUTPUT_QUIET ERROR_QUIET TIMEOUT 60)
        endif()
        message(FATAL_ERROR "[${what}] 출력에 '${regex}' 가 없다")
    endif()
endfunction()

# ---- 1. 판 ----
run(version 0 out "${bin}/genesyra${ext}" version)
expect(version "${out}" "호환: 형식 판이 같다 \\(7 프로그램\\)")
foreach(p GenesyraHub GenesyraClient GenesyraStudio GenesyraIDE GenesyraServer sbx)
    expect(version "${out}" "${p} +${p} ${VERSION}")
endforeach()

# ---- 2. 만들기 · 검사 · 자동 플레이 ----
run(create 0 out "${bin}/genesyra${ext}" create "${proj}" --id e2e.game --name "E2E 게임" --template board)
expect(create "${out}" "프로젝트를 만들었습니다: .* e2e\\.game 0\\.1\\.0")
run(validate 0 out "${bin}/genesyra${ext}" validate "${proj}")
expect(validate "${out}" "프로젝트 검사: 오류 0, 경고 0")
run(test 0 out "${bin}/genesyra${ext}" test "${proj}")
expect(test "${out}" "시험: 통과 1 · 실패 0")
tree_digest("${proj}" project0)

# ---- 3. Studio — 열기 · 테스트 세션 (묶음의 Server · Client 를 따로) ----
run(studio 0 out "${bin}/GenesyraStudio${ext}" --headless --world "${proj}" --frames 30 --autosave-seconds 0)
expect(studio "${out}" "GenesyraStudio 끝: frames 30")
run(test-session 0 out "${bin}/GenesyraStudio${ext}" --headless --world "${proj}" --autosave-seconds 0 --run-command studio.test-start
    --test-clients 2 --test-headless-frames 120 --test-port ${PORT} --quit-after-commands)
expect(test-session "${out}" "클라이언트가 모두 끝났다 — 서버를 멈춘다")
expect(test-session "${out}" "테스트 세션 끝: 모두 종료 코드 0")
foreach(p player-1 player-2)
    file(READ "${user}/tmp/sbx-test-${PORT}/${p}.log" plog)
    expect(test-session-${p} "${plog}" "Connecting → InWorld")
endforeach()

# ---- 4. IDE — 스크립트 진단 ----
run(ide 0 out "${bin}/GenesyraIDE${ext}" --headless --project "${proj}" --open content/ttt/scripts/rules.ts --frames 30 --log-level info)
expect(ide "${out}" "GenesyraIDE 끝: frames 30 · 문서 1 [^\n]* 진단 오류 0")

# ---- 5. 패키지 ----
run(package 0 out "${bin}/genesyra${ext}" package "${proj}" --out "${pkg}")
run(validate-package 0 out "${bin}/genesyra${ext}" validate "${pkg}")

# ---- 6. 분리 서버 · Client 접속 ----
run(server-start 0 out "${bin}/genesyra${ext}" server start "${pkg}" --name e2e --port 0)
set(serverUp TRUE)
if(NOT out MATCHES "서버 e2e 시작 — pid [0-9]+ · 포트 ([0-9]+)")
    execute_process(COMMAND "${bin}/genesyra${ext}" server stop e2e WORKING_DIRECTORY "${work}" OUTPUT_QUIET ERROR_QUIET TIMEOUT 60)
    message(FATAL_ERROR "server start 가 포트를 알리지 않았다")
endif()
set(port "${CMAKE_MATCH_1}")
# 게임의 팩은 프로젝트의 content/ 에 — 패키지만 가진 플레이어의 접속은 APP-C-04 (Client / Server 패키지 분리)
run(client-connect 0 out "${bin}/GenesyraClient${ext}" --headless --connect "127.0.0.1:${port}" --content "${proj}/content"
    --frames 120 --fps 60 --log-level info)
expect(client-connect "${out}" "Connecting → InWorld")
expect(client-connect "${out}" "GenesyraClient 끝: frames 120")
run(server-stop 0 out "${bin}/genesyra${ext}" server stop e2e)
set(serverUp FALSE)
expect(server-stop "${out}" "서버 e2e 멈춤")
run(server-list 0 out "${bin}/genesyra${ext}" server list)
expect(server-list "${out}" "띄운 서버 없음")

# ---- 7. 플레이 (받는 사람) ----
run(play 0 out "${bin}/GenesyraClient${ext}" --headless --play "${pkg}" --frames 60 --log-level info)
expect(play "${out}" "GenesyraClient 끝: frames 60")
file(READ "${cfg}/player.json" playerJson)
expect(player-json "${playerJson}" "\"gameId\": \"e2e\\.game\"")

# ---- 8. Hub — 읽기 · 호환 · 띄우고 먼저 끝나기 ----
run(hub 0 out "${bin}/GenesyraHub${ext}" --headless --frames 5 --log-level info --config-dir "${cfg}")
expect(hub "${out}" "프로그램 7 · 프로젝트 [0-9]+ · 게임 1 · 서버 0")
if(out MATCHES "호환 안 됨")
    message(FATAL_ERROR "[hub] 같은 설치를 호환이 아니라고 했다")
endif()
run(hub-play 0 out "${bin}/GenesyraHub${ext}" --headless --frames 5 --log-level info --config-dir "${cfg}" --section games --select 0
    --action 0 --launch-append "--headless --frames 30 --report-on-exit")
expect(hub-play "${out}" "띄우기 \\(헤드리스 — --launch-append\\): [^\n]*GenesyraClient[^\n]* --play [^\n]*MyGame\\.sbpkg")
expect(hub-play "${out}" "GenesyraClient 시작 — pid [0-9]+")
# Hub 는 끝났다 — 띄운 Client 가 끝까지 돌면 보고 묶음 (--report-on-exit) 을 남긴다
set(report "")
foreach(i RANGE 120)
    file(GLOB found "${reports}/*-GenesyraClient/report.json")
    if(found)
        list(GET found 0 report)
        break()
    endif()
    execute_process(COMMAND "${CMAKE_COMMAND}" -E sleep 1)
endforeach()
if(report STREQUAL "")
    message(FATAL_ERROR "[hub-play] Hub 가 띄운 Client 가 끝까지 돌지 않았다 (보고 묶음 없음 — ${reports})")
endif()
file(READ "${report}" reportJson)
expect(hub-play-report "${reportJson}" "\"--play\"")
execute_process(COMMAND "${CMAKE_COMMAND}" -E sleep 2) # 보고를 쓴 뒤 프로세스가 끝나기를 — 폴더를 지우기 전에

# ---- 끝: 원본 · 설치 그대로 ----
tree_digest("${proj}" project1)
if(NOT project1 STREQUAL project0)
    message(FATAL_ERROR "프로젝트 폴더가 바뀌었다:\n--- 앞\n${project0}--- 뒤\n${project1}")
endif()
tree_digest("${bin}" install1)
if(NOT install1 STREQUAL install0)
    message(FATAL_ERROR "설치 폴더가 바뀌었다 (프로그램이 옆에 썼다):\n--- 앞\n${install0}--- 뒤\n${install1}")
endif()
message("플랫폼 시나리오: 새 설치 · 빈 사용자 폴더 — create → Studio · 테스트 세션 → IDE → package → 분리 서버 · 접속 → 플레이 → Hub 띄우기")
file(REMOVE_RECURSE "${OUT}")
