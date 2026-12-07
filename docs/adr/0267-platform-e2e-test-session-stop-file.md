# ADR-0267. 플랫폼 통합 시나리오 platform_e2e · 테스트 세션의 프로젝트 content/ · 멈춤 파일 · Hub `--launch-append`

- 상태: **Accepted** · 날짜: 2026-12-07
- 관련: [ADR-0115](0115-studio-test-session-processes-net-sim.md) (Studio 테스트 세션), [ADR-0264](0264-per-program-release-bundles.md) (프로그램별 묶음),
  [ADR-0246](0246-sandbox-hub-launcher.md) (Hub 띄우기), [ADR-0245](0245-sandbox-platform-cli.md) (`sandbox server start · stop` — 멈춤 파일),
  [PLATFORM_TEST_MATRIX](../platform-apps/PLATFORM_TEST_MATRIX.md) (APP-G-01)

## 맥락

APP-G-01 은 요청 18 장의 시나리오를 프로그램을 따로 설치한 모양에서 확인하라고 한다. 시험은 프로그램마다 있었지만 (studio_test_session ·
ide_headless_* · sandbox_cli · hub_headless_actions · release_components), 묶음을 합친 새 설치 · 처음 쓰는 사람의 빈 사용자 폴더에서 한 프로젝트를
따라 프로그램들이 이어지는지는 없었다. 손으로 그 흐름을 돌리자 두 결함이 드러났다:

1. Studio 테스트 세션의 클라이언트가 **프로젝트 팩 게임에 접속하지 못한다** — 게임 프로젝트의 팩은 그 프로젝트의 content/ 에 있는데 (ADR-0041)
   클라이언트는 엔진 content/ 만 본다 ("팩 'ttt' 을 찾을 수 없다"). studio_test_session 은 엔진 팩 (`--from ecosystem_small`) 프로젝트라 몰랐다.
2. 자동 시험 (`--test-headless-frames`) 의 서버는 `--ticks F/2+300 --exit` 로 끝났다 — **차례 게임은 틱이 가지 않아** 서버가 끝나지 않고 Studio 가
   영원히 기다린다.

Hub 는 헤드리스에서 띄우기를 로그에만 남겨 (시험이 창을 띄우지 않게) "Hub 를 닫아도 띄운 프로그램이 돈다" 를 자동으로 볼 수 없었다.

## 결정

1. **테스트 세션 클라이언트에 `--content <프로젝트>/content`** — 그 폴더가 있으면 (planTestSession). 서버가 알리는 팩을 거기서 읽는다.
2. **자동 시험의 서버는 멈춤 파일로 끝낸다** — 서버 인자 `--stop-file <로그 폴더>/server.stop` (sandbox server stop 과 같은 길). TestService::poll 이
   클라이언트가 모두 끝난 것을 보면 그 파일을 쓴다 (못 쓰면 강제로 끝낸다). start 가 앞 세션이 남긴 파일을 지운다. 틱 수 (`--ticks --exit`) 는 쓰지
   않는다. 사람이 쓰는 세션 (headlessFrames 0) 은 그대로 — 사람이 끝낸다.
3. **Hub `--launch-append "<인자 …>"`** (시험 — `--headless` 와만): 헤드리스의 행동이 프로그램을 실제로 따로 띄운다 (spawnDetached), 명령 끝에 그
   인자들 (빈칸으로 나눔 — 띄운 프로그램도 `--headless` 로). 창 모드의 띄우기는 바뀌지 않는다.
4. **CTest `platform_e2e`** (tests/project/platform_e2e.cmake): 묶음 여섯 (hub · client · server · studio · ide · sdk) 을 한 곳에 → 사용자 폴더
   (APPDATA · LOCALAPPDATA · HOME · XDG_* · TMP) 를 빈 새 폴더로, SBX_CONFIG_DIR · SBX_CACHE_DIR · SBX_REPORTS_DIR 를 지운다 → sandbox version
   (호환 7) → create (board 템플릿 — 스크립트 게임) · validate · test → Studio 열기 · 테스트 세션 (Server + Client 2) → IDE (진단 오류 0) → package ·
   validate → sandbox server start <패키지> · Client 접속 (InWorld) · stop → Client `--play` (player.json) → Hub 읽기 (프로그램 7 · 게임 1, 호환) ·
   "플레이" 를 `--launch-append "--headless --frames 30 --report-on-exit"` 로 → Hub 가 먼저 끝나고 띄운 Client 의 보고 묶음이 생긴다. 끝에 프로젝트
   폴더와 설치 폴더가 바이트 그대로인지.

## 결과

- 얻는 것: APP-G-01 — PLATFORM_TEST_MATRIX 의 모든 줄이 ✅ 이거나 사유가 있다. Studio 테스트 세션이 프로젝트 팩 게임 · 차례 게임에서 돈다.
- 동작 변경: 자동 테스트 세션의 서버는 클라이언트가 모두 끝난 뒤 끝난다 (전에는 틱 수 — 틱이 가는 게임에서는 클라이언트보다 먼저 끝날 수도 있었다).
- 남은 것: 패키지만 가진 플레이어가 그 게임의 서버에 접속하려면 지금은 `--content <프로젝트>/content` 가 필요하다 (Client / Server 패키지 —
  APP-C-04). 실제 창 · Linux · macOS 는 미검증 (G-03).
