# GenesyraIDE 태스크 등록부

상태와 진행률의 단일 원천이다. 진행률은 이 표의 상태를 센 것이고 어림하지 않는다 (CURRENT_STATUS 1장).

| 상태 | 뜻 |
|------|------|
| Done | 구현했고, 아래 "검증" 의 시험 · 실행으로 확인했다 |
| Partial | 일부만. 남은 것은 비고에 |
| Todo | 시작하지 않았다 |
| Blocked | 선행 (GraphicsUI · GraphicsSDK · 다른 단계) 이 필요하다. 비고에 무엇이 필요한지 |

UI-R 열은 GraphicsUI 통합 리팩토링 ([graphics-ui-refactor/TASK_REGISTRY](../graphics-ui-refactor/TASK_REGISTRY.md)) 의 같은 일이다. 같은 일을 다시 만들지
않고 그 결과를 쓴다.

## IDE-P0 — 구조 분석

| ID | 작업 | 상태 | 검증 · 비고 | UI-R |
|----|------|------|-------------|------|
| IDE-P0-01 | 저장소 · 모듈 · 타깃 · 의존성 조사 | Done | [ARCHITECTURE](ARCHITECTURE.md) 1장 — 재사용할 서비스 · 컨트롤, 클라이언트에 묶인 것 | — |
| IDE-P0-02 | 문서 묶음 (이 폴더) · ADR-0217 | Done | check_docs 0 문제 | — |

## IDE-P1 — 공통 서비스 · 라이브러리 분리

| ID | 작업 | 상태 | 검증 · 비고 | UI-R |
|----|------|------|-------------|------|
| IDE-P1-01 | GenesyraGuiKit — 공용 GraphicsUI 컨트롤 (DockWorkspace · CodeEditor · CodeBuffer · SyntaxHighlighter · TextField) | Done | Studio 작업 공간 시험 그대로 통과, sbx_forbid_link | R2-05 · R5-01 |
| IDE-P1-02 | GenesyraAppShell — ImGuiLayer · 글꼴 사슬 · 과도기 렌더 경로를 클라이언트에서 | Done | 클라이언트 시험 그대로 (옛 이름 헤더) | R1-04 |
| IDE-P1-03 | GenesyraIdeServices — 프로젝트 (폴더 트리 · 경로 검사) · 문서 (DocumentService) · 파일 형식 · 지원 수준 | Done | `unit_ide` (형식 · 프로젝트 · 문서 3 케이스) | — |
| IDE-P1-04 | include · 링크 경계 (ide/services · ide/gui · GenesyraIDE) | Done | check_includes 0 위반, 루트의 sbx_forbid_link | — |
| IDE-P1-05 | 프로젝트 파일에서 스크립트 작업 공간 (팩 · 의존 팩 · 설치 패키지 · 저장 안 한 글) — 월드 · 콘텐츠 로더 없이 | Done | ADR-0218, `unit_ide` "ide diagnostics" | R5-02 |

## IDE-P2 — GenesyraIDE 독립 실행 파일

| ID | 작업 | 상태 | 검증 · 비고 | UI-R |
|----|------|------|-------------|------|
| IDE-P2-01 | CMake 타깃 GenesyraIDE (`SBX_BUILD_IDE`) | Done | Debug · /WX 빌드 | — |
| IDE-P2-02 | 앱 루프 (창 · ImGui 입력 · IdeWorkspace · 렌더러 — 최소화 중 쉼) | Done | `ide_headless_*` CTest | — |
| IDE-P2-03 | 명령줄 `--project` · `--open` · `--theme` · `--font` · `--size` · `--headless` · `--frames` · `--console` · `--log-level` · `--version` · `--help` | Done | `ide_version` · `ide_rejects_unknown_option` · `ide_headless_missing_project` | — |
| IDE-P2-04 | 프로젝트 없이 시작 | Done | `ide_headless_no_project`, 단위 시험 "프로젝트 없이 시작" | — |
| IDE-P2-05 | GraphicsUI 그리기 연결 | Partial | 과도기 경로 (GraphicsUI → ImDrawList → ImGuiRenderer). 최종 직접 렌더는 Blocked (GUI-UP-01) | R1-10 |
| IDE-P2-06 | 클라이언트 무의존 | Done | sbx_forbid_link (GenesyraNetwork · GenesyraEditor · GenesyraStudioGui), 클라이언트 소스를 컴파일하지 않는다 | — |
| IDE-P2-07 | 실제 OS 창 · GPU 로 실행 (D3D12 · Vulkan · Metal) | Todo | 이 작업에서는 창을 띄우지 않았다 (사용자 화면). [QA_CHECKLIST](QA_CHECKLIST.md) 1 | R8 |

