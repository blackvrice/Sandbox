# ADR-0221. SandboxIDE 시작 화면 · 사용자 설정 (최근 프로젝트 · 테마 · 배치) (IDE-P3-07 · P3-08)

- 상태: **Accepted** · 날짜: 2026-11-30
- 관련: [ADR-0217](0217-sandbox-ide-separate-executable-shared-gui-libraries.md) (SandboxIDE), [ADR-0220](0220-ide-explorer-file-operations-context-menu.md)
  (탐색기 이름 칸 · 맥락 메뉴), [ADR-0111](0111-studio-home-project-service-recent.md) (Studio 홈의 ProjectService), [docs/ide](../ide/README.md)

## 맥락

프로젝트 없이 시작한 SandboxIDE 는 읽기 전용 안내 글만 보였다. 프로젝트를 열려면 `--project` 로 다시 시작해야 했다. 끝내면 배치 · 테마도 잊었다.

Studio 홈의 `ProjectService` 는 최근 목록 (studio.json) 을 갖지만 IDE 에는 맞지 않는다.
- 연 프로젝트를 검사하고 오류가 있으면 열지 않는다. IDE 는 고치려고 연다.
- Sandbox 프로젝트만 다룬다. IDE 는 아무 폴더도 연다.

OS 폴더 고르기 대화 상자는 Platform 에 없다 (IDE-UP-02).

## 결정

1. **IDE 설정 = 사용자 설정 폴더의 `ide.json`** (IdeSettings, ide/services).
   - 내용: 최근 프로젝트 (경로 · 이름 · Sandbox 프로젝트인가 · 연 때) · 테마 · 배치 (DockWorkspace::save 바이트의 16 진수) · 배치 판.
   - Studio 의 studio.json 과 파일을 나눈다.
   - 규칙은 Studio 의 최근 목록과 같다: 맨 앞 · 같은 폴더 하나 · 10 개, 없어진 폴더는 missing (지우지 않는다).
   - 깨진 파일은 옆 (ide.json.broken) 으로 옮기고 기본값 + 경고. 더 새 판이면 읽기만 하고 덮어쓰지 않는다.
2. **사용자 설정 폴더는 foundation 의 `io::userConfigDir`.** 클라이언트의 `defaultConfigRoot` 를 옮겼다 — 규칙 그대로, 클라이언트는 그것을 부른다.
3. **언제 읽고 쓰나.**
   - 창: `<설정 폴더>/ide.json`. 헤드리스: `--settings <파일>` 을 줄 때만 (CTest 가 사용자 설정을 건드리지 않게). `--no-settings` 는 읽지도 쓰지도
     않는다.
   - 프로젝트를 열면 최근 목록을 곧 저장한다. 끝날 때 배치 · 테마를 적는다.
   - 테마: `--theme` 이 있으면 그것, 없으면 설정의 테마.
   - 배치: 저장한 판 (`kLayoutVersion`) 이 다르거나 읽지 못하면 기본 배치 (출력에 알림). 패널을 더하거나 빼면 판을 올린다.
4. **시작 화면 = 프로젝트가 없을 때의 탐색기 자리.**
   - 줄: 폴더 열기 · 새 프로젝트 · 최근 프로젝트 (누르면 연다, 오른쪽 누르기 = 열기 · 목록에서 빼기). 편집기 자리의 안내 글도 그렇게 바꿨다.
   - 파일 메뉴: 폴더 열기 (Ctrl+O) · 새 프로젝트 · 최근 프로젝트 (하위 메뉴) · 프로젝트 닫기 (고친 문서가 있으면 거절).
   - 폴더 열기 · 새 프로젝트는 탐색기 이름 칸 (ADR-0220) 에 경로를 적는다 — 처음 글은 최근 프로젝트의 부모 폴더. OS 대화 상자는 IDE-UP-02 [계획].
   - 새 프로젝트: 폴더 → 게임 id (제안 `me.<폴더>` — Studio 홈의 suggestGameId) → `core::createProject` (sbx new 와 같은 빈 월드 · 엔진 카탈로그 ·
     이 빌드의 엔진 판) → 연다. 폴더는 없거나 비어 있어야 한다.
5. 열기는 검사하지 않는다 (아무 폴더 · 깨진 프로젝트도 연다 — 고치려고). 프로젝트 검사는 빌드 · 검사 (IDE-P8).

## 결과

- 얻는 것: IDE 를 다시 시작하지 않고 프로젝트를 열고 · 만들고 · 바꾼다. 다음 실행이 최근 목록 · 배치 · 테마를 기억한다.
- 포기하는 것: 폴더는 경로를 적어 고른다 (대화 상자 전까지). 최근 목록은 Studio 와 나뉜다.
- IDE-P3-07 은 Partial 로 둔다 — OS 대화 상자 (IDE-UP-02) 가 남았다.
- 시험
  - `unit_ide` "ide settings (ADR-0221)": 왕복 · 같은 폴더 하나 · missing · forget · 10 개 · 깨진 파일 옮김 · 더 새 판 덮어쓰지 않음 · 파일 없음.
  - `unit_ide` "ide start (ADR-0221)":
    - 시작 줄 · 최근 열기 (누르기) · 고친 문서가 있으면 닫기 거절 · 최근 하위 메뉴.
    - Ctrl+O 경로 · 배치 · 테마 저장 → 다음 실행에서 복구 · 목록에서 빼기 (맥락 메뉴) · 다른 판의 배치는 기본.
    - 새 프로젝트 (이름 칸 둘 · 제안 id · sandbox.project.json) · 비지 않은 폴더 거절.
  - CTest `ide_headless_settings` (--settings — 최근 목록 저장), `ide_headless_no_settings` (헤드리스 기본 = 없음), `ide_settings_conflict`.
