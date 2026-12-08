# Studio 레이아웃 · 설정 (v0.8 M6-T6 — docs/25-STUDIO-ARCHITECTURE.md 4장, ADR-0114 · UI-R2-07 · UI-R10-01 ADR-0287 ·
#   UI-R10-04 ADR-0290):
#   헤드리스 GenesyraStudio --world <프로젝트> --layout qa --run-command studio.save-layout → studio/layouts/qa.guidock (GraphicsUI
#   작업 공간의 배치 — "GUIDOCK" 바이트) · studio.json layout = qa (최근 목록 · autosaveSeconds 는 그대로) → --layout 없이 다시
#   열면 qa (기억 · 그 배치를 되살린다) → studio.reset-layout 은 그 이름의 프리셋을 저장 → 깨진 qa.guidock 은 qa.guidock.broken 으로
#   옮기고 프리셋 (종료 코드 0) → 예전 ImGui 설정 옮기기 (.ini → .ini.old, studio.json "windows" 지움 — 그 이름은 프리셋,
#   다음 실행은 옮기지 않는다) → 틀린 이름은 종료 코드 2 → 안전 모드는 아무 파일도 쓰지 않는다.
#   cmake -DCLIENT=<GenesyraStudio> -DSBX=<sbx> -DOUT=<작업 폴더> -P studio_layout.cmake
foreach(v CLIENT SBX OUT)
    if(NOT DEFINED ${v})
        message(FATAL_ERROR "${v} 가 필요합니다")
    endif()
endforeach()
file(REMOVE_RECURSE "${OUT}")
file(MAKE_DIRECTORY "${OUT}/config")
set(ENV{SBX_CONFIG_DIR} "${OUT}/config")
set(game "${OUT}/Lay")
set(layouts "${OUT}/config/studio/layouts")

execute_process(COMMAND "${SBX}" new "${game}" --id ctest.layout --from ecosystem_small RESULT_VARIABLE rc OUTPUT_QUIET ERROR_QUIET)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "sbx new 실패 (${rc})")
endif()

function(run expect what)
    execute_process(COMMAND "${CLIENT}" --headless --world "${game}" --frames 20000 ${ARGN}
        RESULT_VARIABLE rc OUTPUT_VARIABLE o ERROR_VARIABLE e TIMEOUT 300)
    message("${what} → ${rc}\n${o}${e}")
    if(NOT rc EQUAL ${expect})
        message(FATAL_ERROR "${what}: 종료 코드 ${rc} (기대 ${expect})")
    endif()
    set(last "${o}${e}" PARENT_SCOPE)
endfunction()

# 파일이 GraphicsUI 배치 ("GUIDOCK" 으로 시작) 인가
function(expect_dock file what)
    if(NOT EXISTS "${file}")
        message(FATAL_ERROR "${what}: ${file} 이 없다")
    endif()
    file(READ "${file}" magic LIMIT 7 HEX) # 바이너리 — 글자로 읽으면 뒤의 바이트가 섞인다
    if(NOT magic STREQUAL "475549444f434b") # "GUIDOCK"
        message(FATAL_ERROR "${what}: ${file} 이 GUIDOCK 바이트가 아니다 ('${magic}')")
    endif()
endfunction()

# 1. 새 이름 qa 로 시작 → 저장 — 작업 공간의 배치 · studio.json 의 다른 키는 그대로
file(WRITE "${OUT}/config/studio.json" [=[{"recentProjects": [{"path": "C:/Elsewhere", "name": "else"}], "autosaveSeconds": 0}]=])
run(0 "--layout qa · 레이아웃 저장" --layout qa --run-command studio.save-layout --quit-after-commands)
if(NOT last MATCHES "레이아웃 'qa'" OR NOT last MATCHES "레이아웃 'qa' 을 저장했다: [^\n]*studio.layouts.qa\\.guidock")
    message(FATAL_ERROR "레이아웃 qa 를 열고 작업 공간 배치를 저장했다는 로그가 없다")
endif()
expect_dock("${layouts}/qa.guidock" "저장")
file(READ "${OUT}/config/studio.json" studio)
string(JSON active GET "${studio}" layout)
string(JSON recent GET "${studio}" recentProjects 0 name)
string(JSON autosave GET "${studio}" autosaveSeconds)
if(NOT active STREQUAL "qa" OR NOT recent STREQUAL "else" OR NOT autosave EQUAL 0)
    message(FATAL_ERROR "studio.json 에 layout = qa 와 원래 키 (최근 목록 · autosaveSeconds) 가 같이 없다:\n${studio}")
endif()