## IDE-P3 — IDE 기본 셸 · 도킹

| ID | 작업 | 상태 | 검증 · 비고 | UI-R |
|----|------|------|-------------|------|
| IDE-P3-01 | 메뉴 바 (파일 · 편집 · 보기 · 빌드 · 도움말 — 빌드는 [계획] 항목이 꺼진 채) | Done | 단위 시험 (5 메뉴 · 빌드 항목 꺼짐) | R2-04 |
| IDE-P3-02 | 기본 배치 (탐색기 왼쪽 · 편집기 · 출력 | 문제 아래), 탭 옮기기 · 분할선 | Done | 단위 시험 (자리), 끌기는 공용 DockWorkspace 시험 | R2-05 |
| IDE-P3-03 | 상태 표시줄 (프로젝트 · 준비/고친 것 · UTF-8 · 줄 · 칸 · 형식) | Done | 단위 시험 (한글 한 글자 = 한 칸) | R2-04 |
| IDE-P3-04 | 테마 어둡게 · 밝게 · 고대비 | Done | 메뉴 · `--theme`. 실기 화면 확인은 IDE-P2-07 과 함께 | R2-03 |
| IDE-P3-05 | 단축키 (Ctrl+S · Ctrl+Shift+S · Ctrl+W · Ctrl+Tab · Ctrl+Q, 편집기 Ctrl+F · H · Z · Y) | Done | 단위 시험 (저장 · 모두 저장 · 닫기 · 끝내기) | — |
| IDE-P3-06 | 툴바 | Done | ADR-0229 — DockWorkspace 메뉴 바 아래 띠 + Toolbar (GraphicsUI Button, GenesyraGuiKit — Studio 작업 공간도 같이). 메뉴와 같은 명령 · 켜짐, 보기 › 툴바 · 설정 (ide.json). `unit_ide` "ide toolbar" · `unit_client` "workspace toolbar" | R2-04 |
| IDE-P3-07 | 시작 화면 (최근 프로젝트 · 새 프로젝트 · 폴더 열기 대화 상자) | Partial | ADR-0221 — 시작 줄 (폴더 열기 · 새 프로젝트 · 최근), 파일 메뉴 (Ctrl+O · 최근 하위 메뉴 · 프로젝트 닫기), 경로는 탐색기 이름 칸. `unit_ide` "ide start". OS 폴더 대화 상자는 IDE-UP-02 | R2-09 |
| IDE-P3-08 | 레이아웃 저장 · 복구 | Done | ADR-0221 — `ide.json` (배치 · 판 · 테마 · 최근), 다른 판이면 기본 배치. `unit_ide` "ide settings" · "ide start", CTest `ide_headless_settings` | R2-07 |
| IDE-P3-09 | 명령 팔레트 | Done | ADR-0227 — DockWorkspace 떠 있는 창 + CommandPalette (GenesyraGuiKit), 항목 = 지금 메뉴. Ctrl+Shift+P · F1. `unit_ide` "ide palette" | R2-08 |
| IDE-P3-10 | 설정 화면 | Done | ADR-0228 — SettingsForm (GenesyraGuiKit — GraphicsUI PropertyGridModel) 를 떠 있는 창에. 테마 · 마지막 프로젝트 열기 · 작업 복구 · 테스트 세션, 확인할 때만 적용 · ide.json. Ctrl+, · 실행 구성… `unit_ide` "ide settings screen" | R2-09 |
| IDE-P3-11 | DPI 대응 | Partial | 배율 = ImGui 의 DPI 배율 (클라이언트와 같은 길). 다른 DPI 모니터 실기는 Todo | R1-09 |
| IDE-P3-12 | 독립 창 분리 · 다중 모니터 | Blocked | 다중 OS 창 (UPSTREAM S-01) · GraphicsUI ApplicationHost 의 창 여럿 | R2-06 |

## IDE-P4 — 프로젝트 · 파일 관리

