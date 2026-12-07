#pragma once
// GenesyraClient 의 월드 = 서버의 복제본 (Phase 10B, docs/08-NETWORK.md 4 · 6.4 · 9장, docs/16-ROADMAP.md 10.5,
// ADR-0026). --direct-sim(클라이언트가 Core 를 직접 돌리는 임시 경로, ADR-0020 · 0021)을 대신한다.
//
//   Local   --world <시나리오|세이브 폴더>: 같은 프로세스의 LocalServerHost(ServerHost + Loopback)에 접속한다.
//           창 실행은 서버가 자기 스레드(Simulation · Net IO)에서 돈다. 헤드리스 · 시험은 inlineServer — update(dt) 가
//           그 자리에서 서버를 돌린다 (같은 dt 열이면 같은 결과).
//   Remote  --connect host:port: ENet 으로 GenesyraServer 에 접속한다. 콘텐츠가 다르다고 거절되면 서버가 알려 준 팩을
//           --content 루트에서 읽어 한 번 다시 접속한다 (sbx_net_probe 와 같은 규칙). 네트워크가 끊기면(시간 초과)
//           같은 세션 토큰으로 2 초마다 다시 접속한다 (60 초까지, 11.4) — 그동안 옛 복제본을 그린다.
//
// 둘 다 같은 길: ClientSession 이 Snapshot 을 ClientWorld 에 적용하고, 프레임마다 InterpolationClock 의 renderTick 으로
// SpriteExtraction 이 그릴 거리를 만든다. 일시정지 · 한 틱 · 속도는 서버로 가는 명령 (역할이 모자라면 거절 — 상태 줄과
// 네트워크 패널에 보인다). 선택은 netId 로, 선택한 개체의 서버 전용 상태는 Inspect 로 받는다.
// Phase 12A: 편집 통로 — 툴 명령을 서버로 보내고 결과를 돌려주며, EditPreview 를 그릴 때 더한다 (ADR-0028). 에디터의
// IEditorHost 는 Studio 가 붙인다 (apps/client/studio/EditChannel — 세션은 에디터를 모른다, APP-B-01 · ADR-0247).
// 12B: 컴포넌트 값 = 복제 월드의 EditorVisible 값 + 선택 상세(Inspect)의 서버 전용 값, 개체 목록, 그린 위치 (ADR-0029).
// 12C: 접속자 표 · 역할 바꾸기 요청, 역할 → EditPermissions, 서버가 보낸 월드 오버레이를 팩 콘텐츠에 얹은 DB 를
// content() 로 (오버레이가 바뀔 때마다 다시 — 검증에 실패하면 팩 그대로 쓰고 경고), --owner-key (ADR-0030).
// 12D: "월드" 패널의 세이브 · 로드 · 리플레이 요청 (접속하면 목록을 한 번, 받아들여진 결과마다 다시), 서버 월드가
// 바뀌면 (WorldChanged) 새 복제 월드로 — 선택 · 기다리던 명령을 비우고 worldGeneration 이 올라 에디터도 기록을 비운다.
// 재생 중 일시정지 · 한 틱 · 속도는 재생을 다룬다 (서버 통계의 재생 상태로 판단). 로컬 서버의 세이브 폴더 = savesRoot
// (ADR-0031).
// v0.3 M5-T3: 콘텐츠 (오버레이 포함) 에 client 시스템이 있으면 ClientScriptSystems 를 두고, update 마다 스냅숏을 적용한
// 뒤 복제 월드로 onUpdate 를 돌린다 — 표시는 scriptOverlay() (ADR-0067). 콘텐츠의 바이트코드가 바뀌면 다시 만든다.
// v0.10 RT-06-7 (ADR-0140): 스크립트 세션 = 복제 월드 하나 — 첫 스냅숏이 적용된 프레임에 onStart, 복제 월드가 바뀌면
// (다시 접속 · 서버 월드 바뀜) · 콘텐츠가 바뀌면 · 접속이 끝나면 (끊김 · 세션을 없앰) onStop.
// v0.3 M5-T4: scriptProfile() = 서버가 보낸 스크립트 시스템 표 (ServerStats — 프로토콜 14) + client 시스템의 최근 1 초
// (진단 시계로 잰 시간 — ADR-0068).
//
// 한 스레드(Main)에서 쓴다.

