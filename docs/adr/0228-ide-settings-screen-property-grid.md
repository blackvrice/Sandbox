# ADR-0228. SandboxIDE 설정 화면 — GraphicsUI PropertyGridModel 위의 SettingsForm (SandboxGuiKit), 떠 있는 창 · 확인할 때만 적용 (IDE-P3-10)

- 상태: **Accepted** · 날짜: 2026-12-01
- 관련: [ADR-0221](0221-ide-start-screen-settings-layout.md) (ide.json), [ADR-0224](0224-ide-explorer-drag-drop-run-config.md) (테스트 세션 구성),
  [ADR-0225](0225-ide-quit-confirm-recovery.md) (작업 복구), [ADR-0227](0227-command-palette-modal-pane.md) (떠 있는 창), [docs/ide](../ide/README.md)

## 맥락

IDE 설정은 ide.json 에 있다 (최근 · 테마 · 배치 · 실행 구성). 그러나 바꾸는 길이 흩어져 있다: 테마는 보기 메뉴, 실행 구성은 탐색기 위 글 칸에
`"2 latency=80,jitter=10,loss=0.05"` 처럼 적는다. 작업 복구는 끌 수 없다. 설정을 한 곳에서 보고 고칠 화면이 없다 (IDE-P3-10 Todo).
GraphicsUI 에는 PropertyGridModel (타입 스키마 · 묶음 · min/max · 검증기 · 거르기 · 원자적 쓰기) 이 있지만 이 저장소에서 쓰는 곳이 없다.
ADR-0227 은 도킹 위에 글 칸이 있는 화면을 띄울 자리 (DockWorkspace::openModal) 를 만들었다.

## 결정

1. **SettingsForm** (editor/gui, SandboxGuiKit) — PropertyGridModel 을 모델로 쓰는 떠 있는 설정 화면. Studio 도 쓸 수 있게 IDE 를 모른다.
   - 칸 = `SettingsField` (PropertySchema + 고르기 값 · 보이는 이름 · 도움말). 묶음 머리는 스키마의 category, 처음 나온 차례.
   - 컨트롤은 칸의 종류로: boolean = 켜짐 · 꺼짐 (GraphicsUI Toggle), text + 고르기 · min ~ max 가 8 개 이하인 integer = 고르기 띠
     (누르기 · ←→ · Home · End), 그 밖 = 글 칸 (TextField).
   - 글 칸은 치는 대로 읽어 검사한다 (정수 · 수 — 부동소수는 strtod). 틀리면 그 줄에 이유 ("수가 아니다" · "범위 밖 — 0 ~ 2000"). 모델 값은
     마지막 옳은 값이다.
   - 찾기 칸 (열면 포커스) 은 PropertyGridModel::rows(거르기) — 이름 · 묶음 · id. 숨은 칸은 높이 0 · 포커스 받지 않음 (Tab 이 건너뛴다).
   - 키: Tab · Shift+Tab (호스트 포커스 순회), ↑↓ = 칸, Enter = 확인, Esc = 취소. 찾기 칸의 ↓ · Enter = 첫 칸.
   - 아래: 오류 · 안내 줄, 일 단추 (곧 하는 일 — 쓰는 곳의 action), 취소, 확인.
   - **확인할 때만** 쓰는 곳 (apply) 에 값을 준다. 틀린 칸이 있으면 거절하고 그 칸으로 간다. apply 가 거절하면 그 이유를 보이고 열린 채.
     취소 · Esc · 창 밖 누르기는 버린다.
   - 넘치면 아래가 잘린다 — 스크롤은 [계획] (IDE 설정은 한 화면).
2. **SandboxIDE 설정** — 파일 › 설정… · Ctrl+, · 팔레트.
   - 모양: 테마 (어둡게 · 밝게 · 고대비).
   - 시작 · 복구: 시작할 때 마지막 프로젝트 열기 (`reopenLast` — 명령줄 --project 가 없을 때, 없어진 폴더면 시작 화면) · 작업 복구 (`recovery`).
   - 테스트 세션: 클라이언트 수 (1 ~ 4) · 지연 · 흔들림 (ms, 0 ~ 2000) · 손실 (0 ~ 0.5) — 범위는 planTestSession 과 같고, 확인할 때
     parseIdeRunConfig 로 다시 검사한다.
   - 일 단추: 최근 목록 비우기 (곧 — 취소해도 그대로).
   - 확인 = 적용 + ide.json 저장 + 출력 패널 한 줄.
   - **빌드 › 실행 구성…** 은 이제 설정 화면을 "테스트 세션" 으로 거른 채 연다. ADR-0224 의 탐색기 글 칸은 그만 쓴다 (글 형식 · setRunConfig 는 그대로).
3. **ide.json** — `reopenLast` (기본 false) · `recovery` (기본 true) 를 더한다. 판은 1 그대로다: 열쇠를 더하기만 했고, 옛 IDE 는 모르는 열쇠를
   무시한다. 없으면 기본값.
4. **작업 복구를 끄면** 저장하지 않은 글을 복구본에 쓰지 않는다. 끝낼 때 이 실행의 복구본 폴더도 지운다. 앞 실행이 남긴 제안 (pending) 은
   지우지 않는다 — 사람이 고를 때까지 둔다.
5. **[계획] Studio 의 GraphicsUI 작업 공간 설정** 이 같은 SettingsForm 을 쓴다 (Studio 설정 창은 ImGui).

## 결과

- 얻는 것: IDE 설정을 한 화면에서 찾고 고친다. 실행 구성을 글 형식 없이 고친다. 틀린 값은 줄마다 이유가 보이고 저장되지 않는다.
  PropertyGridModel 의 첫 사용처다.
- 잃는 것: 테마를 바꿔 보려면 확인해야 한다 (미리 보기 없음).
- IDE-P3-10 Done.
- 시험: `unit_ide` "ide settings screen".
  - Ctrl+, → 떠 있는 창 · 칸 7 개 · 찾기 "손실" → 1 개.
  - 테마 띠 누르기 (확인 전에는 적용하지 않음) · ↓ · Space (켜짐) · → · End (클라이언트 4).
  - 글 칸 "8o" → "수가 아니다" · Enter 거절 (열린 채 · 그 칸으로) · "80" · "2500" → "범위 밖" (모델은 250).
  - 확인 단추 → 적용 · 저장. Esc 취소 → 그대로. 팔레트 "실행 구성" → 테스트 세션 묶음.
  - 다음 실행: 저장한 값 · 마지막 프로젝트 다시 열기 · 최근 비우기 단추.
  - 코드 길 쓰기 (범위 밖 거절). 작업 복구 끔 → 복구본 글 없음 · 끝낼 때 폴더 지움.
