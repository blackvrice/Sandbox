# GenesyraIDE 로드맵 (IDE-P0 ~ P15)

세부 작업 · 상태는 [TASK_REGISTRY](TASK_REGISTRY.md), 지금 상태는 [CURRENT_STATUS](CURRENT_STATUS.md).

| 단계 | 내용 | 상태 (2026-11-30) |
|------|------|-------------------|
| IDE-P0 | 구조 분석 · 의존성 조사 · 문서 | ✅ |
| IDE-P1 | 공통 라이브러리 분리 (GenesyraGuiKit · GenesyraAppShell · GenesyraIdeServices · 경계 · 스크립트 작업 공간) | ✅ |
| IDE-P2 | GenesyraIDE 독립 실행 파일 | 5/7 (직접 렌더 Blocked · 실제 창 확인 Todo) |
| IDE-P3 | 기본 셸 · 도킹 (메뉴 · 상태 표시줄 · 테마 · 단축키) | 9/12 (시작 화면 · 설정 — ADR-0221, 명령 팔레트 — ADR-0227, 설정 화면 — ADR-0228, 툴바 — ADR-0229) |
| IDE-P4 | 프로젝트 · 파일 관리 | ✅ 9/9 (파일 조작 · 맥락 메뉴 · 끌어다 놓기 · 검색 · 바꾸기 · 끝내기 확인 · 복구 · 최근 파일 · 바깥 변경 — ADR-0220 · 0224 · 0226 · 0225 · 0230 · 0232) |
| IDE-P5 | 기존 코드 편집기 이전 | 3/4 + Partial 1 (문서마다 편집 상태 — ADR-0231 · 줄 옮기기 · 줄 주석 · 자동 닫기 — ADR-0233 · 여러 커서 — ADR-0238. 분할 편집 남음) |
| IDE-P6 | GraphicsUI 공통 코드 편집기 (CodeEditorModel · TextDocument) 통합 | ✅ 1/1 (비교 · Genesyra 컨트롤을 둠 · 구문 강조 어댑터 — ADR-0236) |
| IDE-P7 | LanguageService (진단 · 완성 · 탐색) · Formatter | ✅ 3/3 (진단 — ADR-0218, 완성 · 탐색 — ADR-0219, 서식 맞추기 — ADR-0234) |
| IDE-P8 | 빌드 · 실행 관리 | 1/2 (+ Partial 1 — ADR-0222) |
| IDE-P9 | 디버거 · 프로파일러 | 1/1 (리플레이 디버거 — ADR-0223. 프로파일러는 태스크 없음 [계획]) |
| IDE-P10 | Studio 연동 · IPC | Partial 1 (Studio → IDE 파일 · 줄 열기 — ADR-0235, 실제 두 창 QA 남음) |
| IDE-P11 | Git · 터미널 | ✅ 1/1 (Git 상태 — ADR-0237 · 스테이지 · 커밋 · 한 줄 터미널 — ADR-0239) |
| IDE-P12 | 크로스 플랫폼 · 성능 | 시작 전 |
| IDE-P13 | GenesyraStudio 독립 실행 파일 | ✅ 1/1 (GenesyraStudio — ADR-0241) |
| IDE-P14 | GenesyraClient 제작 기능 제거 | ✅ 1/1 (게임 전용 — ADR-0242) |
| IDE-P15 | 통합 QA · 배포 | Partial 1 (배포 묶음 — ADR-0240, 통합 QA 남음) |

## GraphicsUI 리팩토링과 같이 가는 법

1. GraphicsUI 리팩토링 (UI-R0 ~ R10) 을 멈추지 않는다. IDE 는 그 결과를 쓴다.
   - 공용 컨트롤 · 메뉴 바 · 도킹: UI-R2 · R5.
   - 렌더: UI-R1-10.
2. 같은 일은 한 번만 만든다. TASK_REGISTRY 의 UI-R 열이 연결을 적는다.
3. IDE 는 과도기 렌더 경로를 Studio 와 같이 쓴다. 직접 렌더 (GUI-UP-01) 가 풀리면 둘 다 그 경로로 바꾼다.
4. 클라이언트 안의 스크립트 IDE 는 IDE-P7 · P9 의 기능 동등을 확인할 때까지 남긴다 (IDE-P14).

## 다음 순서

