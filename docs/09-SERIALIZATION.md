# 09. 직렬화 — Save · Replay · 비트스트림 · 버전

> **규범 문서.** 디스크·와이어 포맷과 버전·마이그레이션 규칙을 정합니다.
> 상태: 3장 Save 와 6장 마이그레이션이 **Phase 4에서 구현됨** (2026-10-05, 3.5 참고). 4장 Replay 는 Phase 5C, 5장 비트스트림은 **Phase 9 에서 구현됨**
> (`network/protocol/BitStream`), 컴포넌트 값 바이트(`BinaryCodec`)는 Phase 10A — 양자화 · 위치 · 회전 압축은 `[계획 — 측정 뒤]`.
> Phase 12D: 서버가 실행 중에 세이브 · 불러오기 · 리플레이 기록 · 재생 (4.1, [ADR-0031](adr/0031-world-ops-generation-replay-playback.md)).
> v0.2: 게임 패키지 .sbpkg · 세이브의 게임 결속 (9장), 오버레이 트리거. v0.3: 스크립트 컴포넌트의 세이브 · 자동 마이그레이션 (6장),
> 스크립트 시스템 상태 world.json scriptSystems (3장), 오버레이 스크립트 overlay/scripts/ (3장) — 2026-10-26.

---

## 1. 원칙

```text
S1. 모든 포맷은 리플렉션 Visitor 하나로 읽고 쓴다. 컴포넌트마다 직렬화 코드를 손으로 쓰지 않는다.
S2. 디스크·와이어에는 stableId, saveId, NetEntityId 만. EntityId·ComponentTypeId·포인터 금지.
S3. 모든 파일은 버전을 갖고, 로더는 지원 범위 밖 버전을 명확한 오류로 거부한다 (조용히 기본값 금지).
S4. 사람이 읽는 포맷(JSON)은 저작·디버그용, 바이너리는 크기·속도가 필요한 곳만.
S5. 로드 순서·키 순서는 정렬되어 있다 (04 4.5).
```

## 2. 버전 체계

| 버전               | 위치          | 바뀌면                                             |
|--------------------|---------------|----------------------------------------------------|
| `WorldVersion`     | `world.json`  | 폴더 구조·파일 집합 변경. 로더 분기                |
| `SchemaVersion`    | `world.json`  | world.json·entities 스키마 변경. 마이그레이션 단계 |
| 컴포넌트 `version` | 컴포넌트 등록 | 필드 구조 변경. 컴포넌트 마이그레이션 체인         |
| `ReplayVersion`    | replay 헤더   | 리플레이 파일 구조                                 |
| `kProtocolVersion` | 핸드셰이크    | 와이어 메시지 ([08](08-NETWORK.md) 5장)            |
| `kSimVersion`      | 리플레이·골든 | 시뮬레이션 규칙 ([04](04-DETERMINISM.md) 6장)      |
| 패키지 `format`    | .sbpkg 머리   | 게임 패키지 구조 (9장)                             |

### 이력

| 항목          | 버전 | 날짜                 | 변경 |
|---------------|------|----------------------|------|
| WorldVersion  | 1    | 2026-10-05 (Phase 4) | 최초 |
| SchemaVersion | 1    | 2026-10-05 (Phase 4) | 최초 |
| ReplayVersion | 1    | (Phase 5)            | 최초 |
| 패키지 format | 1    | 2026-10-20 (v0.2 M5-T2) | 최초 (ADR-0054). world.json 의 선택 키 "game" 도 이때 (worldVersion · schemaVersion 그대로) |
| 패키지 format | 2    | 2026-10-28 (v0.4 M5-T2) | packs — 라이선스 요약 (ADR-0077) |
| 패키지 format | 3    | 2026-11-03 (v0.6 M6-T9) | assets — 프로젝트 에셋 (원본 · .meta, ADR-0090). 에셋이 없는 게임은 2 그대로 쓴다 (0.5 엔진도 열고 바이트가 같다) |

---

## 3. 세이브 (World 패키지)

```text
worlds/<name>/
  world.json
  chunks/<cx>_<cy>.chunk      지형 (바이너리, zstd)
  entities.jsonl              엔티티 1줄 1개 (Persistent 컴포넌트만), saveId 오름차순
  overlay/rules/<id>.json     이 월드가 콘텐츠를 덮어쓴 것 (Phase 12C — 항목 하나에 파일 하나, 팩 파일과 같은 JSON 객체.
  overlay/behaviors/<id>.json   Rule 도 배열이 아니라 객체 하나. 오버레이가 있을 때만)
  overlay/prefabs/<id>.json
  overlay/triggers/<id>.json  (v0.2 M4-T3 — ADR-0052. 선택 폴더라 worldVersion 1 그대로, 옛 엔진은 해시 검증에서 실패)
  overlay/scripts/<id>.json   (v0.3 M5-T2 — ADR-0066. {"id", "source"}, id = "<팩>.<scripts/ 아래 경로를 . 로>". 스크립트 항목이
                              없는 오버레이의 지문은 그대로 — 빈 새 종류는 지문에 넣지 않는다)
  thumbnail.png               (클라이언트가 저장 시 생성, 선택)
```

게임 프로젝트의 월드(`<프로젝트>/worlds/<이름>/`, 매니페스트 `entryWorld`)도 이 형식 그대로입니다 — 맵 형식을 따로 두지 않는다
([ADR-0040](adr/0040-game-project-manifest-world-is-save-folder.md), [18-PLATFORM](18-PLATFORM.md) 5.2).

### 3.1 world.json

