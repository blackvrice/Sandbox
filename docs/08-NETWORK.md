# 08. 네트워크 — Transport · Protocol · Replication · Interest

> **규범 문서.** 서버 권한 네트워킹 전체를 정합니다. 상태: **Phase 9 구현** — Transport(ENet · Loopback · Simulated) ·
> 비트스트림 · 메시지(핸드셰이크 · 명령 · 결과 · 통계 · 끊기) · ServerHost · CommandValidator · ClientSession (12장).
> **Phase 10A 구현** — 복제(6 · 7장: ReplicationWriter · ClientWorld · Snapshot · SnapshotAck · TerrainChunk).
> **Phase 10B 구현** — GenesyraClient 가 언제나 서버(같은 프로세스의 LocalServerHost 또는 원격)에 접속, 보간(9장), 선택 상세
> (Inspect · InspectResult), 스냅숏 간격은 실제 시간, 프로토콜 3.
> **Phase 11 구현** — Interest(8장: Subscribe 청크 사각형 · 지연 해제 · 늘 보낼 것), 예산 우선순위(6.3), 관심 청크만 지형,
> 세션 토큰 다시 접속(4장), 프로토콜 4. **Phase 12B** — 프로토콜 5: 선택 상세에 서버 전용 EditorVisible 컴포넌트 값 (Inspector,
> [ADR-0029](adr/0029-inspector-server-values-undo-entries.md)). **Phase 12C** — 프로토콜 6: 접속자 표 · 역할 바꾸기 · 주인 열쇠(4장),
> 월드 오버레이 전달(ContentOverlay) · EditContent 명령 ([ADR-0030](adr/0030-roles-player-list-content-overlay.md)).
> **Phase 12D** — 프로토콜 7: 세이브 · 로드 · 리플레이 기록 · 재생 요청(WorldOp), 서버 월드가 바뀌면 WorldChanged 와 generation
> (4장 · 5장, [ADR-0031](adr/0031-world-ops-generation-replay-playback.md)). **v0.2 M1-T3** — 프로토콜 8: Welcome · Reject 에 게임
> 정체성 GameIdentity{gameId, name, version} (게임 프로젝트 서버만, [ADR-0042](adr/0042-handshake-game-identity-protocol-8.md)).
> **v0.2 M2-T3** — 프로토콜 9: 게임 시작 · 중단 명령 GameControl (5.1 태그 24), 게임 재시작 WorldOp Restart (op 7) ·
> WorldChanged reason Restart (3) — 시작 월드를 다시 연다 ([ADR-0046](adr/0046-game-control-command-restart-reopens-entry-world.md)).
> **v0.2 M3-T1** — 프로토콜 10: 플레이어 행동 명령 PlayerAction (5.1 태그 30 — 역할 player 부터,
> [ADR-0047](adr/0047-player-action-content-command-point-targets.md)).
> **v0.2 M4-T3** — 프로토콜 11: 콘텐츠 종류 Trigger (EditContent · ContentOverlay 의 kind 3,
> [ADR-0052](adr/0052-trigger-editor-form-overlay-kind-protocol-11.md)).
> **v0.2 M5-T1** — 프로토콜 12: 테스트 플레이 WorldOp TestPlay (8) · TestStop (9), WorldChanged reason 4 · 5, ServerStats 모드 3
> ([ADR-0053](adr/0053-test-play-copy-world-park-edit-world-protocol-12.md)).
> **v0.3 M5-T2** — 프로토콜 13: 콘텐츠 종류 Script (EditContent · ContentOverlay 의 kind 4 — 스크립트 파일 오버레이,
> [ADR-0066](adr/0066-script-overlay-kind-recompile-same-components-protocol-13.md)).
> **v0.3 M5-T4** — 프로토콜 14: ServerStats 끝에 스크립트 시스템 표 (프로파일 —
> [ADR-0068](adr/0068-script-profile-injected-diagnostic-clock-serverstats-protocol-14.md)).
> **v0.5 M2-T5 (3)** — 프로토콜 15: 플레이어 신호 명령 PlayerSignal (5.1 태그 31 — 팩 signals.json 의 이름 · i32 값, 역할 player 부터,
> [11](11-CONTENT-SCHEMA.md) 6.1장).
> **v0.6 NG-14** — 프로토콜 16: 표시 digest (Auth · Welcome 끝 u64 — 그림 · 키 · 머티리얼. contentHash 와 따로, 다르면 접속하고 경고 —
> [ADR-0097](adr/0097-package-data-integrity-snapshot-ids-paths-digests.md) 5).
> **v0.8 M5-T2** — 프로토콜 17: 리플레이 탐색 WorldOp Seek (op 10) · WorldOp 끝 target varint (call) —
> [ADR-0117](adr/0117-replay-seek-worldop-protocol-17.md).
> **v0.9 M6-T4** — 프로토콜 18: ServerStats 끝에 스크립트 함수 표 (자기 연료 상위 — [ADR-0125](adr/0125-script-function-profile-self-fuel-protocol-18.md)).
> **v0.10 RT-06-7 조각 2** — 프로토콜 19: GameEvents (id 32 — client 시스템이 구독한 게임 이벤트, [ADR-0141](adr/0141-client-onevent-replicated-game-events-protocol-19.md)).
> 결정 근거: [ADR-0003](adr/0003-server-authoritative.md), [ADR-0010](adr/0010-enet-transport.md), [ADR-0024](adr/0024-network-foundation-enet-serverhost-two-halves.md),
> [ADR-0025](adr/0025-replication-change-stamp-records-epochs.md), [ADR-0026](adr/0026-network-session-local-server-inspect.md),
> [ADR-0027](adr/0027-interest-chunk-rect-linger-priority-reconnect-token.md).

---

## 1. 결정 표

| 항목                 | 결정                                                                              | 이유                                                             |
|----------------------|-----------------------------------------------------------------------------------|------------------------------------------------------------------|
| Server Authority     | 서버만 진짜 `SimulationWorld`. 클라이언트는 명령을 보내고 결과를 받는다           | 50k 엔티티, 동시 편집, Late Join. 신뢰 경계가 하나               |
| Lockstep             | 기본 방식으로 쓰지 않음                                                           | 전 클라이언트 전체 계산, Late Join 비용, 최저 사양 클라에 맞춰짐 |
| 싱글플레이           | in-process Server + Loopback                                                      | 코드 경로 단일화                                                 |
| Transport            | `INetworkTransport`. 1차 ENet, Loopback, Simulated. 후속 GameNetworkingSockets    | 2장                                                              |
| Channel              | Control(신뢰·순서) / Snapshot(비신뢰·순차) / Bulk(신뢰·저우선)                    | 3장                                                              |
| 직렬화               | 자체 비트스트림 + 리플렉션 Visitor, 위치 양자화                                   | [09](09-SERIALIZATION.md) 5장                                    |
| NetEntityId          | 서버 부여 u32, 세션 내 재사용 금지, epoch                                         | 7장                                                              |
| Snapshot Rate        | 기본 15 Hz = 2틱마다. 허용값 10/15/30 (틱레이트 약수)                             | 간격 일정 → 보간 지터 없음                                       |
| Delta                | 클라이언트별 ack baseline 대비 변경 컴포넌트                                      | 6장                                                              |
| Interest             | 청크 구독 ∩ Spatial 버킷 + alwaysRelevant, 히스테리시스                           | 8장                                                              |
| Late Join            | 핸드셰이크 → Bulk(관련 청크 지형 + 엔티티 baseline) → Ready → Delta               | 4장                                                              |
| Reconnect            | 세션 토큰으로 60초 내 재접속 시 같은 ClientId·역할. 상태는 Late Join으로 재동기화 | 단순성                                                           |
| Protocol Version     | `kProtocolVersion` 정확 일치 + capabilities 비트                                  | 불일치 즉시 거절 + 사유                                          |
| Content Hash         | 로드된 Content 매니페스트(경로 정렬 + 바이트)의 해시                              | 같은 Prefab/Rule 정의 확인                                       |
| Client Interpolation | renderTime = 추정 서버 시각 − 보간 지연(2 스냅샷 간격 + 지터 여유 ≈ 150 ms)       | 패킷 하나 손실 흡수                                              |
| 예측                 | 게임플레이 예측 없음. 에디터 EditPreview만                                        | [10](10-EDITOR.md) 6장                                           |

