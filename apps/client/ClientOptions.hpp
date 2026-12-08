#pragma once
// GenesyraClient 명령줄. 전체 목록(계획)은 docs/15-BUILD.md 7장.
// Phase 6: 빈 창 + 앱 상태기계. Phase 7A: --rhi-* · --vsync · --frames-in-flight. Phase 8A: --seed · --threads ·
// --content · --assets. Phase 8C: --font · --no-ui. Phase 10B: --world · --connect · --name (--direct-sim 은 지웠다).
// Phase 12C: --owner-key. Phase 12D: --saves. Phase 13A: --rhi <auto|dx12|vulkan> (14C: metal). Phase 13C: --platform.

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "foundation/log/Log.hpp"
#include "foundation/types/Error.hpp"
#include "network/transport/SimulatedTransport.hpp"
#include "platform/common/Window.hpp"
#include "render/rhi/RhiTypes.hpp"

namespace sbx::client {

struct ClientOptions {
    bool showHelp = false;
    bool showVersion = false;
    bool showVersionJson = false; // --version-json — 기계가 읽는 한 줄 (APP-F-02, ADR-0265)
    std::optional<log::Level> logLevel;

    bool console = false;   // Windows: 콘솔을 붙인다 (GUI 서브시스템 실행 파일)
    bool headless = false;  // OS 창 없이 HeadlessWindow 로 (CI·창 없는 OS)
    bool crashTest = false; // --crash-test (시험 훅 — SBX_TEST_HOOKS, ADR-0216): 충돌 처리기를 단 뒤 일부러 충돌 (보고 묶음 시험)
    bool safeMode = false;  // --safe-mode: 사용자 설정 · 키 설정 · UI 배율 · 패키지 캐시 없이 (v0.5 M1-T3)
    std::string updateFeed; // --update-feed <파일>: 릴리스 피드 (client.json updateFeed 보다 먼저 — v0.5 M1-T3)
    std::string locale;     // --locale <BCP 47>: 게임 UI 문자열 표 (client.json locale · OS 보다 먼저 — v0.7 M4-T1)
    std::optional<f32> gameUiScale; // --game-ui-scale 0.75~2: 게임 UI 배율 (client.json gameUiScale 보다 먼저 — M4-T4)
    std::optional<u64> frames;      // 이만큼 돌고 끝 (없으면 창을 닫을 때까지)
    std::optional<double> fps;      // 프레임 페이싱 Hz. 0 = 페이싱 없음. 기본: 창 60, --headless 0
    std::string inputFile;          // 기본 바인딩 위에 덮어쓸 settings/input.json
    bool logInput = false;          // 입력 이벤트를 로그로 (QA)
    u32 width = 1600;               // 논리 단위
    u32 height = 900;

    // 렌더링 (Phase 7A, docs/06-RENDERING.md 13장)
    bool noRender = false;                                          // --no-render: 창만 (Phase 6 동작)
    rhi::BackendType rhi = rhi::BackendType::Auto;                  // --rhi: 이 빌드에 든 백엔드 (13A, ADR-0032)
    platform::WindowSystem platform = platform::WindowSystem::Auto; // --platform auto|x11|wayland (13C, Linux)
    bool rhiDebug = false;  // --rhi-debug: D3D12 Debug Layer · Vulkan Validation 레이어
    bool rhiGbv = false;    // --rhi-gbv: GPU-Based Validation (Debug Layer 포함)
    bool rhiWarp = false;   // --rhi-warp: 소프트웨어 디바이스
    bool rhiFl11 = false;   // --rhi-fl11: FL 11_0 어댑터도 허용 (오래된 GPU · Wine 시험)
    bool vsync = true;      // --vsync on|off
    u32 framesInFlight = 2; // --frames-in-flight 2|3