```jsonc
{
  "worldVersion": 1,
  "schemaVersion": 1,
  "simVersion": 1,
  "name": "ecosystem01",
  "content": { "packs": ["ecosystem"], "contentHash": "0x…" },
  "seed": "0x1234abcd",
  "tick": 18000,
  "nextSaveId": 52311,
  "chunkSize": 32,
  "bounds": { "minChunk": [0, 0], "maxChunk": [15, 15] },
  "terrainMaterials": ["eco.dirt", "eco.grassland", "eco.water"],     // 저장 당시 인덱스 → id
  "tags": ["animal", "herbivore", "plant", "predator", "prey"],      // 저장 당시 TagSet 비트 → 이름
  "components": { "core.transform": 1, "life.energy": 1, "render.sprite": 1 },  // 저장 당시 버전
  "simulation": { "paused": false, "speed": 1.0 },
  "worldHash": "0x…"                                                  // 저장 시점 해시 (D2 검증용)
}
```

### 3.2 entities.jsonl

```jsonc
{"saveId":101,"prefab":"eco.rabbit","components":{"core.transform":{"position":[12.5,40.25],"rotation":0},"life.energy":{"value":61.5,"max":100,"drainPerSecond":1.5},"render.sprite":{"material":"eco/rabbit"}}}
```

```text
- prefab 은 출처 기록용. 로드 시 Prefab 을 다시 적용하지 않고 저장된 컴포넌트를 그대로 쓴다.
- 스크립트 타이머 (v0.10 RT-06-10, ADR-0138) 는 개체마다 하나 — prefab 없는 개체에 `script.timer` { system, key, dueTick, period } 만.
  로드하면 남은 타이머가 같은 틱에 같은 차례 (saveId) 로 만기한다. 세이브 형식 번호는 그대로 (components 표에 한 줄).
- 월드 상태 (v0.10 RT-06-10, ADR-0139) 는 개체 하나 — `script.state` { revision } 와 defineState 의 상태 컴포넌트들. 로드하면 그 개체 ·
  값을 그대로 쓰고, 팩이 새로 정의한 상태만 다음 틱에 기본값으로 붙는다. 세이브 형식 번호는 그대로.
- EntityRef 필드는 saveId 로 기록 → 로드 2-pass (전부 생성 후 참조 연결).
- 모르는 stableId → Opaque 로 보존 (다시 저장하면 그대로 나간다).
- float 은 최단 왕복 표현(std::to_chars) — 로드 후 비트가 같아야 D2 가 성립한다.
```

### 3.3 청크 파일

```text
header { magic "SBXC", version u16, coord i32×2, revision u64, layerMask u8, compression u8 }
layers  material u16[1024], flags u8[1024], moveCost u8[1024], height i16[1024]   (layerMask 순서)
압축   zstd level 3 (초기 구현은 무압축 허용, compression=0)
```

### 3.4 저장·로드 절차

```text
저장  Simulation 스레드: 틱 경계(EndTick)에서 Persistent 컴포넌트·청크(변경분)·오버레이를 메모리 스냅샷으로 복사
      Worker: 직렬화·압축·임시 파일 쓰기 → 원자적 rename. 틱을 막지 않는다.
      증분: terrainRevision 이 마지막 저장 이후 바뀐 청크만 다시 쓴다.
로드  world.json 검증(버전, contentHash 비교 — 불일치 시 경고 후 계속 가능, 누락 Prefab 은 Opaque 유지)
      → 테이블 재매핑(materials, tags) → 청크 → 엔티티 1-pass 생성 → 2-pass 참조 연결
      → 마이그레이션(6장) → SpatialIndex 재구성 → worldHash 계산 (world.json 값과 같아야 함, D2)
```

### 3.5 구현 상태 (Phase 4)