---

## 2. Transport

```cpp
enum class Channel : std::uint8_t { Control = 0, Snapshot = 1, Bulk = 2 };

class INetworkTransport {   // network/transport/Transport.hpp — 한 객체 = 한 스레드, ConnectionId 재사용 없음
public:
    virtual ~INetworkTransport() = default;
    virtual Expected<void> listen(const Endpoint&, u32 maxConnections) = 0;
    virtual u16 boundPort() const noexcept = 0;               // listen 에서 port 0 이면 OS 가 고른 포트
    virtual Expected<ConnectionId> connect(const Endpoint&) = 0;
    virtual void send(ConnectionId, Channel, std::span<const std::byte>) = 0;   // 복사, 끊긴 id 면 버림
    virtual void flush() = 0;
    virtual void poll(std::vector<TransportEvent>& out) = 0;   // Connected / Disconnected{reason} / Received
    virtual void wait(u32 maxMs);                              // Net IO 스레드가 이벤트를 기다린다
    virtual void disconnect(ConnectionId, DisconnectReason) = 0; // 쌓인 송신 뒤에 끊는다. 상대만 Disconnected 를 받는다
    virtual void drain(u32 maxMs);                             // 끊는 중인 연결이 상대에게 닿을 시간 (서버 종료)
    virtual TransportStats stats(ConnectionId) const = 0;      // rtt, rttVar, loss, bytes · packets in/out
};
```

| 구현                    | 용도              | 비고                                                                                                                                                         |
|-------------------------|-------------------|--------------------------------------------------------------------------------------------------------------------------------------------------------------|
| `EnetTransport`         | 실제 네트워크     | ENet 1.3.18 채널 3개 매핑. Snapshot = `ENET_PACKET_FLAG_UNSEQUENCED` 아님, **unreliable sequenced**(오래된 것 폐기). 끊기 = `disconnect_later`, 무응답 15 초. Windows 는 소켓의 `SIO_UDP_CONNRESET` 을 끈다 — 서버보다 먼저 뜬 클라이언트도 접속 (ADR-0261) |
| `LoopbackTransport`     | 싱글플레이·테스트 | 같은 프로세스, 큐 복사. 직렬화는 그대로 거친다 (경로 동일성)                                                                                                 |
| `SimulatedTransport`    | 테스트 · Studio   | 다른 Transport를 감싸 지연·지터·손실·재정렬·대역폭 제한 주입. 시드 고정. v0.8 ST-06-9: `--net-sim` (클라이언트 --connect · 서버) 이 ENet 을 감싼다 (wrapSimulated · ADR-0115) |
| `GnsTransport` `[후속]` | 암호화·NAT·릴레이 | ADR로 도입                                                                                                                                                   |

