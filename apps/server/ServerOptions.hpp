#pragma once
// GenesyraServer 명령줄. 전체 목록은 docs/15-BUILD.md 7장.
// Phase 1: --help / --version / --log-level.  Phase 3: --scenario / --ticks / --seed / --realtime (헤드리스 실행).
// Phase 9: --world / --port / --bind / --max-clients / --default-role / --threads / --ticks N --exit (네트워크 서버).
// Phase 12C: --owner-key (그 열쇠로 접속한 사람이 Owner). Phase 12D: --saves (세이브 · 리플레이 폴더).
// v0.2 M2-T3: --start-game (게임 모드가 있는 프로젝트를 Lobby 에서 바로 시작 — 헤드리스 · CI).
// [계획] --autosave · --record-replay · --metrics-csv.

#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "foundation/log/Log.hpp"
#include "foundation/types/Error.hpp"
#include "network/transport/SimulatedTransport.hpp"

namespace sbx::server {

inline constexpr u16 kDefaultPort = 7777;

struct ServerOptions {
    bool showHelp = false;
    bool showVersion = false;
    bool showVersionJson = false; // --version-json — 기계가 읽는 한 줄 (APP-F-02, ADR-0265)
    std::optional<log::Level> logLevel;

    // Phase 3 헤드리스 실행: 시나리오를 돌리고 최종 해시와 시간을 출력한다
    std::optional<std::string> scenario;
    std::optional<u64> ticks; // --scenario: 진행할 틱 (없으면 시나리오 기본값). --world: --exit 와 함께 멈출 틱
    u64 seed = 1;
    bool realtime = false;   // true 면 30 Hz 로 페이싱 (기본은 최대 속도)
    std::string contentRoot; // 콘텐츠 팩 루트 (비면 빌드 때 정한 저장소의 content/)

    // Phase 9 네트워크 서버: 시나리오 이름 또는 세이브 폴더(world.json 이 있는 곳)
    std::optional<std::string> world;
    u16 port = kDefaultPort; // 0 = 아무 빈 포트 (실제 포트를 출력한다)
    std::string bind;        // 비면 모든 인터페이스
    u32 maxClients = 16;
    std::string defaultRole = "editor";
    std::string ownerKey;        // 비지 않으면 이 열쇠로 접속한 사람이 Owner (12C)
    std::string saves = "saves"; // 세이브 · 리플레이 폴더 (12D, WorldOp — <saves>/<이름>)
    bool savesGiven = false;     // --saves 를 줬다 (--world 없이 주면 오류)
    std::optional<u32> threads;  // 시뮬레이션 Worker 수 (없으면 코어 수 - 2 를 1 ~ 4)
    bool exitAtTicks = false;    // --exit: --ticks 에 도달하면 끝낸다 (CI · 벤치)
    u32 snapshotKBps = 256;      // 클라이언트당 복제 예산 KB/s (0 = 제한 없음, 08 6.3)
    // --script <파일>: 자동 플레이 스크립트 (v0.2 M6-T1, ADR-0055) — 게임이 끝나거나 maxTicks 면 결과 한 줄을 쓰고
    // 끝낸다, expect 가 다르면 종료 코드 1
    std::optional<std::string> script;
    bool crashTest = false; // --crash-test (시험 훅 — SBX_TEST_HOOKS, ADR-0216): 일부러 충돌한다 (--world 면 월드를 연 뒤 — 보고 묶음 시험, v0.5 M1-T1 · T2)
    bool startGame = false; // --start-game: 게임 세션을 바로 시작 (서버가 GameControl Start 를 넣는다, M2-T3)
    // --net-sim <글>: 보내는 쪽 지연 · 손실 흉내 (v0.8 ST-06-9 — Studio 테스트 세션, "latency=80,jitter=10,loss=0.05")
    std::optional<net::SimulatedLinkDesc> netSim;
    // --record <이름>: 첫 틱부터 세이브 폴더 (--saves · 프로젝트 worlds/) 의 <이름> 에 기록 — 끝나면 replay.sbxr (v0.8
    // M5-T3 — 자동 플레이 --script 와 함께 쓰면 그 판의 리플레이)
    std::string record;
    // 분리 실행 제어 (APP-E-03 — genesyra server start · stop, ADR-0245). --ready-file: 듣기 시작하면 {"port", "world"} 를 원자적으로 쓴다
    // (--port 0 의 실제 포트도). --stop-file: 그 파일이 생기면 Ctrl+C 처럼 깨끗이 멈추고 지운다 (창 없는 프로세스엔 신호를 보낼 수 없다 — Windows)
    std::string readyFile;
    std::string stopFile;
};

[[nodiscard]] Expected<ServerOptions> parseServerOptions(std::span<const std::string_view> args);

[[nodiscard]] std::string serverUsage();

} // namespace sbx::server