| ID | 작업 | 상태 | 검증 · 비고 | UI-R |
|----|------|------|-------------|------|
| IDE-P4-01 | 폴더 · 파일 트리 (숨김 · 심볼릭 링크 빼기) | Done | 단위 시험 | R3-06 |
| IDE-P4-02 | 파일 열기 (누르기 · Enter), 이진 · 16 MB 넘는 파일 · 프로젝트 밖 거절 | Done | 단위 시험 | — |
| IDE-P4-03 | 고친 표시 (탭 ● · 제목 ● · 상태) · 저장 · 모두 저장 | Done | 단위 시험 | — |
| IDE-P4-04 | 바깥 변경 — 저장 때 덮어쓰지 않는다 | Done | DocumentService (단위 시험). 살피기 · 다시 읽기 · 고르기 (ADR-0232 — 1 초 · 창 포커스, 고치지 않은 문서는 곧 다시 읽기, 고친 문서 · 저장 거절은 고르기). diff 보기 · 트리 감시는 [계획] | — |
| IDE-P4-05 | 새 파일 · 새 폴더 · 이름 바꾸기 · 옮기기 · 복제 · 휴지통 | Done | ADR-0220 — ProjectFiles (+ createProjectFile), 열린 문서 따라가기 · 고친 문서 거절. `unit_ide` "ide explorer" · `unit_editor` project files | R3-06 |
| IDE-P4-06 | 끌어다 놓기 · 맥락 메뉴 | Done | 맥락 메뉴 (OverlayManager — ADR-0220) · 끌어다 놓기 (GraphicsUI DragDropManager — ADR-0224). `unit_ide` "ide explorer" · "ide explorer drag" | R3-10 · R3-11 |
| IDE-P4-07 | 프로젝트 안 검색 · 바꾸기 | Done | ADR-0226 — IdeSearch (프로젝트 글 파일 · 저장 안 한 글 · 대소문자 · 낱말), Ctrl+Shift+F · H (확인 → 고친 채). `unit_ide` "ide search service" · "ide search" | R5-04 |
| IDE-P4-08 | 끝내기 전 확인 · 비정상 종료 작업 복구 | Done | ADR-0225 — 고르기 (모두 저장 · 버리기 · 취소 — Ctrl+Q · 창 닫기), Studio AutosaveService 의 문서 복구 (ide-recovery/ · 3 초 · 바뀔 때만). `unit_ide` "ide quit" · "ide recovery" | — |
| IDE-P4-09 | 최근 파일 · 열린 파일 목록 | Done | ADR-0230 — 프로젝트마다 ide.json 의 최근 항목에 (최근 15 · 마지막 탭 · 지금 문서). 파일 › 최근 파일 · 이동 › 파일로 가기 (Ctrl+P — 열린 → 최근 → 프로젝트 파일, CommandPalette 화면), 다시 열면 그 탭 (설정 reopenFiles), 이름 바꾸기 · 휴지통을 따라간다. `unit_ide` "ide recent files" · "ide recent files service" | — |

## IDE-P5 ~ P15

