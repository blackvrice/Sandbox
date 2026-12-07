# ADR-0235. Studio ↔ SandboxIDE 연결 — 사용자 설정 폴더의 우편함 (원자적 파일), 첫 요청은 "파일 · 줄 열기" 하나, 없으면 IDE 를 분리해 띄운다 (IDE-P10-01)

- 상태: **Accepted** · 날짜: 2026-12-02
- 관련: [IPC_DESIGN](../ide/IPC_DESIGN.md) (초안 — 이 ADR 이 첫 판을 정한다), [ADR-0217](0217-sandbox-ide-separate-executable-shared-gui-libraries.md) (SandboxIDE),
  [ADR-0232](0232-ide-external-file-changes.md) (같은 파일을 둘이 열 때 — 디스크 해시), [ADR-0115](0115-studio-test-session-processes-net-sim.md) (spawnProcess)

## 맥락

IDE-P10-01 은 Todo 였다 — "IPC 계약 (ADR) · Studio ↔ IDE 파일 · 줄 열기". IPC_DESIGN 초안은 Named Pipe (Windows) · Unix Domain Socket
(Linux · macOS) + 길이 접두 JSON-RPC 쪽이었다. 그런데

- 지금 필요한 쓰임은 하나다 — Studio 의 스크립트 자리 (콘텐츠 패널의 캐럿) 를 IDE 에서 연다. 답이 필요 없는 한 방향 알림이다.
- 파이프 · 소켓은 OS 마다 구현이 둘이고 (Linux · macOS 확인은 리팩토링 뒤로 미뤘다), 받는 쪽이 따로 듣는 스레드나 비동기 입출력을 가져야 한다.
- IDE 는 이미 frame 마다 디스크를 살핀다 (바깥 변경 — ADR-0232). 같은 길로 폴더 하나를 살피는 비용은 작다.
- Studio 가 IDE 를 띄우면 Studio 가 끝나도 IDE 는 남아야 하는데, `spawnProcess` 는 자식을 Job 에 넣고 끝낼 때 같이 끝낸다 (테스트 세션용).

## 결정

1. **전송 = 우편함** (`editor/services/IdeLink` — SandboxEditorServices, Studio 와 IDE 가 같은 코드): `<사용자 설정 폴더>/ipc/`.
   - `ide-<id>.json` — 살아 있는 IDE 하나의 기록 `{"format": "sandbox.ipc.ide", "version": 1, "id", "project", "heartbeatMs"}`. id 는
     무작위 16 진수 (pid 는 Foundation 에 없다). 2 초마다 다시 쓰고 (heartbeat — 벽시계, 도구이지 시뮬레이션이 아니다), 6 초 넘게 그대로면
     죽은 것. 끝날 때 지운다. 1 분 넘은 기록 · 받은 편지함은 다음 IDE 가 열 때 치운다 (읽지 못하는 다른 판의 기록은 파일 시각으로).
   - `ide-<id>/` — 받은 편지함. 요청 하나 = 파일 하나, 이름 = 보낸 ms (16 자리) 차례. `writeFileAtomic` (.tmp → 이름 바꾸기) 이라 받는
     쪽은 `.json` 만 읽고, 읽은 것 (틀린 것도) 은 지운다. 한 번에 32 개까지.
2. **요청 = "파일 열기" 하나** — `{"format": "sandbox.ipc.request", "version": 1, "kind": "openFile", "project", "path" (프로젝트 기준
   '/'), "line", "column" (1 부터 · 0 = 없음), "from"}`. 다른 판 (VersionMismatch) · 다른 kind (Unsupported) 는 까닭을 출력에 남기고 버린다.
