# 토끼 지키기 HUD (hud_guard) — 노코드 미니게임 + HUD (v0.13 M7-T2)

스크립트 없이 콘텐츠 데이터만으로 만든 미니게임과 그 HUD. 규칙 · 월드는 [rabbit_guard](../rabbit_guard/README.md) 와 같고
(contentHash · 자동 플레이 해시가 같다), 이 데모는 **HUD 를 데이터로 만드는 법** 을 보인다 ([20](../../docs/20-CREATOR-ALPHA.md) 10장 Phase 7 — C3 의 노코드 쪽).

```text
게임     eco.protect: 카운트다운 3 초, 토끼가 모두 사라지면 패배 · 늑대를 다 잡거나 2 분을 버티면 승리.
         Q 먹이 주기 · E 덫 놓기 (커서 자리), 토끼를 잃으면 점수 −1 (트리거 eco.rabbit_lost), 늑대를 잡으면 +1 (행동 eco.trap)
스크립트 0 — content/ 에 scripts/ 가 없다 (sbx check 에 "스크립트:" 줄이 없다)
```

## 해 보기

```text
GenesyraClient --world samples/hud_guard              싱글플레이 — "게임" 패널의 시작 → 토끼를 골라 Q · E
GenesyraClient --world samples/hud_guard --locale en  HUD 를 영어로
genesyra build samples/hud_guard                      게임 패키지
```

## HUD 문서 — 스크립트 없이 쓰는 바인딩

HUD 는 `content/ecosystem/presentation/` 의 파일 넷이다 (클라이언트 전용 — contentHash 밖, 바꿔도 게임 해시는 그대로).

```text
ui/hud.json      위 막대 (문서 eco.hud): 게임 상태 · 점수 · 먹이 · 덫 버튼 · 밤 / 낮 테마 · 도움말 접기
ui/status.json   왼쪽 아래 (문서 eco.status): 고른 토끼의 기운 막대 · 기운 글 · 마지막 행동 결과
ui/styles.json   스타일 eco.bar · eco.meter · eco.button, 테마 eco.night
strings/ko.json · en.json   글 (키 eco.hud.* · eco.status.*) — 로케일은 OS 또는 --locale
```

| 보이는 것 | 바인딩 | 값 |
|---|---|---|
| 게임 상태 | `session:state` | Lobby · Starting · Running · Finished |
| 점수 | `session:score[0]` | 팀 0 의 점수 (트리거 · 행동의 score.add) |
| 기운 막대 · 글 | `component:life.energy.value@selected` · `…max@selected` | 고른 개체 (여럿이면 첫째) 의 복제된 값 |
| 마지막 행동 | `session:message` | 이 클라이언트가 보낸 행동의 마지막 결과 |

```text
버튼     on.click {"action": "eco.feed"} — 행동을 커서 자리로 보낸다 (Q · E 키와 같다, presentation/input.json)
테마     on.click {"ui": "theme", "target": "eco.night" | "none"}
접기     on.click {"ui": "toggle", "target": "eco.hud.help"} — "<문서>.<노드>"
값 모름  고른 개체가 없거나 행동을 아직 보내지 않았으면 그 자리는 "-", 막대는 0
```

`var:<키>` 바인딩은 client 스크립트 (`ctx.ui.set`) 가 채운다 — 노코드 HUD 에는 쓰지 않는다 (채울 쪽이 없어 늘 "-").
그 밖의 노드 · 이벤트 모양은 [11-CONTENT-SCHEMA](../../docs/11-CONTENT-SCHEMA.md) 의 `presentation/ui`.

## 자동 플레이 (사람 없이 끝까지)

```text
GenesyraServer --world samples/hud_guard --script samples/hud_guard/playthrough.json --port 0
GenesyraClient --headless --world samples/hud_guard --script samples/hud_guard/playthrough.json
```

둘 다 마지막에 같은 한 줄을 쓴다 (CTest `sample_hud_guard` — 패키지로도 같은 줄, `sbx check` 스크립트 0 · 경고 0):

```text
게임 결과: 게임 Finished · win · team 0 · rule 3 · 점수 -60 · tick 3691 · hash 0x02d03b52e9655a3f
```

HUD 바인딩은 CTest `unit_client` 의 "samples/hud_guard (M7-T2)" 시험이 로컬 서버로 게임을 돌려 확인한다 — 게임 중에는 모든 글이 "-" 없이 찬다.
