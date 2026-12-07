# ADR-0239. SandboxIDE Git 쓰기 (스테이지 · 스테이지 취소 · 커밋) · 터미널 (한 줄 명령 — 대화형 아님) (IDE-P11-01)

- 상태: **Accepted** · 날짜: 2026-12-02
- 관련: [ADR-0237](0237-ide-git-status-read-only.md) (Git 상태 읽기), [ADR-0222](0222-ide-check-build-run.md) (F5 실행 — IdeRunner · 로그 꼬리),
  [docs/ide](../ide/README.md)

## 맥락

IDE-P11-01 은 Partial 이었다 — Git 상태 읽기만 (ADR-0237). 남은 것: 고친 것을 커밋하기 (지금은 다른 터미널로), 터미널.
진짜 터미널 (가상 콘솔 · PTY — Windows ConPTY · POSIX forkpty, 색 · 커서 · 입력) 은 OS 마다 다른 큰 일이다. IDE 에는 이미 프로세스를 띄우고 로그
파일 꼬리를 읽는 IdeRunner (F5 게임 · 테스트 세션 — ADR-0222) 가 있다.

## 결정

1. **Git 쓰기 — 작업 폴더의 글을 바꾸지 않는 것만**: 스테이지 (`git add -- <경로…>`), 스테이지 취소 (`git restore --staged -- <경로…>`),
   커밋 (`git commit -m <메시지>`). 되돌리기 (`restore`) · diff · 가지 바꾸기 · push 는 [계획] (글 · 원격을 바꾼다 — 확인 화면과 함께).
   - 인자는 `ide/services/IdeGit` (`-C <프로젝트>` — pathspec 은 프로젝트 기준, `--` 뒤라 옵션으로 읽히지 않는다).
   - 다른 스레드에서 하나씩 (돌고 있으면 거절), 끝나면 출력에 "Git 커밋: 됐다 — [main abc1234] …" · 실패 까닭, 그리고 상태를 다시 읽는다.
   - 어디서: 변경 패널의 맥락 메뉴 (그 줄 스테이지 · 스테이지 취소 · 모두 스테이지 · 커밋…), 새 **Git 메뉴** (변경 · 새로 고침 · 모두 스테이지 · 커밋… —
     스테이지한 것이 있을 때만 · 터미널). 커밋 메시지는 변경 패널의 글 칸.
2. **터미널 — 한 줄 명령**: 새 **터미널 패널** (아래 탭 묶음). Ctrl+` · Git › 터미널: 명령 실행… · 패널에서 Enter = 명령 칸. 프로젝트 폴더에서 셸로:
   Windows `powershell.exe -NoLogo -NoProfile -NonInteractive -Command <명령>` (출력 UTF-8 — 앞에 `$OutputEncoding = [Console]::OutputEncoding =
   UTF8`), 그 밖 `/bin/sh -c <명령>` (`ideShellArgs`).
   - cmd.exe 가 아니라 PowerShell 인 까닭 — 띄우는 쪽 (spawnProcess) 이 인자를 CommandLineToArgvW 규칙 (`\"`) 으로 감싸는데 cmd.exe 는 그것을 모른다
     (`git commit -m "메시지"` 가 깨진다). PowerShell 은 그 규칙대로 읽는다.
   - 작업 폴더는 `TestLaunch::cwd` (새 칸 — 런처가 SpawnOptions 로 넘긴다).
   - 두 번째 IdeRunner (게임 실행과 따로) — 출력은 로그 파일 꼬리 (끝난 줄), 끝나면 "터미널 끝남 (종료 코드 n)", 터미널: 중지 = 강제로 끝낸다,
     돌고 있으면 다음 명령 거절. 2,000 줄까지 남긴다. 명령이 끝나면 Git 상태를 다시 읽는다.
   - **표준 입력이 없다** — 대화형 프로그램 (편집기 · 비밀번호 묻기 · REPL) 은 바로 끝나거나 멈춘다 (중지). 진짜 터미널 (PTY · 색 · 커서) 은 [계획].
3. **배치 판 4** — 터미널 패널.

## 결과

- 얻는 것: IDE 안에서 바뀐 파일을 스테이지 · 커밋하고, 빌드 스크립트 · git log · sbx 명령 같은 한 줄 명령을 돌려 본다.
- 잃는 것: 대화형 프로그램은 안 된다. 출력은 끝난 줄만 (줄바꿈 없는 마지막 조각은 보이지 않는다). 명령마다 PowerShell 시작 (Windows — 수백 ms).
- IDE-P11-01 Done (Git 상태 · 쓰기 · 한 줄 터미널). [계획]: PTY 터미널, 되돌리기 · diff · 가지 · push.
- 시험:
  - `unit_ide` "ide git write": 인자 (따옴표 메시지 · '-' 로 시작하는 경로) · 스테이지 → 다시 읽기 (상태 스테이지) · 앞 일이 돌면 거절 · 커밋 출력 · 스테이지 취소 ·
    저장소가 아니면 거절 · Git 메뉴 켜짐 (커밋은 스테이지한 것이 있을 때).
  - `unit_ide` "ide terminal" (가짜 런처): 인자 · 작업 폴더 · 출력 줄 · 돌면 거절 · 끝 · 중지 · Ctrl+` → 명령 칸 → Enter.
  - `unit_ide` "ide terminal: 진짜 셸" — PowerShell (Windows) · sh: 프로젝트 폴더의 한글 파일 이름 · 한글 출력 (UTF-8) · 종료 코드 3.