#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "apps/client/WorldSession.hpp"
#include "apps/client/presentation/PackSounds.hpp"
#include "apps/client/presentation/SpriteExtraction.hpp"
#include "core/command/EditChannel.hpp"
#include "core/ecs/ComponentCatalog.hpp"
#include "core/scenarios/PlayScript.hpp"
#include "core/script/ClientScriptSystems.hpp"
#include "network/client/ClientSession.hpp"
#include "network/client/InterpolationClock.hpp"
#include "network/server/LocalServerHost.hpp"

namespace sbx::client {

enum class NetworkSessionMode : u8 { Local = 0, Remote };

struct NetworkSessionDesc {
    NetworkSessionMode mode = NetworkSessionMode::Local;
    std::string world;   // Local: 시나리오 이름 · 세이브 폴더
    std::string connect; // Remote: host[:port] (기본 포트 7777)
    std::string displayName = "player";
    std::filesystem::path contentRoot;
    std::filesystem::path packageCache; // Local: .sbpkg 를 풀 곳 (비면 기본 — v0.5 M1-T3)
    u64 seed = 1;
    u32 workers = 0;           // Local: 시뮬레이션 Job Worker 수
    bool inlineServer = false; // Local: update(dt) 안에서 서버를 돌린다 (헤드리스 · 시험)
    f64 connectTimeoutSeconds = 10;
    std::string ownerKey;            // Remote: 서버 --owner-key 와 같으면 Owner (12C)
    std::filesystem::path savesRoot; // Local: 세이브 · 리플레이 폴더 (12D, --saves). 비면 저장 · 불러오기를 서버가 거절
    std::string recordName;          // Local: 첫 틱부터 기록 (v0.8 M5-T3 — --record <이름>, 끝내면 replay.sbxr)
    std::optional<scenario::PlayScript> script; // Local: 자동 플레이 (v0.2 M6-T1 — --script)
    // Local: 팩의 presentation/materials.json · 프로젝트 에셋의 스프라이트를 요청할 곳 (v0.6 M6-T9). nullptr 이면 색만
    // (헤드리스)
    render::AssetManager* assets = nullptr;
    platform::IAudioBackend* audio =
        nullptr; // 팩 sounds.json 을 올리고 client.playSound 를 재생 (v0.11 NG-17 — 없으면 세기만)
    // Remote: Transport 를 만든다 (없으면 ENet). 시험은 Loopback 을 넣는다
    std::function<Expected<std::unique_ptr<net::INetworkTransport>>()> transportFactory;
};

class NetworkSession final : public IWorldSession {
public:
    static Expected<std::unique_ptr<NetworkSession>> create(const NetworkSessionDesc& desc,
                                                            render::MaterialLibrary& materials);
    ~NetworkSession() override; // 접속을 끊고 (로컬이면) 서버를 멈춘다

    NetworkSession(const NetworkSession&) = delete;
    NetworkSession& operator=(const NetworkSession&) = delete;
    NetworkSession(NetworkSession&&) = delete;
    NetworkSession& operator=(NetworkSession&&) = delete;

    void update(f64 dtSeconds) override;
    [[nodiscard]] bool ready() const override;
    [[nodiscard]] std::optional<std::string> failure() const override { return m_failure; }
    void extract(render::RenderWorld& out) override;
    [[nodiscard]] render::WorldRect bounds() const override;
    void setView(render::WorldRect visible) override { m_view = visible; }
    void togglePause() override;
    void stepOnce() override;
    void changeSpeed(int dir) override;
    [[nodiscard]] std::string status() const override;
    void selectAt(Vec2 world, bool additive) override;
    void selectBox(render::WorldRect area, bool additive) override;
    void clearSelection() override;
    void setDetailOverlay(bool on) override { m_detailOverlay = on; }
    [[nodiscard]] std::string selectionStatus() const override;
    [[nodiscard]] WorldInfo info() const override;
    bool reloadPackMaterials() override;

