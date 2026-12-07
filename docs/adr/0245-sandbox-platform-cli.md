# ADR-0245. 플랫폼 명령줄 `sandbox` — sbx 와 같은 구현, 다른 프로그램은 따로 띄우고, 서버 제어는 준비 · 멈춤 파일

- 상태: **Accepted** · 날짜: 2026-12-02
- 관련: [ADR-0243](0243-platform-program-separation-plan.md) (APP-E-03), [ADR-0043](0043-sbx-project-tool-new-from-scenario-template.md) (sbx), [ADR-0235](0235-studio-ide-link-file-mailbox.md)
  (spawnDetached), [APPLICATION_BOUNDARIES](../platform-apps/APPLICATION_BOUNDARIES.md) 6 장, [PROCESS_COMMUNICATION](../platform-apps/PROCESS_COMMUNICATION.md)

## 맥락

플랫폼 분리 요청의 SandboxCLI 는 create · validate · package · open · run · server start / stop · version · publish 를 요구한다. 프로젝트 명령은 이미
`sbx` 에 있고 (new · check · build · test · doctor …), CI · 문서 · 배포 묶음이 그 이름을 쓴다. 서버 시작 / 중지는 따로 도는 서버가 필요하고, Windows
에서 창 없는 분리 프로세스에는 Ctrl+C 를 보낼 수 없다 (강제 종료는 접속자 알림 · 기록 마무리를 건너뛴다).

## 결정

1. **같은 구현** — sbx 의 명령 실행을 `runSbxCli` (tools/sbx/SbxCli.cpp) 로 옮겨 정적 라이브러리 **SandboxCliCore** 로. `sbx` 와 `sandbox` 둘 다
   그것을 링크한다 (sbx 의 이름 · 동작 · 종료 코드 그대로 — 호환). `sandbox` 는 create · validate · package 를 new · check · build 로 바꿔 넘기고,
   모르는 이름도 sbx 로 넘긴다 (거기서 거절).
2. **다른 프로그램은 링크하지 않고 띄운다** — open (SandboxStudio `--world` · `--ide` 면 SandboxIDE `--project`) · run (SandboxClient `--world`) ·
   server start 는 sandbox 와 같은 폴더의 실행 파일을 `proc::spawnDetached` 로 (sandbox 가 끝나도 돈다). `--dry-run` 은 명령줄만 쓴다 (시험 · 확인).
3. **서버 제어 = 파일** — SandboxServer `--ready-file` (듣기 시작하면 실제 포트 · 월드를 원자적으로 — `--port 0` 도) · `--stop-file` (생기면 Ctrl+C 와 같은
   길로 멈추고 지운다). 기록은 `<사용자 설정>/servers/<이름>.json` (pid · 포트 · 대상 · 월드). 살아 있음은 `proc::processAlive(pid)` — 같은 이름 두 번
   시작은 거절, stop 은 20 초 안에 끝나지 않으면 실패로 알린다 (강제 종료는 하지 않는다).
4. **version** — 이 판과 옆 프로그램마다 `--version` 의 첫 줄 (각자 알린 판 — 시뮬레이션 · 프로토콜 판은 그 줄에). 기계가 읽는 형식은 APP-F-02.
5. **publish** — 플랫폼 서비스가 없으니 "플랫폼 서비스 없음" 과 종료 코드 3 (가짜 성공 금지 — ADR-0243 6).
6. **경계** — `sbx_forbid_link(SandboxCliCore · sandbox)`: Network · Platform · Render · Editor · GUI (StudioGui · GuiKit · IdeGui · AppShell · ImGui ·
   GraphicsUI) 금지. 서버 · 도구 전용 구성 (ADR-0244) 에도 만들어진다. 배포 묶음에 넣는다.
7. `proc::spawnDetached` 에 CREATE_NO_WINDOW (Windows) — 콘솔 프로그램 (서버) 이 부모의 터미널에 붙어 출력이 섞이거나 터미널을 닫을 때 같이 끝나지 않게.

## 결과

- 얻는 것: 요청의 명령 이름이 생기고 sbx 와 구현 · 동작이 갈라지지 않는다. 서버가 분리 실행에서도 깨끗이 멈춘다. Hub (APP-E-01) 가 같은 서버 기록을 쓸 수 있다.
- 잃는 것: 실행 파일이 둘 (sbx · sandbox) — sbx 는 호환을 위해 남긴다. pid 는 끝난 뒤 다시 쓰일 수 있다 (짧은 확인에만 쓴다).
- 미검증: open · run 의 실제 창 (자동 시험은 --dry-run), Linux · macOS 실행 (리팩토링 뒤 — IDE-P12-01).
