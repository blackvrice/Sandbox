# UI-R6 — Game UI Designer

> 작업: [TASK_REGISTRY](../TASK_REGISTRY.md) UI-R6-01 ~ 04. 선행: UI-R2-02 (GXML · GCSS 도입 방식).

## R6-01 형식 결정 (ADR — 비교 분석)

| | Genesyra 게임 UI 문서 (ui/ — JSON, U1 ~ U8) | GXML · GCSS · Document IR |
|---|---|---|
| 배치 | 앵커 · offset · 쌓기 · list · scroll · wrap | row · column · grid · flex |
| 데이터 | var · session · component 바인딩 (ui/binding) | StateStore 필드 · 계산 값 |
| 저장 | 팩 · 프로젝트 파일 (기존 게임이 가지고 있다) | .gxml · .gcss 원본, .guir 배포 |
| 검사 | U1 ~ U8 (팩 검사 · sbx check) | 등록 스키마 · LSP 진단 |

결정할 것: (a) GXML 로 옮기고 변환기 제공, (b) Genesyra 형식을 유지하고 GraphicsUI 는 렌더 · 입력만, (c) 둘 다 읽기. 기존 프로젝트의
UI 데이터를 잃지 않는 경로 (R6-02 — 변환기 · 왕복 시험) 가 조건이다.

**결정 ✅ (2026-11-29, [ADR-0196](../../adr/0196-game-ui-format-keep-sandbox-documents.md)) — (b).** Genesyra 게임 UI 문서가 정본 (기존 데이터
변경 없음). GXML Core (노드 8 — 목록 · 스크롤 · 입력 컨트롤 · 진행 · 이미지 · 앵커 없음, Python AOT · 배포에 파서 없음) 로는 기존 문서를 잃지
않고 옮길 수 없고, GraphicsUI 게임 런타임 UI (P9-07) 는 미진행이다. GraphicsUI 와의 이음매 = `ui::IUiRenderer` → GraphicsUI DrawCommand
어댑터 (디자이너 미리보기 · 나중의 게임 런타임 R7-01 이 같이 쓴다). (c) 는 검사 · 권한이 두 벌이라 하지 않는다 — P9-07 · 안정 API 뒤 새 ADR.

## R6-02 왕복 시험 (변환기 대신)

형식을 바꾸지 않으므로 변환기가 없다. 대신 예제 · 템플릿 UI 문서 전부: 읽기 (parseUiDocument) → 디자이너 다시 쓰기 → 다시 읽기가 같은 문서,
편집하지 않은 저장은 바이트 그대로 — 디자이너가 데이터를 잃지 않는다는 시험.

✅ (2026-11-29) — `tests/unit/editor/test_ui_design_service.cpp` "ui designer (UI-R6-02, ADR-0196)": `samples/` · `content/` 의
`presentation/ui/*.json` 전부 (지금 예제 4 문서 — styles.json 은 디자이너가 편집하지 않는다). 편집 없는 저장 = 바이트 그대로 → 뿌리를 같은 값으로
다시 쓰기 · 첫 자식을 옮겼다 되돌리기 → 저장한 글이 같은 JSON 값 · 같은 모델 (id · layer · visible · 노드 수) · 같은 검사 결과 · 같은 배치
(1280 × 720), 되돌리기 끝 = 원래 글. 다시 쓴 글이 원래 바이트와 다른 문서가 하나 이상 (실제로 다시 쓴 글을 읽었다).

## R6-03 · 04

Designer 캔버스 · 계층 · 속성 · 드래그 · 앵커 · 화면 비율 Preview · 스타일 · 이벤트 · 바인딩 · Undo · UI Prefab · 애니메이션 · 소스
편집과 시각 편집 동기화. GraphicsUI 의 Designer 는 VS Code 확장 (P8-08) 이라 Core 에 없다 — Genesyra 안의 Designer 는 지금의
UiDesignerPanel 기능 동등부터. 자리 (ADR-0196): 작업 공간의 C++ 패널 (`editor/gui`) + UiDesignService (같은 JSON · 검사 · 되돌리기),
미리보기는 ui/ 배치 엔진 → IUiRenderer 어댑터 → 패널 PaintList.