# 2. --layout 없이 — 기억한 qa, 그 배치를 되살린다
run(0 "다시 열기 (기억)" --run-command studio.save-layout --quit-after-commands)
if(NOT last MATCHES "레이아웃 'qa'" OR NOT last MATCHES "작업 공간 배치 'qa' 을 되살렸다")
    message(FATAL_ERROR "다시 열었을 때 기억한 레이아웃 qa 의 배치를 되살리지 않았다")
endif()

# 3. 기본 배치로 — 그 이름의 프리셋을 저장한다
run(0 "기본 배치로" --run-command studio.reset-layout --quit-after-commands)
if(NOT last MATCHES "레이아웃 'qa' — 기본 배치로")
    message(FATAL_ERROR "기본 배치로 되돌린 로그가 없다")
endif()
expect_dock("${layouts}/qa.guidock" "기본 배치로")

# 4. 깨진 배치 — 옆으로 옮기고 프리셋 (실패가 아니다), 저장하면 다시 GUIDOCK
file(WRITE "${layouts}/qa.guidock" "this is not a dock layout\n")
run(0 "깨진 qa.guidock" --quit-after-commands --run-command studio.save-layout)
if(NOT last MATCHES "깨졌다" OR NOT EXISTS "${layouts}/qa.guidock.broken")
    message(FATAL_ERROR "깨진 레이아웃을 옮기지 않았다")
endif()
expect_dock("${layouts}/qa.guidock" "깨진 배치 뒤 저장")

# 5. 예전 ImGui 설정 (UI-R10-04, ADR-0290) — layouts/<이름>.ini 는 .ini.old 로 옮기고 (지우지 않는다) 그 이름은 프리셋,
#    studio.json 의 "windows" 키는 지운다 (다른 키는 그대로). 한 번만 — 다음 실행은 아무 것도 옮기지 않는다
file(WRITE "${layouts}/old.ini" "[Window][편집]\nPos=123,45\nSize=390,330\nCollapsed=0\n\n")
file(READ "${OUT}/config/studio.json" studio)
string(JSON studio SET "${studio}" windows [=[["hierarchy", "console"]]=])
file(WRITE "${OUT}/config/studio.json" "${studio}")
run(0 "예전 ImGui 설정 옮기기" --layout old --quit-after-commands --run-command studio.save-layout)
if(NOT last MATCHES "예전 ImGui 배치를 [^\n]*old\\.ini\\.old 로 옮겼다" OR NOT last MATCHES "예전 키 \"windows\"[^\n]*지웠다")
    message(FATAL_ERROR "예전 ImGui 배치 · studio.json \"windows\" 를 옮기고 지웠다는 로그가 없다")
endif()
if(EXISTS "${layouts}/old.ini" OR NOT EXISTS "${layouts}/old.ini.old")
    message(FATAL_ERROR "old.ini 를 old.ini.old 로 옮기지 않았다")
endif()
expect_dock("${layouts}/old.guidock" "예전 .ini 의 이름에 저장")
file(READ "${OUT}/config/studio.json" studio)
string(JSON gone ERROR_VARIABLE gone_err GET "${studio}" windows)
string(JSON recent GET "${studio}" recentProjects 0 name)
string(JSON active GET "${studio}" layout)
if(NOT gone_err OR NOT recent STREQUAL "else" OR NOT active STREQUAL "old")
    message(FATAL_ERROR "studio.json 의 \"windows\" 만 지워야 한다 (다른 키 그대로):\n${studio}")
endif()
run(0 "옮긴 뒤 다시 열기" --quit-after-commands --run-command studio.save-layout)
if(last MATCHES "예전 ImGui 배치를" OR last MATCHES "예전 키 \"windows\"")
    message(FATAL_ERROR "옮긴 뒤에도 다시 옮겼다 (한 번만이어야 한다)")
endif()

# 6. 틀린 이름 — 인자 오류
run(2 "틀린 레이아웃 이름" --layout "../Bad" --quit-after-commands --run-command studio.save-layout)

# 7. 안전 모드 — 설정 폴더에 아무 것도 쓰지 않는다
file(REMOVE_RECURSE "${OUT}/safe")
file(MAKE_DIRECTORY "${OUT}/safe")
set(ENV{SBX_CONFIG_DIR} "${OUT}/safe")
run(0 "안전 모드" --safe-mode --layout qa --run-command studio.save-layout --quit-after-commands)
if(NOT last MATCHES "안전 모드 — 저장하지 않는다")
    message(FATAL_ERROR "안전 모드의 레이아웃 로그가 없다")
endif()
file(GLOB_RECURSE written "${OUT}/safe/*")
if(written)
    message(FATAL_ERROR "안전 모드가 설정 폴더에 썼다: ${written}")
endif()
message("studio_layout: 통과")