    // ---- 편집 통로 (12A · 12B · 12C — Studio 의 EditChannel 이 editor::IEditorHost 로 잇는다) ----
    // 편집 명령을 보낸다 (sequence, 0 = 보내지 못함). 결과는 takeOutcomes 로 (도착 순서, 가져가면 비운다)
    u32 submit(cmd::CommandPayload payload);
    [[nodiscard]] std::vector<edit::CommandOutcome> takeOutcomes();
    // 접속 전이면 null. 서버 오버레이까지 적용한 콘텐츠 (12C)
    [[nodiscard]] const content::ContentDatabase* content() const;
    [[nodiscard]] const world::WorldGrid* grid() const;
    // 그린 개체 고르기 (그린 위치 · 크기 — preview 포함). pickBox 는 netId 오름차순
    [[nodiscard]] std::optional<NetEntityId> pickAt(Vec2 world) const;
    [[nodiscard]] std::vector<NetEntityId> pickBox(render::WorldRect area) const;
    [[nodiscard]] std::span<const NetEntityId> selection() const { return m_selection; }
    void setSelection(std::vector<NetEntityId> ids);
    // 이번 프레임부터 그릴 때 더할 위치 (빈 목록 = 없음)
    void setPreview(std::span<const edit::PreviewOffset> offsets);
    [[nodiscard]] u64 snapshotsApplied() const { return m_seenSnapshots; }
    // 서버의 표시 digest 가 내 것과 다르다 (v0.6 NG-14 — 접속은 됐다, 그림 · 머티리얼이 다를 수 있다)
    [[nodiscard]] bool presentationMismatch() const noexcept { return m_presentationMismatch; }
    // 복제 월드가 있으면 그 월드의 카탈로그 (팩 스크립트 컴포넌트 포함 — ADR-0059 6), 없으면 엔진 카탈로그
    [[nodiscard]] const ecs::ComponentCatalog* catalog() const;
    // EditorVisible 컴포넌트 (stableId 오름차순 — 복제 값 + 선택 상세의 서버 전용 값). 모르는 개체면 빈 목록
    [[nodiscard]] std::vector<edit::ComponentState> components(NetEntityId id) const;
    void listEntities(std::vector<edit::EntityRow>& out) const; // 복제 월드의 개체, netId 오름차순
    // 로컬 서버의 세이브 폴더 (그 이름의 월드). 원격 · 세이브 폴더 없음이면 없다
    [[nodiscard]] std::optional<std::filesystem::path> savedWorldFolder(std::string_view name) const;
    [[nodiscard]] std::optional<Vec2> positionOf(NetEntityId id) const;
    [[nodiscard]] edit::EditPermissions permissions() const;
    // ---- 12C: 접속자 ----
    [[nodiscard]] std::optional<PlayersInfo> players() const override;
    void requestRole(u16 clientId, u8 role) override;
    // ---- 12D: 세이브 · 로드 · 리플레이 ----
    [[nodiscard]] std::optional<WorldOpsInfo> worldOps() const override;
    void worldOp(WorldOp op, std::string name, u64 target = 0) override;
    [[nodiscard]] std::vector<WorldOpOutcome> takeWorldOpOutcomes() override;
    // 서버 월드가 바뀐 횟수 (WorldChanged.generation) · content() 의 판 번호 (UI-R9-03)
    [[nodiscard]] u32 worldGeneration() const { return m_session ? m_session->generation() : 0; }
    [[nodiscard]] u64 contentRevision() const { return m_contentRevision; }
    // ---- v0.2 M2-T3: 게임 진행 ----
    [[nodiscard]] std::optional<GameInfo> game() const override;
    [[nodiscard]] std::optional<CameraStart> cameraStart() const override;
    void gameCommand(GameCommand c) override;
    // ---- v0.2 M3-T1: 플레이어 행동 ----
    [[nodiscard]] std::optional<ActionsInfo> playerActions() const override;
    void playerAction(std::string id, Vec2 world) override;
    [[nodiscard]] std::optional<GameUiInfo> gameUi() const override;
    void playerSignal(std::string id, i32 value) override;
    [[nodiscard]] const ui::IUiDataSource* uiData() const override { return &m_uiData; }
    [[nodiscard]] std::optional<Vec2> uiActionPoint() const override;
    // var 바인딩 값 (v0.7 M3-T4 — client 스크립트 ctx.ui.set 이 쓴다 · 시험). 키 256 개까지 (넘으면 버린다)
    void setUiVar(std::string key, ui::UiScalar value) override;
    [[nodiscard]] std::vector<std::pair<std::string, bool>> takeUiShows() override;
    void setUiStrings(const ui::StringTable* strings) override { m_uiStrings = strings; }
    // ---- v0.3 M5-T3: 클라이언트 스크립트 ----
    [[nodiscard]] std::optional<ScriptOverlayInfo> scriptOverlay() const override;
    [[nodiscard]] std::optional<ScriptProfileInfo> scriptProfile() const override;
    void setScriptInput(const script::ClientScriptInput& input) override { m_scriptInput = input; }
    [[nodiscard]] std::vector<std::string> takeScriptSounds() override { return std::exchange(m_scriptSounds, {}); }
    // client 스크립트가 보낸 신호 (PlayerSignal 명령 — 처음부터 센 수, 시험 · 진단)
    [[nodiscard]] u64 scriptSignalsSent() const noexcept { return m_scriptSignalsSent; }
    static constexpr f64 kClientProfileWindow = 1.0; // client 시스템 프로파일의 창 (실제 초)
    [[nodiscard]] const script::ClientScriptSystems* clientScripts() const noexcept { return m_clientScripts.get(); }
    // 서버가 리플레이를 재생 중이다 (마지막 통계 기준)
    [[nodiscard]] bool playingReplay() const noexcept;
    // 오버레이를 적용하지 못했으면 그 이유 (시험 · 패널)
    [[nodiscard]] const std::string& overlayError() const noexcept { return m_overlayError; }