```text
파일     core/persist/WorldSave.{hpp,cpp}  saveWorld(world, dir) / loadWorld(catalog, content, dir, options)
         core/persist/ChunkFile.{hpp,cpp}  청크 파일 인코딩·디코딩 (3.3 그대로, compression 0)
         core/persist/Migration.{hpp,cpp}  MigrationRegistry (6장)
         foundation/io/FileIo.hpp          readFile · writeFileAtomic · replaceDirectory
샘플     tests/data/saves/v1_sample  (worldVersion 1 · schemaVersion 1 · simVersion 2) — 고치지 않고, 포맷이 바뀌면 새 샘플을 추가한다

초안과 달라진 점 · 구현에서 정한 것
- 원자성: 파일마다 rename 하는 대신 <dir>.saving 에 전부 쓴 뒤 폴더째 바꿔 넣는다 (<dir> → <dir>.old → 삭제).
  지난 세이브의 청크 파일이 섞이지 않고, 중간 실패에 이전 세이브가 반쯤 덮이지 않는다. (ADR-0013)
- 저장은 호출 스레드에서 동기로 한다 (50k 엔티티 약 0.2 s, 14-PERFORMANCE 7.3). Worker 직렬화·증분 저장·zstd 는 [계획].
- 청크 파일은 terrainRevision > 0 인 청크만 쓴다. 나머지는 world.json 의 fillMaterial 로 다시 만든다.
- world.json 추가 필드: entityCount(줄 수 검증), fillMaterial, opaqueEntities, simulation.{pendingSteps, editSequence}.
  seed·worldHash 는 "0x…" 16진 문자열. contentHash 는 머티리얼 표의 지문 (팩 매니페스트 기반은 Phase 5, 7장).
  tags 는 Phase 5, overlay/ 는 Phase 12C (아래), thumbnail 은 [계획].
- overlay/ (12C, ADR-0030): 로드는 월드를 만든 뒤 오버레이를 적용한다 (setContentOverlay — 팩 원본 + 오버레이로 콘텐츠를
  다시 만든다). 검증에 실패하면(팩이 바뀌었다) 경고하고 팩 콘텐츠로 로드, 해시 비교는 건너뛴다. 폴더 구조의 선택 항목이라
  worldVersion 은 1 그대로 (초안에 있던 폴더).
- entities.jsonl 한 줄 = {"saveId": n, "components": {"<이름>": <리플렉션 JSON>}}. persist.persistence 는 saveId 로 대신하고
  net.identity 는 저장하지 않는다 (세션 값 — 로드하면 saveId 순으로 1 부터 다시 매긴다). prefab 필드는 Phase 5.
  CRLF 줄 끝도 읽는다 (Windows git autocrlf).
- Opaque: 모르는 이름의 컴포넌트는 {version, value} 로 보관했다가 다시 저장한다 (버전 표에도 남긴다).
- 로드 검증 순서: 버전 → 경계·fillMaterial → 머티리얼 표(모르는 id 는 오류) → 청크(파일 이름·좌표·중복·인덱스) →
  엔티티(saveId 오름차순·nextSaveId 미만·버전 표·보호 컴포넌트 금지·리플렉션 검증) → 엔티티 수 → 해시.
- 해시 검증(D2): world.json 의 worldHash 와 다시 계산한 값을 비교하고 다르면 실패한다. 단 비교가 의미 없는 경우는 건너뛰고
  이유를 돌려준다: simVersion 이 다름 · 마이그레이션 적용 · 이번 로드에 Opaque 있음 · 저장한 프로세스에 Opaque 있었음.
- 컴포넌트 버전이 다른데 MigrationRegistry 가 없으면 실패, 저장 버전이 현재보다 높으면(새 빌드의 세이브) 실패.
- EntityRef 2-pass 재연결은 Phase 5B (EntityRef 필드를 가진 컴포넌트가 아직 없다).

Phase 5A 추가 (schemaVersion 은 1 그대로 — 모두 선택 필드, Phase 4 세이브도 읽는다)
- world.json "content": {"packs": [팩 id], "contentHash"} — 지금 콘텐츠와 다르면 LoadResult.warnings 에 남기고 계속한다.
- world.json "tags": [이름] = 저장 당시 비트 → 이름. 로드 때 core.tags 비트를 지금 콘텐츠의 비트로 재매핑한다.
  지금 콘텐츠에 없는 태그는 빠지고 경고. 표가 다르면 해시 비교를 건너뛴다.
- world.json "opaqueComponents": [이름] = 저장한 프로세스가 몰랐던 컴포넌트. 로더가 모르는 이름 집합과 **같을 때만**
  해시를 비교한다 (서버는 render.* 를 모르므로 서버가 저장·로드하면 비교한다. Phase 4 의 "Opaque 가 있으면 건너뜀" 규칙을 대체 — [ADR-0014](adr/0014-content-model-spawnqueue-name-tables.md)).
- Prefab 이 준 Opaque 컴포넌트(render.sprite 등)는 생성 때 version 1 로 붙고 세이브로 그대로 왕복한다.
- (v0.3 M4-T3, [ADR-0064](adr/0064-script-budgets-tick-fuel-disable-after-traps-saved-state.md)) world.json "scriptSystems" (선택 —
  기본값이 아닌 스크립트 시스템만, 없으면 키가 없다): [{"id", "digest": 팩 바이트코드의 FNV-1a 64 ("0x…"), "traps": 이어진 트랩,
  "disabled"}]. 로드가 같은 id · digest 면 되살리고, digest 가 다르거나 (스크립트를 고쳤다) 시스템이 없으면 버리고 경고. WorldHash
  에는 들지 않는다. schemaVersion 그대로

Phase 5B 추가 (포맷 변화 없음 — 새 컴포넌트가 entities.jsonl 에 늘었을 뿐, schemaVersion 1 그대로)
- 엔티티 참조는 saveId(u64) 필드로 저장한다 (ai.behavior.target). EntityRef 2-pass 재연결은 필요 없어졌다 — EntityRef 필드는
  아직 없다 ([계획] 복제 Phase 10 과 함께). ADR-0015.
- 틱 캐시 필드(ai.sensor.sensed · ai.behavior.pendingAction · cacheIndex)는 저장하지 않는다 — 로드 후 첫 틱이 읽기 전에 다시 쓴다.
- 진행 중인 경로 Job 은 저장하지 않는다. ai.path 가 state = Submitted 와 start · goal · submittedTick 을 들고 저장되고,
  로드가 끝날 때(finishRestore) saveId 순으로 같은 입력을 다시 제출한다 → 다음 틱 Stage 5 결과가 같다 (D2).
```

---

## 4. 리플레이

```text
replay.sbxr
  header {
    magic "SBXR", replayVersion u16, simVersion u32, protocolVersion u32, buildId u64,
    contentHash u64, startWorld { path, worldHash }, startTick u64, hashInterval u16
  }
  records* { kind=Command,    tick varint, editSequence varint, issuer u16, sequence u32, SimCommand(바이너리) }
           { kind=Hash,       tick varint, worldHash u64 }
           { kind=Speed,      tick, speed }                      (재생 속도 복원용, 결과에 무관)
  footer  { endTick, finalHash, recordCount }
```

| 규칙             | 내용                                                                                                          |
|------------------|---------------------------------------------------------------------------------------------------------------|
| 기록 대상        | 서버가 **실제로 적용한** 명령만 (거절·중복·재전송 없음)                                                       |
| 시작점           | 반드시 세이브 (`startWorld`). 빈 월드라도 빈 세이브를 만든다                                                  |
| 일시정지 중 편집 | tick이 같으므로 `editSequence`로 순서 보존                                                                    |
| 재생             | 세이브 로드 → 명령을 tick/editSequence 순으로 주입 → Hash 레코드마다 비교                                     |
| 불일치           | simVersion 다르면 "규칙 차이", 같으면 "버그" — 틱→엔티티→컴포넌트→필드까지 진단 ([04](04-DETERMINISM.md) 5.3) |

**Phase 5C 구현** (`core/replay/Replay.*`, `core/command/CommandJson.*`, [ADR-0016](adr/0016-replay-call-index-json-lines.md))

