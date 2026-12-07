# ADR-0280. 제품 이름 Sandbox → Genesyra

- 상태: **Accepted** · 날짜: 2026-12-07
- 관련: [ADR-0217](0217-sandbox-ide-separate-executable-shared-gui-libraries.md) · [0241](0241-sandbox-studio-separate-executable.md) ·
  [0245](0245-sandbox-platform-cli.md) · [0246](0246-sandbox-hub-launcher.md) (프로그램 · 타깃 이름), [19](../19-SANDBOXSCRIPT.md) (스크립트 언어)

## 맥락

사용자가 제품 이름을 Sandbox 에서 **Genesyra** 로 바꾸기로 했다 (2026-12-07). 이름은 저장소의 여러 층에 들어 있다.

| 층 | 예 | 규모 (2026-12-07 조사) |
|---|---|---|
| 제품 · 화면 | 창 제목 "Sandbox Studio", 판 표시 "Sandbox 0.7.0" | 소스의 문자열 41 곳 |
| 실행 파일 · 빌드 타깃 | SandboxClient · SandboxServer · SandboxStudio · SandboxIDE · SandboxHub, 라이브러리 Sandbox* 29 개 | 타깃 34 개 |
| 스크립트 언어 | SandboxScript | 소스 114 곳 (문서 제외) |
| 코드 접두사 | namespace `sbx`, `SBX_` 옵션 · 매크로, `sbx_` 도구 | 1,232 파일 |
| 데이터 형식 · 사용자 폴더 | `sandbox.project.json`, `.sandbox/`, `sandbox.lock`, 형식 id `sandbox.*`, `%APPDATA%\sandbox` | 세이브 · 프로젝트 · 설정의 호환 |

## 결정

1. **바꾸는 것** — 사람이 보거나 부르는 제품 이름:
   - 제품 · 화면 이름: `Sandbox` → `Genesyra`. 예: "Genesyra Studio", "Genesyra Player", "Genesyra Hub".
   - 실행 파일 · CMake 타깃 · 별칭: `Sandbox<이름>` → `Genesyra<이름>`, `Sandbox::<이름>` → `Genesyra::<이름>`. 예: `GenesyraClient` · `GenesyraIDE`.
     이름에 Sandbox 가 든 소스 파일 (`*.manifest`, `SandboxCliOptions`) 도 바꾼다.
   - CMake `project(Genesyra …)`.
   - 스크립트 언어: SandboxScript → **GenesyraScript**. 문서 파일 이름 `19-SANDBOXSCRIPT.md` 는 링크가 많아 그대로 두고 제목만 바꾼다.
   - 살아 있는 문서 (README · AGENTS · docs/ 의 현황 · 설계 · 로드맵 · 가이드).
2. **바꾸지 않는 것** — 호환 · 비용 때문:
   - 코드 접두사 `sbx` · `SBX_` · `sbx_`: 사용자에게 보이지 않는다. 바꾸면 1,200 파일이 흔들린다.
   - 데이터 형식 · 사용자 폴더 (`sandbox.project.json` · `.sandbox/` · `sandbox.lock` · 형식 id `sandbox.*` · 캐시 · 설정 · 보고 폴더 `sandbox`).
     바꾸면 기존 프로젝트 · 패키지 · 설정을 읽지 못한다. 바꾸려면 따로 마이그레이션 (읽기는 둘 다, 쓰기는 새 이름) 을 계획한다. [계획]
   - 이력 문서: 기존 ADR (ADR 규칙), DEVELOPMENT_LOG 의 옛 항목, docs/releases 의 릴리스 노트, 동결 문서 docs/design · docs/platform (docs/README 3장 6).
   - 저장소 · 폴더 경로: GitHub `blackvrice/Sandbox`, 로컬 `D:\Game\Sandbox`. 바꾸는 것은 사용자의 일이다.
   - vendored `external/`.
3. **명령줄 `sandbox`** (ADR-0245) 와 배포 묶음 이름 (`sandbox-<종류>-<판>-<플랫폼>.zip`) 은 다음 단계에서 `genesyra` 로 바꾼다.
   소문자 `sandbox` 는 데이터 형식 id 와 섞여 있어 한 번에 바꾸지 않는다.

## 결과

- 실행 파일 이름이 바뀐다. 옛 이름의 실행 파일을 찾는 바깥 스크립트 · 바로 가기는 새 이름으로 고쳐야 한다.
  - 프로그램끼리 서로 찾는 이름 (Studio → Client · Server, IDE → Client · Server, Hub → 모두) 은 같은 커밋에서 바꾼다.
- 골든 WorldHash · 와이어 · 세이브 형식은 그대로다. 제품 이름은 시뮬레이션 · 직렬화에 들어가지 않는다.
- 옛 ADR 은 옛 이름 (SandboxClient …) 을 그대로 쓴다. 이 ADR 이 대응표다.
