# GenesyraIDE — 현황 (2026-12-02)

## 1. 요약

| 항목 | 값 |
|------|-----|
| 태스크 | 52 (출처: [TASK_REGISTRY](TASK_REGISTRY.md) — 그 표의 상태를 센 것) |
| Done | 42 (81 %) |
| Partial | 7 — IDE-P2-05 (과도기 렌더) · P3-07 (OS 폴더 대화 상자 — 시작 화면은 됨) · P3-11 (DPI) · P5-04 (분할 편집) · P8-02 (IDE 에서 진짜 프로세스 실행 QA) · P10-01 (두 프로그램 실제 창 QA) · P15-01 (통합 QA) |
| Blocked | 1 — IDE-P3-12 (독립 창 · 다중 모니터 — S-01) |
| Todo | 2 |
| 단계 | IDE-P0 ✅ · P1 ✅ 5/5 · P2 5/7 · P3 9/12 (+ Partial 2) · P4 ✅ 9/9 · P5 3/4 (+ Partial 1) · P6 ✅ 1/1 · P7 ✅ 3/3 · P8 1/2 (+ Partial 1) · P9 1/1 · P10 0/1 (+ Partial 1) · P11 ✅ 1/1 · P13 ✅ 1/1 · P14 ✅ 1/1 · P15 0/1 (+ Partial 1) · 그 밖 시작 전 |

## 2. 지금 GenesyraIDE 로 할 수 있는 것

```text
GenesyraIDE.exe                                 시작 화면 (폴더 열기 · 새 프로젝트 · 최근 프로젝트)
GenesyraIDE.exe --project samples/mana_regen    프로젝트 (sandbox.project.json) 또는 아무 폴더
GenesyraIDE.exe --project <폴더> --open <경로>  그 파일도 연다
GenesyraIDE.exe --settings <파일> | --no-settings   IDE 설정 (기본 <사용자 설정 폴더>/ide.json — 헤드리스는 --settings 를 줄 때만)
```