```text
파일     replay.sbxr = JSON Lines (머리 1행 · 레코드 · end 1행). 바이너리 명령은 와이어 포맷(Phase 9)과 함께 — 그때 replayVersion 2
머리     magic "SBXR", replayVersion 1, simVersion, contentHash, packs[], startWorld(리플레이 파일 기준 상대 경로),
         startWorldHash, startTick, hashInterval. (protocolVersion · buildId 는 [계획] 네트워크와 함께)
cmd      {k:"cmd", call, tick, editSeq, c:{op…}} — call = 기록 시작 뒤 몇 번째 tick() 호출인가. 일시정지 편집 단계는 틱 번호가
         같아도 call 이 다르므로 위치가 보존된다 (문서 초안의 editSequence 역할 — editSeq 는 진단용으로 함께 남긴다)
hash     {k:"hash", call, tick, hash} — hashInterval 틱마다
end      {k:"end", calls, endTick, finalHash}. end 가 없으면 잘린 파일로 보고 거절한다
명령     수락된 명령만, 적용 순서대로. 엔티티 참조(NetEntityId)는 **saveId** 로 기록한다 — 로드한 월드는 netId 를 다시 매기므로.
         바꾸는 시점은 적용 전 (DeleteEntity 뒤에는 대상이 없다). 재생 때 그 월드의 netId 로 되돌린다.
재생     시작 세이브 로드(해시 확인) → call 마다 그 call 의 명령을 헤더 (executeTick 0, issuer 0, 기록 순번) 으로 넣고 tick() 한 번 →
         Hash 레코드마다 비교. 기록 때 수락된 명령이 거절되면 경고. 첫 불일치에서 멈추고 simVersion 으로 규칙 차이/버그를 가른다
도구     sbx_sim_check --replay-roundtrip [--replay-dir D]   기록 → 재생 (CTest det_replay_*)
         sbx_sim_check --replay D/replay.sbxr                기록된 리플레이 검사만
```

### 4.1 서버의 저장 폴더 (Phase 12D, ADR-0031)

```text
<saves>/                      GenesyraServer --saves (기본 saves) · 싱글플레이 GenesyraClient --saves (같은 기본)
  <이름>/                     세이브 = 3장 World 패키지 그대로 (이름 = [A-Za-z0-9_-]{1,48} — 경로가 아니다)
  <이름>/replay.sbxr          리플레이 폴더 = replay.sbxr + start/ (시작 세이브 — 머리의 startWorld "start")
  <이름>/start/               기록을 시작한 순간의 세이브 (오버레이 포함)
  <이름>.saving/              저장 중 임시 폴더 (3.4 — 목록에 나오지 않는다)
기록     "월드" 패널 · WorldOp 기록 시작 → start/ 저장 + ReplayRecorder (서버 단계마다 afterTick — 일시정지 편집 단계도 call
         하나) → 기록 끝 · 불러오기 · 재생 · 서버 멈춤 때 finish 하고 replay.sbxr 를 쓴다
재생     ReplayPlayer (core/replay — playReplay 도 이것으로): start 를 열어 시작 틱 · 해시 확인 → 서버 단계마다 call 하나 (step),
         해시 레코드 · 끝 해시 비교, 불일치는 처음 것을 기억하고 끝까지. 서버는 그 월드를 모두에게 보여 주고 끝나면 이어 쓴다
목록     world.json 만 읽는다 (tick · entityCount — 리플레이는 start/ 의 것). 콘텐츠 해시가 서버와 다른 세이브 · 리플레이는
         불러오기 · 재생을 거절한다 (접속한 클라이언트가 그 콘텐츠를 가지고 있다 — 팩을 바꾸려면 서버를 다시 띄운다)
[계획]   지우기 · 이름 바꾸기, 썸네일, 자동 저장, 클라이언트로 내려받기 · 올리기, 재생 되감기 · 시크
```

---

## 5. 비트스트림 (와이어·바이너리)

```text
BitWriter / BitReader
  정수        varint (LEB128) — 부호 있는 값은 zigzag
  고정 폭     writeBits(value, n)
  bool        1비트
  float       기본 32비트 IEEE. FieldMeta.quantize 가 있으면 (min, max, bits) 양자화
  문자열      varint 길이 + UTF-8 (상한 필수)
  배열        varint 개수 + 원소 (상한 필수)
  위치        청크 상대 좌표 × 1/256 타일, 16비트 + 청크 좌표 (스냅샷당 청크 그룹핑)
  회전        8비트
  EntityRef   NetEntityId varint
읽기 오류  경계 초과·상한 초과 → reader.error() = true, 이후 모든 읽기는 0. 호출자는 메시지 단위로 검사 후 폐기.
엔디안      리틀 엔디안 고정
```

양자화는 **표현용 손실**입니다. 서버 시뮬레이션 값은 float 그대로이고 복제본만 거칩니다.

**Phase 9 · 10A 구현:** 메시지 필드는 `network/protocol/BitStream` (위 규칙 — 위치 · 회전 압축은 `[계획]`). 컴포넌트 값은
`core/serialization/BinaryCodec` (리플렉션 Visitor, S1) 이 **바이트 정렬**로 만들어 비트스트림 안에 길이 붙은 바이트열로
넣는다 — 받는 쪽이 모르는 컴포넌트를 건너뛸 수 있게. 구현은 Serivexa 바이너리 패키지의 legacy 코덱 (아래 바이트 그대로 — 옛 Genesyra 코덱과
같다는 것을 `tests/unit/network/test_serivexa_binary.cpp` 가 본다, [ADR-0294](adr/0294-serivexa-binary-codec-package.md)):