    // 시험 · 끝 요약
    [[nodiscard]] const std::string& name() const noexcept { return m_name; }
    [[nodiscard]] const net::ClientWorld* clientWorld() const noexcept;
    [[nodiscard]] net::ClientSession* session() noexcept { return m_session.get(); }
    [[nodiscard]] net::LocalServerHost* localServer() noexcept { return m_local.get(); }
    bool requestRecoverySave(const std::filesystem::path& dir) override; // v0.8 M6-T7
    [[nodiscard]] std::vector<RecoverySave> takeRecoverySaves() override;
    [[nodiscard]] const WorldSnapshot& lastSnapshot() const noexcept { return m_snapshot; }
    [[nodiscard]] f64 renderTick() const { return m_snapshot.renderTick; }
    [[nodiscard]] u64 serverTick() const;
    [[nodiscard]] bool paused() const noexcept;
    [[nodiscard]] f32 speed() const noexcept;
    [[nodiscard]] u64 commandsRejected() const noexcept { return m_commandsRejected; }
    [[nodiscard]] f64 applyMs() const noexcept { return m_applyMs; }

    static constexpr f32 kSpeeds[] = {0.25f, 0.5f, 1.f, 2.f, 4.f, 8.f};
    static constexpr f64 kSubscribeInterval = 0.5; // 관심 영역은 바뀌어도 초당 2 번까지 (08 8장)
    static constexpr f64 kReconnectSeconds = 60;   // 이만큼 다시 접속하지 못하면 실패 (서버 토큰도 60 초)
    static constexpr f64 kRetryInterval = 2;
    [[nodiscard]] u32 reconnects() const noexcept { return m_reconnects; }
    [[nodiscard]] bool reconnecting() const noexcept { return m_lostAt >= 0; }
    // 보이는 사각형 → 관심 청크 사각형 (1 청크 여유, 월드 경계로 자른다 — 항상 올바른 사각형)
    [[nodiscard]] static net::Subscribe interestFor(render::WorldRect visible, const net::WorldMeta& world);

private:
    NetworkSession(const NetworkSessionDesc& desc, render::MaterialLibrary& materials);
    [[nodiscard]] Expected<void> connect();
    [[nodiscard]] Expected<std::unique_ptr<net::INetworkTransport>> makeTransport() const;
    [[nodiscard]] net::ClientSessionDesc sessionDesc(const content::ContentDatabase& content) const;
    void updateReconnect();
    void handleRejected();
    u32 send(cmd::CommandPayload payload); // sequence (0 = 보내지 못함)
    void selectionChanged();
    void applyPreview(); // 스냅숏의 그릴 위치에 EditPreview 를 더한다 (고르기 · 외곽선도 옮긴 자리로)
    void refreshOverlay(const net::ClientWorld& world); // 서버 오버레이가 바뀌었으면 콘텐츠를 다시 만든다 (12C)
    void updateWorldOps();                              // 12D: 목록 요청 · 결과
    void updateClientScripts(const net::ClientWorld& world, f64 dtSeconds); // v0.3 M5-T3
    // 스크립트 세션 끝 (v0.10 RT-06-7) — world 가 지금 복제 월드면 그것을, 아니면 월드 없이 onStop. 내보낸 UI 값도 적용
    void stopClientScripts(const net::ClientWorld* world);
    void drainClientScriptOutputs();                   // 신호 · UI · 소리 (run · stop 뒤)
    [[nodiscard]] bool controlPaused() const noexcept; // 일시정지 단추가 볼 값 (재생 중이면 재생의 멈춤)
    [[nodiscard]] f32 controlSpeed() const noexcept;