| ID | 작업 | 상태 | 비고 | UI-R |
|----|------|------|------|------|
| IDE-P5-01 | 기존 코드 편집 컨트롤 재사용 (줄 번호 · 구문 색 · 접기 · 찾기 · 바꾸기 · 되돌리기 · IME · 클립보드 · 가상 그리기) | Done | 공용 CodeEditor (UI-R5-01 · 04 의 시험) | R5-01 |
| IDE-P5-02 | 다중 파일 탭 | Done | 단위 시험 (두 문서 · Ctrl+Tab) | — |
| IDE-P5-03 | 문서마다 되돌리기 기록 · 캐럿 자리 유지 | Done | 단위 시험 (ADR-0231 — 탭을 오가도 되돌리기 · 캐럿 · 스크롤 · 접기, 바깥 변경은 한 단계) | — |
| IDE-P5-04 | 분할 편집 · 다중 커서 · 줄 이동 · 주석 토글 · 괄호 자동 완성 | Partial | 줄 옮기기 · 한 벌 더 · 줄 주석 · 괄호 · 따옴표 자동 닫기 ✅ (ADR-0233), 다중 커서 ✅ (ADR-0238 — Alt+누르기 · Ctrl+Alt+↑↓ · Ctrl+D · Ctrl+Shift+L, 한 되돌리기 단계). 분할 편집만 남음 (글 · 보기 나누기 — [계획]) | R5-01 |
| IDE-P6-01 | Genesyra CodeEditor ↔ GraphicsUI CodeEditorModel · TextDocument 비교 · 어댑터 | Done | ADR-0236 — [비교](CODE_EDITOR_COMPARISON.md) (Genesyra 컨트롤을 둔다 — 장식 · 떠 있는 것 · 접기가 GraphicsUI 에 없고 다중 커서는 둘 다 없음), 어댑터 GuiSyntaxHighlighter (GXML · GCSS 구문 색). 저장소를 TextDocument 로는 [계획] | — |
| IDE-P7-01 | 실시간 진단 · 밑줄 · 문제 패널 (누르면 그 자리) · 상태 표시줄 | Done | ADR-0218, `unit_ide` · CTest `ide_headless_project` · `ide_headless_installed_package` (샘플 오류 0) | R5-02 |
| IDE-P7-02 | 완성 · hover · 서명 · 정의로 · 참조 · 이름 바꾸기 · 빠른 수정 | Done | ADR-0219 — 공용 ScriptCodeAssist (GenesyraGuiKit), `unit_ide` "ide language" 2 케이스. 실제 창 확인은 [QA_CHECKLIST](QA_CHECKLIST.md) 2 | R5-02 |
| IDE-P7-03 | GenesyraScript Formatter (AST 왕복 · 컴파일 결과 같음 검증) | Done | ADR-0234 — script::formatSource (배치를 지키는 포매터, 낱말열이 같아야 적용), `unit_script` "formatter" (샘플 27 파일 · 9 팩 컴파일 결과 같음), IDE 편집 › 서식 맞추기 Shift+Alt+F. 줄 나누기 · 저장할 때 맞추기는 [계획] | R5-02 |
| IDE-P8-01 | 검사 · 빌드 · 패키지 (BuildService · sbx 와 같은 길) · 오류 목록 · 소스로 이동 | Done | ADR-0222 — F7 · Ctrl+Shift+B, 문제 패널 (BuildIssue — 스크립트 줄:칸으로). `unit_ide` "ide build" (samples/mana_regen 사본 — 검사 통과 · 실패 · 누르기 · 패키지) | R4 |
| IDE-P8-02 | 실행 구성 · GenesyraClient / GenesyraServer 프로세스 시작 · 중지 · 로그 | Partial | ADR-0222 — F5 게임 · Ctrl+F5 테스트 세션 · Shift+F5 · 로그 꼬리 (가짜 런처 시험 · 인자는 헤드리스 수동 실행). 구성 편집 ✅ (ADR-0224 — 클라이언트 수 · 흉내, ide.json). 남은 것: IDE 에서 진짜 프로세스 실행 확인 (QA) | — |
| IDE-P9-01 | 리플레이 디버거 (ScriptDebugService) | Done | ADR-0223 — Studio 디버거 패널을 GenesyraGuiKit 으로 옮겨 같이 쓴다, F9 · 줄 번호 칸 중단점 · 멈춘 줄 · 편집기에서 보기. `unit_ide` "ide debugger" (진짜 기록 · 디버그 스레드) | R5-03 |
| IDE-P10-01 | IPC 계약 (ADR) · Studio ↔ IDE 파일 · 줄 열기 | Partial | ADR-0235 — 우편함 (editor/services/IdeLink), IDE 받기 · `--line`, Studio 명령 "IDE 에서 열기" · spawnDetached (단위 시험 · CTest). 두 프로그램을 실제 창으로 함께 띄운 확인은 [QA_CHECKLIST](QA_CHECKLIST.md). IDE → Studio · 창 앞으로는 [계획] | — |
| IDE-P11-01 | Git · 터미널 | Done | Git 상태 읽기 (ADR-0237), 스테이지 · 스테이지 취소 · 커밋 · 한 줄 터미널 (ADR-0239 — PowerShell / sh, 진짜 셸 시험). 대화형 (PTY) 터미널 · 되돌리기 · diff · 가지 · push 는 [계획] | — |
| IDE-P12-01 | Linux · macOS 빌드 · 실행 | Todo | 사용자 지시 — 리팩토링 뒤 한꺼번에 | R8 |
| IDE-P13-01 | GenesyraStudio 독립 실행 파일 | Done | ADR-0241 — GenesyraClientApp (정적 라이브러리) + main 의 SBX_APP_STUDIO, CTest studio_version · studio_rejects_player · studio_headless_smoke · release_bundle | — |
| IDE-P14-01 | GenesyraClient 의 제작 기능 제거 (기능 동등 검증 뒤) | Done | ADR-0242 — GenesyraClient 는 게임 (늘 Player 모드 · 제작 옵션 거절 → GenesyraStudio), 동등은 같은 코드 (ADR-0241). 사용자 선택 (2026-12-02): Studio 안 스크립트 편집은 둔다. 제작 코드를 링크하지 않는 작은 클라이언트는 [계획] | R10 |
| IDE-P15-01 | 통합 QA · 배포 묶음에 GenesyraIDE | Partial | 배포 묶음 ✅ (ADR-0240 — CTest release_bundle 이 푼 묶음의 GenesyraIDE 를 헤드리스로). 실제 창 통합 QA 는 [QA_CHECKLIST](QA_CHECKLIST.md) | R10 |