```text
bool 1 바이트 · 부호 없는 정수 LEB128 · 부호 있는 정수 zigzag LEB128 · enum = 바탕 타입
f32 / f64 리틀 엔디안 IEEE 비트 그대로 (양자화 [계획] — 지금은 서버 값과 비트 단위로 같다)
Vec2 = f32 둘 · Vec2i = zigzag 둘 · FixedString = 길이 + 바이트 · std::array = N 개 · SmallVector = 개수 + 원소 (상한 4096)
EntityId = EntityRefCodec (복제: NetEntityId, 모르는 대상 = 0 → null)
읽기      끝 넘음 · 상한 · 긴 varint → 실패 (예외 없음). 바이트를 정확히 다 써야 성공
카탈로그  ComponentInfo::writeBinary / readBinary (02 9장)
```

---

## 6. 마이그레이션

```cpp
// 컴포넌트 필드 구조가 바뀌면 version 을 올리고 JSON 단계 변환을 등록한다
SBX_COMPONENT(sbx::comp::Energy, "life.energy", /*version*/ 2, …);
registerMigration("life.energy", /*from*/ 1, /*to*/ 2, [](nlohmann::json& j) {
    j["drainPerSecond"] = j.value("drainPerTick", 0.05f) * 30.0f;   // 단위 변경
    j.erase("drainPerTick");
});
```

```text
- 마이그레이션은 JSON 단계에서만 한다 (세이브는 JSON, 바이너리 청크는 WorldVersion 분기로).
- from → to 체인을 순서대로 적용. 빠진 단계가 있으면 로드 실패 (명확한 오류).
- 마이그레이션 함수는 영구 보존. 삭제하지 않는다.
- 테스트: tests/data/saves/<버전>_sample/ 에 버전별 샘플 세이브를 커밋하고, 최신으로 로드되는지 검사.
  (구현: tests/unit/persist/test_sample_saves.cpp. 마이그레이션 체인·누락 단계는 test_world_save.cpp)
- 리플레이는 마이그레이션하지 않는다. simVersion 이 다르면 재생은 시도하되 결과는 "규칙 차이"로 분류.
- (v0.3 M3-T4, ADR-0061) 스크립트 컴포넌트 (defineComponent) 는 함수 없이 자동으로 옮긴다 (persist::migrateScriptComponent):
  저장 version < 스키마 version 이면 스키마에 없는 필드는 버리고 (로드 경고에 이름), 없는 필드는 기본값, i32 · enum 이 된 필드의
  정수인 실수는 정수로 — 그 밖의 종류 · 범위 불일치는 "마이그레이션 뒤 읽지 못했다" 로 실패. 저장 version > 스키마 = VersionMismatch.
  같은 version 에서 필드를 빼면 실패 ("version 을 올린다"), 더하기만이면 기본값 + 경고. 옮긴 것이 있으면 해시 비교를 건너뛴다
```

---

## 7. 콘텐츠 매니페스트와 contentHash

```text
매니페스트 = content/<pack>/ 아래 모든 .json 을 경로 정렬 → (상대경로, 바이트 FNV-1a64) 목록
contentHash = 매니페스트를 다시 해시
월드 오버레이는 contentHash 에 포함하지 않는다 (서버가 ContentOverlay 로 내려준다). Phase 12C 구현: 오버레이를 적용한
ContentDatabase 의 contentHash 도 팩의 것 그대로 — 오버레이 지문은 WorldHash 에 (04 5장).
```

## 8. 필수 테스트

```text
- Visitor 왕복: JSON / Binary / Bit 각각, 모든 필드 타입
- float 왕복 비트 동일 (to_chars / from_chars)
- 세이브 → 로드 → worldHash 동일 (D2)
- Opaque 컴포넌트 보존 왕복
- 재매핑: 콘텐츠 머티리얼·태그 순서를 바꾼 뒤 로드
- 마이그레이션 체인, 누락 단계 오류
- 리플레이 기록 → 재생 divergence 0 (D3), 손상 파일 거부
- 서버 저장 · 불러오기 · 기록 → 재생 (12D — network test_world_ops, edit_session 시나리오 det_replay_edit_session)
- BitReader 퍼징 (무작위 바이트 → 크래시 없음)
```

---

## 9. 게임 패키지 (.sbpkg — v0.2 M5-T2, [ADR-0054](adr/0054-game-package-sbpkg-sha256-digest-save-binding.md))

검증된 실행 배포 단위. 결정 D-02: 자체 컨테이너 · SHA-256 · 압축 없음 · 서명 없음 (압축 · 서명은 [계획]). 구현
`core/package/GamePackage`, 해시 `foundation/hash/Sha256`.

