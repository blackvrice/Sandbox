# ADR-0214. GraphicsUI Core 를 1e071e6 으로 다시 가져온다 — 메뉴 · 팝업 · 끌어다 놓기 · 코드 편집기 모델이 Core 에 (UI-R1-01 갱신)

- 상태: **Accepted** · 날짜: 2026-11-30
- 관련: [ADR-0174](0174-graphics-ui-integration.md) (Core 만 고정 커밋으로 — 이 ADR 이 고정 커밋을 fa1e371 → 1e071e6 으로 옮긴다),
  [ADR-0202](0202-sandbox-code-editor-control.md) (GUI-UP-04 대신 만든 코드 편집 컨트롤), 문서
  [DEPENDENCY_CONTRACT](../graphics-ui-refactor/DEPENDENCY_CONTRACT.md) · [UPSTREAM_REQUIREMENTS](../graphics-ui-refactor/UPSTREAM_REQUIREMENTS.md)

## 맥락

Sandbox 는 GraphicsUI Core 를 `fa1e371` (2026-11-26) 에 고정해 가져왔다. 그 뒤 GraphicsUI main 은 `1e071e6` (2026-11-30 12:56 +0900, "P13-09
CodeEditorModel") 까지 30 여 커밋 나갔고, Core 에 약 1 만 줄이 들어왔다 — Sandbox 가 업스트림에 적은 요구 여럿이 채워졌다. 리팩터링의
남은 작업 대부분 (메뉴 바 · 맥락 메뉴 · 콤보 · 끌어다 놓기) 이 GUI-UP-03 · 05 에 막혀 있었다. 사용자가 다시 가져오기를 확인했다
(2026-11-30 — "external/graphics-ui 는 고치지 않는다" 의 예외는 "업스트림 커밋을 그대로 다시 가져오기" 뿐, 수정은 여전히 없다).

## 결정

1. **고정 커밋 1e071e6** (`1e071e6c00266c058bf26c893469533d34439feb`, main) — `tools/vendor_graphics_ui.py` 로 Core 만 (`git archive` — 업스트림
   작업 트리의 커밋하지 않은 code_editor 수정은 들어오지 않는다). Core 소스 17 → 29 (`CORE_SOURCES.txt`), 파일 76. 수정 없음.
2. **새로 쓸 수 있는 Core API** (아직 Sandbox 는 쓰지 않는다 — 쓰는 작업마다 ADR):
   - `overlay.hpp` — `OverlayManager`: 메뉴 바 · 맥락 메뉴 · 하위 메뉴 · 팝업 · 모달 · 툴팁 스택, 최상위 라우팅 · 바깥 클릭 · Esc · 단축키 ·
     포커스 복원, `buildDisplayList` → **GUI-UP-03**
   - `drag_drop.hpp` — `DragDropManager`: payload · 놓을 자리 등록 · 포인터 / 키보드 끌기 · 결과 · 그리기 → **GUI-UP-05** (OS 파일 드롭은
     ApplicationHost 쪽)
   - `code_editor.hpp` · `text_document.hpp` · `syntax.hpp` · `language_service.hpp` — CodeEditorModel (그래핌 캐럿 · 보이는 줄 · IME 조합 격리) ·
     조각 표 문서 · 증분 구문 색 · LSP 클라이언트 → **GUI-UP-04** (Sandbox 는 ADR-0202 의 자체 컨트롤을 그대로 둔다 — 바꿀지는 따로)
   - `multi_selection.hpp` (**GUI-UP-09**) · `property_grid.hpp` (혼합 값 · 되돌리기) · `splitter_tabs.hpp` · `node_graph.hpp` (**GUI-UP-06**) ·
     `virtual_canvas.hpp` · `application_host.hpp` (호스트 계약 — **GUI-UP-08** 의 일부)
   - `render.hpp` — `DrawImage` (논리 `ImageHandle` + uv · tint) 가 그리기 명령에 → **GUI-UP-02 의 Core 쪽** (자원 resolver 는 렌더러)
3. **흡수.** 공개 헤더 변경은 더하기뿐 — 다만 `DrawCommand` / `RenderCommand` variant 에 `DrawImage` 가 늘었다. 과도기 ImDrawList 브리지는 그
   갈래를 명시적으로 그리지 않는다 (resolver 가 없다 — Sandbox 화면은 아직 이미지를 내지 않는다). 그 밖 Sandbox 코드 변경 없음.
4. **SDK 렌더러는 아직 가져오지 않는다.** 업스트림 SDK 렌더러 (P11-01 ~ 04 — 외부 GraphicsSDK 타깃 provider · 외부 장치 · 외부 렌더 타깃 ·
   빌린 D3D12 surface, Vulkan 렌더러) 가 GUI-UP-01 · 02 를 채울 수 있지만, GraphicsUI 의 GraphicsSDK 고정은 여전히 `9ae01bb7`
   (dependencies.lock.json) 이고 Sandbox 는 `95967d2e` 다. Sandbox 의 SDK 로 빌드되는지 조사 (P11-01 provider) 는 R1-10 의 다음 일.
5. **작업 상태.** 막힘이 GUI-UP-03 · 05 뿐이던 작업은 Blocked → Planned (R3-01 · R3-10 · R3-11). GUI-UP-03 · 05 · 09 를 남은 칸으로 적던 일부 작업
   (R2-04 · R2-08 · R3-02 · R3-03 · R6-03) 은 Partial 그대로 — 비고에 "업스트림에 있음".

## 결과

- 검증: Debug · /WX (ci-werror) 빌드, 전체 CTest 101 / 101 (client_graphicsui_home_headless · 골든 WorldHash 시험 포함 — GraphicsUI 는 시뮬레이션
  밖), check_includes · check_docs.
- 다음: `OverlayManager` 로 작업 공간 메뉴 바 (R2-04) → 맥락 메뉴 · 툴팁 (R3-11) · 콤보 (R3-03) → `DragDropManager` (R3-10 · R6-03).