- 할 수 있는 것
  - 시작 화면 (ADR-0221): 폴더 열기 (Ctrl+O — 경로를 적는다) · 새 프로젝트 (폴더 · 게임 id — sbx new 와 같은 빈 월드) · 최근 프로젝트 (오른쪽
    누르기 = 목록에서 빼기). 파일 메뉴에 최근 프로젝트 · 프로젝트 닫기. 다음 실행이 최근 목록 · 배치 · 테마를 기억한다.
  - 프로젝트 탐색기: 트리 · 누르기 · Enter 로 열기. 이진 · 16 MB 넘는 파일 · 프로젝트 밖 경로는 거절한다.
  - 최근 파일 (ADR-0230): 파일 › 최근 파일 (이 프로젝트에서 연 15 개) · 이동 › 파일로 가기 Ctrl+P (열린 파일 → 최근 → 프로젝트 파일, 이름 ·
    경로로 거르기). 프로젝트를 다시 열면 마지막 탭 · 지금 문서가 그대로 열린다 (설정으로 끈다). 이름 바꾸기 · 휴지통을 따라간다.
  - 문서마다 편집 상태 (ADR-0231): 탭을 오가도 되돌리기 기록 · 캐럿 · 스크롤 · 접은 줄이 그 문서에 남는다. 프로젝트 바꾸기 · 다른 파일의
    이름 바꾸기는 바뀐 줄만 한 되돌리기 단계 (Ctrl+Z 로 되돌린다). 다시 실행했을 때의 캐럿 · 스크롤은 [계획].
  - 바깥 변경 (ADR-0232): 열린 탭을 1 초마다 (수정 시각 · 크기) · 창 포커스 때 (바이트까지) 살핀다. 고치지 않은 문서는 곧 다시 읽고 (한 되돌리기
    단계 — 설정으로 끈다), 고친 문서 · 저장 거절은 고르기 (디스크의 것으로 다시 읽기 · 덮어쓰기 · 유지). 지워진 파일은 탭에 표시. diff 보기는 [계획].
  - 편집 도움 (ADR-0233): Alt+↑↓ 줄 옮기기 · Shift+Alt+↑↓ 한 벌 더 · Ctrl+/ 줄 주석 (스크립트), 괄호 · 따옴표 자동 닫기 (덮어 치기 ·
    짝 지우기 · 감싸기 · 괄호 사이 Enter 는 블록 — 설정으로 끈다). 다중 커서 · 분할 편집은 [계획] (IDE-P6).
  - 서식 맞추기 (ADR-0234): 편집 › 서식 맞추기 (Shift+Alt+F) — 스크립트의 들여쓰기 · 줄 안 빈칸을 맞춘다 (줄바꿈 · 낱말 · 주석은 그대로,
    한 되돌리기 단계). 문법 오류면 하지 않는다. 줄 나누기 · 저장할 때 맞추기는 [계획].
  - Studio 연결 (ADR-0235): Studio 명령 "IDE 에서 열기" — 고른 스크립트의 캐럿 자리를 그 프로젝트를 연 IDE 로 (없으면 IDE 를 띄워 그 줄).
    IDE 는 지금 프로젝트 안의 파일만 연다. IDE 창 앞으로 · IDE → Studio 는 [계획].
  - GXML · GCSS 구문 색 (ADR-0236): GraphicsUI 강조기를 어댑터로. GraphicsUI CodeEditorModel 과의 비교는 [CODE_EDITOR_COMPARISON](CODE_EDITOR_COMPARISON.md)
    — Genesyra 편집 컨트롤을 둔다.
  - Git 상태 (ADR-0237): 변경 패널 (가지 · 바뀐 파일 — 누르면 그 파일) · 탐색기 줄의 글자 (M · ? · U …) · 상태 표시줄 (가지 ↑↓ · 변경 수).
    열 때 · 저장 뒤 · 창 포커스 때 다른 스레드에서 다시 읽는다. 읽기만 — stage · commit · diff · 터미널은 [계획].
  - 여러 커서 (ADR-0238): Alt+누르기 · Ctrl+Alt+↑↓ · Ctrl+D (다음 같은 글) · Ctrl+Shift+L (모든 같은 글) · Esc. 치기 · 지우기 · Enter · Tab · 옮기기는
    커서마다 (한 되돌리기 단계). 분할 편집은 [계획].
  - Git 쓰기 · 터미널 (ADR-0239): 변경 패널 맥락 메뉴 · Git 메뉴로 스테이지 · 스테이지 취소 · 커밋. 터미널 패널 (Ctrl+`) — 프로젝트 폴더에서 한 줄 명령
    (PowerShell / sh, 출력 · 끝 · 중지). 대화형 터미널은 [계획].
  - 배포 묶음 (ADR-0240): genesyra-<버전>-<플랫폼>.zip 에 GenesyraIDE 가 들어간다 (BUILD.txt 안내).
  - GenesyraStudio (ADR-0241): 제작 도구를 따로 띄운다 (같은 앱 코드 — GenesyraClient 와 동작이 같다). 게임 열기는 GenesyraClient.
  - GenesyraClient 는 게임 (ADR-0242): 늘 Player 모드, 제작 옵션은 "GenesyraStudio 로" 안내. 세 실행 파일 — Client (게임) · Studio (제작) · IDE (스크립트 · 데이터).
  - 툴바 (ADR-0229): 메뉴 바 아래 — 열기 · 저장 · 모두 저장 | 검사 · 빌드 · 실행 · 테스트 세션 · 중지 | 찾기 · 명령 · 설정. 메뉴와 같은 켜짐,
    마우스를 올리면 오른쪽 끝에 이름 · 단축키. 보기 › 툴바 · 설정으로 끈다.
  - 설정 화면 (ADR-0228): 파일 › 설정… · Ctrl+, — 테마 · 시작할 때 마지막 프로젝트 열기 · 작업 복구 켜기 · 테스트 세션 (클라이언트 수 · 지연 ·
    흔들림 · 손실) · 최근 목록 비우기. 찾기 칸으로 거르고, 틀린 값은 줄에 이유가 보인다. 확인할 때만 적용 · 저장 (취소 · Esc = 버리기).
  - 명령 팔레트 (ADR-0227): Ctrl+Shift+P · F1 — 모든 메뉴 명령을 이름으로 찾아 실행 ("파일 › 저장" · 단축키 표시 · 꺼진 명령은 흐리게).
  - 프로젝트 안 검색 · 바꾸기 (ADR-0226): Ctrl+Shift+F (찾기 결과 — 누르면 그 자리) · Ctrl+Shift+H (바뀔 곳을 보이고 확인 → 고친 채 연다 — 저장은
    사용자가), 편집 메뉴의 대소문자 구분 · 낱말 단위. 저장 안 한 글도 찾는다.
  - 끝내기 전 확인 · 작업 복구 (ADR-0225): 고친 문서가 있으면 Ctrl+Q · 창 닫기에 "모두 저장하고 끝내기 · 저장하지 않고 끝내기 · 취소". 저장하지 않은
    글은 3 초마다 (바뀌었을 때만) 복구본에 — 비정상 종료 뒤 프로젝트를 열면 복구 (고친 채) · 버리기를 제안한다.
  - 탐색기 끌어다 놓기 (ADR-0224): 파일 · 폴더를 폴더 줄 (빈 곳 = 맨 위) 로 — Esc 그만, 지킴 항목은 끌 수 없다.
  - 탐색기 파일 조작 (ADR-0220): 오른쪽 누르기 · Shift+F10 맥락 메뉴 — 새 파일 · 새 폴더 · 이름 바꾸기 (F2) · 옮기기 · 복제 · 휴지통 (Delete).
    이름은 탐색기 위 글 칸에 묻는다. 열린 문서는 새 경로로 따라가고, 고친 문서가 걸리면 거절한다. 휴지통은 `.sandbox/trash` (되살릴 수 있다).
  - 여러 문서 탭: 고친 표시 ● · Ctrl+Tab.
  - 코드 편집 컨트롤: GenesyraScript · JSON 구문 색, 접기, 찾기 · 바꾸기, 되돌리기, 클립보드, IME.
  - 저장 · 모두 저장 (Ctrl+S · Ctrl+Shift+S): 원자적이다. JSON 은 검사를 지나야 쓴다. 바깥에서 고친 파일은 덮어쓰지 않는다.
  - 닫기 (Ctrl+W — 고친 문서는 거절), 끝내기 (Ctrl+Q).
  - 실시간 진단 (팩 스크립트 — ADR-0218): 월드 없이, 입력이 멈추고 300 ms 뒤 Studio 와 같은 검사기. 의존 팩 · 설치 패키지 · 저장 안 한 글도
    본다. 편집기 밑줄, 문제 패널 (누르면 그 자리), 상태 표시줄 "오류 n · 경고 m".
  - 스크립트 언어 기능 (팩 스크립트 — ADR-0219, Studio 콘텐츠 패널과 같은 키 · 같은 언어 서비스):
    - Ctrl+Space · '.' 완성 (↑↓ · Enter · Tab · Esc), 마우스 hover 0.35 초 (진단 + 서명 · 설명), '(' 서명.
    - F12 정의로 (다른 파일 · 의존 팩이면 그 파일을 연다 — 설치 패키지는 읽기 전용), Shift+F12 참조 (찾기 결과 패널 — 누르면 그 자리).
    - F2 이름 바꾸기 (같은 팩의 다른 파일은 고친 채 열린다 — 저장은 사용자가), Ctrl+. 빠른 수정. 편집 · 이동 메뉴에도 있다.
  - 검사 · 빌드 · 실행 (ADR-0222 — Genesyra 프로젝트): F7 검사 · Ctrl+Shift+B 빌드 (sbx check · sbx build 와 같다 — 문제 패널, 누르면 그 파일 · 스크립트
    줄), F5 게임 실행 (GenesyraClient --world) · Ctrl+F5 테스트 세션 (서버 + 클라이언트 n — 빌드 › 실행 구성… = 설정 화면의 테스트 세션 — ADR-0224 · 0228) · Shift+F5 중지 — 로그는 출력 패널에 "[게임] …".
    디스크의 프로젝트로 (저장하지 않은 문서는 알린다).
  - 스크립트 디버거 (ADR-0223 — Studio 와 같은 패널 · 서비스): 프로젝트 worlds/ 의 기록을 디버그 재생 — F9 · 줄 번호 칸 왼쪽 끝 중단점, 시작 · 계속 ·
    단계 · 호출 스택 · 지역 · 감시 · logpoint, 멈춘 줄을 편집기에 칠하고 [편집기에서 보기].
  - 출력 · 문제 패널: 저장 실패도 그 파일 줄로 보이고, 누르면 그 파일을 연다.
  - 메뉴 바, 상태 표시줄 (줄 · 칸 · 형식), 테마 3 종, 도킹 (탭 옮기기 · 분할선).
- 아직 없는 것 (있다고 하지 않는다)
  - 의존 팩에 선언된 이름 바꾸기 — 그 팩의 파일에서 바꾼다 (언어 서비스의 규칙, Studio 와 같다).
  - Formatter, IDE 에서 기록 만들기 · 라이브 프로세스 디버그 (IPC — IDE-P10).
  - OS 폴더 고르기 대화 상자 (IDE-UP-02 — 그동안 경로를 적는다).
  - 휴지통에서 되살리기 UI.

## 3. 막힌 것 · 위험

| 무엇 | 왜 | 풀리는 조건 |
|------|-----|-------------|
| ImGui 를 링크한다 (대체 길) | 기본 길은 ImGui 없음 (2026-12-08, ADR-0285 — 글꼴 파일 재기 · GPU 층을 창에 직접). GPU 층이 없는 곳 (Metal — 업스트림) 의 대체 길로 앱 셸이 ImGui 를 잇는다 | 업스트림 Metal · UI-R10 |
| 독립 창 · 다중 모니터 | 다중 OS 창이 없다 | S-01 · GraphicsUI ApplicationHost 의 창 여럿 |
| 실제 창 실행 확인 | 이 작업은 사용자 화면에 창을 띄우지 않았다 | [QA_CHECKLIST](QA_CHECKLIST.md) 1 |

## 4. 검증 기록

| 날짜 | 무엇 | 결과 |
|------|------|------|
| 2026-11-30 | `unit_ide` (6 케이스 · 129 단언) | 통과 — 형식 · 프로젝트 · 경로 · 문서 저장 · 바깥 변경 · JSON 검사 · 작업 공간 (시작 · 메뉴 · 탐색기 누르기 · 치기 · 저장 · 닫기 · 끝내기 · 문제 패널) |
| 2026-11-30 | CTest `ide_version` · `ide_rejects_unknown_option` · `ide_headless_no_project` · `ide_headless_project` (samples/mana_regen + mana.ts) · `ide_headless_missing_project` | 통과 (Windows MSVC Debug, 헤드리스) |
| 2026-11-30 | Debug · /WX 빌드, 전체 CTest | 106/107 — 실패 `studio_test_session` (localhost UDP — 이 기계의 네트워크 상태, IDE 와 무관) |
| 2026-11-30 | `unit_ide` 7 케이스 · 175 단언 (진단 — ADR-0218 더함), CTest `ide_headless_project` · `ide_headless_installed_package` | 통과 — samples/mana_regen 3 스크립트 · samples/stash bonus.ts (설치 패키지 inventory) 진단 오류 0 |
| 2026-11-30 | `unit_ide` 9 케이스 · 306 단언 (언어 기능 — ADR-0219 더함) | 통과 — F12 · Shift+F12 · hover · 완성 · 서명 · F2 · Ctrl+. · 설치 패키지 읽기 전용 |
| 2026-11-30 | `unit_ide` 10 케이스 · 398 단언 (탐색기 — ADR-0220 더함), `unit_editor` createProjectFile | 통과 — 맥락 메뉴 · 이름 칸 · 새 파일 · 새 폴더 · 이름 바꾸기 · 옮기기 · 복제 · 휴지통 · 지킴 · 열린 문서 |
| 2026-11-30 | `unit_ide` 12 케이스 · 503 단언 (설정 · 시작 화면 — ADR-0221 더함), CTest `ide_headless_settings` · `ide_headless_no_settings` · `ide_settings_conflict` | 통과 |
| 2026-11-30 | `unit_ide` 14 케이스 · 569 단언 (검사 · 빌드 · 실행 — ADR-0222 더함), 수동 `GenesyraClient --world samples/mana_regen --headless --frames 60` (IDE 가 띄울 인자) | 통과 — 끝 0 |
| 2026-12-01 | `unit_ide` 15 케이스 · 629 단언 (디버거 — ADR-0223 더함), `unit_client` debugger panel (옮긴 뒤) | 통과 |
| 2026-12-01 | `unit_ide` 17 케이스 · 744 단언 (끌어다 놓기 · 실행 구성 — ADR-0224 더함) | 통과 |
| 2026-12-01 | `unit_ide` 19 케이스 · 841 단언 (끝내기 · 복구 — ADR-0225 더함) | 통과 |
| 2026-12-01 | `unit_ide` 21 케이스 · 895 단언 (검색 · 바꾸기 — ADR-0226 더함) | 통과 |
| 2026-12-02 | CTest client_* · studio_* (GenesyraStudio 로 옮김) · player_mode · client_replay · release_bundle · ide_* 36 개 (GenesyraClient 게임 전용 — ADR-0242 더함) | 통과 |
| 2026-12-02 | CTest `studio_version` · `studio_rejects_player` · `studio_headless_smoke` · `release_bundle` (GenesyraStudio — ADR-0241 더함) | 통과 |
| 2026-12-02 | CTest `release_bundle` (푼 묶음의 GenesyraIDE — 헤드리스 · 진단 오류 0) (배포 묶음 — ADR-0240 더함) | 통과 |
| 2026-12-02 | `unit_ide` "ide git write" · "ide terminal" 2 케이스 (진짜 PowerShell 포함) (Git 쓰기 · 터미널 — ADR-0239 더함) | 통과 |
| 2026-12-02 | `unit_client` "code buffer multi-cursor" · "code editor multi-cursor" (여러 커서 — ADR-0238 더함) | 통과 |
| 2026-12-02 | `unit_ide` "ide git" 3 케이스 (porcelain v2 · 변경 패널 · 진짜 git 임시 저장소) (Git 상태 — ADR-0237 더함) | 통과 |
| 2026-12-02 | `unit_client` "gui syntax adapter" 2 케이스 · `unit_ide` "ide gxml · gcss" (GraphicsUI 강조기 어댑터 — ADR-0236 더함) | 통과 |
| 2026-12-02 | `unit_editor` "ide link" 4 케이스 · "script file" · "프로세스: 띄우고 놓기" · `unit_ide` "ide link" · CTest `ide_headless_open_line` (Studio 연결 — ADR-0235 더함) | 통과 |
| 2026-12-02 | `unit_script` "formatter" 4 케이스 (샘플 27 파일 · 9 팩 컴파일 결과 같음) · `unit_ide` "ide format" (서식 맞추기 — ADR-0234 더함) | 통과 |
| 2026-12-01 | `unit_ide` 29 케이스 · `unit_client` "code buffer lines · pairs" · "code editor lines · pairs" (편집 도움 — ADR-0233 더함) | 통과 |
| 2026-12-01 | `unit_ide` 28 케이스 · `unit_editor` "document service: 바깥 변경 살피기" (바깥 변경 — ADR-0232 더함) | 통과 |
| 2026-12-01 | `unit_ide` 27 케이스 · `unit_client` "code buffer assign" · "code editor view" (문서마다 편집 상태 — ADR-0231 더함) | 통과 |
| 2026-12-01 | `unit_ide` 26 케이스 · 1237 단언 (최근 파일 — ADR-0230 더함) | 통과 |
| 2026-12-01 | `unit_ide` 24 케이스 (툴바 — ADR-0229 더함) · `unit_client` "workspace toolbar" | 통과 |
| 2026-12-01 | `unit_ide` 23 케이스 · 1064 단언 (설정 화면 — ADR-0228 더함) | 통과 |
| 2026-12-01 | `unit_ide` 22 케이스 · 947 단언 (명령 팔레트 — ADR-0227 더함) | 통과 |
| 2026-11-30 | 실제 창 · GPU | 하지 않았다 |