```text
파일      magic "SBXPKG\0\n" (8) · format u32 = 3 (에셋이 있을 때) · 2 (없을 때 — 1 도 읽는다) · indexBytes u64 · index (JSON, 키 정렬) · 파일 바이트
          (index 순서, 빈틈 없음) — 작은 끝. 상한: 파일 65536 개 · 패키지 2 GiB · index 16 MiB · packs 256
index     {format, gameId, name, version, engine, entryWorld, gameMode, digest, files: [{path, size, sha256, offset}],
           packs: [{id, version, license, digest, path}], assets: [{path, id, sha256}] (형식 3),
           profile?: {name, platform, arch, renderBackends} (v0.6 NG-08 — 형식 번호와 무관한 선택 키)}
          path = 프로젝트 기준 상대 ('/' · [A-Za-z0-9_.-] · "." ".." 없음 — project::checkRelativePath), 바이트 순 · 겹침 없음 ·
          대소문자만 다른 파일 · 폴더 없음 (project::findCaseConflict — v0.6 NG-13, 읽을 때도 거절). 빌드는 심볼릭 링크를 담지 않는다
          offset = 파일 데이터 시작에서 (앞 파일 크기 합)
packs     (형식 2 — v0.4 M5-T2, ADR-0077 — 라이선스 요약 SBOM) 읽은 팩마다, 팩 id 순: pack.json 의 version · license (없으면 빈
          문자열), 팩 폴더 path ("content/<폴더>" · ".sandbox/packages/<팩>"), 팩 digest (그 폴더의 파일을 팩 기준 경로로 — 설치한
          팩이면 잠금의 digest 와 같다). index 를 읽을 때 팩 digest 를 files 에서 다시 계산하고, 파일을 볼 때 (검증 · 풀기)
          pack.json 의 id · version · license 와 견준다 — 다르면 열지 않는다. game digest 에는 들지 않는다 (파일에서 나온 값)
assets    (형식 3 — v0.6 M6-T9, ADR-0090 5) 프로젝트 assets/ 의 원본마다 (같은 id 사본도 따로), 경로 순: id (.meta 의 것) · sha256
          (원본 — files 의 것과 같다). 원본 · <경로>.meta 는 files 에 있다. 읽을 때: assets/ 아래 원본, id 모양, files 에 있고 sha256 같음,
          .meta 있음, 같은 id = 같은 내용, assets/ 아래 파일은 모두 목록의 원본 · .meta (몰래 실은 것 없음). 파일을 볼 때 .meta 의 id 와
          견준다 — 다르면 열지 않는다. 빌드: 에셋 훑기 (core/asset) 오류 (A3 · A5) 나 id 없는 원본 (A1 · A2) 이 있으면 만들지 않는다
          ("sbx asset import"), 짝 없는 .meta (A4) 는 싣지 않는다
profile   (선택 — v0.6 NG-08, ADR-0097 6) sbx build --profile <이름> 일 때만: 그 프로필 파일 export/<이름>.json 을 files 에 싣고 대상을
          index 에 적는다 (다른 export/ 파일 · 프로필 없는 빌드는 export/ 를 싣지 않는다 — 바이트 그대로). 형식 번호를 올리지 않는다 —
          옛 엔진은 모르는 키를 지나친다 (형식 2 패키지에도 실린다). 읽을 때: 모양 · 그 파일이 files 에 있음, 파일을 볼 때 프로필 파일을
          다시 검사해 (오류 없음) platform · arch · renderBackends 가 같아야 한다 — 다르면 열지 않는다. 연 쪽 (sbx check · 서버 · 클라이언트
          — WorldSource 경고) 의 플랫폼 · 아키텍처가 다르면 "이 패키지는 <대상> 용으로 내보냈다" 경고 — 막지 않는다 (데이터는 어디서나 열린다)
digest    SHA-256( 파일마다 "<sha256> <size> <path>\n", path 순 ) — 시각 · 순서 · 압축이 없어 같은 프로젝트 = 같은 바이트
담는 것   sandbox.project.json · 프로젝트 콘텐츠가 읽은 팩 (requires 포함, 폴더째 — presentation/ 포함) · 시작 월드 폴더 ·
          프로젝트 에셋 (assets/ — 형식 3).
          다른 worlds/ · build/ · 그 밖의 파일은 담지 않는다. 빌드 전에 openProject 와 같은 검사 (오류면 만들지 않는다)
빌드 스냅숏 (v0.6 NG-01, ADR-0097 1) 입력 파일을 한 번 읽은 바이트가 이 빌드의 입력 — 그 바이트로 만든 패키지를 읽는 쪽 규칙 (index ·
          SHA-256 · 팩 · 에셋 요약) 으로 보고, 그 바이트만 푼 임시 폴더를 openProject 로 연다 (검사한 것 = 실은 것). 쓰기 직전에 원본을 다시
          해시해 다르면 거절 "빌드 중 바뀐 파일 '<경로>'" — 출력은 원자적 (임시 → 이름 바꾸기) 이라 실패하면 옛 출력 그대로 · 임시 파일 없음
열기      머리 · index 모양 → 파일마다 SHA-256 → digest 가 하나라도 다르면 거절 (고친 패키지는 열지 않는다) →
          <임시>/sbx-packages/<digest 앞 16>/ 에 풀고 (같은 digest 가 있으면 파일마다 다시 확인하고 쓴다) openProject
세이브    패키지를 돌리는 서버 · 싱글플레이의 세이브 폴더 기본값 = <패키지 폴더>/<이름>-saves
```

세이브 결속 (world.json 의 선택 키 — 게임 프로젝트 · 패키지 서버가 저장할 때):

```jsonc
"game": { "gameId": "studio.demo", "version": "0.1.0", "package": "<패키지 digest — 프로젝트 폴더로 돌렸으면 없음>" }
```

```text
불러오기  다른 gameId → 거절 ("다른 게임 '…' 의 세이브")   다른 version · package → 열고 결과에 알린다   "game" 없음 → 그대로
옛 엔진   선택 키라 무시한다 (worldVersion 1 · schemaVersion 1 그대로)
게임 버전 (v0.6 NG-04, ADR-0098 2 — core/scenarios/SaveMigration, 서버의 세이브 불러오기) 세이브 version ↔ 지금 게임 version:
          같다 = 그대로 · 세이브가 더 새것 = 거절 ("더 새 게임 버전 … 의 세이브") · 옛것 + 매니페스트 migrations 없음 = 열고 알린다 (지금까지) ·
          옛것 + migrations 있음 = 세이브 버전에서 시작하는 단계를 to 를 따라 지금 버전까지 (빠진 · 넘어가는 단계 = 거절, 백업도 안 만든다).
          적용 전 <이름>.bak-<세이브 버전> 으로 폴더 복사 (이미 있으면 그대로 — 처음 것이 가장 옛것), 단계마다 스크립트 onMigrate (19 18장 —
          결정적: 같은 세이브 + 같은 단계 = 같은 WorldHash). 실패하면 연 월드를 버린다 — 지금 월드 · 세이브 파일 그대로.
          세이브 버전이 SemVer 가 아니면 지금까지처럼 열고 알린다. 세이브 형식 번호 (worldVersion · schemaVersion) 는 그대로
시험      foundation test_sha256 (FIPS 180-4 벡터 · 나눠 넣기), project test_game_package (담는 것 · 같은 바이트 · 고친 · 자른 ·
          머리 · digest · 캐시 다시 쓰기 · --world · 라이선스 요약 — 내용 · 고친 version · 팩 digest · 형식 1), network
          test_world_ops (결속), CTest project_package (sbx build → check → 서버)
```

