# GenesyraHub 헤드리스 (APP-E-01, ADR-0246) — 실제 실행 파일 · 실제 프로그램 폴더 (빌드 bin/<구성>).
#   1. 설정 폴더 (studio.json · ide.json · player.json · servers/) 를 만들고 Hub 가 읽은 수 · 판 (--version 을 물어) 을 로그에서 본다
#   2. 행동 — 프로젝트를 Studio 로 · IDE 로, 게임 플레이: 헤드리스는 띄우지 않고 명령을 로그에 낸다 → 인자가 genesyra open · run 과 같다
#   3. 쓸 수 없는 행동 (없는 폴더) 은 종료 코드 1
#   4. Hub 는 다른 프로그램의 설정 파일을 고치지 않는다 (바이트가 같다)
# 사용: cmake -DHUB=<GenesyraHub> -DSBX=<sbx> -DOUT=<폴더> -P hub_headless.cmake
cmake_minimum_required(VERSION 3.25)
file(REMOVE_RECURSE "${OUT}")
file(MAKE_DIRECTORY "${OUT}/config/servers")
set(cfg "${OUT}/config")
set(game "${OUT}/HubGame")

execute_process(COMMAND "${SBX}" new "${game}" --id ctest.hub --from ecosystem_small RESULT_VARIABLE rc OUTPUT_QUIET ERROR_QUIET)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "sbx new 실패 (${rc})")
endif()
file(WRITE "${OUT}/hub.sbpkg" "not really a package")
file(WRITE "${cfg}/studio.json"
     "{\"recentProjects\": [{\"path\": \"${game}\", \"name\": \"HubGame\", \"gameId\": \"ctest.hub\", \"openedAt\": \"2026-12-01T10:00:00Z\"}]}\n")
file(WRITE "${cfg}/ide.json"
     "{\"format\": \"sandbox.ide.settings\", \"version\": 1, \"recentProjects\": [{\"path\": \"${game}\", \"name\": \"HubGame\", \"sandbox\": true, \"openedAt\": \"2026-12-02T10:00:00Z\"}, {\"path\": \"${OUT}/no-such-folder\", \"name\": \"gone\", \"sandbox\": true, \"openedAt\": \"2026-11-01T10:00:00Z\"}]}\n")
file(WRITE "${cfg}/player.json"
     "{\"schemaVersion\": 1, \"recentGames\": [{\"path\": \"${OUT}/hub.sbpkg\", \"gameId\": \"ctest.hub\", \"name\": \"HubGame\", \"version\": \"0.1.0\", \"playedAt\": \"2026-12-01T09:00:00Z\"}]}\n")
foreach(f studio.json ide.json player.json)
    file(SHA256 "${cfg}/${f}" before_${f})
endforeach()

function(run_hub out_var expect_rc)
    execute_process(COMMAND "${HUB}" --headless --frames 5 --log-level info --config-dir "${cfg}" ${ARGN}
                    RESULT_VARIABLE rc OUTPUT_VARIABLE o ERROR_VARIABLE e TIMEOUT 120)
    if(NOT rc EQUAL expect_rc)
        message(FATAL_ERROR "GenesyraHub ${ARGN} → ${rc} (기대 ${expect_rc})\n${o}${e}")
    endif()
    set(${out_var} "${o}${e}" PARENT_SCOPE)
endfunction()

# 1. 읽기 · 판
run_hub(log 0)
if(NOT log MATCHES "프로그램 7 · 프로젝트 2 · 게임 1 · 서버 0")
    message(FATAL_ERROR "Hub 가 읽은 수가 다르다:\n${log}")
endif()
if(NOT log MATCHES "GenesyraServer GenesyraServer [0-9]+\\.[0-9]+\\.[0-9]+" OR NOT log MATCHES "genesyra genesyra [0-9]")
    message(FATAL_ERROR "프로그램 판 (--version) 이 없다:\n${log}")
endif()

# 2. 행동 — 띄우는 명령 (헤드리스는 로그에만)
run_hub(log 0 --section projects --select 0 --action 0)
if(NOT log MATCHES "띄우기 \\(헤드리스 — 띄우지 않는다\\): [^\n]*GenesyraStudio[^\n]* --world [^\n]*HubGame")
    message(FATAL_ERROR "Studio 로 열기 명령이 다르다:\n${log}")
endif()
run_hub(log 0 --section projects --select 0 --action 1)
if(NOT log MATCHES "GenesyraIDE[^\n]* --project [^\n]*HubGame")
    message(FATAL_ERROR "IDE 로 열기 명령이 다르다:\n${log}")
endif()
run_hub(log 0 --section games --select 0 --action 0)
if(NOT log MATCHES "GenesyraClient[^\n]* --play [^\n]*hub.sbpkg")
    message(FATAL_ERROR "게임 플레이 명령이 다르다:\n${log}")
endif()
run_hub(log 0 --section projects --action 2)
if(NOT log MATCHES "행동 '새 프로젝트': GenesyraStudio 시작")
    message(FATAL_ERROR "새 프로젝트 (Studio 홈) 가 다르다:\n${log}")
endif()

# 3. 쓸 수 없는 행동 — 없는 폴더 · 서비스 없음 갈래
run_hub(log 1 --section projects --select 1 --action 1)
run_hub(log 1 --section account --action 0)

# 4. 설정 파일 그대로
foreach(f studio.json ide.json player.json)
    file(SHA256 "${cfg}/${f}" after)
    if(NOT after STREQUAL before_${f})
        message(FATAL_ERROR "Hub 가 ${f} 를 고쳤다")
    endif()
    if(EXISTS "${cfg}/${f}.broken")
        message(FATAL_ERROR "Hub 가 ${f} 를 옮겼다")
    endif()
endforeach()
message("GenesyraHub 헤드리스 — 읽기 · 판 · 행동 명령 · 거절 · 설정 그대로")