세 구현은 [Nexoryta](https://github.com/blackvrice/Nexoryta) 네트워크 SDK 바이너리 패키지 (v0.1.0) 의 것을 감싼 어댑터다 — 공개 헤더 ·
동작 · 와이어는 그대로, 옛 구현 · `external/enet` 은 지웠다 ([ADR-0293](adr/0293-nexoryta-network-package.md)).

ENet은 암호화가 없습니다. 공개 인터넷 서버를 운영하기 전에 GNS로 교체하거나 DTLS 계층을 추가해야 합니다 ([16-ROADMAP](16-ROADMAP.md) 위험 R6).

---

## 3. 채널

| 채널     | 보장                       | 내용                                                               | 크기 상한                                 |
|----------|----------------------------|--------------------------------------------------------------------|-------------------------------------------|
| Control  | 신뢰 + 순서                | 핸드셰이크, 명령(C→S), CommandResult, 권한 변경, 채팅, ServerStats | 메시지 64 KB                              |
| Snapshot | 비신뢰 + 순차              | Delta Snapshot                                                     | 패킷 1,200 B 목표(MTU), 클라이언트별 예산 |
| Bulk     | 신뢰 + 순서, 낮은 우선순위 | 청크 지형, 엔티티 baseline, 콘텐츠 오버레이                        | 조각화, 청크 단위                         |

---

## 4. 연결 흐름

```text
Client                                     Server
  │─ Hello{protocolVersion, buildId, caps} ─▶│ 버전 불일치 → Reject{VersionMismatch, serverVersion}
  │◀──────────────── Challenge{nonce} ───────│
  │─ Auth{sessionToken | displayName,        │
  │       contentHash, nonce} ──────────────▶│ contentHash 불일치 → Reject{ContentMismatch, manifest}
  │◀─ Welcome{clientId, role, epoch,          │
  │     worldMeta, serverTick, tickRate,      │
  │     snapshotRate, sessionToken} ──────────│
  │─ Subscribe{chunks[]} ───────────────────▶│
  │◀═ Bulk: TerrainChunk × k ════════════════│
  │◀═ Bulk: EntityBaseline{tick=Tb, …} ══════│ 관련 엔티티 전체 Replicated 상태
  │─ Ready{baselineTick=Tb} ────────────────▶│
  │◀── Snapshot(from Tb) … ──────────────────│ 정상 Delta
```

Phase 10A 는 Subscribe · EntityBaseline · Ready 없이 간다 (ADR-0025 결정 6): Welcome 직후 서버가 epoch 1 Snapshot(기준 없음 =
모두 spawn)과 TerrainChunk 를 보내고, 그 뒤로는 ack 된 기준 위의 차분. 관련 엔티티 = 모든 엔티티 (Interest 는 Phase 11).

```text
타임아웃   핸드셰이크 10초, 무응답 연결 15초
Reconnect  Auth{sessionToken} 이 60초 내 유효하면 같은 clientId/role. 상태는 위 Bulk 부터 다시. (Phase 11 — 아래)
Kick/Ban   Control: Disconnect{reason} 후 연결 종료
```

Phase 9 구현 (ServerHost · ClientSession — Subscribe 부터는 Phase 10 · 11):

```text
거절      버전 · 콘텐츠(팩 목록 + contentHash 를 실어 준다) · 가득 참(maxClients — Transport 는 4 개 더 받아 Reject 로 말한다) ·
          순서(Hello 전에 Auth 등) · nonce · 이름(1 ~ 32 글자, 제어 문자 없음) · 시간 초과(10 초). Reject 뒤 서버가 끊는다.
          buildId 가 다르면 경고만 (프로토콜이 같으면 접속).
콘텐츠    Reject{ContentMismatch} 를 받은 클라이언트는 packs 를 자기 content 루트에서 읽어 해시가 맞으면 다시 접속한다
          (sbx_net_probe). 콘텐츠 팩 자체를 보내 주는 것은 [계획] — 12C 의 ContentOverlay 는 월드 오버레이(팩 위에 고친 것)만.
게임      (프로토콜 8) 서버가 게임 프로젝트를 돌리면(--world <프로젝트>, ADR-0041) Welcome · Reject 가 GameIdentity 를 싣는다.
          클라이언트는 표시하고("월드" 패널 · --headless 의 game 줄 · probe), 팩을 못 읽으면 "--content <프로젝트>/content" 를
          안내한다. 프로젝트를 스스로 찾거나 내려받지는 않는다 ([계획] v0.5 패키지 공유 · v0.7 게임 다운로드).
게임 진행 (프로토콜 9) 게임 모드가 있는 프로젝트 서버는 세션(game.session — 복제 컴포넌트)이 Lobby 로 시작한다. admin 이
          Command{GameControl start} 로 시작 (역할 player 이상 접속자가 GameMode.players.min 에 모자라면 서버가 거절), abort 로
          중단, WorldOp Restart 로 시작 월드를 다시 연다 → 모두에게 WorldChanged{Restart}. GameMode.restart 가 auto 면 Finished 뒤
          delay 만큼 서버 단계가 지나면 서버가 스스로 Restart (ADR-0046).
Welcome 뒤 Command → CommandResult, 1 초마다 ServerStats, 서버 종료 시 Disconnect{ServerShutdown}. 그 밖의 메시지 → ProtocolError 로 끊기.
          Phase 10A: Welcome 뒤 Snapshot(15 Hz) · TerrainChunk 를 받고 SnapshotAck 를 보낸다.
          Phase 10B: Inspect(볼 netId) → InspectResult. GenesyraClient 는 접속하고 첫 스냅숏을 받을 때까지 Connecting,
          거절 · 끊김 · 시간 초과면 끝낸다 (종료 코드 1). 콘텐츠가 다르면 서버 팩을 읽어 한 번 다시 (probe 와 같다).
역할      Welcome.role = 서버 --default-role (기본 editor). 역할 바꾸기는 Phase 12C — 아래.
```

Phase 11 (ADR-0027):

```text
Subscribe  Welcome 뒤 아무 때나 (바뀔 때만 · 초당 2 번까지). 구독 전 = 월드 전체. Snapshot 이 곧바로 시작하는 것은 10A 그대로
           (Subscribe 는 기다리지 않는다) — 관심 밖 개체는 다음 스냅숏에서 despawn, 지형은 관심 청크만 (8장)
토큰      Welcome.sessionToken = 서버가 만든 무작위 16 바이트. 서버 표 = 토큰 → {clientId, 역할}. 연결이 끊기면 60 초
           (ServerHostDesc::reconnectSeconds) 유효, ClientQuit 로 스스로 나가면 바로 지운다
다시 접속  Auth.token 이 표에 있으면 같은 clientId · 역할 (이름은 새로 보낸 것). 그 토큰의 연결이 아직 살아 있으면 옛 연결을
           Kicked 로 끊고 이어 받는다. 모르는 · 지난 토큰은 새 접속으로 친다 (거절하지 않는다). 복제는 새 epoch 부터
클라이언트 NetworkSession(--connect): 시간 초과로 끊기면 2 초마다 같은 토큰으로 다시, 60 초 넘으면 실패 (종료 코드 1).
           그동안 옛 복제본을 그리고 상태 줄에 "다시 접속 중 N 초", 새 연결이 첫 스냅숏을 받으면 바꿔 낀다.
           거절 · ServerShutdown · Kicked 는 바로 실패. 로컬 서버(--world)는 끊길 일이 없어 다시 접속하지 않는다
```

Phase 12C (ADR-0030):

```text
접속자 표  서버 Net 절반이 Welcome 직후 · 나감 · 역할이 바뀔 때마다 모두에게 PlayerList (표 전체). 클라이언트는 자기 줄로 지금
           역할을 안다 (Welcome.role 은 처음 값)
역할 바꾸기 SetRole{clientId, role} → Net 절반이 10-EDITOR 7장 "역할 부여" 열대로 판단 (net::roleCanAssign: Owner = 누구든 무엇이든,
           Admin = Admin 아래인 사람을 Editor 이하로, 자기 자신 · 없는 번호 = 거절) → 보낸 사람에게 SetRoleResult, 바뀌었으면
           PlayerList. 바뀐 역할은 다시 접속 표(토큰)에도 쓴다
주인 열쇠  GenesyraServer --owner-key <k>: Auth.ownerKey 가 같으면 Owner 로 들어온다. 틀린 열쇠 · 열쇠 없는 서버에 열쇠 =
           Reject{BadHandshake}. 평문 — LAN · 신뢰하는 환경 전용 (9장 보안 수준 그대로)
오버레이   Sim 절반: 들어온 클라이언트에 ContentOverlay{reset, 전체}, 월드의 contentRevision 이 바뀌면 바뀐 항목만 모두에게
           (Bulk — 스냅숏보다 먼저 내보낸다). ClientSession 이 모아 overlay() 로 — Bulk 라 Welcome 보다 먼저 와도 받는다
```

Phase 12D (ADR-0031):

```text
월드 요청  WorldOp{op, name} — 1 목록 · 2 저장 · 3 불러오기 · 4 기록 시작 · 5 기록 끝 · 6 재생. 이름 = [A-Za-z0-9_-]{1,48}
           (<서버 --saves>/<이름> — 경로가 아니다). Net 절반: 목록 = 모든 역할, 나머지 = admin 부터 (실행 제어 열). Sim 절반이
           틱 사이에 해서 보낸 사람에게 WorldOpResult (목록은 WorldList — 이름 순, world.json 요약)
월드 바꾸기 불러오기 · 재생 = 같은 팩 콘텐츠의 세이브만 (world.json 의 contentHash). generation++ → 복제를 클라이언트마다 새 epoch
           (ReplicationWriter::resetWorld) → 모두에게 WorldChanged{generation, WorldMeta, reason, name} + ContentOverlay{reset}.
           그 배치에 들어온 명령은 거절 ("월드가 바뀌어 적용하지 않았습니다"). 결과를 기다리던 명령 · 선택 상세는 버린다
generation Welcome · Snapshot 에 싣는다. WorldChanged 는 Bulk (새 월드의 지형보다 먼저). ClientSession: 지금보다 새 generation
           의 Snapshot 은 WorldChanged 까지 쥔다 (64 개), 옛 것은 버린다 (ack 없음). WorldChanged → 새 경계로 ClientWorld 를 다시
           만들고 쥔 것을 적용 · 선택 상세를 비운다. Welcome 보다 먼저 온 WorldChanged 는 그 월드로 시작한다
리플레이   기록 = <이름>/start/ 세이브 + ReplayRecorder (tick() 마다). 재생 = start 를 불러와 바꾸고 Sim 단계마다 ReplayPlayer 의
           call 하나 (해시 비교). 재생 중 편집 명령은 거절, Pause · Resume · Step n · Speed 는 재생을 다룬다. 끝나면 모두에게
           WorldOpResult{재생, 요약} 후 그 월드에서 일시정지. ServerStats 에 기록 · 재생 상태. 서버를 멈추면 기록 중인 것을 쓴다
```

---

## 5. 메시지 카탈로그 (`kProtocolVersion = 19` — 17 · 18 · 19 가 더한 것은 표 아래 단락)

| id | 이름           | 방향   | 채널     | 필드                                                                                                                                                                  |
|----|----------------|--------|----------|-----------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| 1  | Hello          | C→S    | Control  | protocolVersion u32, buildId u64, caps u32                                                                                                                            |
| 2  | Challenge      | S→C    | Control  | nonce u64                                                                                                                                                             |
| 3  | Auth           | C→S    | Control  | token bytes(≤32, 빈 것 = 새 접속 — 4장 다시 접속), displayName str(32 글자 · 64 바이트, 제어 문자 없음), contentHash u64, nonce u64, ownerKey str(64, 12C), presentationDigest u64 (16) |
| 4  | Welcome        | S→C    | Control  | clientId u16, role u8, epoch u8, world{name, 경계 4×i32, paused, speed}, serverTick u64, tickRate u8, snapshotRate u8, sessionToken(16), generation (12D), game (8), presentationDigest u64 (16) |
| 5  | Reject         | S→C    | Control  | reason u8 (1 버전 · 2 콘텐츠 · 3 가득 참 · 4 핸드셰이크 · 5 이름 · 6 종료), detail str(256), serverProtocolVersion u32, contentHash u64, packs[≤16] str(64), game (8) |
| 10 | Subscribe      | C→S    | Control  | all bool, (all 이 아니면) 청크 사각형 minX · minY · maxX · maxY zigzag (양끝 포함, 뒤집힘 · 축마다 128 이상 = 형식 오류)                                              |
| 11 | Ready          | C→S    | Control  | baselineTick u64 `[계획 — 쓰지 않는다: Welcome 뒤 Snapshot 이 바로 시작, ADR-0025]`                                                                                   |
| 20 | Command        | C→S    | Control  | sequence u32 (1 부터 단조 증가), payload (5.1)                                                                                                                        |
| 21 | CommandResult  | S→C    | Control  | sequence u32, accepted bool, reason u8 (ErrorCode), detail str(256), appliedTick u64 (틱 전 거절이면 0), created[] NetEntityId                                        |
| 30 | Snapshot       | S→C    | Snapshot | generation (12D) · snapshotId · epoch · baselineId · serverTick varint, paused, speed f32, complete, entities[], despawns[] NetEntityId (6.2)                         |
| 31 | SnapshotAck    | C→S    | Snapshot | epoch varint, snapshotId varint (적용한 가장 최근 것)                                                                                                                 |
| 32 | GameEvents     | S→C    | Control  | generation · tick · dropped varint, events[] (≤ 256) {kind u8 · netId varint · x · y f32 · 태그 칸 표시 u8 + 칸마다 u64 · value · previous · team · player zigzag · name str(64) · targets[] (≤ 16) varint} — 프로토콜 19 (종류 8 ~ 11 은 20) |
| 40 | TerrainChunk   | S→C    | Bulk     | x · y zigzag, revision varint, runs[] {count, material} varint (길이 부호화, 머티리얼 번호 kTilesPerChunk 개)                                                         |
| 41 | EntityBaseline | S→C    | Bulk     | baselineTick, entities[] (Spawn 형식) `[계획 — Snapshot(새 epoch) 이 대신한다, ADR-0025]`                                                                             |
| 42 | ContentOverlay | S→C    | Bulk     | reset bool, items[] {kind u8 (0 prefab · 1 rule · 2 behavior), id str(64), json str(16 KB — "" = 지움)} × ≤ 1024 (12C, 16 MB 까지)                                    |
| 50 | ServerStats    | S→C    | Control  | serverTick u64, entities u32, tickMs avg · max f32 (최근 1 초), ticksPerSecond f32, paused, speed f32, clients u8 (1 Hz), 기록 · 재생 상태 (12D), 스크립트 시스템 표 (프로토콜 14), 스크립트 함수 표 (프로토콜 18). Native 시스템별 시간은 [계획] |
| 51 | Inspect        | C→S    | Control  | ids[] NetEntityId varint × ≤ 32 (빈 목록 = 그만, 10B)                                                                                                                 |
| 52 | InspectResult  | S→C    | Snapshot | serverTick, entries[] {netId, state str(64), sensorRadius f32, path[] Vec2 × ≤ 64, goal?, target netId} (10B)                                                         |
| 60 | Chat           | 양방향 | Control  | text str(256) `[계획 Phase 12]`                                                                                                                                       |
| 61 | PlayerList     | S→C    | Control  | players[] {clientId varint, role u8, name str(64)} × ≤ 256, clientId 오름차순 (12C — 예약했던 RoleChanged 를 대신한다)                                                |
| 62 | Disconnect     | 양방향 | Control  | reason u8 (DisconnectReason — Transport 의 disconnect 이유와 같은 값)                                                                                                 |
| 63 | SetRole        | C→S    | Control  | clientId varint, role u8 — 역할 바꾸기 요청 (12C, 10-EDITOR 7장)                                                                                                      |
| 64 | SetRoleResult  | S→C    | Control  | clientId varint, role u8, accepted bool, detail str(256) — SetRole 을 보낸 사람에게 (12C)                                                                             |
| 65 | WorldOp        | C→S    | Control  | op u8 (1 목록 · 2 저장 · 3 불러오기 · 4 기록 시작 · 5 기록 끝 · 6 재생 · 7 재시작 (9) · 8 테스트 플레이 · 9 멈춤 (12) · 10 탐색 (17) — 그 밖은 형식 오류), name str(48) (12D), target varint (탐색의 call — 그 밖은 0, 17) |
| 66 | WorldOpResult  | S→C    | Control  | op u8, name str(48), accepted bool, detail str(256) — 보낸 사람에게 (재생 끝은 모두에게) (12D)                                                                        |
| 67 | WorldList      | S→C    | Control  | worlds[] {name str(48), replay bool, tick varint, entities varint} × ≤ 256, 이름 순 (12D)                                                                             |
| 68 | WorldChanged   | S→C    | Bulk     | generation varint, worldMeta{name, 청크 경계 4 × zigzag, paused, speed}, reason u8 (1 불러오기 · 2 재생 · 3 재시작 (9) · 4 테스트 플레이 · 5 멈춤 (12)), name str(48) (12D) |

메시지 헤더: `id: varint`. 필드 인코딩은 [09](09-SERIALIZATION.md) 5장. 메시지를 추가·변경하면 `kProtocolVersion`을 올리고 이 표를 갱신합니다.
(Phase 9 에서 3 · 4 · 5 · 21 · 50 의 필드를 구현에 맞췄다 — 아직 내보낸 적 없는 프로토콜이라 버전은 1 그대로, ADR-0024.)
프로토콜 2 (Phase 10A): Welcome 끝에 replicated[] (복제 컴포넌트 stableId u64 × ≤ 64 — Snapshot 의 컴포넌트 번호 = 이 표의 칸) ·
Snapshot · SnapshotAck · TerrainChunk. Snapshot · TerrainChunk 는 16 MB 까지, 그 밖은 64 KB. 프로토콜 3 (10B): Inspect ·
InspectResult — 서버 전용 컴포넌트(ai.behavior · ai.sensor · ai.path)를 선택한 개체에 한해 (ADR-0026). 읽기 전용, 모든 역할.
프로토콜 4 (11): Subscribe (예약 → 구현), Auth.token · Welcome.sessionToken 을 실제로 쓴다 (ADR-0027).
프로토콜 5 (12B): InspectResult 의 entries 마다 끝에 components[] {stableId u64, json str(4 KB)} × ≤ 16 — 복제되지 않는
EditorVisible 컴포넌트(core.movement · life.age · ai.sensor …)의 리플렉션 JSON, 에디터 Inspector 가 쓴다 (ADR-0029).
프로토콜 6 (12C): 명령 EditContent(5.1 태그 8), ContentOverlay(42 — Snapshot · TerrainChunk 처럼 16 MB 까지), PlayerList(61 —
예약했던 RoleChanged 자리), SetRole(63) · SetRoleResult(64), Auth 끝에 ownerKey (ADR-0030).
프로토콜 7 (12D): WorldOp(65) · WorldOpResult(66) · WorldList(67) · WorldChanged(68 — Bulk), Welcome 끝에 generation varint,
Snapshot 처음에 generation varint, ServerStats 끝에 mode u8 (0 보통 · 1 기록 중 · 2 재생 중 · 3 테스트 플레이 (12)) · modeName str(48) · replayCall ·
replayCalls · hashesChecked varint · mismatch · replayPaused bool · replaySpeed f32 (ADR-0031).
프로토콜 8 (v0.2 M1-T3): Welcome 끝 · Reject 끝에 game = gameId str(64) · name str(256) · version str(128) (게임이 아니면 셋 다
빈 문자열 — gameId 없이 name · version 만 있으면 형식 오류). 서버는 상한으로 자른다 (ADR-0042).
프로토콜 9 (v0.2 M2-T3): 명령 GameControl (5.1 태그 24), WorldOp 의 op 7 Restart (이름 무시 — 게임 재시작), WorldChanged 의
reason 3 Restart (ADR-0046). 메시지 모양은 그대로이고 열거 값만 늘었다.
프로토콜 10 (v0.2 M3-T1): 명령 PlayerAction (5.1 태그 30 — action str(64), position f32 × 2) (ADR-0047).
프로토콜 11 (v0.2 M4-T3): EditContent (5.1 태그 8) · ContentOverlay (42) 의 kind u8 가 0~3 (3 = trigger). 메시지 모양은 그대로 (ADR-0052).
프로토콜 12 (v0.2 M5-T1): WorldOp op 8 TestPlay · 9 TestStop (이름 무시), WorldChanged reason 4 TestPlay · 5 TestStop, ServerStats
mode 3 (테스트 플레이). 메시지 모양은 그대로 — 열거 값만 (ADR-0053).
프로토콜 13 (v0.3 M5-T2): EditContent (태그 8) · ContentOverlay (42) 의 kind u8 가 0~4 (4 = script — 값 {"id", "source"}).
메시지 모양은 그대로 (ADR-0066).
프로토콜 14 (v0.3 M5-T4): ServerStats 끝에 windowSeconds f32 · scripts varint (≤ 64) × {id str(128) · calls · fuel · nanos (창) ·
traps · budget · cut · maxFuel · maxNanos (누적) varint · disabled bool} · scriptsOmitted varint (ADR-0068).
프로토콜 15 (v0.5 M2-T5 (3)): 명령 PlayerSignal (5.1 태그 31 — name str(64), value i32 (u32 비트)). 메시지 모양은 그대로 — 명령 종류만.
프로토콜 16 (v0.6 NG-14): Auth · Welcome 끝에 presentationDigest u64 — 읽은 팩마다 (로드 순) presentation/** 지문 + 프로젝트 에셋 (경로 ·
id · SHA-256) 의 FNV-1a64 (scenario::presentationDigest). contentHash (시뮬레이션) 가 다르면 지금처럼 Reject{ContentMismatch}, 표시
digest 만 다르면 들여보내고 (서버 로그 info) 클라이언트가 Welcome 의 값과 견줘 경고 "보이는 것이 서버와 다를 수 있습니다" (원격 클라이언트에
게임 패키지의 그림이 없을 때 — asset: 참조는 마젠타).
프로토콜 17 (v0.8 M5-T2): WorldOp 끝에 target varint, op 10 = 탐색 (재생 중인 리플레이의 call 로 — 앞이면 Sim 단계마다 20 ms 예산으로 빠르게,
뒤면 시작 세이브를 다시 열어 처음부터 — 모두에게 WorldChanged{Replay}). 닿으면 멈춘 채 보낸 사람에게 WorldOpResult{10, "call N · tick T
(ms)"}. 재생 중이 아니거나 다른 이름이면 거절 (ADR-0117).
프로토콜 18 (v0.9 M6-T4): ServerStats 끝에 scriptFunctions varint (≤ 16) × {site str(192) · calls · fuel varint (누적 — 자기 연료)} ·
scriptFunctionFuel varint (모든 함수의 자기 연료 합). site = "<팩 폴더>/scripts/a.ts:8:3 (onTick)" (함수 선언 자리 — ADR-0125).
프로토콜 19 (v0.10 RT-06-7 조각 2): GameEvents (32) — 서버가 틱을 돈 뒤, 콘텐츠의 client 시스템이 구독한 종류 (death · spawn · score ·
action · signal) 의 그 틱 이벤트를 모두에게 (구독이 없으면 보내지 않는다 · 관심 영역은 보지 않는다 [계획]). 종류는 그 다섯만 (나머지 = 형식
오류). 받는 쪽은 세대마다 큐 (1024 — 넘으면 새 것을 버리고 센다) 에 두고 복제 월드가 tick 에 닿은 프레임에 client onEvent 로 (ADR-0141).
프로토콜 20 (v0.11 RT-06-5): GameEvents 의 종류에 collisionEnter · collisionExit · triggerEnter · triggerExit (8 ~ 11) — netId = 자기,
targets = [상대] (죽었으면 0 · 빈 목록). 배치는 19 그대로 (받는 종류만 늘었다 — 옛 클라이언트는 형식 오류로 끊으므로 번호를 올린다, ADR-0151).
프로토콜 21 (v0.12 ST-06-5): 명령 EditContent (5.1 태그 8) 끝에 propagate bool — Prefab 을 이미 있는 개체에 전한다 (ADR-0158).
프로토콜 22 (v0.12 RT-06-11): ServerStats 끝에 엔진 시스템 표 varint n (≤ 32) × {name str(48), stage u8, calls varint, nanos varint,
maxNanos varint} — 서버의 진단 시계 (ADR-0161).
메시지 하나 = Transport 패킷 하나. 예약된 id(`[계획]`)를 받거나, 남는 바이트 · 상한 초과 · 잘못된 열거 값이면 형식 오류 → 연결을
끊는다 (ProtocolError). 구현: `network/protocol/Messages.{hpp,cpp}`.

### 5.1 Command 페이로드 (`network/protocol/CommandCodec`)

```text
종류 태그 u8 (값 고정): 1 CreateEntity · 2 DeleteEntity · 3 MoveEntity · 4 AddComponent · 5 RemoveComponent · 6 ChangeComponent ·
                       7 PaintTerrain · 8 EditContent (12C) · 20 Pause · 21 Resume · 22 Step · 23 SetSimulationSpeed ·
                       24 GameControl (프로토콜 9) · 30 PlayerAction (프로토콜 10) · 31 PlayerSignal (프로토콜 15)
EditContent  종류 u8 (0 prefab · 1 rule · 2 behavior — 그 밖은 형식 오류), id str(64), 값 JSON 텍스트 (객체 또는 null)
GameControl  op u8 (1 start · 2 abort — 그 밖은 형식 오류). 권한 = 실행 제어 (admin 부터)
PlayerAction action id str(64), position f32 × 2 (유한). 권한 = 플레이어 행동 (player 부터). 대상은 서버 시뮬레이션이 고른다
PlayerSignal name str(64), value i32. 권한 = 플레이어 행동 (player 부터). 선언 · 범위 · perTick 은 서버 시뮬레이션이 본다 (11 6.1장)
(태그 없음) PlayerJoin · PlayerLeave — 서버 내부 명령 (v0.5 M2-T5 (4a), ADR-0093). ServerHost 가 접속 · 역할 바꿈 · 나감 · 월드 바꿈 뒤 맞추기 때
             시뮬레이션의 플레이어 표에 넣는다. 와이어 형식이 없다 — 프로토콜 번호 그대로 (15)
엔티티 참조  NetEntityId varint          좌표 · 속도  f32 (유한해야 한다)          타일  zigzag varint (i32 범위)
컴포넌트 값 · 패치  JSON 텍스트 (≤ 16 KB, 파싱되어야 한다 — 리플렉션 JsonReader 가 적용)   prefab · material id  str(64)
개수 상한   대상 4096 · 컴포넌트 64 · 칠할 타일 4096 · 브러시 반지름 31 · 한 틱 3600 (03 4.1 · SimulationWorld 상수)
```

---

## 6. Replication

### 6.1 원칙

```text
- 서버는 클라이언트별로 마지막으로 ack 된 스냅샷(baseline) 을 기억한다 (최근 32개 송신 기록 유지).
- 스냅샷 = baseline 이후 변경분: Spawn, Despawn, 변경된 Replicated 컴포넌트, 이번 구간 Event.
- 손실 스냅샷은 재전송하지 않는다. 다음 Delta 가 더 오래된 baseline 에서 계산되어 자연 복구된다.
- baseline 이 32개 송신 기록보다 오래되면 해당 클라이언트에 Bulk EntityBaseline 으로 재동기화.
```

Phase 10A 구현 (`network/replication/ReplicationWriter`, ADR-0025) — 위 원칙을 이렇게 푼다:

```text
"바뀜"      changedAt > 기록의 stamp. stamp = SimulationWorld::changeStamp — tick() 마다 max(이전 + 1, 틱) 로 오르는 순번이라
            일시정지 편집 단계(같은 틱)도 잡힌다 (02 8장). 일시정지가 없으면 틱 번호와 같다.
기록        클라이언트마다 보낸 스냅숏 32 개. 기록 = netId 오름차순 {netId, mask, stamp, pendingSpawn}.
            B = 가장 최근 ack 된 기록, inflight = B 이후 보낸 기록들 (받는 쪽이 무엇을 적용했든 맞도록 합을 본다)
spawn       B 에 없음 (또는 pendingSpawn) → 복제 컴포넌트 전부 + Opaque(render.* JSON 텍스트, spawn 때만)
update      바뀐 컴포넌트 (B 에 없던 것 · changedAt > stamp), 또는 mask 가 B · inflight(OR) 와 다르면 mask 만이라도
despawn     (B ∪ inflight) − 지금. ack 될 때까지 매번
예산        bytesPerSnapshot 를 넘으면 나머지 spawn · update 는 미룬다 (기록은 B 의 것을 이어 받는다 — B 에 없고 inflight 에만
            있으면 pendingSpawn). 시작 위치를 돌려 가며 (round-robin — 11 에서 우선순위로 바뀜, 6.3). despawn 은 예산 밖
다시 맞추기 ack 된 기준이 기록 밖으로 밀려났고 epoch 의 첫 스냅숏도 밀려났으면 epoch++ 하고 기준 없이 처음부터 (EntityBaseline 대신)
지형        청크 revision 이 이 클라이언트에 마지막으로 보낸 것과 다르면 TerrainChunk (Bulk · 신뢰 — 보낸 것으로 친다), 스냅숏당 64 청크
            (11: 관심 청크만, 중심에서 가까운 것부터 — 8장)
Event       [계획] (6.2 events[])
```

### 6.2 Snapshot 패킷

```text
Snapshot {
  snapshotId   u32
  serverTick   u64 (varint)
  baselineId   u32            (0 = 없음, 전체)
  ackedCommandSeq u32         (이 클라이언트 명령 중 적용 완료된 최대 seq)
  spawns[]     { netId, prefabId u64, components[] { stableId, version, fields(bitstream) } }
  updates[]    { netId, components[] { stableId, changedFieldMask?, fields } }
  despawns[]   { netId }
  events[]     { type, netIds[], payload }
}
```

`updates`의 컴포넌트는 처음에는 **컴포넌트 전체 필드**를 보냅니다. 필드 단위 마스크는 측정 후 최적화입니다.

Phase 10A 와이어 (`network/protocol/Messages`) — 위 설계와 다른 점: spawns · updates 를 한 목록으로 합쳤고(spawn 비트),
컴포넌트 번호는 stableId 대신 Welcome.replicated 표의 칸 (u8), prefabId · version · ackedCommandSeq · events 는 없다
(명령 결과는 CommandResult 가 따로 준다).

```text
Snapshot {
  snapshotId varint (epoch 안에서 1 부터) · epoch varint · baselineId varint (0 = 없음) · serverTick varint
  paused bool · speed f32 · complete bool (예산 때문에 미룬 엔티티가 없다)
  entities[] { netId varint, spawn bool, mask varint (u64: bit i = 표의 칸 i — 받는 쪽은 mask 에 없는 것을 뗀다),
               components[] { index varint, bytes (길이 + BinaryCodec 바이트, 09 5장 — 모르는 칸은 건너뛴다) },
               opaque str (spawn 일 때만, ≤ 16 KB) }
  despawns[] netId varint
}
상한  엔티티 2^20 · 컴포넌트 64 · 컴포넌트 값 64 KB · 메시지 16 MB
```

### 6.3 서버 측 (Stage 18)

```text
for client in clients (clientId 오름차순):
  relevant = Interest.relevantEntities(client)
  for e in relevant (netId 오름차순):
     미스폰 → Spawn (Replicated 전체)
     else for T in Replicated (stableId 오름차순): pool<T>.changed[e] > client.ackedTick → Update
  (client.known − relevant) ∪ destroyedLog ∩ client.known → Despawn  (ack 될 때까지 반복 포함)
  우선순위 정렬: 선택·소유 엔티티 > 카메라 중심 거리 > 마지막 전송 후 경과
  바이트 예산(기본 256 KB/s ÷ snapshotRate) 초과분은 다음 스냅샷으로 이월
  직렬화 바이트 → Net IO 스레드
```

Phase 10A: Interest 없이 모든 엔티티 (netId 오름차순), 우선순위 대신 round-robin (11 에서 아래로 바뀜). ServerHost 의 Sim 절반이
스냅숏 간격마다 (일시정지 중에도 — 편집이 보이게) `ReplicationWriter::build` → 메시지를 Net 절반으로. 예산 =
GenesyraServer `--snapshot-kbps` (기본 256, 0 = 제한 없음) × 1024 × 간격 ÷ 30. 10B: 간격은 실제 시간 (2 ÷ 30 초 = 15 Hz,
속도 배율과 무관 — ×8 에서도 클라이언트 적용 · 대역폭이 같다. 단계 시각이 흔들려도 간격의 1/4 까지 당겨 보낸다). 같은 때에
선택 상세를 요청한 클라이언트에 InspectResult.

Phase 11 (ADR-0027) — `relevant` 와 우선순위:

```text
훑기       스냅숏마다 한 번 (클라이언트 수와 무관): 엔티티마다 복제 상태 · core.transform 위치 → 청크 (위치 없으면 "늘 보낼 것")
relevant   클라이언트마다: 관심 청크 비트맵(8장) 안의 엔티티 ∪ 늘 보낼 것(Inspect 로 선택한 개체 · 위치 없는 개체)
           관심 밖으로 나간 것 = 지금 없는 것 → 6.1 의 despawn 이 그대로 (ack 까지 매번). 다시 들어오면 spawn
우선순위   예산이 있을 때만 (없으면 netId 순 그대로): 늘 보낼 것 → spawn(이 클라이언트가 모르는 것) → update.
           같은 단계 안에서는 점수 = 관심 중심까지 거리(칸) − 미룬 틱 × 0.5 칸 (agingTilesPerTick), 작은 것부터.
           미룬 시각은 클라이언트별로 처음 미룬 changeStamp 를 기억하고 보내면 지운다 — 멀리 있는 개체도 결국 간다
           (소유 개체 — Phase 12. 카메라 중심 = 관심 사각형 중심)
통계       ReplicationStats.relevant · relevantChunks (네트워크 패널 "관심 영역"), lastCollectMs (sbx_bench)
```

Phase 15B ([ADR-0038](adr/0038-sim-50k-tag-class-index-own-entity-parallel-writes.md), 14 7.12) — 메시지 바이트는 그대로:

```text
훑기       복제 mask = 풀마다 한 번 훑어 엔티티 index 표로 (엔티티 × 풀 contains 대신), netId 정렬 = 기수 정렬,
           청크별 목록(청크 안 netId 순) + 위치 없음 · 경계 밖 목록을 같이 만든다
relevant   관심 청크의 목록 ∪ 위치 없음 ∪ 늘 보낼 것 → 정렬 (월드 전체를 클라이언트마다 훑지 않는다)
인코딩     (엔티티, 컴포넌트) 바이트를 build 마다 한 번 — 아레나에 두고 클라이언트들이 복사해 쓴다 (값 · netId 변환이
           클라이언트와 무관). 같은 개체를 많이 볼수록 이득 (클라 16 · 월드 전체 219 → 127 ms)
[계획]     스냅숏 만들기를 Net 스레드로 · 메시지 아레나 (컴포넌트마다 vector 를 없앤다), 양자화 · 필드 마스크
```

### 6.4 클라이언트 측

```text
수신 → snapshotId 가 최신보다 오래되면 폐기
Spawn  → ClientWorld.create + NetEntityMap 등록 (이미 있으면 덮어쓰기)
Update → NetEntityMap 조회 → 컴포넌트 기록 → SnapshotBuffer 에 Transform 기록
Despawn→ 파괴 + tombstone[netId] = snapshotId (baseline 보다 오래되면 정리)
EntityRef 필드 → netId 를 로컬 EntityId 로 변환, 모르면 대기 목록 (다음 Spawn 시 연결)
Event  → AudioExtraction / 이펙트
ack    → 다음 SnapshotAck 에 lastSnapshotId + 최근 32개 수신 비트마스크
```

Phase 10A 구현 (`network/client/ClientWorld`, ClientSession 이 쓴다):

```text
버림    epoch 이 작음 · snapshotId ≤ 마지막 적용 (늦은 옛 패킷 — tombstone 대신: 적용이 단조라 despawn 된 엔티티가 되살아나지 않는다)
새 epoch 모두 지우고 시작
적용    despawns → 파괴. entities → 없으면 만든다 (spawn 비트가 없어도 — 방어), mask 에 없는 것을 떼고 받은 값을 쓴다 (멱등)
EntityRef netId → 로컬 EntityId, 모르면 null [계획 — 대기 목록]
표본    core.transform 이 바뀔 때마다 (serverTick, 위치, 회전) 둘 (직전 · 지금). 직전 표본의 틱은 적어도 직전 스냅숏의
        틱 (멈췄다 움직인 개체 — 10B) — 보간 9장
지형    TerrainChunk → WorldGrid 에 쓰고 로컬 revision 을 올린다. Welcome 보다 먼저 온 것은 모아 두었다가 적용
ack     적용한 스냅숏마다 SnapshotAck{epoch, snapshotId} (비트마스크 없음 — 서버는 가장 최근 ack 만 기준으로 쓴다)
Event   [계획]
```

### 6.5 대역폭 추정 (설계값, 측정 아님)

```text
가시 엔티티 2,000, 이동 중 50%, 위치 2×16bit + 회전 8bit + netId varint ≈ 9 B
→ 1,000 × 9 B × 15 Hz ≈ 135 KB/s (무압축). 상한 256 KB/s.
```

---

## 7. NetEntityId

```text
표현     u32 id (0 = invalid). 세션 epoch(u8)는 Welcome 에서 공유, 패킷에는 id 만.
부여     서버가 엔티티 생성 시 nextNetId++ (재사용 없음). 30 TPS 로 매 틱 1,000 개 생성해도 39시간.
         고갈 임박(2^32 − 2^24) 시 서버가 경고하고 다음 재시작에서 epoch++ 후 0부터.
클라      NetEntityMap: unordered_map<NetEntityId, EntityId> + 역방향 (조회 전용 → 04 4.2 위반 아님)
          Phase 10A: ClientWorld 안의 표 (ClientWorld::find · entities)
```

| 문제                                         | 해결                                                            |
|----------------------------------------------|-----------------------------------------------------------------|
| 슬롯 재사용으로 옛 참조가 새 엔티티를 가리킴 | NetEntityId는 EntityId 슬롯과 무관, 재사용 없음                 |
| Despawn 손실                                 | ack될 때까지 매 스냅샷에 포함                                   |
| 늦은 옛 스냅샷이 despawn된 엔티티를 되살림   | 순차 채널 + tombstone                                           |
| 컴포넌트 내 엔티티 참조                      | `Hint::EntityRef` → 전송 시 netId, 수신 시 로컬 EntityId        |
| 세이브                                       | NetEntityId 저장 안 함. saveId 사용 ([09](09-SERIALIZATION.md)) |

---

## 8. Interest Management

```text
Subscribe{chunks}: 클라이언트가 카메라 가시 영역 + 1청크 여유를 보낸다 (변경 시만, 최대 2 Hz)
서버:
  relevantChunks   = subscribed ∩ 존재 청크 (상한 256청크/클라이언트)
  relevantEntities = SpatialIndex.queryChunk(c) for c in relevantChunks
                   ∪ alwaysRelevant (월드 전역 엔티티, 해당 클라이언트 소유·선택 중인 엔티티)
히스테리시스: 구독 해제는 2초 지연 → 경계 왕복 시 Spawn/Despawn 폭주 방지
지형: 새로 구독한 청크는 Bulk TerrainChunk (클라이언트가 같은 revision 을 캐시하면 생략)
```

Chunk System과 Interest가 **같은 ChunkCoord 분할**을 씁니다. 추가 공간 자료구조가 없습니다 ([05](05-WORLD.md)).

Phase 11 구현 (`ReplicationWriter::setInterest` · `setAlwaysRelevant`, ADR-0027) — 위 설계와 다른 점:

```text
구독 형식   청크 목록이 아니라 사각형 하나 (양끝 포함) 또는 all. 256 청크 상한 없음 — 줌 아웃하면 다 보이고 예산이 양을 정한다.
            클라이언트: 카메라 visibleRect + 1 청크 여유 → 월드 경계로 자른다 → 경계 전체면 all (NetworkSession::interestFor)
판정        청크 비트맵 (월드 경계 크기) — 엔티티의 청크 = core.transform 위치를 내림한 타일의 청크. SpatialIndex 는 쓰지 않는다
            (스냅숏마다 위치를 한 번 훑는 편이 같은 값을 낸다 — 50k 4 ~ 7 ms, sbx_bench net.snapshot 훑기)
히스테리시스 사각형에서 빠진 청크는 30 스냅숏(15 Hz 에서 2 초, interestLingerSnapshots) 동안 관심에 남는다. 시간이 아니라 스냅숏
            수 — 일시정지 · 속도 배율 · Inline 시험에서 결정적. all → 사각형 전환은 남기지 않는다 (줌 인 직후 한 번에 줄인다)
alwaysRelevant  Inspect 로 선택한 개체 (서버가 Inspect 요청을 그대로 쓴다) · 위치 없는 개체. 소유 개체 [계획 Phase 12]
지형        관심 청크 중 보낸 revision 과 다른 것만, 중심에서 가까운 것부터 스냅숏당 64. 관심에서 빠진 청크는 클라이언트가 그대로
            들고 있다 (돌아왔을 때 같은 revision 이면 다시 안 보낸다 — "캐시"). 관심 밖에서 바뀐 청크는 들어올 때 보낸다
```

---

## 9. 클라이언트 보간

```text
serverTimeEstimate: Snapshot.serverTick 수신 시각들의 지수 평활 (RTT/2 보정)
renderTick = serverTimeEstimate − interpDelay (분수 틱)
SnapshotBuffer: 최근 32개 (serverTick, netId → Transform)
pos = lerp(a.pos, b.pos, α), 회전은 최단 각도 보간
순간이동: 한 구간 이동 > maxSpeed × 구간 × 4 → 스냅 (RTS TickInterpolator 규칙)
버퍼 고갈: 최대 1 구간 외삽, 이후 정지
```

Phase 10B 구현 (ADR-0026) — SnapshotBuffer 32 대신 엔티티별 표본 둘 (엔티티마다 바뀐 스냅숏이 다르다 — 예산 · 변경 없음):

```text
InterpolationClock (network/client)
  est(now)   = base + (now − t) × 30 × speed. 스냅숏마다 오차의 0.1 만 당긴다 (지터 평균), 0.5 초 넘게 어긋나면 다시 맞춤.
               마지막 스냅숏보다 0.25 초 몫 넘게 앞서지 않는다 (스냅숏이 끊기면 멈춘다)
  renderTick = est − 0.1 초 몫 (스냅숏 간격 1.5 배), 앞으로만 (다시 맞춘 직후 · 속도가 바뀐 직후는 예외)
  일시정지    renderTick = 마지막 serverTick (편집이 바로 보인다). 재개하면 멈춘 자리에서 이어 간다
sampleTransform (ClientWorld 표본 직전 · 지금)
  renderTick 이 둘 사이면 선형 · 회전은 최단 각도, 밖이면 끝값 (외삽 없음 [계획]), 같은 틱(일시정지 편집)이거나 한 구간에
  8 칸 넘게 움직였으면 지금 값 (순간이동)
GenesyraClient: 프레임마다 SpriteExtraction 이 renderTick 으로 위치를 정한다 (06 9장)
```

---

### 9.x 클라이언트 예측 (게임마다 선택) [계획 v0.7]

기본은 이 장의 보간 그대로 (network.model = "snapshot"). "predicted" 게임은 자기 개체만 Client 고정 Tick 에서 예측하고 스냅숏의 ack 로
맞춘다 (다시 돌리는 틱 상한 · 오차 계측). 프로토콜은 PlayerSignal (15, v0.5) 다음 번호에서 InputFrame · ack 를 더한다.
[22](22-RUNTIME-V2.md) 4장, [ADR-0087](adr/0087-client-fixed-tick-prediction-opt-in.md). 외부 서비스용 NetworkModule (v0.8 — 서버만) 은 이
Transport 와 다른 모듈 · 스레드다 (22 7장).

## 10. 데이터 흐름

```text
── Client → Server ───────────────────────────────────────────────
Editor/Input → SimCommand{seq} → ClientSession.outbox → [Net IO] BitWriter → Control
 → Server [Net IO] 역직렬화 + 형식 검증 → CommandValidator (순번 · 속도 제한 · 권한 — 월드를 보지 않는다, ADR-0024)
     거절 → CommandResult{Rejected, appliedTick 0}      통과 → Simulation inbox (배치 swap)
 → [Sim] executeTick = currentTick + 1 → CommandQueue → [Stage 2] 적용 (대상 · 콘텐츠 · 값 검사 — 거절도 CommandResult)
 → ReplayRecorder [계획 — 서버 --record-replay]

── Server → Client ───────────────────────────────────────────────
[Stage 18] Replication → 클라이언트별 바이트 → [Net IO] Snapshot/Bulk
 → Client [Net IO] → Main inbox → ClientWorld 적용 · SnapshotBuffer · ack
 → Interpolation → Extraction → Render

── 주기 ──────────────────────────────────────────────────────────
Simulation 30 TPS ≠ Snapshot 15 Hz (2틱마다, 틱 경계 정렬) ≠ Render 60+ FPS
```

---

## 11. 보안·견고성 최소선

```text
- 모든 수신 길이·개수에 상한. 초과 → 연결 종료 (BitReader 는 경계 검사 실패 시 예외가 아니라 error 상태)
- 명령 속도 제한 (03 4.1)
- 서버는 클라이언트가 보낸 executeTick·netId 소유권을 신뢰하지 않는다
- 콘텐츠 JSON(ChangeRule 등) 은 크기 상한 + 스키마 검증 후 적용
- 암호화 없음 (ENet) — LAN/신뢰 환경 한정임을 문서·UI 에 명시
```

---

## 12. 필수 테스트

```text
- BitWriter/Reader 왕복, 경계 초과 시 error                                         ✅ Phase 9 (test_bitstream · test_messages)
- 핸드셰이크: 버전 불일치, contentHash 불일치, 재접속 토큰                          ✅ Phase 11 (test_server_host — 토큰 · 이어 받기 · 만료)
- 명령: 다음 틱 스탬프 · 결과 · 월드 거절 · 권한 · 속도 제한 · 종료 틱                ✅ Phase 9
- Transport: Loopback · Simulated(지연 · 손실 · 순서, seed) · ENet(실제 UDP, 3 채널)    ✅ Phase 9 (test_transport · test_enet)
- 서버 + 클라이언트 두 프로세스 (GenesyraServer + sbx_net_probe, 실제 UDP)           ✅ Phase 9 (CTest net_server_probe_smoke)
- Loopback 수렴: 서버 틱 T 상태 == 클라 복제본 (Replicated 필드, 양자화 오차 허용)   ✅ Phase 10A (net_convergence — 바이트 비교)
- SimulatedTransport(100 ms, 지터 20 ms, 손실 5%, 재정렬) 에서 수렴                   ✅ Phase 10A (+ 64 KB/s 예산)
- Despawn 손실, 늦은 스냅샷 tombstone, EntityRef 대기 목록                           ✅ 대기 목록 빼고 (test_replication)
- 보간 시계 · 표본 보간 · 선택 상세 · 로컬 서버 · ×8 에서도 15 Hz                     ✅ Phase 10B (test_client_view)
- GenesyraClient 가 로컬 · 원격 서버에 접속 (콘텐츠 다시 맞추기 · 권한 거절 · 끊김)    ✅ Phase 10B (test_network_session)
- Interest: 관심 밖 despawn · 다시 들어오면 spawn · 히스테리시스 · 늘 보낼 것 · 관심 청크 지형 ✅ Phase 11 (test_interest)
- 예산 우선순위: 가까운 것 먼저 · 미룬 개체도 결국 · spawn 먼저                      ✅ Phase 11 (test_interest)
- 다시 접속: 같은 번호로 돌아오고 그동안 옛 복제본을 그린다 · 60 초 넘으면 실패      ✅ Phase 11 (test_network_session)
- 대역폭: 50k 월드에서 클라이언트당 바이트가 가시 엔티티 수에 비례                  ✅ Phase 11 (sbx_bench net.snapshot, 14 7.11)
- 월드 요청: 저장 · 목록 · 불러오기 · 같은 배치 거절 · 기록 → 재생 · 재생 제어      ✅ Phase 12D (test_world_ops)
- 새 generation 스냅숏은 WorldChanged 까지 쥔다 · 이른 WorldChanged                 ✅ Phase 12D (test_world_ops)
- 두 클라이언트 동시 편집 수렴 · 역할 × 명령 권한 표 (서버 끝까지)                  ✅ Phase 12D (test_multi_client)
```

---

## 13. 구현 (Phase 9 · 10A · 10B · 11 · 12D)

```text
network/transport/   Transport.hpp (INetworkTransport · Endpoint · DisconnectReason) · LoopbackTransport(+ LoopbackNetwork 허브,
                     시험용 severAll — 모든 연결을 시간 초과로 끊는다, 11) · SimulatedTransport · EnetTransport — 구현은 Nexoryta 패키지 (pimpl, 변환은
                     NexorytaInterop — <nexoryta/…> 는 이 폴더의 .cpp 에만, ADR-0293)
network/protocol/    BitStream · Messages (카탈로그 · encode/decode · Role · RejectReason) · CommandCodec (5.1)
network/server/      ServerHost (Net 절반 + Sim 절반, Inline | Threaded — 12D: 월드 요청 · 월드 바꾸기 · 리플레이 기록 · 재생) ·
                     CommandValidator · LocalServerHost (싱글플레이 — ServerHost + Loopback, 역할 Owner · 예산 없음, 10B ·
                     저장 폴더 --saves, 12D)
network/client/      ClientSession (핸드셰이크 · 명령 · 결과 · 통계 · 복제 적용 · ack · 선택 상세) · ClientWorld (복제 월드,
                     6.4) · InterpolationClock (9장)
network/replication/ ReplicationWriter (6.1 · 6.3 · 8장 관심 · 우선순위 — Simulation 스레드) · Inspect (InspectResult 만들기)
core/scenarios/      WorldSource (시나리오 이름 · 게임 프로젝트 · 세이브 폴더 → 월드 — 서버 --world 와 클라이언트 --world 가 같이)
core/serialization/  BinaryCodec (컴포넌트 값 바이트, 09 5장 — 구현은 Serivexa 패키지, ADR-0294)
apps/server          GenesyraServer --world <시나리오 | 게임 프로젝트 | 세이브 폴더> … (15-BUILD 7장)
tools/net_probe      sbx_net_probe — 접속 · 명령 · 통계 확인 도구
apps/client          GenesyraClient --world (LocalServerHost) · --connect (원격) — NetworkSession (06 9장, 10B)
```

ServerHost 스레드 (01 5장, ADR-0024):

```text
Net IO 스레드     transport.wait(2 ms) → poll → 핸드셰이크 · 검사 → inbox · 결과 송신 · outbox 비우기 → flush
Simulation 스레드 30 TPS × speed 로 틱. inbox → executeTick 스탬프 → ScenarioRunner.step → 네트워크 명령의 결과만 outbox
                  (시나리오가 넣은 명령은 issuer 가 같아도 가리지 않는다 — (issuer, sequence) 집합). 1 초마다 ServerStats.
                  3 틱 넘게 밀리면 기준점을 다시 잡는다 (overruns, 03 3장)
                  스냅숏 간격(실제 시간)마다 ReplicationWriter::build + InspectResult (roster · ack · Inspect 요청 · Subscribe 는
                  Net 절반이 큐로 넘긴다 — Inspect 집합은 alwaysRelevant 로도) → outbox (Phase 10A · 10B · 11)
토큰 표           Net 절반에만 (월드와 무관). 끊긴 토큰은 netStep 마다 만료 검사 (Phase 11)
월드 요청 (12D)   Net 절반이 권한으로 거른 WorldOp 을 큐로 → Sim 절반이 틱 사이에 (inbox 를 넣기 전). 월드를 바꾸면 그 배치의 명령은
                  거절. 재생 중에는 ScenarioRunner.step 대신 ReplayPlayer.step (재생 배율로 단계 간격을 나눈다)
멈추기            Sim 멈춤 → (기록 중이면 리플레이를 쓴다) → Net 멈춤 → 모두에게 Disconnect{ServerShutdown} + 끊기 → drain(300 ms)
```