## 10. 패키지 (팩) digest · 로컬 소스 · 캐시 (v0.4 M2-T1 — [ADR-0071](adr/0071-v0-4-package-manager-scope-pack-as-package-single-version-resolution.md) 3, `core/package/PackSource`)

```text
digest    팩 폴더의 파일마다 "<sha256> <size> <path>\n" 를 path 순으로 이은 SHA-256 (9장의 packageDigest 그대로). path 는 팩 폴더
          기준 '/' 구분 — 폴더 이름 · 위치 · 시각과 무관 (같은 내용 = 같은 digest). 잠금 파일 (M3) 이 이 값을 고정한다
훑기      일반 파일 · 폴더만 — 심볼릭 링크 · 장치 · 그 밖은 거절. 대소문자만 다른 경로 거절 (NG-13). 경로는 9장의 규칙 (project::checkRelativePath — '..' · 역슬래시 ·
          예약 이름 금지). 파일 4,096 개 · 하나 16 MiB · 합 256 MiB 까지 (kMaxPackFiles · kMaxPackFileBytes · kMaxPackBytes).
          버전 관리 폴더 (.git · .svn · .hg) 와 캐시 표시 파일 (.sbx-pack-digest) 은 빼고 센다. pack.json 의 id 가 있어야 한다
로컬 소스 의존의 path (11 1.3 · 18 5.2) 는 그것을 적은 팩 · 프로젝트 폴더 기준 (resolveLocalSource). 의존 키와 pack.json 의 id 가
          다르면 거절
캐시      <cache>/packages/<digest 앞 16>/ — 임시 폴더에 복사 → 다시 훑어 digest 가 같을 때만 이름 바꾸기 (원자적 — 반쯤 들어간
          캐시가 없다, 복사 중에 소스가 바뀌면 거절). 있던 것은 다시 훑어 같으면 그대로, 다르면 (누가 고쳤다) 다시 넣는다.
          오프라인 = digest 로만 찾는다 (없음 NotFound, 고쳐짐 ValidationFailed — 지우지 않는다)
사용자 캐시 SBX_CACHE_DIR, Windows %LOCALAPPDATA%\sandbox\cache, macOS ~/Library/Caches/sandbox, 그 밖 $XDG_CACHE_HOME/sandbox ·
          ~/.cache/sandbox (모두 없으면 임시 폴더). 지우기 · 크기 관리는 [계획]
Git 소스  (v0.4 M2-T2, ADR-0072) 시스템 git 을 셸 없이 (core/package/GitSource + tools/sbx/Process): clone --no-checkout → checkout
          --detach <rev> → rev-parse HEAD (푼 커밋 40 글자). 줄 끝 변환을 끈다 (core.autocrlf=false · core.eol=lf — 저장소의 바이트
          그대로라 머신과 무관한 digest). 저장소 뿌리 = 팩, 꺼낸 폴더를 로컬 소스처럼 캐시에 (.git 은 digest 밖).
          url · rev 모양을 먼저 본다 ('-' 시작 · 공백 · "::" 원격 도우미 · ".." 거절). git 이 없으면 NotFound
도구      sbx digest <팩 폴더> [--cache | --cache-dir <폴더>] · sbx fetch --git <URL> --rev <rev> [--id] [--cache-dir] (15 7장)
시험      project test_pack_source (같은 내용 = 같은 digest · .git 빼기 · 바뀌면 다르다, 거절 — 없음 · pack.json · id · 경로 · 큰 파일,
          캐시 넣기 · 그대로 · 고쳐짐 · 다시 넣기 · 오프라인 · 다른 id · 임시 폴더 안 남음), test_git_source (셸 없는 실행기의 따옴표 ·
          모양 거절 · 로컬 bare 저장소의 태그 · 커밋 · 없는 rev · 다른 id)
```

## 11. 의존 그래프 해결 (v0.4 M3-T1 — [ADR-0071](adr/0071-v0-4-package-manager-scope-pack-as-package-single-version-resolution.md) 4 · D-05, `core/package/Resolve`)

```text
출발      프로젝트 매니페스트의 dependencies (18 5.2). 의존마다 소스를 받고 (Root = <프로젝트>/content 의 팩 — 캐시하지 않는다 ·
          Path = 적은 쪽 폴더 기준 → 캐시 · Git → 캐시), 그 pack.json 의 dependencies 와 requires (범위 · 소스 없는 의존) 를 너비
          우선으로 따라간다
한 버전   팩 id 마다 하나. 같은 id 를 다른 소스로 다시 가리키면 그 소스를 받아 digest 를 견준다 — 같으면 하나 (requiredBy 에 더한다),
          다르면 충돌 ("팩 'items' 충돌: a 는 path ../items_a (1.0.0), b 는 path ../items_b (1.1.0) — …"). 프로젝트가 그 id 를 직접
          적었으면 그 소스가 이긴다 (고정 — 다른 소스는 받지 않는다)
범위      소스가 곧 버전 — 범위는 고르지 않고 확인한다. 그 팩을 가리킨 모든 범위 (고정한 팩도) 를 version 이 만족해야 한다:
          "<요구자> 는 '<팩>' <범위> 을 요구하는데 <팩> 는 <version> 이다 (<소스>)", SemVer 가 아니면 그 뜻의 오류
그 밖     순환 ("의존에 순환이 있다: x → y → x"), content/ 에 없는 팩, Git 실행기 없음, Git 패키지의 path 의존 (저장소 밖), pack.json
          모양, 자기 자신 — 오류를 모두 모은다 (처음 하나에서 멈추지 않는다)
결과      팩 id 순: id · version · license · digest · 소스 (path · git URL · rev · 푼 커밋) · 읽을 폴더 · dependencies · requiredBy
          ("project" 또는 팩 id). 잠금 파일 (12장) 이 이것을 쓴다. 해결은 매번 소스를 받는다 (Git 은 네트워크) — 잠금 그대로
          설치 (오프라인 재현) 는 M3-T3 [계획]
도구      sbx resolve <프로젝트> [--cache-dir] (15 7장 — 오류가 있으면 종료 코드 1)
시험      project test_resolve (content/ · path · 이어지는 의존 · requires, 범위 밖 · SemVer 아님 · 모두 모음, 같은 digest = 하나 ·
          충돌 · 고정이 이김 + 범위, 순환 · 없는 팩 · 실행기 없음 · 모양 · 자기 자신)
```

