# ADR-0293. 네트워크 전송 구현을 Nexoryta 바이너리 패키지로 — 유일한 길, 옛 구현 · external/enet 삭제

- 상태: **Accepted** · 날짜: 2026-12-09
- 관련: [ADR-0292](0292-axiontela-foundation-package.md) (Axiontela — 같은 방식: 고정 판 · SHA-256 · 바이너리 · 전달),
  [ADR-0024](0024-network-foundation-enet-serverhost-two-halves.md) (ENet · ServerHost), [ADR-0010](0010-enet-transport.md) (ENet 선택),
  [ADR-0115](0115-studio-test-session-processes-net-sim.md) (--net-sim), [ADR-0279](0279-ci-windows-only-until-linux-macos-devices.md) (Windows 만 CI),
  문서 [08-NETWORK](../08-NETWORK.md) 2 · 13장, [15-BUILD](../15-BUILD.md) 5.3

## 맥락

`network/transport/` 의 전송 구현 (LoopbackTransport · SimulatedTransport · EnetTransport) 과 `external/enet` (ENet 1.3.18) 은 게임과 무관한
범용 코드라 독립 SDK [Nexoryta](https://github.com/blackvrice/Nexoryta) 로 옮겼다 (그쪽 docs/MIGRATION.md · docs/analysis/GENESYRA_NETWORK_ANALYSIS.md).
Nexoryta v0.1.0 (2026-12-09 릴리스) 은 이 저장소의 커밋 24e755ff 의 코드를 그대로 빌드해 견주는 오라클 시험을 갖는다:
Endpoint 해석 · Loopback 이벤트 열 · Simulated 의 도착 시각 (설정 7 가지 — 같은 splitmix64 난수 흐름) 이 같고, ENet 은 옛 구현 ↔ Nexoryta 가
양방향으로 접속 · 메시지 · 끊기 이유를 주고받는다. ENet 소스는 바이트 단위로 같다 (Nexoryta 는 심볼 이름에 `nexoryta_enet_` 만 붙인다).
그 사이 이 저장소의 network/transport · external/enet 은 바뀌지 않았다 (24e755ff..90043c9).

## 결정

1. **Nexoryta 가 유일한 구현이다.** LoopbackTransport · SimulatedTransport (흉내 엔진) · EnetTransport 의 옛 구현과 `external/enet` (· `sbx_enet` 타깃 ·
   C 언어 켜기) 를 지운다. `network/transport/` 의 공개 헤더는 `sbx::net` 이름 · 모양 그대로 남고 (`INetworkTransport` · `Channel` · `Endpoint` ·
   `DisconnectReason` · `TransportEvent` — 호출하는 코드는 그대로), 세 클래스는 pimpl 안에 Nexoryta 객체를 둔 얇은 어댑터다.
   변환은 `network/transport/NexorytaInterop` 한 곳 (DisconnectReason · 채널 값이 같다는 static_assert 포함).
2. **Genesyra 에 남는 것**: `INetworkTransport` 와 그 형들 (Transport.hpp), `parseEndpoint` · `disconnectReasonName` (한국어 표시),
   `--net-sim` 해석 (`parseSimulatedLink` — 키 latency · jitter · loss · kbps, 범위 그대로) · `describeSimulatedLink` (표시 글) · `wrapSimulated`.
   SimulatedTransport 는 아무 Genesyra 전송이나 감싸야 하므로 안쪽을 `LegacyTransportBridge` (INetworkTransport → nexoryta::ITransport) 로 넘긴다.
3. **기본 PACKAGE** — `nexoryta.lock.json` 의 판 (EXACT) · 플랫폼 URL · SHA-256 으로 받아 `NEXORYTA_CACHE_DIR` 에 두고 `find_package`
   (`cmake/NexorytaDependency.cmake` — Nexoryta 패키지의 `lib/cmake/Nexoryta/consumer/` 사본). SYSTEM · SOURCE 는 `SBX_NEXORYTA_MODE` 로 남긴다.
   잠금 파일의 `sdks.Axiontela` 는 `axiontela.lock.json` 과 같아야 한다 — 다르면 구성이 멈춘다 (Nexoryta 패키지는 그 판으로 빌드됐다).
4. Nexoryta 는 GenesyraNetwork 의 **PRIVATE** 의존이다. `<nexoryta/…>` 는 network/transport 에서만 (tools/check_includes.py), `<enet/…>` 는
   어디서도 include 하지 않는다. 패키지는 Debug · Release 만 — RelWithDebInfo · MinSizeRel 은 Release lib 로 (`MAP_IMPORTED_CONFIG_*`).
5. 오류: Nexoryta 의 NetworkError → Axiontela Error (같은 형) 로 옮기고, Genesyra 가 받지 않는 코드 (Timeout · Cancelled · OutOfMemory ·
   SystemError — `sbx::kLastErrorCode` 밖) 는 IoError 로. 메시지 앞에 무엇을 하다가 실패했는지 (한국어) 를 붙인다. `send` 의 실패 (끊긴 연결 ·
   범위 밖 채널) 는 옛 계약대로 버린다.

## 결과

- 와이어 · 프로토콜 · `kProtocolVersion` · 세이브 · 골든 WorldHash 는 바뀌지 않는다 (ENet 프로토콜 · 옵션 · 채널 · 끊기 이유가 같다).
- 새 구성은 처음 한 번 Nexoryta 패키지를 받는다 (Windows 약 10.9 MB). 오프라인이면 캐시에 같은 아카이브를 두거나 SYSTEM.
- 전송의 버그 · 기능은 Nexoryta 저장소에서 고치고 새 판을 낸 뒤 잠금 파일을 올린다 (15-BUILD 5.3 — 단독 커밋, net 시험 · 골든 같음).
- **Linux · macOS 패키지는 아직 없다** (Nexoryta CI 가 돌지 않았다). 그 플랫폼의 구성은 `-D SBX_NEXORYTA_MODE=SOURCE` 로 Nexoryta 체크아웃을
  쓴다. 이 저장소의 CI 는 Windows 만이라 (ADR-0279) 막히는 것은 없다.
- 얻는 것: ENet C 소스 (6,509 줄) · configure 검사 · 흉내 · ENet 래퍼 구현이 이 저장소에서 빠진다 (network/transport 는 어댑터 · 변환만 — 639 줄 빼고 430 줄 더함). 포기하는 것: 전송을 고치며 바로 시험하려면 SOURCE 모드.
- 대안: (가) 옛 구현을 `#else` 로 남긴 선택 옵션 (ADR-0292 의 첫 단계) — 두 구현을 같이 고쳐야 해 하지 않았다. (나) Nexoryta 의 형을 그대로
  공개 — 호출하는 코드 (ServerHost · ClientSession · 앱 · 시험) 를 모두 바꿔야 해 하지 않았다.
- 재검토: Nexoryta 가 Linux · macOS 패키지를 내면 잠금 파일에 더한다. 전송 계층 위 (세션 · 메시지) 를 Nexoryta 로 옮길 때 새 ADR.