1. ✅ IDE-P1-05 · P7-01 — 진단 (ADR-0218).
2. ✅ IDE-P7-02 — 완성 · hover · 서명 · 정의로 · 참조 · 이름 바꾸기 · 빠른 수정 (ADR-0219 — 공용 ScriptCodeAssist).
3. ✅ IDE-P4-05 · P4-06 (맥락 메뉴) — 탐색기 파일 조작 (ADR-0220). 끌어다 놓기는 남음.
4. ✅ IDE-P3-07 · P3-08 — 시작 화면 (최근 · 새 프로젝트) · 레이아웃 저장 (ADR-0221). OS 폴더 대화 상자는 IDE-UP-02.
5. ✅ IDE-P8 — 검사 · 빌드 · 실행 (ADR-0222). 실행 구성 편집은 남음.
6. ✅ IDE-P9-01 — 디버거 (ADR-0223 — Studio 패널을 GenesyraGuiKit 으로).
7. ✅ Partial 정리 — IDE-P4-06 끌어다 놓기 · P8-02 실행 구성 (ADR-0224). P8-02 는 진짜 프로세스 QA 만 남음.
8. ✅ IDE-P4-08 — 끝내기 전 확인 · 작업 복구 (ADR-0225).
9. ✅ IDE-P4-07 — 프로젝트 안 검색 · 바꾸기 (ADR-0226).
10. ✅ IDE-P3-09 — 명령 팔레트 (ADR-0227).
11. ✅ IDE-P3-10 — 설정 화면 (ADR-0228 — SettingsForm, 같은 떠 있는 창).
12. ✅ IDE-P3-06 — 툴바 (ADR-0229 — Studio GraphicsUI 작업 공간도 같은 띠).
13. ✅ IDE-P4-09 — 최근 파일 · 파일로 가기 (Ctrl+P) · 다시 열면 그 탭 (ADR-0230).
14. ✅ IDE-P5-03 — 문서마다 되돌리기 기록 · 캐럿 · 스크롤 · 접기, 바깥 변경은 한 되돌리기 단계 (ADR-0231).
15. ✅ IDE-P4-04 — 바깥 변경 살피기 · 곧 다시 읽기 · 고친 문서는 고르기 (ADR-0232). IDE-P4 끝.
16. ✅ IDE-P5-04 (일부) — 줄 옮기기 · 한 벌 더 · 줄 주석 · 괄호 · 따옴표 자동 닫기 (ADR-0233). 다중 커서 · 분할 편집은 IDE-P6.
17. ✅ IDE-P7-03 — GenesyraScript 서식 맞추기 (ADR-0234). IDE-P7 끝.
18. ✅ IDE-P10-01 (일부) — Studio → IDE 파일 · 줄 열기 (ADR-0235 — 우편함 · spawnDetached). 실제 두 창 QA 남음.
19. ✅ IDE-P6-01 — CodeEditorModel 비교 · GXML · GCSS 구문 강조 어댑터 (ADR-0236). Genesyra 편집 컨트롤을 둔다.
20. ✅ IDE-P11-01 (일부) — Git 상태 읽기: 변경 패널 · 탐색기 글자 · 상태 표시줄 (ADR-0237). 터미널 · stage · commit 은 남음.
21. ✅ IDE-P5-04 (더) — 여러 커서 (ADR-0238). 분할 편집만 남음.
22. ✅ IDE-P11-01 — Git 쓰기 · 터미널 (ADR-0239). IDE-P11 끝.
23. ✅ IDE-P15-01 (일부) — 배포 묶음에 GenesyraIDE (ADR-0240). 통합 QA 남음.
24. ✅ IDE-P13-01 — GenesyraStudio 독립 실행 파일 (ADR-0241).
25. ✅ IDE-P14-01 — GenesyraClient 는 게임 (ADR-0242). 남은 IDE 태스크는 실제 창 QA · GraphicsUI 선행 (GUI-UP-01 · S-01 · IDE-UP-02) · Linux · macOS (IDE-P12 — 리팩토링 뒤).
26. [계획] Studio 콘텐츠 패널이 ScriptCodeAssist 를 쓰게 · Studio GraphicsUI 작업 공간의 명령 팔레트 (ADR-0227 결정 4) · 설정 화면 (ADR-0228 결정 5) (ADR-0219 결정 3 — 같은 동작을 한 벌로).
