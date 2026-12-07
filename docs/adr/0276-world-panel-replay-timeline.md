# ADR-0276. GraphicsUI 월드 패널의 재생 타임라인 막대

- 상태: **Accepted** · 날짜: 2026-12-07
- 관련: [ADR-0185](0185-workspace-world-panel-test-play.md) (월드 패널), [TASK_REGISTRY](../graphics-ui-refactor/TASK_REGISTRY.md) UI-R4-06

## 맥락

ImGui "월드" 창은 재생 중에 타임라인 슬라이더 (`SliderScalar` — 끌어서 놓으면 그 call 로 탐색) 를 보인다. GraphicsUI 월드 패널은 슬라이더 대신
call 칸 + [탐색] 만 있었다 (ADR-0185 "다른 점").

## 결정

1. 상태 줄 아래에 **타임라인 막대** (`WorldPanel::timelineHandle` — 목록처럼 포커스 · 처리기를 받는 칸). 재생 중 (`mode == 2`, 전체 call > 0,
   바꿀 수 있는 역할) 이면 지나온 부분 · 손잡이를 그리고, 아니면 흐린 막대 (누르기는 아무 일 없음).
2. 누르면 포인터를 쥐고 그 자리의 call (`callAt` — 막대 양 끝 6 단위 안쪽을 0 ~ 전체로, 밖은 자름) 을 미리 보인다 (`scrub`, 탐색 줄
   글 "→ call n / 전체 (놓으면 탐색 · Esc 그만)"). 놓을 때 한 번 WorldOp Seek (ImGui 의 `IsItemDeactivatedAfterEdit` 와 같다 — 끄는 동안은
   서버에 보내지 않는다). Esc · 포인터 취소 = 그만. 재생이 끝나면 끌던 것은 버린다.
3. 포커스면 ← → = 한 call, Home · End = 처음 · 끝 — 곧 탐색 (키는 한 번이 한 걸음). call 칸 + [탐색] 은 그대로 둔다 (정확한 수).

## 결과

- UI-R4-06 의 "탐색 슬라이더" 칸이 끝났다. 남은 것은 장면 / 게임 Viewport 분리 (R4-02) 뒤의 게임 칸 플레이.
- `unit_client_dock` "world panel (ADR-0185)" 에 타임라인 (152 · 304 · 끝 자름 · 놓을 때 한 번 · Esc · 키 넷 · 재생 아님).
