# 프로그램 경계 — 책임 · 넣지 않는 것 · 지금 상태 (APP-A-02)

> 상태 표기: ✅ 구현 + 자동 시험, ◐ 일부 · 창 QA 남음, ❌ 없음, [계획] 태스크 있음. 근거는 칸의 ADR · 시험 · 파일. 2026-12-02 기준.

## 1. Genesyra Hub — ◐ (`GenesyraHub` — APP-E-01, ADR-0246. 계정 · 스토어는 서비스 없음 — E-02)

| 요청 기능 | 상태 | 비고 |
|-----------|------|------|
| 계정 로그인 · 관리, 게임 탐색 · 검색, 즐겨찾기 서버 동기, 다운로드 · 업데이트 | ❌ [계획] | 플랫폼 서비스 (계정 PS-12-2 · 카탈로그 PS-12-4 · 배포 PS-13-2) 가 없다 — Hub 의 "계정 · 스토어" 갈래는 영역마다 "플랫폼 서비스 없음" (가짜 목록 · 로그인 없음) |
| 게임 라이브러리 · 최근 플레이 | ✅ W | player.json 을 클라이언트와 같은 코드로 읽기만 (`apps::readRecentGames` — GenesyraAppServices). 플레이 = `GenesyraClient --play` 를 따로 · 없는 파일은 거절 (unit_hub · hub_headless_actions) |
| 프로그램 (Client · Studio · IDE · Server · CLI) 찾기 · 버전 · 실행 | ✅ W | Hub 옆의 실행 파일 (`apps::findPrograms`) · `--version-json` (판 · 형식 판 — 섞였으면 경고, ADR-0265) · 창이 있는 프로그램만 띄운다 (서버 · 명령줄은 이유) — genesyra version 과 같은 코드 |
| 개발 프로젝트 목록 · 만들기 · 가져오기 · 최근 | ◐ W | Studio 최근 (`readRecentProjects`) + IDE 최근 (`IdeSettings::loadReadOnly`) 을 폴더로 합친다 — 같은 코드로 읽기만. 만들기 = Studio 홈을 띄운다 (템플릿 · 예제는 Studio 의 것). 가져오기 · 하나의 목록 서비스는 APP-B-04 |
| Studio · IDE 실행 · 실행 옵션 | ✅ W | `GenesyraStudio --world <p>` · `GenesyraIDE --project <p>` — genesyra open 과 같은 인자 함수 (`apps::openInStudio` · `openInIde`). 그냥 폴더 (매니페스트 없음) 는 IDE 로만 |
| 띄운 서버 보기 · 멈추기 | ✅ W | genesyra 의 서버 기록 (`servers/`) · pid 로 살아 있음 · 멈춤 = 멈춤 파일 (genesyra server stop 과 같은 약속) |
| 설치 경로 · 저장 공간 · 플랫폼 설정 · 오프라인 모드 · 업데이트 복구 · 롤백 | ❌ [계획] | 설치 · 업데이트는 APP-F-03 (PS-20-1 서명 업데이트). Hub 자신의 설정 (테마 저장 · 창 크기) 도 아직 없다 (`--theme` 만) |
| **구조**: 런타임을 직접 실행하지 않는다 · 다른 프로그램을 품지 않는다 · 별도 프로세스 · Hub 가 끝나도 다른 것은 돈다 · Hub 없이도 각 프로그램 실행 | ✅ W (창 QA 남음) | `sbx_forbid_link(GenesyraHub` — Network · Editor · StudioGui · IdeGui · ClientApp), 서비스는 창 · 렌더 · GraphicsUI 금지. 띄우기 = `proc::spawnDetached` (Hub 종료와 무관). 실제 창에서 Hub 를 닫은 뒤 도는지는 수동 QA |

## 2. Genesyra Client — ◐ (실행 경로 ✅, 소스 · 링크 분리 ❌)

