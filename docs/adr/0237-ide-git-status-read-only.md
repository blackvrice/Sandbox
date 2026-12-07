# ADR-0237. SandboxIDE Git 상태 — 읽기만 (porcelain v2 · 다른 스레드), 변경 패널 · 탐색기 표시 · 상태 표시줄 (IDE-P11-01)

- 상태: **Accepted** · 날짜: 2026-12-02
- 관련: [ADR-0217](0217-sandbox-ide-separate-executable-shared-gui-libraries.md) (IDE 서비스는 플랫폼을 모른다), [ADR-0232](0232-ide-external-file-changes.md)
  (창 포커스 · 바깥 변경), [ADR-0084](0084-release-feed-https-via-system-curl.md) (runProcess), [docs/ide](../ide/README.md)

## 맥락

IDE-P11-01 은 Todo 였다 — "Git · 터미널". 게임 프로젝트는 대개 Git 저장소이고, 무엇을 고쳤는지 · 어느 가지인지를 IDE 안에서 보고 싶다.
IDE 서비스 (SandboxIdeServices) 는 플랫폼 · 프로세스를 모른다. git 을 띄우는 것은 앱 (apps/ide — SandboxProcess) 이 할 수 있다.
터미널 (가상 콘솔 · PTY) 은 OS 마다 다른 큰 일이다.

## 결정

1. **읽기만** — 가지 · upstream · 앞뒤 수 · 바뀐 파일 (고침 · 더함 · 지움 · 이름 바꿈 · 베낌 · 종류 바뀜 · 추적 안 함 · 충돌) 과 stage 여부.
   stage · commit · 되돌리기 · diff · 가지 바꾸기는 하지 않는다 (글을 바꾸는 명령 — 확인 화면과 함께 [계획]).
2. **`ide/services/IdeGit`** — 두 명령: `git -C <프로젝트> rev-parse --show-prefix` (저장소 뿌리 → 프로젝트 — 실패면 저장소가 아니다),
   `git -C <프로젝트> status --porcelain=v2 --branch -z --untracked-files=all -- .`. porcelain 경로 (저장소 뿌리 기준) 에서 prefix 를 떼어
   프로젝트 기준으로 (밖이면 버린다 — 하위 폴더 프로젝트). runProcess 가 stderr 를 합치므로 알아보지 못하는 기록 · 앞에 붙은 경고 줄은
   건너뛴다. 띄우기는 앱이 넘긴 `IdeGitRun` (서비스는 플랫폼을 모른다).
3. **언제 · 어디서** — 프로젝트를 열 때 · 저장 뒤 · 파일 조작 뒤 · 프로젝트 새로 고침 · 창 포커스 (다른 앱에서 커밋 · 가지 바꾸기) · 보기 ›
   Git 상태 새로 고침 · 변경 (Git). `std::async` 로 **다른 스레드**에서 (git 두 번 — 큰 저장소는 수백 ms, 창이 멈추지 않게). 읽는 중에 또
   부르면 끝난 뒤 한 번 더. frame 이 끝난 것을 가져와 적용하고, 그사이 프로젝트를 바꿨으면 버린다. 실행 함수 · 경로는 값으로 넘긴다 (작업
   공간을 건드리지 않는다).
4. **보이기**
   - **변경 패널** (아래 탭 묶음 — 출력 · 문제 · 찾기 결과 · 디버거 옆): 머리글 "main → origin/main (↑1 ↓0) — 바뀐 파일 3", 줄 "M  경로"
     · 이름 (고침 · 추적 안 함 …, stage · 일부 stage, 이름 바꿈의 앞 이름). 누르면 그 파일 (지운 파일 빼고).
   - **탐색기**: 바뀐 파일 줄의 오른쪽 글에 글자 ("M · SandboxScript"), 충돌은 붉게, 나머지 바뀐 파일은 강조 색.
   - **상태 표시줄**: "main ↑1 ↓0 · 변경 3".
   - 저장소가 아니면 "Git 저장소가 아니다", git 이 없으면 "git 을 찾을 수 없다 (PATH)" (출력에도 한 번).
5. **배치 판 3** — 패널이 늘어 저장한 배치 (판 2) 는 기본 배치로 돌아간다 (출력에 알림 — 디버거 패널 때와 같은 규칙).
6. **창 모드만** — 헤드리스 (CI · CTest 의 SandboxIDE) 는 git 을 띄우지 않는다.
7. **터미널은 하지 않는다** — [계획] (ConPTY · forkpty, 그리기 · 입력). IDE-P11-01 은 Partial.

## 결과

- 얻는 것: IDE 안에서 바뀐 파일 · 가지를 본다 (저장하면 곧 · 다른 앱에서 돌아오면 곧). 창은 멈추지 않는다.
- 잃는 것: 새로 고칠 때마다 git 프로세스 둘. 파일 감시는 없다 — 바깥 편집은 창 포커스 · 새로 고침 때.
- 시험:
  - `unit_ide` "ide git: porcelain v2 읽기" — 가지 · 앞뒤 · 일곱 갈래 · 공백 경로 · 저장소 밖 · 무시 · 경고 줄 · 뿌리 프로젝트 · 떨어진 HEAD ·
    인자 · 저장소 아님 · git 없음 · 두 명령 (가짜 실행 함수).
  - `unit_ide` "ide git: 변경 패널 …" — 다른 스레드 (가짜 실행 함수, 부른 수) · 열 때 · 저장 뒤 · 탐색기 글자 · 머리글 · 줄 · 누르면 그 파일 ·
    메뉴 · 닫으면 비움.
  - `unit_ide` "ide git: 진짜 git" — 임시 저장소 (init · commit · 고침 · 추적 안 함) · 하위 폴더 프로젝트 · 저장소 밖 (git 이 없으면 건너뛴다).