    // 월드 (Phase 10B — 8A 의 --direct-sim 을 대신한다)
    std::optional<std::string> world;   // --world <시나리오|세이브 폴더>: 같은 프로세스의 서버(LocalServerHost)
    std::optional<std::string> connect; // --connect host:port: 원격 GenesyraServer
    std::string name = "player";        // --name: 접속 이름
    std::string ownerKey;               // --owner-key: 서버 열쇠와 같으면 owner (12C, --connect 만)
    std::optional<std::string> saves;   // --saves: 싱글플레이 세이브 · 리플레이 폴더 (12D, 기본 saves)
    // --script <파일>: 자동 플레이 (v0.2 M6-T1 — 로컬 서버가 스크립트로 돈다. 헤드리스면 게임이 끝날 때 결과 한 줄을
    // 쓰고 끝)
    std::optional<std::string> script;
    // Studio 홈의 "새 프로젝트" 명령을 시작하자마자 (v0.8 M6-T1 — 헤드리스 시험 studio_new_project · 자동화):
    // --new-project <폴더> --game-id <id> [--template <id> (기본 empty)] [--project-name <이름>]. 만들고 그 프로젝트로
    // 들어간다
    std::optional<std::string> newProject;
    std::string newGameId;
    std::string newTemplate = "empty";
    std::string newName;
    // 들어간 뒤 명령 표의 명령을 차례로 (v0.8 M6-T3 — 헤드리스 시험 studio_build · 자동화): --run-command <id> (여러
    // 번),
    // --quit-after-commands 면 명령 (비동기 빌드 포함) 이 끝나면 끝낸다 — 실패한 명령 · 빌드가 있으면 종료 코드 1
    std::vector<std::string> runCommands;
    bool quitAfterCommands = false;
    // 자동 저장 · 크래시 복구 (v0.8 M6-T7): --autosave-seconds <s> (0 = 주기 저장 끔, 기본 180), --recover = 복구
    // 제안을 바로 받아들인다 (헤드리스 시험 studio_recovery · 자동화)
    std::optional<f64> autosaveSeconds;
    bool recover = false;
    u32 abortAfterAutosaves = 0; // 시험 훅 (SBX_TEST_HOOKS, ADR-0216): n 번째 자동 저장 뒤 정리 없이 끝낸다 (studio_recovery)
    // 레이아웃 (v0.8 M6-T6): --layout <이름> = 이 레이아웃으로 시작하고 지금 것으로 기억한다 (studio.json — 안전 모드면
    // 이 실행만). 이름 [a-z0-9_-] 1 ~ 32
    std::string layout;
    // 리플레이 뷰어 (v0.8 M5-T1 — 20 4장): --replay <기록 폴더> (start/ + replay.sbxr). 옵션을 읽을 때 월드로 바꾼다:
    // 폴더가 <프로젝트>/worlds/<이름> 이면 --world <프로젝트>, 아니면 --world <폴더>/start · --saves <폴더의 부모>.
    // 들어가면 그 이름을 재생한다 (WorldOp Play — 서버가 콘텐츠 해시 · 시작 세이브를 확인한다)
    std::string replayName;
    std::optional<u64> replaySeek; // --replay-seek <call> (v0.8 M5-T2 — --replay 와 함께)
    // 기록 (v0.8 M5-T3): --record <이름> = 첫 틱부터 <세이브 폴더>/<이름> 에 기록 (--world — 로컬 서버, 끝내면
    // replay.sbxr),
    // --report-on-exit = 끝낼 때 보고 묶음 (로그 + 기록이 있으면 replay/) 을 만든다 (버그 보고 · 자동 플레이)
    std::string record;
    // Player 모드 (v0.8 NG-03 — ADR-0121): --play <패키지> (또는 .sbpkg 경로 하나만 — 파일 연결 · 더블클릭) = 그 게임을
    // 받는 사람으로 연다 (편집 · 개발 창 없음), --player = 최근 게임 화면. 열지 못하면 오류 화면 (헤드리스면 종료 코드
    // 2)
    bool player = false;
    // 제작 옵션 (IDE-P14-01, ADR-0242) — 받은 차례로. GenesyraClient (게임) 는 이것이 있으면 거절하고 GenesyraStudio 로 안내한다
    std::vector<std::string> studioOnly;
    bool reportOnExit = false;
    // --net-sim <글>: --connect 의 보내는 쪽 지연 · 손실 흉내 (v0.8 ST-06-9 — Studio 테스트 세션)
    std::optional<net::SimulatedLinkDesc> netSim;
    // Studio 테스트 세션 (v0.8 ST-06-9 — "테스트" 창 · studio.test-start 의 처음 값): --test-clients <1~4> (기본 2),
    // --test-net-sim <글> (지연 · 흔들림 · 손실 — kbps 는 받지 않는다), --test-headless-frames <n> (> 0 = 클라이언트를
    // 헤드리스로 n 프레임 · 서버도 스스로 끝 — 자동 시험), --test-port <p> (기본 7790)
    u32 testClients = 2;
    std::optional<net::SimulatedLinkDesc> testNetSim;
    u32 testHeadlessFrames = 0;
    u16 testPort = 7790;
    u64 seed = 1;                  // --seed (--world)
    std::optional<u32> simThreads; // --threads: 로컬 서버의 시뮬레이션 Worker 수 (없으면 코어 수로 정한다)
    std::string contentRoot;       // --content (비면 빌드 때 정한 저장소의 content/)
    std::string assetRoot;         // --assets (비면 저장소의 assets/)

    // UI (Phase 8C)
    std::string font;     // --font <ttf|ttc>: ImGui 폰트 (비면 OS 한글 폰트 → 내장)
    bool noUi = false;    // --no-ui: ImGui 패널 없이
    // --ui imgui|graphicsui (UI-R1, ADR-0174): Studio 의 UI. 기본 graphicsui (ADR-0284) — 홈 · 프로젝트 안 작업 공간 (ADR-0179),
    // imgui = 기존 ImGui 홈 · 셸 (UI-R10 까지 남는다). --no-ui 면 어느 쪽이든 UI 없이
    bool graphicsUi = true;
    bool noAudio = false; // --no-audio: 소리 장치를 열지 않는다 (Null — v0.11 NG-17)
};

[[nodiscard]] Expected<ClientOptions> parseClientOptions(std::span<const std::string_view> args);

[[nodiscard]] std::string clientUsage(std::string_view app = "GenesyraClient"); // app = 실행 파일 이름 (GenesyraStudio — ADR-0241)

// 싱글플레이(--world)의 세이브 폴더 · Ctrl+S 기본 이름 (v0.2 M1-T5, ADR-0044). --saves 가 있으면 그것, 게임 프로젝트면
// <프로젝트>/worlds 와 시작 월드 이름(entryWorld 가 worlds/<이름> 일 때), 아니면 saves · quicksave
struct WorldSaveDefaults {
    std::filesystem::path savesRoot = "saves";
    std::string saveName = "quicksave";
};
[[nodiscard]] WorldSaveDefaults worldSaveDefaults(const ClientOptions& options);

} // namespace sbx::client
