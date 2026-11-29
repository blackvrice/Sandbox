# ADR-0200. 콘텐츠 판 번호 — 작업 공간 콘텐츠 패널의 보기는 열쇠가 바뀔 때만 만든다, GXML 바인딩 비용 측정 (UI-R9-03)

- 상태: **Accepted** · 날짜: 2026-11-29
- 관련: [ADR-0192](0192-large-lists-borrowed-content-items-index-keys.md) (콘텐츠 줄은 보기를 빌린다 · 벤치 `gui.workspace_list`),
  [ADR-0191](0191-workspace-shown-panes-only-models.md) (보이는 패널만), [ADR-0182](0182-workspace-content-panel-prefab-form.md) (콘텐츠 패널),
  [ADR-0175](0175-studio-gui-location-gxml-adoption.md) (GXML 화면)

## 맥락

UI-R9-03 의 남은 것 둘. (1) 앱은 콘텐츠 패널이 보이는 동안 frame 마다 `makeGuiContentView` 로 보기를 처음부터 만든다 — 콘텐츠 DB 의 그
종류 항목 전부 (`contentItems` · `groupByPack`) · 고른 항목의 글 · 요약 · Prefab 카탈로그. 콘텐츠가 바뀌었는지 알 판 번호가 없어서다
(ADR-0192 는 패널 쪽 비용을 줄였고, 앱 쪽 만들기는 남겼다). 벤치에서 10 만 항목이면 frame 의 절반 이상이 이 만들기다. (2) GXML 바인딩
비용은 재지 않았다 — GXML 화면은 Studio 설정 하나 (필드 하나) 이고, GXML Core 에 목록이 없다.

## 결정

1. **판 번호.** `IEditorHost::contentRevision()` (기본 0 = 모름) — `content()` 가 다른 것이 될 때마다 오른다. `NetworkSession` 은 1 부터,
   `refreshOverlay` 가 오버레이 DB 를 바꾸는 모든 길 (비우기 · 적용 실패 · 새 DB — 세션이 바뀐 때 포함) 에서 올린다.
2. **보기의 열쇠.** `GuiContentKey` (`apps/client/ui/GuiContentModel`) = 판 번호 · DB 포인터 · worldGeneration · 패널의 종류 · 고른 항목 ·
   역할 (content) · 카탈로그 포인터 · Editor 의 콘텐츠 거절 줄 — `makeGuiContentView` 가 읽는 것 전부. 앱은 열쇠가 같으면 보기를 다시 만들지
   않는다 (판 번호가 0 이면 매번 — 모르는 호스트). 작업 공간을 새로 만들면 열쇠를 비운다 (새 패널에 보기를 다시 준다). 검색어 · 줄 고르기는
   패널 안의 일이라 열쇠 밖이다 (ADR-0192).
3. **GXML 바인딩 벤치.** `gui.gxml_binding` — Studio 설정 (DocumentView) 한 frame, 상태 필드를 그대로 / frame 마다 바꿔 (StateStore 쓰기 →
   바인딩 → 배치 → DisplayList). 필드 수 축은 없다 (GXML Core 에 목록이 없다 — 바인딩이 많은 화면이 생기면 그때). `gui.workspace_list` 의
   콘텐츠에 `cached` 변형 (보기 한 번 · frame 마다 그리기만 — 앱의 지금 차례).

## 결과

- 측정 (RelWithDebInfo, 2026-11-29, 1080p, 창 · GPU 없이): 콘텐츠 패널 frame — 항목 1k 0.117 → 0.085 ms, 10k 0.440 → 0.089 ms, 100k 15.146 →
  0.094 ms (frame 마다 새 보기 → cached). 앱 쪽 `contentItems` 등 DB 읽기도 같이 빠진다 (벤치 밖). GXML: still 0.021 ms · changed 0.020 ms —
  필드 하나의 바인딩 비용은 측정 잡음 안.
- 시험: app (로컬 서버) — 숨은 탭 0 번, 탭을 보이면 1 번, 바뀌지 않는 frame 10 개 동안 그대로, 종류를 바꾸면 1 번, 서버가 받아들인 오버레이
  (판 번호가 오름) 에 1 번 (보기의 오버레이 수 1), 그 뒤 그대로.
- UI-R9-03 완료. 다른 패널 (월드 · 프로파일) 의 모델은 프로토콜 상한 안이라 (≤ 256 · ≤ 64 줄) frame 마다 만들어도 1 000 에서 0.2 ms 아래.
