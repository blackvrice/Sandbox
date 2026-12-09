# 프로그램 간 통신 (APP-A-01 · D-03 · D-06 · E-01)

> 다른 프로그램의 메모리 · UI 객체에 직접 닿지 않는다 — 아래 통로만. 2026-12-02 기준.

## 1. 통로 — 지금 · 목표

| 통로 | 쓰임 | 지금 | 근거 |
|------|------|------|------|
| 명령줄 인자 | 실행 · 열 프로젝트 · 파일 · 줄 · 접속 · 테스트 세션 | ✅ Client (`--play` `--world` `--connect`), Studio (같은 인자 + 제작 옵션), IDE (`--project --open --line --column`), Server (`--world --port --ticks`), sbx | 15-BUILD 7 장 · ADR-0241 · 0242 · 0235 |
| 자식 프로세스 (기다림 · 로그 파일) | Studio · IDE 테스트 세션 · F5 (서버 + 클라이언트) | ✅ `proc::spawnProcess` (Windows Job — 부모와 같이 끝) | ADR-0115 · 0222 |
| 분리 프로세스 (놓기) | Studio → IDE 띄우기, sandbox → Studio · IDE · Client · Server, (Hub → 모든 프로그램) | ✅ `proc::spawnDetached` (Windows: Job 밖 · 콘솔 창 없음) · `proc::processAlive` | ADR-0235 · 0245 |
| 준비 · 멈춤 파일 | genesyra server start · stop ↔ 분리된 GenesyraServer | ✅ `--ready-file` (듣기 시작 — 실제 포트 · 월드, 원자적) · `--stop-file` (생기면 Ctrl+C 처럼 멈추고 지운다 — 창 없는 프로세스엔 신호를 못 보낸다), 기록 `<사용자 설정>/servers/` | ADR-0245 |
| 로컬 우편함 IPC | Studio → IDE 파일 · 줄 열기 | ✅ 사용자 설정 폴더의 ipc/ (IDE 기록 · heartbeat · 받은 편지함 · 원자적 파일) | ADR-0235 — `editor/services/IdeLink` |
| 게임 네트워크 프로토콜 | Client ↔ Server | ✅ ENet · 프로토콜 22 · 차분 스냅숏 · 명령 | 08 · `network/protocol` |
| Debug Protocol | IDE ↔ Client · Server (중단점 · 단계 · 변수) | ❌ 지금은 기록 재생 (리플레이를 IDE 안 VM 으로 다시) | APP-D-06 |
| HTTP · WebSocket | 플랫폼 서비스 · 릴리스 피드 | ◐ 릴리스 피드만 (시스템 curl — ADR-0084). 서비스 API [계획] | PLATFORM_SERVICES |
| 파일 공유 (프로젝트 폴더) | Studio · IDE 동시 편집 | ◐ DocumentService 디스크 해시 · IDE 바깥 변경 살피기 (ADR-0232) | APP-D-04 |

## 2. 공통 식별자 · 버전 (목표 — [VERSION_COMPATIBILITY](VERSION_COMPATIBILITY.md))

| 이름 | 지금 | 어디 |
|------|------|------|
| Project ID | `sandbox.project.json` 의 gameId (`studio.mygame`) | core/project |
| Game ID · Package Version | 같은 gameId · version, 패키지 digest | core/package |
| Session ID | 테스트 세션 포트 · 로그 폴더 (`sbx-test-<port>`), 네트워크 clientId | TestService · network |
| Runtime · SDK · Protocol Version | 엔진 판 (VERSION), kSimVersion 4, 프로토콜 22, 바이트코드 16, Host API 1, IdeLink 1 | 각 헤더 |
| 실행 옵션 | 명령줄 | — |
| 프로세스 끝 감지 | 자식: ChildProcess::poll, 우편함: heartbeat 6 초 | TestService · IdeLink |

## 3. 보안 (로컬)

- 우편함 폴더는 사용자 계정의 것 — 다른 사용자는 쓰지 못한다. IDE 는 **지금 연 프로젝트 안의 있는 파일 열기**만 받는다 (실행 · 저장 명령은 받지 않는다).
- 위험 명령 (실행 · 저장 · 빌드 · 디버그 연결) 을 받게 되면 토큰 (시작한 쪽이 0600 파일로 — IPC_DESIGN 3) 을 정한다 [계획] (APP-D-06 과 함께).
- 명령줄은 셸을 거치지 않는다 (CreateProcessW / posix_spawn — 인자 그대로).
