# ADR-0222. SandboxIDE 검사 · 빌드 · 실행 — BuildService · 자식 프로세스 (IDE-P8)

- 상태: **Accepted** · 날짜: 2026-11-30
- 관련: [ADR-0112](0112-studio-build-service-worker-run-command.md) (Studio BuildService — sbx check · sbx build 와 같은 길), [ADR-0115](0115-studio-test-session-processes-net-sim.md) (Studio 테스트 세션 ·
  IProcessLauncher), [ADR-0217](0217-sandbox-ide-separate-executable-shared-gui-libraries.md), [docs/ide](../ide/README.md)

## 맥락

SandboxIDE 의 "빌드" 메뉴는 [계획] 항목뿐이었다. 프로젝트를 검사하거나 패키지를 만들려면 sbx · SandboxClient (Studio) 로 가야 했다.
IDE 는 게임 월드 · 서버를 띄우지 않는다 (ADR-0217). 그러니 실행은 다른 프로세스여야 한다.

## 결정

1. **검사 · 빌드 = Studio 의 BuildService 그대로** (sbx check · sbx build 와 같은 validateProject · buildPackage).
   - IdeBuild (ide/services) 가 엔진 컴포넌트 카탈로그와 함께 갖는다. 엔진 에셋 루트는 앱이 준다 (sbx check 와 같은 U8 검사).
   - 검사는 그 자리에서 (UI 스레드). 빌드는 BuildService 의 일꾼 스레드에서 돌고, frame 이 poll 로 보고를 받는다.
   - 디스크의 프로젝트를 쓴다. 저장하지 않은 문서가 있으면 출력에 알린다 (자동 저장하지 않는다).
2. **문제 패널** — 검사 문제마다 한 줄 ("<파일>:<자리>: 오류 <규칙> — …", 보조 글 "검사").
   - BuildReport 에 자리가 있는 문제 (`BuildIssue` — 파일 · pointer · 규칙 · 글 · 고치는 법) 를 더했다. 글 목록 (errors · warnings) 은 그대로 —
     Studio 화면은 바뀌지 않는다.
   - 누르면 그 파일을 연다. 스크립트 문제 ("줄:칸") 면 그 자리로 간다 (칸은 글자 차례 → UTF-8 바이트). JSON pointer 는 파일 처음.
   - 차례: 지금 문서의 진단 → 검사 · 빌드 → 저장 실패. 다시 검사할 때까지 남는다.
3. **실행 = 자식 프로세스** — 무엇을 띄울지 (planIdeRun) 와 상태 (IdeRunner) 는 IDE 서비스가 갖는다 (플랫폼을 모른다). 띄우기 · 끝내기는 앱이 넘긴
   IProcessLauncher (Studio 테스트 세션과 같은 인터페이스) — SandboxIDE 는 SandboxProcess 의 spawnProcess 로.
   - 게임 실행 (F5): `SandboxClient --world <프로젝트>` (싱글플레이).
   - 테스트 세션 (Ctrl+F5): Studio 와 같은 planTestSession (SandboxServer + 클라이언트 2 — 127.0.0.1:7790).
   - 중지 (Shift+F5) = 모두 끝낸다. IDE 가 끝나도 끝낸다 (Windows 는 Job 객체).
   - 실행 파일은 IDE 옆 (같은 빌드 · 같은 배포 묶음). 없으면 그 메뉴는 꺼진다.
   - 로그: `<프로젝트>/.sandbox/run/<이름>.log`. IDE 는 frame 마다 새로 쓴 줄을 출력 패널에 "[게임] …" 으로 붙인다 (끝난 줄만, 한 번에 200 줄).
     끝나면 "… 끝남 (종료 코드 n)".
4. 메뉴 · 키: 빌드 › 프로젝트 검사 (F7) · 빌드 (Ctrl+Shift+B) · 게임 실행 (F5) · 테스트 세션 (Ctrl+F5) · 실행 중지 (Shift+F5). Sandbox 프로젝트
   (sandbox.project.json) 를 연 때만 켜진다. 상태 표시줄: "빌드 중" · "실행 중 n".
5. **[계획]**
   - 실행 구성 편집 (클라이언트 수 · 네트워크 흉내 · 헤드리스 프레임).
   - Studio 의 ProcessLauncher 와 IDE 의 것을 한 곳으로 — IDE 는 클라이언트를 링크하지 않아 지금은 같은 30 줄이 두 곳에 있다.
   - 빌드 전 자동 저장 선택.

## 결과

- 얻는 것: IDE 에서 sbx 와 같은 검사 · 빌드, 오류에서 소스로 가기, 게임 · 테스트 세션 띄우기와 로그.
- 포기하는 것: 실행은 저장한 디스크의 프로젝트다 — 저장하지 않은 편집은 들어가지 않는다 (Studio 테스트 세션과 같다).
- 시험
  - `unit_ide` "ide run plan": 인자 · 로그 자리 · 실행 파일이 없으면 거절.
  - `unit_ide` "ide build" — samples/mana_regen 의 임시 사본:
    - F7 통과. 스크립트에 모르는 이름 → 검사 실패 · 문제 줄 (검사) 누르기 → 그 파일 · 줄.
    - 고친 뒤 빌드 (일꾼 · 한 번에 하나) → 패키지 파일.
    - 가짜 런처: F5 인자 · 상태 표시줄 · 로그 꼬리 (끝난 줄만, CRLF) · 끝 · Ctrl+F5 세 프로세스 · Shift+F5 중지.
  - 수동: IDE 가 띄울 인자로 `SandboxClient --world samples/mana_regen --headless --frames 60` → 끝 0.
  - IDE 에서 진짜 프로세스를 띄우는 것 (창) 은 사람이 확인한다 ([QA_CHECKLIST](../ide/QA_CHECKLIST.md)).
