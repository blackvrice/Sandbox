# ADR-0294. 컴포넌트 바이너리 와이어를 Serivexa 바이너리 패키지로 — 유일한 길, 옛 코덱 삭제

- 상태: **Accepted** · 날짜: 2026-12-10
- 관련: [ADR-0292](0292-axiontela-foundation-package.md) (Axiontela), [ADR-0293](0293-nexoryta-network-package.md) (Nexoryta — 같은 방식:
  고정 판 · SHA-256 · 바이너리 · Axiontela 판 맞춤), [ADR-0025](0025-replication-change-stamp-records-epochs.md) (복제),
  [ADR-0059](0059-script-components-schema-dynamic-pool-name-order-catalog.md) (동적 컴포넌트), [ADR-0279](0279-ci-windows-only-until-linux-macos-devices.md) (Windows 만 CI),
  문서 [09-SERIALIZATION](../09-SERIALIZATION.md) 5장, [08-NETWORK](../08-NETWORK.md) 6장, [15-BUILD](../15-BUILD.md) 5.4

## 맥락

컴포넌트 값의 바이너리 와이어 (`core/serialization/BinaryCodec.hpp` — 복제 스냅숏 · 세이브의 컴포넌트 바이트, 09 5장) 는 게임과 무관한 범용
코덱 (LEB128 · zigzag · IEEE 비트 · 길이 붙은 문자열 · 개수 붙은 배열) 이라 독립 SDK [Serivexa](https://github.com/blackvrice/Serivexa) 의
`serivexa::binary::legacy` 코덱으로 옮겼다. Serivexa v0.1.0 (2026-12-09 릴리스, Axiontela 0.1.0 위 — EXACT) 은 이 형식을 그대로 구현하고
옛 Genesyra 코덱을 오라클로 견주는 시험을 갖는다.

첫 단계 (PR #8 — `SBX_USE_SERIVEXA`, 기본 OFF) 는 master 가 아닌 `feature/axiontela-integration` 에 병합돼 master 에 들어오지 않았다.
그 코드 (다리 · 시험) 를 master 위로 옮기며 선택 옵션 없이 유일한 구현으로 만든다.

## 결정

1. **Serivexa 가 유일한 구현이다.** 옛 `ByteWriter` · `ByteReader` · `BinaryWriteVisitor` · `BinaryReadVisitor` 를 엔진에서 지우고,
   `binaryWrite` · `binaryRead` (내장 컴포넌트의 `componentToBinary` · `componentFromBinary`, 동적 컴포넌트의 카탈로그 `writeBinary` ·
   `readBinary`) 가 Serivexa legacy Archive 를 쓴다. BinaryCodec.hpp 에 남는 것: `EntityRefCodec` · `kMaxBinarySequence` · reflect 방문을
   Archive 로 넘기는 다리 (`serivexa_bridge::FieldBridge` — EntityId 는 여기서 EntityRefCodec 으로 와이어 u64), Vec2 · Vec2i 의
   `serivexa::TypeAdapter` (Serivexa 는 게임 타입을 모른다). 다리는 Archive 의 `write` · `read` (값 하나) 를 부르고 `field(name, …)` 는
   쓰지 않는다 — field 는 필드마다 오류 경로 (이름을 std::string 으로) 를 쌓아 복제 스냅숏 만들기가 30 ~ 50 % 느려졌다 (측정 — 결과 참고).
   위치 기반 형식이라 이름은 와이어에 없고 바이트는 같다. 잃는 것은 실패 메시지의 필드 경로뿐 (Genesyra 는 성공 · 실패만 본다).
2. **바이트를 바꾸지 않는다.** 옛 코덱은 `tests/unit/network/test_serivexa_binary.cpp` 안에 기준 (reference) 으로만 남아, 엔진 컴포넌트 27 종 ×
   무작위 값 (NaN 비트 · 정수 전체 범위 포함) × EntityRefCodec 있음/없음 의 쓰기 바이트, 변형한 입력의 수용/거절, 받은 값을 견준다.
   동적 컴포넌트 (모든 필드 종류) 도 같은 기준으로. `kProtocolVersion` · 세이브 판 · 골든 WorldHash 는 그대로다.
3. **기본 PACKAGE** — `serivexa.lock.json` 의 판 (EXACT) · 플랫폼 URL · SHA-256 으로 받아 `SERIVEXA_CACHE_DIR` 에 두고 `find_package`
   (`cmake/SerivexaDependency.cmake` — Serivexa 패키지 `lib/cmake/Serivexa/consumer/` 의 사본). SYSTEM · SOURCE 는 `SBX_SERIVEXA_MODE` 로.
   잠금 파일의 `sdks.Axiontela` 는 `axiontela.lock.json` 과 같아야 한다 — 다르면 구성이 멈춘다. 잠금 파일에는 Windows x64 패키지만 둔다.
4. BinaryCodec 이 헤더 템플릿이라 `Serivexa::Binary` 는 GenesyraCore 의 **PUBLIC** 의존이다 (Nexoryta 와 다르다 — 소비자가 템플릿을
   인스턴스화한다). 대신 `<serivexa/…>` 를 include 하는 곳은 core/serialization 뿐이다 (tools/check_includes.py — 자체 시험 37 → 38).
   패키지는 Debug · Release 만 — RelWithDebInfo · MinSizeRel 은 Release lib 로 (`MAP_IMPORTED_CONFIG_*`).

## 결과

- 와이어 · 세이브 · 리플레이 · 골든 WorldHash 는 바뀌지 않는다 (위 2 의 시험 + CTest 의 `det_*_golden` · `det_replay_*` · 복제 시험).
- 성능 (sbx_bench net.snapshot, Release, 같은 PC, master ↔ 이 변경 번갈아 3 회씩 — 측정값, 중앙값): field 를 쓴 첫 다리는 스냅숏 만들기
  1 명 · 전체 관심 18.9 → 33.6 ms, 4 명 · 화면 8.1 → 14.1 ms 로 느렸다. write · read 다리는 17.3 → 15.6 ms, 7.4 → 5.8 ms, 16 명 · 전체
  198.9 → 160.9 ms — 실행 간 편차 (±25 %) 안에서 같거나 빠르다. 클라이언트당 바이트는 모든 경우 같다.
- 새 구성은 처음 한 번 Serivexa 패키지를 받는다 (Windows 약 7.8 MB). 오프라인이면 캐시에 같은 아카이브를 두거나 SYSTEM.
- 코덱의 버그 · 기능은 Serivexa 저장소에서 고치고 새 판을 낸 뒤 잠금 파일을 올린다 (15-BUILD 5.4 — 단독 커밋, 위 시험 · 골든 같음).
- 서버 (GenesyraServer) 도 Core 를 통해 Serivexa 를 링크한다 — 그래픽 · 창 헤더가 아니라 경계 규칙 (AGENTS 4장) 에 걸리지 않는다.
- **Linux · macOS** 패키지는 Serivexa 릴리스에 있지만 이 저장소는 그 플랫폼을 빌드 · 시험하지 않아 (ADR-0279) 잠금 파일에 두지 않는다 —
  그 플랫폼은 `-D SBX_SERIVEXA_MODE=SOURCE`. 장치가 생기면 검증 뒤 더한다.
- 얻는 것: 코덱 구현 (BinaryCodec.hpp 284 줄 → 143 줄) 이 이 저장소에서 빠지고, 다른 직렬화 (JSON 등) 를 같은 SDK 로 옮길 길이 열린다.
  포기하는 것: 코덱을 고치며 바로 시험하려면 SOURCE 모드.
- 대안: (가) PR #8 처럼 `SBX_USE_SERIVEXA` 선택 옵션 (옛 코드를 `#else` 로) — 두 구현을 같이 고쳐야 해 하지 않았다 (ADR-0292 · 0293 과 같은
  판단). (나) 기준 구현 없이 고정 바이트 골든만 — 무작위 · 변형 입력의 수용/거절까지 보려면 기준 구현이 필요하다.
- 재검토: JSON 직렬화 (JsonVisitor) 를 Serivexa 로 옮길 때 새 ADR.