R6-03 🟡 (2026-11-29, [ADR-0197](../../adr/0197-workspace-ui-designer-panel.md)) — `GameUiDesignerPanel` (작업 공간 "UI 디자이너", 장면 그룹의 콘텐츠
뒤 탭): 문서 ‹ › · 해상도 ‹ › · 배율 − + · 저장 · 결과 줄, 계층 (누르기 · ↑↓) · 위로 · 아래로 · 지우기 · ‹ 종류 › 더하기 (panel · scroll 안), 미리보기 =
게임과 같은 그리기 (`UiDesignService::drawPreview` → `UiPaintRenderer`, 문서 옆 styles.json) + 노드 테두리 · 고른 노드 강조 · 누르면 고르기 · 끌면
오프셋, 속성 (키 — 값 JSON 목록 · 키 칸 · 값 칸 · 적용 · 키 지우기 — 여러 줄 JSON 칸 대신), 검사 줄. ImGui 창과 같은 UiDesignService 를 쓴다
(도우미는 Editor Services 로 옮겼다). 남음: 에셋 끌어 놓기 (GUI-UP-05), 이미지 텍스처 (R1-10). R6-04 (화면 비율 Preview · 스타일 편집 · 이벤트 ·
바인딩) 는 이 패널 위에서.

R6-04 🟡 (2026-11-29, [ADR-0198](../../adr/0198-ui-designer-events-bindings-aspect-ratios.md)) — 오른쪽 칸 위 [속성 · 이벤트 · 바인딩] 탭. 이벤트:
button 의 on.click · 입력 컨트롤의 on.change — ‹ 종류 › (없음 · signal · action · ui · game, change 는 없음 · signal) · ‹ op › (ui show · hide ·
toggle · theme, game start · restart · abort) · 대상 칸 · 값 칸 (click 의 signal — 정수) · 후보 › (ui 대상 = 이 문서의 "<문서>.<노드>", theme = 문서 옆
styles.json 의 테마 · none) · 적용 → `UiDesignService::setEvent` (검사와 같은 모양 — 틀리면 거절, 문서 그대로). 바인딩: 값 칸 목록 (`uiBindingSlots` —
text · button 의 args (+ 끝 다음 칸), progress value · max, list items, 입력 컨트롤 value (var: 만), disabled) · ‹ 출처 › (고정 · var · session ·
component — 칸이 받는 것만) · 식 칸 · 적용 → `setBinding` (식은 `ui::checkBinding`) · 빼기 → `removeBinding` (꼭 있어야 하는 칸은 거절). 화면 비율:
해상도 6 (1024 × 768 4:3 · 2560 × 1080 21:9 더함) · 위 막대 "모두" = 해상도 전부를 칸마다 (칸을 누르면 그 해상도로).

R6-04 ✅ 스타일 (2026-11-29, [ADR-0199](../../adr/0199-ui-designer-style-editing-same-undo.md)) — "스타일" 탭. 문서 옆 styles.json 을 같은
DocumentService 로 연다 (되돌리기 같은 줄 · 미리보기 표는 그 문서의 지금 글). 스타일 목록 (● = 고른 노드의 것) · 노드에 쓰기 · 노드에서 빼기
(`style` 키) · ‹ 칸 › (color · border · fontSize · padding) · 값 칸 → `setStyleField` (그 칸 하나만 가진 표를 parseUiStyles 에 — 검사와 같은
규칙 · 틀리면 거절) · 칸 빼기 · 새 이름 + 더하기 → `addStyle` (팩 접두, styles.json 이 없으면 만든다). 저장은 UI 문서 · 스타일 문서를 모두 검사한
뒤 둘 다. 스타일 지우기 · 이름 바꾸기 · 테마 편집은 글 편집기로 (부르는 노드가 깨진다).