| 요청 | 상태 | 근거 · 비고 |
|------|------|-------------|
| 패키지 로딩 · 무결성 검증 | ✅ | `--play <.sbpkg>` · `--world <.sbpkg>` — 파일마다 SHA-256 · digest (ADR-0054), CTest player_mode · tech_alpha_e2e |
| 게임 실행 · 종료 · 렌더 · 게임 UI · 입력 · 오디오 | ✅ | Render (D3D12 · Vulkan · Metal), 게임 UI 런타임 (v0.7), 오디오 (v0.11 — 세 OS 소리 수동 QA 남음) |
| 멀티플레이 접속 · 재접속 · 접속 실패 처리 | ✅ / ◐ | `--connect`, NetworkSession 재접속 · 오류 화면 (Player). 보안 전송은 [계획] (PS-14-1) |
| 클라이언트 예측 · 보간 | ◐ | 보간 (InterpolationClock) ✅. 예측은 [계획] (v0.17) |
| 게임별 · 그래픽 · 성능 설정 | ◐ | client.json (vsync · 게임 UI 배율 · 로케일 · 키), 게임별 설정은 [계획] |
| **넣지 않는 것**: 에디터 · Scene · Component · Prefab 편집기 · Script IDE · 배포 관리 · 에셋 변환 · Studio 디버그 UI · 백엔드 관리 | ◐ | **실행 경로**: Player 모드 고정 · 제작 옵션 거절 (ADR-0242, CTest client_rejects_studio_options). **소스 · 링크**: 게임 런타임은 `GenesyraClientRuntime` 으로 나뉨 (제작 코드 링크 금지 — ADR-0248). ✅ 실행 파일도 게임 층 `GenesyraClientGame` 만 링크 (APP-C-02 — ADR-0262 · 0263, sbx_forbid_link) |
| 권위 서버 판정 · 싱글플레이 별도 모드 | ✅ | 싱글플레이도 같은 프로세스의 로컬 서버 (LocalServerHost) 에 명령으로 — 판정은 서버 (02 · 08) |
| 개발용 삼각형 · 테스트 Scene · 임시 통계 · 강제 시뮬레이션이 일반 실행에 안 보임 | ✅ | 진단 창 (시뮬레이션 · 통계 · 네트워크 · 스크립트 프로파일 · 접속자) 은 Studio 앱 (GenesyraStudioApp) 에만 있고 GenesyraClient 는 그것을 링크하지 않는다 (sbx_forbid_link · check_includes CLIENT_GAME). 인자 없는 실행 = Player 홈 (ADR-0242). 메뉴 배경은 고정 색 (ClientRenderer kMenuClear — 지우기 색 데모 없음). 시험: player_mode 가 홈 · --world · --play 의 끝 보고 "ImGui 창:" 에 개발 창이 없는지 본다 (APP-C-05). 실제 창 QA 는 수동 (MANUAL-QA) |

## 3. Genesyra Studio — ◐

| 요청 | 상태 | 근거 |
|------|------|------|
| 프로젝트 만들기 · 열기 · 탐색기 · 설정 | ✅ | Studio 홈 (M6-T1 · UI-2), ProjectExplorerPanel, ProjectService |
| 월드 · 엔티티 · 컴포넌트 · Sprite 배치 · Prefab · 에셋 브라우저 · 인스펙터 · 계층 · Undo / Redo · 끌어다 놓기 · 도킹 | ✅ | editor/ · editor/gui (UI-R2 ~ R3), 시험 unit_editor · unit_client |
| 2D 뷰포트 | ✅ | / **3D 뷰포트 ❌** (엔진이 2D) |
| 게임 UI 디자이너 | ✅ | GameUiDesignerPanel (v0.10 ST-06-4 — 창 QA 남음) |
| 창 분리 (독립 OS 창) | ❌ | 다중 OS 창 (UPSTREAM S-01) |
| 스크립트 연결 — 전체 IDE 를 품지 않는다, IDE 로 파일 · 위치 | ◐ | "IDE 에서 열기" (ADR-0235). Studio 콘텐츠 패널의 스크립트 편집은 사용자 결정 (2026-12-02) 으로 둔다 — 경량 편집 범위 정의는 APP-D-08 |
| 미리보기 · 로컬 서버 · Client + Server · 다중 Client · 원격 서버 | ◐ | 테스트 세션 (ST-06-9 — 서버 + 1 ~ 4 클라이언트 프로세스), 플레이 (같은 프로세스 로컬 서버). 원격 테스트 서버 접속은 `--connect` 로만 (APP-D-05) |
| 빌드 · 패키징 요청 · 게시 요청 · 테스트 · 프로파일 | ◐ | 빌드 (M6-T3 — BuildService), 프로파일 (스크립트 프로파일). 게시 [계획] (PS-13-1) |
| 에디터 상태 ↔ 게임 실행 상태 분리 (테스트가 원본을 고치지 않음) | ◐ | 테스트 플레이 · 리플레이는 따로 된 세션 — 원본 보호 시험은 APP-D-07 |

## 4. Genesyra IDE — ◐ ([ide/CURRENT_STATUS](../ide/CURRENT_STATUS.md))