    NetworkSessionDesc m_desc;
    std::string m_name;
    // 선언 순서 = 소멸 역순: 세션(복제 월드) → Transport → 로컬 서버 → 콘텐츠 → 카탈로그
    std::unique_ptr<ecs::ComponentCatalog> m_catalog;
    std::unique_ptr<content::ContentDatabase> m_ownContent; // Remote (Local 은 서버의 것을 같이 읽는다)
    std::unique_ptr<net::LocalServerHost> m_local;
    std::unique_ptr<net::INetworkTransport> m_ownTransport; // Remote
    std::unique_ptr<net::ClientSession> m_session;
    // 다시 접속 (11.4): 끊긴 뒤 kRetryInterval 마다 같은 토큰으로. 새 연결이 그릴 수 있게 되면 바꿔 낀다
    std::unique_ptr<net::INetworkTransport> m_retryTransport;
    std::unique_ptr<net::ClientSession> m_retry;
    f64 m_lostAt = -1; // 끊긴 시각 (다시 접속 중이면 ≥ 0)
    f64 m_nextRetryAt = 0;
    u32 m_reconnects = 0;
    net::Endpoint m_target;
    bool m_retriedContent = false;
    // 표시 digest (v0.6 NG-14): 내 것 · 견준 세션 · 결과
    u64 m_myPresentationDigest = 0;
    const void* m_presentationCheckedFor = nullptr;
    bool m_presentationMismatch = false;
    std::optional<std::string> m_failure;

    render::MaterialLibrary& m_materials; // 팩 머티리얼을 다시 읽을 곳 (v0.13 ST-08-5)
    SpriteExtraction m_extraction;
    net::InterpolationClock m_clock;
    WorldSnapshot m_snapshot;
    const net::ClientWorld* m_seenWorld = nullptr;
    u64 m_seenWorldSerial = 0; // m_seenWorld 의 serial — 같은 주소에 다시 만든 월드도 바뀐 것으로 (ABA)
    u64 m_seenSnapshots = 0;
    f64 m_now = 0;

    std::vector<NetEntityId> m_selection; // 오름차순
    bool m_detailOverlay = true;
    std::optional<render::WorldRect> m_view; // 화면에 보이는 사각형 (Application 이 프레임마다)
    f64 m_lastSubscribeAt = -1e9;