## 12. 잠금 파일 · 설치 폴더 (v0.4 M3-T2 — [ADR-0073](adr/0073-lockfile-format-install-folder-content-packs-unlocked.md), `core/package/Lockfile` · `Install`)

```text
sandbox.lock   <프로젝트>/sandbox.lock — 정규형 JSON (키 순서 고정, 들여쓰기 2, 끝 줄바꿈 — 다시 쓰면 같은 바이트)
  {"lockVersion": 1,
   "packs": {"eco": {"version": "0.1.0", "license": "", "source": {"content": true}, "dependencies": []},
             "inv": {"version": "1.2.0", "license": "MIT", "source": {"path": "../shared/inv"},
                     "digest": "<64 글자>", "dependencies": ["eco"]},
             "ui":  {…, "source": {"git": "<URL>", "rev": "v2.0.0", "commit": "<40 글자>"}, "digest": …}}}
  packs = 해결 결과 (11장) 의 팩 id 순. dependencies 는 팩 id 순. digest 는 path · git 팩만 — content/ 팩은 제작자가 고치는 원본이라
  잠그지 않는다 (있으면 오류). 모르는 키 · lockVersion ≠ 1 · 팩 id · digest · source 모양 (git url · rev 는 GitSource 와 같은 검사,
  commit 40 글자) · 잠금에 없는 의존 — 오류를 모두 모은다
설치 폴더      <프로젝트>/.sandbox/packages/<팩 id>/ — 잠금의 path · git 팩만 (훑기 파일 그대로 — 캐시 표시 파일 없음, digest = 잠금)
읽기           로더 (ContentLoader 의 루트 여럿) 가 content/ 다음 설치 폴더에서 팩 id 로 찾는다 (같은 id 가 두 곳이면 V1). 문제 · 스크립트
               로그의 팩 폴더는 "content/<팩>" · ".sandbox/packages/<팩>" (contentHash 와 무관)
확인 (P8)      열기 · 검사 (18 5.2) 가 잠금 모양, 잠금의 설치 팩마다 폴더가 있고 pack.json id · digest 가 같은가, 잠금에 없는 설치 폴더,
               잠금 없는 설치를 본다. (M3-T3 — ADR-0074) 잠금이 매니페스트와 맞는가 (의존마다 잠금에 있고 소스가 같다, 잠금의
               팩은 모두 매니페스트에서 닿는다), 잠금이 없는데 path · git 의존이 있는가 (content/ 에서 찾지 않는다). 하나라도
               어긋나면 설치 폴더를 읽지 않는다 (열기 실패 — sbx install · update)
설치 단계      1 해결 결과의 path · git 팩을 캐시에서 .sandbox/packages.staging/<팩> 으로 복사 → 다시 훑어 digest 확인
               2 콘텐츠 검사 — 매니페스트가 불러올 팩을 content/ + staging 에서 (V* · 스크립트 검증)
               3 packages → packages.old, staging → packages, sandbox.lock 원자적 쓰기, packages.old 지우기
               어느 단계든 실패하면 프로젝트는 그대로 (staging 지우기 · 이름 되돌리기). 중간에 죽어 남은 packages.* 는 다음 설치가
               지운다 — 그 사이 열기는 P8 로 거절한다
.sbpkg         sandbox.lock 과 설치 폴더의 읽은 팩을 담는다 (9장 — 파일 목록에 ".sandbox/packages/<팩>/…"). 푼 쪽도 같은 P8 확인
명령 (M3-T3)   install — 잠금 그대로: 매니페스트와 맞아야 하고, 팩마다 캐시에서 digest 로 (오프라인) → 없으면 소스를 다시 받아
               digest 가 잠금과 같을 때만 (잠금 파일은 같은 바이트). 잠금이 없으면 해결해서 만든다. update [팩] — 다시 해결, 팩을
               주면 잠금의 다른 설치 팩은 그대로여야 한다. add · remove — 매니페스트를 고쳐 update 처럼 (add 는 그 팩만, remove 는
               아무것도 바뀌면 안 된다), 매니페스트는 설치가 성공한 뒤에 쓴다 (15 7장, ADR-0074)
시험           project test_install (잠금 왕복 · 모양 오류, 설치 → 열기 · 요약 줄 · .sbpkg 왕복, P8 다섯 가지, 실패한 설치는 그대로,
               잠금 그대로 · 오프라인 · 바뀐 소스 거절 · Refresh None · One · 어긋난 잠금), CTest project_install (sbx add →
               check · 서버 → install 오프라인 → 고친 설치 거절 → 잘못된 add 는 그대로 → remove)
거부 · 재현    (v0.4 M5-T1) test_package_rejects — 나쁜 소스 (충돌 · 모르는 키 · id 바꿔치기 · 깨진 JSON · 스크립트 오류 · 큰 파일 ·
               경로 탈출 · Git 원격 도우미 · 심볼릭 링크) 마다 거절하고 프로젝트의 바이트 그대로. CTest project_reproduce — 다른
               폴더 · 빈 캐시 · 같은 잠금 → 같은 game digest (09 9장) · 같은 패키지 · 잠금 바이트 (13 표)
```