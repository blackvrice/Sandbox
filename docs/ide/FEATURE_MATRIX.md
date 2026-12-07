# GenesyraIDE 기능 표

| 기능 | GenesyraIDE | 클라이언트 안 Studio (콘텐츠 패널) | 비고 |
|------|-----------|------------------------------------|------|
| 혼자 실행 (월드 · 서버 없이) | ✅ | — | ADR-0217 |
| 프로젝트 / 폴더 열기 · 최근 · 새 프로젝트 | ✅ (시작 화면 · 파일 메뉴 · `--project` — ADR-0221) | ✅ (홈) | IDE 는 경로를 적는다 (OS 대화 상자 — IDE-UP-02). 최근 목록은 따로 (ide.json · studio.json) |
| 파일 트리 | ✅ | ✅ (Project Explorer — ImGui) | |
| 새 파일 · 새 폴더 · 이름 바꾸기 · 옮기기 · 복제 · 휴지통 · 맥락 메뉴 | ✅ (ADR-0220 — GraphicsUI OverlayManager) | ✅ (ImGui — 새 파일은 스크립트만) | 같은 ProjectFiles 규칙 |
| 탐색기 끌어다 놓기 | ✅ (GraphicsUI DragDropManager — ADR-0224) | ✅ (ImGui) | |
| 여러 문서 탭 | ✅ | 한 문서 + drafts | |
| 최근 파일 · 파일로 가기 · 다시 열면 그 탭 | ✅ (ADR-0230 — 파일 › 최근 파일 · Ctrl+P · ide.json 의 프로젝트 항목) | ❌ | 다시 실행했을 때의 캐럿 · 스크롤은 [계획] |
| 문서마다 되돌리기 · 캐럿 · 스크롤 · 접기 | ✅ (ADR-0231 — 탭을 오가도 그대로, 바깥 변경은 한 되돌리기 단계) | 문서 하나 | 찾기 줄은 편집기 하나의 것 |
| 구문 색 (GenesyraScript · JSON) · 접기 · 찾기 · 바꾸기 · 되돌리기 · IME | ✅ | ✅ | 같은 컨트롤 (GenesyraGuiKit) |
| 원자적 저장 · 바깥 변경 거절 · JSON 검사 | ✅ | ✅ | 같은 DocumentService |
| 바깥 변경 살피기 · 다시 읽기 · 고르기 | ✅ (ADR-0232 — 1 초 · 창 포커스, 고치지 않은 문서는 곧 다시 읽기) | ❌ (저장 때 거절만) | diff 보기는 [계획] |
| 줄 옮기기 · 한 벌 더 · 줄 주석 · 괄호 · 따옴표 자동 닫기 | ✅ (ADR-0233 — Alt+↑↓ · Shift+Alt+↑↓ · Ctrl+/, 설정 autoClose) | ✅ (같은 CodeEditor — 콘텐츠 패널, 설정 칸은 [계획]) | 다중 커서 · 분할 편집 · 블록 주석은 [계획] |
| 스크립트 서식 맞추기 | ✅ (ADR-0234 — Shift+Alt+F, 배치를 지키는 포매터) | ❌ | 줄 나누기 · 저장할 때 맞추기 · Studio · `sbx fmt` 는 [계획] |
| Studio → IDE 파일 · 줄 열기 | ✅ 받기 (ADR-0235 — 우편함, 지금 프로젝트 안만) | ✅ 명령 "IDE 에서 열기" (보내기 · 없으면 띄우기) | 창 앞으로 · IDE → Studio 는 [계획] |
| GXML · GCSS 구문 색 | ✅ (ADR-0236 — GraphicsUI 강조기 어댑터) | ❌ | C++ · Studio 의 GXML 편집은 [계획] |
| Git 상태 (가지 · 바뀐 파일) | ✅ (ADR-0237 — 변경 패널 · 탐색기 글자 · 상태 표시줄, 읽기만) | ❌ | stage · commit · diff · 터미널은 [계획] |
| 여러 커서 | ✅ (ADR-0238 — Alt+누르기 · Ctrl+Alt+↑↓ · Ctrl+D · Ctrl+Shift+L) | ✅ (같은 CodeEditor — 콘텐츠 패널) | 분할 편집 · 커서마다 이어 치기 합치기는 [계획] |
| Git 스테이지 · 커밋 · 터미널 | ✅ (ADR-0239 — 한 줄 명령, 대화형 아님) | ❌ | PTY · 되돌리기 · diff · push 는 [계획] |
| 배포 묶음 | ✅ (ADR-0240 — GenesyraIDE 포함) | ✅ (GenesyraClient) | 설치 프로그램은 [계획] |
| 실행 파일 | GenesyraIDE | GenesyraStudio (ADR-0241 — 제작) · GenesyraClient (ADR-0242 — 게임만) | 제작 코드를 링크하지 않는 작은 클라이언트는 [계획] |
| 끝내기 전 확인 · 비정상 종료 뒤 복구 | ✅ (ADR-0225 — 문서) | ✅ (월드 · 문서) | 같은 AutosaveService — 복구본 폴더는 따로 |
| 실시간 진단 · 밑줄 · 문제 목록 | ✅ (월드 없이 — ADR-0218) | ✅ (월드가 있을 때) | 같은 analyzeScript |
| 완성 · hover · 서명 · 정의로 · 참조 · 이름 바꾸기 · 빠른 수정 | ✅ (월드 없이 — ADR-0219) | ✅ (월드가 있을 때) | 같은 키 · 같은 언어 서비스. IDE 의 다른 파일 이름 바꾸기 = 고친 채 연 문서, Studio = drafts |
| 여러 파일 찾기 · 바꾸기 | ✅ (프로젝트의 모든 글 파일 — ADR-0226) | 찾기만 (스크립트 작업 공간 — ADR-0213) | IDE 바꾸기 = 고친 채 연다 |
| Formatter | ❌ | ❌ | 없다 — IDE-P7-03 |
| 검사 · 빌드 (패키지) · 오류에서 소스로 | ✅ (ADR-0222 — 같은 BuildService) | ✅ | IDE 는 스크립트 줄:칸으로 간다 |
| 게임 실행 · 테스트 세션 · 중지 · 로그 · 구성 (클라이언트 수 · 흉내) | ✅ (자식 프로세스 — ADR-0222 · 0224) | ✅ (테스트 세션) | IDE 의 진짜 프로세스 실행은 QA |
| 디버거 (기록 재생 · 중단점 · 단계 · 감시) | ✅ (ADR-0223 — 같은 패널 · 서비스) | ✅ | IDE 는 F9 · 편집기 줄 번호 칸 |
| 메뉴 바 · 상태 표시줄 · 테마 3 종 · 도킹 | ✅ | ✅ | |
| 레이아웃 · 테마 저장 | ✅ (ide.json — ADR-0221) | ✅ (studio.json · layouts) | |
| 명령 팔레트 | ✅ (GraphicsUI 떠 있는 창 — ADR-0227) | ✅ (ImGui) · GraphicsUI 작업 공간은 [계획] | 같은 CommandService 검색 |
| 설정 화면 | ✅ (SettingsForm — PropertyGridModel · 떠 있는 창, ADR-0228) | ✅ (ImGui 설정 창) · GraphicsUI 작업 공간은 [계획] | 설정은 따로 (ide.json · studio.json) |
| 툴바 | ✅ (ADR-0229 — 같은 Toolbar 띠) | ✅ (ImGui) · GraphicsUI 작업 공간 ✅ (ADR-0229 — 툴의 눌린 모양 · 모드 배지는 [계획]) | 메뉴 · 팔레트와 같은 명령 · 켜짐 |
| 독립 창 · 다중 모니터 | Blocked (S-01) | Blocked | |

## 파일 형식 — 지금 IDE 가 하는 일 (`ideSupport`)

| 형식 | 편집 | 구문 색 | 저장 전 검사 | 의미 분석 |
|------|------|---------|--------------|-----------|
| GenesyraScript `.ts` | ✅ | ✅ | — | 진단 ✅ (팩 scripts/ — ADR-0218) · 완성 · hover · 정의로 · 참조 · 이름 바꾸기 · 빠른 수정 ✅ (ADR-0219) |
| JSON | ✅ | ✅ | ✅ (JSON 으로 읽혀야) | ❌ |
| YAML · Markdown · GXML · GCSS · 텍스트 | ✅ | ❌ | ❌ | ❌ |
| 이진 (png · wav · ttf · sbpkg …) | 열지 않는다 | — | — | — |