    // 보낸 명령 (결과를 기다린다) — 거절 문구와 일시정지 · 속도의 "보낸 값"
    std::map<u32, std::string> m_pendingNames;
    std::optional<std::pair<u32, bool>> m_pendingPause; // (sequence, 보낸 paused)
    std::optional<std::pair<u32, f32>> m_pendingSpeed;
    u64 m_commandsRejected = 0;
    std::string m_lastRejection;
    std::string m_gameMessage;   // "게임" 패널 (GameControl 거절 · 재시작 결과)
    std::string m_actionMessage; // "행동" 패널 (PlayerAction 결과 · 거절)
    std::string m_playMessage;   // 행동 · 신호의 마지막 결과 (게임 UI session:message — v0.7 M3-T5)
    // 내 플레이어 (game.owner == 내 clientId) 의 개체 중 netId 가 가장 작은 것 (없으면 null)
    [[nodiscard]] ecs::EntityId ownedEntity() const;
    // 게임 UI 바인딩의 데이터 (v0.7 M3-T4): 복제 월드 · 세션 · 선택 · var — 표시 값 = 복제된 값
    class UiData final : public ui::IUiDataSource {
    public:
        explicit UiData(const NetworkSession& session) : m_session(session) {}
        [[nodiscard]] ui::UiScalar var(std::string_view key) const override;
        [[nodiscard]] ui::UiScalar session(std::string_view field) const override;
        [[nodiscard]] ui::UiScalar component(std::string_view componentField, ui::UiTarget target) const override;
        std::map<std::string, ui::UiScalar, std::less<>> vars;

    private:
        const NetworkSession& m_session;
    };
    UiData m_uiData{*this};
    const ui::StringTable* m_uiStrings = nullptr;        // 앱의 게임 UI 층 (v0.7 M4-T1 — client.uiText)
    std::vector<std::pair<std::string, bool>> m_uiShows; // client.showUi — 앱이 꺼낸다 (64 개까지)
    // 편집 명령 (결과를 takeOutcomes 로) · EditPreview (netId 오름차순) — 12A
    std::vector<u32> m_editorSequences;
    std::vector<edit::CommandOutcome> m_outcomes;
    std::vector<edit::PreviewOffset> m_preview;

    // 월드 오버레이 (12C): 팩 콘텐츠 + 서버 오버레이 (없으면 null — 복제 월드의 팩 콘텐츠를 쓴다)
    std::shared_ptr<const content::ContentDatabase> m_overlaid;
    const net::ClientSession* m_overlaySession = nullptr;
    u64 m_overlayRevision = 0;
    u64 m_contentRevision = 1; // refreshOverlay 가 오버레이 DB 를 바꿀 때마다 (0 은 "모름" 이라 1 부터)
    std::string m_overlayError;
    std::string m_roleMessage; // 가장 최근 역할 바꾸기 결과
    // 클라이언트 스크립트 (v0.3 M5-T3) — 콘텐츠에 client 시스템이 있을 때만
    std::unique_ptr<script::ClientScriptSystems> m_clientScripts;
    script::ClientScriptInput m_scriptInput; // 이번 프레임 (setScriptInput — v0.5 M2-T6)
    std::vector<std::string> m_scriptSounds; // 가져가지 않은 소리 이벤트 (256 개까지)
    SoundLibrary m_sounds;                   // 팩 sounds.json (v0.11 NG-17 — desc.audio 가 있을 때)
    SoundPlayStats m_soundStats;
    void loadSounds(const content::ContentDatabase& content, const std::filesystem::path& projectDir);
    u64 m_scriptSignalsSent = 0;
    // client 시스템 프로파일 (M5-T4): 창이 시작할 때의 누적 (시스템 차례) · 지난 창의 줄
    struct ClientProfileBase {
        u64 calls = 0;
        u64 fuel = 0;
        u64 nanos = 0;
    };
    std::vector<ClientProfileBase> m_clientProfileBase;
    std::vector<ScriptProfileRow> m_clientProfile;
    f64 m_clientProfileStart = 0;

    // 세이브 · 로드 · 리플레이 (12D)
    const net::ClientSession* m_listSession = nullptr; // 목록을 요청한 세션 (다시 접속하면 다시)
    u64 m_seenWorldChanges = 0;
    std::string m_worldMessage;
    std::vector<WorldOpOutcome> m_worldOutcomes; // v0.8 M5-T1 — 앱이 꺼낸다

    // 받은 바이트 (최근 1 초)
    f64 m_bytesWindowStart = 0;
    u64 m_bytesAtWindowStart = 0;
    f64 m_receivedKBps = 0;
    f64 m_applyMs = 0; // ClientSession::update (받기 · 적용) 시간의 지수 평균
};

} // namespace sbx::client
