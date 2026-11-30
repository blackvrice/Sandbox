# ADR-0215. 작업 공간 메뉴 바 — GraphicsUI OverlayManager 로 펼친 메뉴, 띠는 DockWorkspace, 항목은 앱의 명령 표 (UI-R2-04)

- 상태: **Accepted** · 날짜: 2026-11-30
- 관련: [ADR-0214](0214-graphics-ui-core-1e071e6-revendor.md) (GraphicsUI 1e071e6 — OverlayManager), [ADR-0189](0189-workspace-status-bar-footer-notices-pane.md)
  (아래 띠 — 같은 "도킹 밖 띠" 방식), [ADR-0108](0108-editor-services-target-command-table.md) (CommandService), UPSTREAM_REQUIREMENTS GUI-UP-03

## 맥락

UI-R2-04 (메인 메뉴 · 툴바 · 상태 표시줄) 의 메뉴는 GUI-UP-03 (메뉴 · 팝업) 에 막혀 있었다. GraphicsUI 1e071e6 의 `OverlayManager` 는 펼친
메뉴 · 하위 메뉴 · 맥락 메뉴 · 팝업 스택의 배치 (`computeOverlayBounds` — 창 안으로 뒤집기 · 밀기) · 입력 (최상위부터 · 바깥 누르기 · Esc 단계 ·
←→ 다음 메뉴 · ↑↓ · Enter) · 그리기 (`buildDisplayList`) 를 한다. 메뉴 바 띠 자체와 띠 위 누르기는 소비자 몫이다 — 띠는 창 맨 위 (y 0),
칸은 고정 폭 (`MenuMetrics::menu_bar_item_width`) 이라고 본다. ImGui 셸의 메인 메뉴는 파일 · 편집 · 보기 · 프로젝트 · 도움말이고, 항목은
대부분 CommandService 의 명령 id 다.

## 결정

1. **띠는 DockWorkspace** (`setMenuBar(MenuBarItem 목록)` — 빈 목록 = 띠 없음, 같은 목록이면 아무 일 없음): 창 맨 위 28 단위 (MenuMetrics 와 같은
   높이 · 칸 폭 80). 도킹은 띠 아래에서 배치하고, 배치 결과 (그룹 · 탭 · 분할선) 를 띠 높이만큼 옮겨 둔다 — 입력 · 그리기 · 시험이 쓰는 좌표
   (`lastFrame`) 가 그대로 맞다. 띠는 칸 (펼친 칸 강조 · hover · 꺼짐 흐림) 을 크롬으로 그리고, 펼친 메뉴는 테마 색의 `OverlayRenderStyle` 로
   `WorkspaceDraw::overlay` (맨 위) 에.
2. **입력 차례.** 끌기 · 분할선 · 패널 잡기 중이 아니면 메뉴가 먼저: 띠 위 누르기 = 그 메뉴 펼치기 (같은 칸이면 닫기), 열린 채 띠 위로 옮기면
   그 메뉴, F10 = 켜진 첫 메뉴, 열린 동안 포인터 · 키 · 글자 · 휠은 메뉴만 (바깥 누르기 = 닫기만 — 아래 패널을 누르지 않는다), 창 포커스를
   잃으면 닫는다. `wantsPointer` (띠 · 열린 메뉴) · `wantsKeyboard` (열린 메뉴) 가 게임 입력과 나눈다. 고른 항목의 `command_id` 는
   `takeMenuCommand`.
3. **항목은 StudioWorkspace** (`refreshMenu` — `refreshShown` 이 frame 마다, 같으면 그대로): ImGui 셸 메뉴와 같은 갈래 · 같은 명령 — 파일 (월드
   저장 · 레이아웃 저장), 편집 (되돌리기 · 다시 · 선택 해제), 보기 (패널 하위 메뉴 — 체크 = 보이는 패널, 배치 프리셋 scene · scripting · play ·
   기본 배치로, 격자 · 월드 맞춤, 테마), 실행 (플레이 · 멈춤 · 일시정지 · 한 틱), 프로젝트 (검사 · 빌드 · 테스트 시작 · 끝), 도움말 (명령 ·
   단축키 표 · 키 · 정보 패널). 명령 항목의 이름 · 켜짐 (`when`) 은 앱의 CommandService, 단축키는 글로만 (`shortcut` · `keyHint` — 메뉴가 같은 키를
   또 듣지 않게 `MenuItem::shortcut` 은 비운다), 등록되지 않은 명령은 빼고 빈 메뉴는 꺼진다. 고르면 명령 = `WorkspaceIntent::RunCommand` (앱이
   실행 — 툴바 · 단축키와 같은 길), 패널 = 그 탭을 앞으로, 프리셋 = `applyPreset` (작업 공간 안의 일). 패널의 일이 같은 frame 에 있으면 그것이
   먼저 (메뉴의 일은 다음 차례).
4. **[계획]** 툴바 (R2-04 의 남은 칸), 맥락 메뉴 · 툴팁 (R3-11 — 같은 OverlayManager), 하위 메뉴의 체크 상태를 펼친 채 바꾸기.

## 결과

- 시험: 작업 공간 (명령 표로 만든 메뉴 — 빈 메뉴 꺼짐 · 꺼진 명령 · 단축키 글, 도킹이 띠 아래 · wantsPointer, 누르면 펼침 · overlay 그리기, 꺼진
  항목은 그대로 · 빌드 = RunCommand · 닫힘, 같은 칸 = 닫기, 옮겨 바꾸기, 보기 › 패널 › 콘텐츠 = 그 탭 · 체크, 배치 play, F10 · → · Esc · Enter,
  when 이 바뀌면 켜짐, 바깥 누르기는 닫기만), app (로컬 서버 — 앱의 명령 표로 6 메뉴 · 파일 › 월드 저장 · 프로젝트 › 빌드, 도킹이 띠 아래).
  앞선 1145 케이스 그대로 (좌표를 배치에서 읽는다).
- UI-R2-04 는 Partial (상태 표시줄 · 메뉴 ✅, 툴바 남음).