3. **보안** — 폴더는 사용자 계정의 것 (다른 사용자는 쓰지 못한다 — 파이프 · 소켓의 OS 권한과 같은 선이다). IDE 는 **지금 연 프로젝트**의
   요청만, **프로젝트 안 '/' 상대 경로** 만 (절대 · 드라이브 · `\` · `..` 거절), 있는 파일만 연다. 실행 · 저장 · 끝내기 같은 명령은 받지
   않는다 — 그런 요청을 더할 때 토큰 (IPC_DESIGN 3) 을 정한다 [계획].
4. **IDE** — 창 모드에서 `IdeWorkspace::useIdeLink(defaultIdeLinkDir())` (헤드리스 · `--no-link` 는 열지 않는다 — 시험이 사용자 폴더에
   쓰지 않게). frame 이 0.25 초마다 기록을 새로 쓰고 (프로젝트가 바뀌면 곧) 받은 요청을 처리한다: 그 파일을 열고 줄 · 칸으로 (`goToLine`),
   출력에 "SandboxStudio 의 요청으로 열었다: <경로>:<줄>". 명령줄 `--line` · `--column` (`--open` 과 함께) 도 더한다.
5. **Studio** — 명령 "IDE 에서 열기" (`studio.open-in-ide` — 메뉴 · 팔레트). 고른 스크립트 (GraphicsUI 콘텐츠 패널, 없으면 ImGui 콘텐츠
   창) 의 캐럿 자리를 `ideRequestForScript` (오버레이 id → 그 팩 폴더의 파일 → 프로젝트 기준 경로) 로 만들고 `openInIde`:
   그 프로젝트를 연 살아 있는 IDE 가 있으면 요청 (Sent), 없으면 실행 파일 옆 `SandboxIDE` 를 `--project … --open … --line …` 로 띄운다
   (Launched). 스크립트가 없으면 프로젝트만 (이미 열려 있으면 AlreadyOpen).
6. **분리 띄우기** — `proc::spawnDetached` (SandboxProcess): Windows 는 상속 핸들 없이 · `CREATE_BREAKAWAY_FROM_JOB` (막혀 있으면 그 Job
   안에서), POSIX 는 `POSIX_SPAWN_SETSID`. 기다리지도 끝내지도 않는다.
7. **이번에 하지 않는 것** — [계획]: IDE 창을 앞으로 (IWindow 에 없다 — Windows 는 포그라운드 제한도 있다), IDE → Studio 방향 (콘텐츠
   다시 읽기 · 실행 · 디버거), 바뀐 파일 · 빌드 상태 알림, 응답 (보낸 쪽은 결과를 모른다 — IDE 출력에만), 파이프 · 소켓 (응답 · 잦은
   메시지가 필요해지면), POSIX 의 끝난 자식 거두기.

## 결과

- 얻는 것: Studio 에서 고치던 스크립트 자리를 IDE 에서 곧 연다 (열린 IDE 는 0.25 초 안, 없으면 띄워서 그 줄). 플랫폼 코드 없이
  (파일 · 폴더만) 세 OS 에서 같은 길. 받는 쪽이 듣는 스레드를 갖지 않는다.
- 잃는 것: 지연 최대 0.25 초 (+ 파일 쓰기), IDE 마다 2 초에 작은 파일 쓰기 하나. 보낸 쪽은 성공 여부를 모른다.
- IDE-P10-01 Partial — 계약 · IDE 받기 · Studio 명령은 단위 시험, 두 프로그램을 실제 창으로 함께 띄운 확인은 [QA_CHECKLIST](../ide/QA_CHECKLIST.md).
- 시험:
  - `unit_editor` "ide link" 4 케이스: 요청 글 왕복 · 판 · 거절 · 띄울 인자 · 경로 견주기, 기록 · heartbeat · 살아 있음 · 치우기 (다른 판의
    새 기록은 남김) · 끝나면 지움, 보내기 · 받기 (차례 · .tmp · 틀린 파일 · 끝난 IDE), openInIde (띄우기 · 다른 프로젝트 · 보내기 ·
    이미 열림 · 실행 파일 없음).
  - `unit_editor` "script file": ideRequestForScript (프로젝트 기준 경로 · 줄 · 칸 · 프로젝트 밖 · 모르는 팩).
  - `unit_ide` "ide link": 받은 요청 → 그 줄 · 칸, 줄 없이, 다른 프로젝트 · 프로젝트 밖 경로 5 가지 · 없는 파일 · 틀린 파일 거절, 끝나면 기록 지움.
  - `unit_editor` "프로세스: 띄우고 놓기" (spawnDetached · 없는 실행 파일). CTest `ide_headless_open_line` · `ide_rejects_line_without_open`.
