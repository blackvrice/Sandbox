# GenesyraIDE 가 설치 패키지 (.sandbox/packages/inventory) 를 import 하는 스크립트를 월드 없이 검사 오류 0 으로 연다 (ADR-0218).
# samples/stash 를 저장소 그대로 (개발자가 설치해 둔 .sandbox 없이) 작업 폴더에 복사 → 빈 캐시로 sbx install → IDE 헤드리스.
# 저장소의 samples/stash 에 설치된 것에 기대면 깨끗한 checkout (CI) 에서 진단 오류 1 이 난다.
#   cmake -DIDE=<GenesyraIDE> -DSBX=<sbx> -DSAMPLES=<samples> -DOUT=<작업 폴더> -P ide_installed_package.cmake
foreach(v IDE SBX SAMPLES OUT)
    if(NOT DEFINED ${v})
        message(FATAL_ERROR "${v} 가 필요합니다")
    endif()
endforeach()
file(REMOVE_RECURSE "${OUT}")
file(MAKE_DIRECTORY "${OUT}/samples")
file(COPY "${SAMPLES}/packages" DESTINATION "${OUT}/samples" PATTERN ".sandbox" EXCLUDE)
file(COPY "${SAMPLES}/stash" DESTINATION "${OUT}/samples" PATTERN ".sandbox" EXCLUDE)
set(game "${OUT}/samples/stash")

execute_process(COMMAND "${SBX}" install "${game}" --cache-dir "${OUT}/cache"
                RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 300)
message("${out}${err}")
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "sbx install: 종료 코드 ${rc}")
endif()

execute_process(COMMAND "${IDE}" --headless --frames 30 --log-level info --project "${game}" --open content/stash/scripts/bonus.ts
                RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 120)
message("${out}${err}")
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "GenesyraIDE: 종료 코드 ${rc}")
endif()
if(NOT "${out}${err}" MATCHES "제목 \"GenesyraIDE — stash — bonus\.ts\" · 분석 1 · 진단 오류 0")
    message(FATAL_ERROR "IDE 가 설치 패키지의 import 를 오류 없이 풀지 못했다")
endif()
file(REMOVE_RECURSE "${OUT}")