| 요청 | 상태 |
|------|------|
| 탐색기 · 다중 파일 · 편집기 · 구문 색 · 완성 · 서명 · 정의 · 참조 · 검색 · 진단 · 서식 · 이름 바꾸기 · Git · 프로젝트 설정 | ✅ (IDE-P3 · P4 · P5 · P7 · P11, ADR-0218 ~ 0239) |
| Symbol Explorer | ❌ [계획] (APP-D-09) |
| Breakpoint · Step · 변수 · Call Stack · Debug Console | ◐ 기록 재생 디버거 (ADR-0223 — 같은 ScriptDebugService). **라이브** Client · Server 디버깅은 ❌ (APP-D-06 Debug Protocol) |
| 컴파일 · 빌드 · 스크립트 시험 | ✅ (F7 검사 · Ctrl+Shift+B 빌드 · F5 실행 — ADR-0222) |
| SDK API 문서 연동 | ◐ hover · 완성의 SDK 문서 (sandbox.d.ts) |
| **구조**: Hub · Client · Studio 없이 실행 · 런타임 전체를 품지 않음 · 언어 서비스는 라이브러리 | ✅ (GenesyraIDE 는 Network · Editor · StudioGui 링크 금지 — ADR-0217), 언어 서비스는 GenesyraScript |
| Studio · IDE 동시 접근 — 변경 감지 · 저장 충돌 방지 · 알림 · 동기화 | ◐ IDE 쪽 ✅ (ADR-0232), Studio 쪽 [계획] (APP-D-04) |

## 5. Genesyra Server — ◐

| 요청 | 상태 |
|------|------|
| Dedicated · 로컬 시험 서버 · 권위 시뮬레이션 · ECS · 서버 스크립트 · 틱 · 세션 · 동기화 · 로그 · 성능 · 정상 종료 · 관리자 명령 · 잘못된 패킷 · 자원 제한 | ✅ (08 · 03 · 24 — 서버 명령 · 속도 제한 · 예산 · CTest net_*) |
| 접속 · 인증 검증 | ◐ 역할 · 소유자 열쇠 (LAN). 계정 인증 · 보안 전송 [계획] (PS-12-2 · PS-14-1) |
| 게임방 · 세션 관리 | ◐ 한 프로세스 = 한 월드. 방 · 디렉터리 [계획] (PS-14-2) |
| **구조**: 헤드리스 · GraphicsUI · GraphicsSDK · GPU · 오디오 · 입력 · Client UI · Studio · IDE 를 링크하지 않음 | ✅ 링크 금지 규칙 (루트 CMake `sbx_forbid_link(GenesyraServer …)`) · 서버 · 도구 전용 구성이 GUI 스택 없이 구성 · 빌드 (APP-C-03, ADR-0244) |
| GPU 없는 Linux · Windows | ◐ Windows · CI Linux 헤드리스 ✅, 물리 서버 실기는 미검증 |
| 서버 패키지 (서버 코드 · 데이터만) · 클라이언트 패키지에 비밀 없음 | ❌ 지금 .sbpkg 하나에 다 (APP-C-04) |

## 6. Genesyra CLI — ✅ (`genesyra` · `sbx` — APP-E-03, ADR-0245)

| 요청 명령 | 지금 | 비고 |
|-----------|------|------|
| create · validate · build · package · test · install · update · doctor | ✅ `genesyra create · validate · package` = sbx new · check · build, 그 밖 (test · install · update · doctor · ui …) 은 sbx 이름 그대로 | 같은 구현 — 정적 라이브러리 GenesyraCliCore (sbx 실행 파일도 이것) |
| version | ✅ `genesyra version [--json]` — 이 판 + 옆 프로그램마다 `--version-json` (각자 알린 판 · 형식 판) · 섞인 설치의 형식 판 검사 (다르면 종료 1 — APP-F-02, ADR-0265) | — |
| open · run | ✅ `open <폴더> [--ide]` → GenesyraStudio --world · GenesyraIDE --project, `run` → GenesyraClient --world — 따로 띄운다 (sandbox 가 끝나도 돈다), `--dry-run` | 창 QA 는 수동 |
| server start · stop · list | ✅ 분리된 GenesyraServer — `--ready-file` (실제 포트 · 월드) 을 기다려 기록 `<사용자 설정>/servers/<이름>.json`, stop = `--stop-file` → 서버가 깨끗이 멈춘다 (접속자 알림) · pid 로 확인 | CTest genesyra_cli. 같은 이름 두 번 시작 거절 |
| publish | ✅ "플랫폼 서비스 없음" · 종료 코드 3 (가짜 성공 금지) | 서비스는 PS-13-1 |
| CI · 헤드리스 · 외부 IDE | ✅ | 네트워크 · 창 · 렌더 · GUI 를 링크하지 않는다 (`sbx_forbid_link(sandbox · GenesyraCliCore · sbx …)`) — 서버 전용 구성에도 있다 |
