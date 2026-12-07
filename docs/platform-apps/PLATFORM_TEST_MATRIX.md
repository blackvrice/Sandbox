# 플랫폼 시험 표 (요청 18 장 — APP-A-05 · G-01)

> 상태: ✅ 자동 시험 통과 (이 저장소 · Windows MSVC), ◐ 일부 · 수동 QA 남음, ❌ 시험 없음 / 기능 없음. **실행 파일이 생겼다는 것만으로 ✅ 가 아니다.**
> 운영체제: W = Windows (이 작업에서 실행), L · M = Linux · macOS (CI 잡 — 이 리팩토링의 변경은 뒤에 확인, IDE-P12-01). 2026-12-02.

| 시나리오 | 상태 | 시험 · 근거 | 미검증 |
|----------|------|-------------|--------|
| Hub 없이 Client 실행 | ✅ W | CTest client_headless_smoke · client_local_world_headless · player_mode | 실제 창 (MANUAL-QA) |
| Hub 없이 Studio 실행 | ✅ W | studio_headless_smoke · studio_* (ADR-0241) | 실제 창 |
| Hub 없이 IDE 실행 | ✅ W | ide_headless_* (11) | 실제 창 |
| GPU 없는 환경에서 Server | ✅ W | 헤드리스 서버 CTest (net_* · server_*) · 링크 금지 규칙 · 서버 전용 구성 (GUI 스택 없음 — arch_headless_configure, ADR-0244) 빌드 · 실행 | CI server-only 잡 (Linux — 리팩토링 뒤) · 물리 GPU 없는 기계 |
| GUI 없이 CLI | ✅ W | project_* · sbx 시험 (헤드리스) · sandbox_cli (create · validate · package · publish 서비스 없음 · 분리 서버 start / list / stop) · 서버 전용 구성에도 sandbox (ADR-0244 · 0245) | open · run 의 실제 창 (--dry-run 만 자동) |
| Hub 에서 각 프로그램 실행 · Hub 종료 후 정상 | ◐ W | unit_hub (띄우기 인자 = sandbox open · run · 거절) · hub_headless_actions (실제 실행 파일 — Studio · IDE · Client 명령, 설정 파일 그대로) · release_bundle (묶음의 Hub 가 옆 프로그램을 찾는다). 띄우기 = spawnDetached (ADR-0246) | 실제 창에서 띄우고 Hub 를 닫기 (자동 시험은 헤드리스 — 명령만) · G-01 |
| Studio → IDE 파일 · 위치 | ◐ W | unit_editor "ide link" · unit_ide "ide link" (우편함) | 두 프로그램 실제 창 (IDE-P10-01) |
| Studio · IDE 동시 프로젝트 접근 | ◐ | IDE 바깥 변경 (ADR-0232) · DocumentService 해시 | Studio 쪽 살피기 (APP-D-04) |
| Studio 에서 독립 Client · 로컬 Server · 다중 Client | ✅ W | studio_test_session (서버 + 클라이언트 2 — 프로세스) | 창 QA · (UDP 시작 경쟁 고침은 다른 가지 05f831f) |
| IDE 에서 Client · Server 디버깅 | ◐ | 기록 재생 디버거 (IDE · Studio — ADR-0223). 라이브 ❌ | APP-D-06 |
| Client · Server 게임 패키지 생성 | ◐ | 공통 .sbpkg ✅ (project_* · studio_build), 나눈 패키지 ❌ | APP-C-04 |
| 기존 게임 프로젝트 정상 실행 | ✅ W | sample_* (samples/ 전부) · ng18_board_flow · tech_alpha_e2e | — |
| 프로그램별 독립 빌드 | ✅ W | 서버 · 도구 전용 구성 (arch_headless_configure — ADR-0244) · 게임만 구성 — Client · Server · 도구, 편집기 · Studio · IDE · Hub 화면 없이 (arch_game_only_configure · arch_studio_off_needs_tests_off, 로컬 /WX 빌드 · 실행 — ADR-0266) · `SBX_BUILD_IDE` · `SBX_BUILD_HUB` 로 하나씩. 실행 파일의 링크 목록은 sbx_forbid_link 가 지킨다 | Client · Studio · IDE · Hub 는 GUI 스택 (창 · 렌더 · GraphicsUI · ImGui) 을 같이 쓴다 — 그 이상 나누지 않는다. CI 에 게임만 빌드 잡 없음. L · M (IDE-P12-01) |
| 프로그램별 독립 설치 | ◐ W | 프로그램별 묶음 ✅ (release_components — 묶음마다 정확한 실행 파일 · 데이터 · 묶음 안에서 실행 · 합치기, ADR-0264) | 설치 프로그램 · 업데이트 (APP-F-03) |
| 잘못된 패키지 · 버전 호환 오류 | ✅ W | 패키지 검증 시험 · 프로토콜 판 · 바이트코드 판 거절 (unit_core · unit_network · unit_script) · 섞인 설치의 형식 판 검사 ✅ (version_compat — 프로토콜이 다른 서버 → sandbox version 종료 1 · Hub 경고, unit_tools, ADR-0265) | — |
| 플랫폼별 CI | ◐ | CI 다섯 잡 (M1-T4) — 이 리팩토링 변경은 L · M 미확인 | IDE-P12-01 |
| 게임 런타임 성능 회귀 (1080p Medium 평균 60 · 1% Low 50 FPS) | ◐ | sbx_bench · 14-PERFORMANCE 기준선. 실제 GPU · 1080p 측정은 수동 | APP-G-02 (물리 GPU 측정은 미검증으로 적는다) |

## 기준선 (APP-A-05 — 2026-12-02, 커밋 3fd2c65, Windows MSVC Debug)

- 전체 CTest 118 (project_doctor 제외 — 오래 걸림): 117 통과 + ng18_board_flow (고친 뒤 통과). APP-C-03 뒤 119 (arch_headless_configure 더함 — 118 통과 · studio_gui_smoke 는 창 없는 실행에서 건너뜀) — 이 숫자보다 떨어지면 회귀. APP-E-01 뒤 125 (unit_hub · hub_version · hub_rejects_unknown_option · hub_headless · hub_headless_actions 더함).
- 시험 실행 파일 SandboxTests 의 스위트 (ide · editor · client · script …) 는 위 CTest 에 포함.
- 성능 기준선은 [14-PERFORMANCE](../14-PERFORMANCE.md) 의 sbx_bench 표 (Release) — 분리 작업이 시뮬레이션 · 렌더 코드를 옮기면 같은 벤치로 다시 잰다.
