# ADR-0218. SandboxIDE 의 실시간 진단 — 월드 · 콘텐츠 로더 없이 프로젝트 파일에서 검사기 입력을 만든다 (IDE-P1-05 · P7-01)

- 상태: **Accepted** · 날짜: 2026-11-30
- 관련: [ADR-0217](0217-sandbox-ide-separate-executable-shared-gui-libraries.md) (SandboxIDE), [ADR-0204](0204-workspace-script-live-diagnostics.md)
  (Studio 콘텐츠 패널의 실시간 진단), [ADR-0075](0075-cross-pack-script-import-static-link.md) (팩 사이 import), [docs/ide](../ide/README.md)

## 맥락

Studio 콘텐츠 패널의 진단은 `editor::scriptWorkspace(ContentDatabase, …)` 로 검사기 입력을 만든다. ContentDatabase 는 월드를 연 세션이 읽은
콘텐츠다. 그래서 월드가 없으면 진단이 없다. SandboxIDE 는 월드를 만들지 않는다 (ADR-0217). 콘텐츠 로더 (`ContentLoader::load`) 는 월드 없이도 부를 수
있지만 두 가지가 맞지 않는다.
- 팩 전체 (JSON 항목 · 컴포넌트 카탈로그) 를 검증한다. 다른 파일에 오류가 하나라도 있으면 DB 가 없다 — 고치는 중인 프로젝트에서 진단이 사라진다.
- 엔진 카탈로그가 필요하다.

## 결정

1. **IdeScriptIndex** (ide/services) 가 검사기 입력 (`editor::ScriptWorkspace`) 을 프로젝트 파일에서 직접 만든다. 입력 모양은 콘텐츠 로더 · Studio 와 같다.
   - 팩: 프로젝트 트리의 `pack.json` (id · requires) 과 설치 패키지 `.sandbox/packages/<팩>/pack.json` (로더의 둘째 루트와 같은 곳 — 탐색기에는
     숨김, 읽기만).
   - 파일 이름: 팩의 `scripts/**.ts` 는 "scripts/a.ts", 의존 팩 (이어지는 의존까지) 은 "@<팩>/scripts/b.ts". imports 표도 같다.
   - 글: 디스크, 열린 다른 문서의 저장 안 한 글, 편집 중인 파일은 편집기 글.
2. **진단은 같은 함수** — `editor::analyzeScript` (같은 Checker · 밑줄 범위 · 고치는 법 줄). 지연은 같은 ScriptAssist (입력 멈춤 300 ms · 편집
   번호 — 늦은 결과는 버린다). UI 스레드에서 한 번 (Studio 와 같다 — 작업자 스레드는 [계획]).
3. **보이는 곳.**
   - 편집기 밑줄 (CodeMark — 오류 · 경고).
   - 문제 패널 줄: "<경로>:<줄>:<칸>: …" + 코드. 누르면 그 자리로 간다. 진단 줄 다음에 저장 실패 줄.
   - 상태 표시줄: "오류 n · 경고 m" · "검사 중".
   - 실행 파일 끝 로그: 분석 수 · 진단 오류 · 경고 (CTest 가 샘플을 검사한다).
4. 팩 스크립트가 아닌 .ts (팩 폴더 밖) 와 다른 형식은 진단하지 않는다 — `ideSupport` 가 SandboxScript 에만 semantic.
5. **[계획]**
   - 완성 · hover · 서명 · 정의로 · 참조 · 이름 바꾸기 · 빠른 수정 (IDE-P7-02 — 같은 작업 공간 위에서).
   - 엔진 content/ 의 팩을 requires 로 부르는 프로젝트 (IDE 설정에 엔진 콘텐츠 루트).
   - 큰 프로젝트에서 디스크 다시 읽기 캐시 (IDE-P12 측정 뒤).

## 결과

- 얻는 것: 월드 없이, 다른 파일에 오류가 있어도 지금 파일의 진단이 나온다. Studio 와 같은 진단 · 같은 코드다.
- 포기하는 것: 콘텐츠 로더의 팩 검증 (JSON 항목 · Prefab · V1 ~ V7) 은 IDE 진단에 없다 — 빌드 · 검사 (IDE-P8) 가 한다.
- 시험: `unit_ide` "ide diagnostics" (의존 팩 import · 300 ms · 밑줄 · 문제 줄 누르기 · Ctrl+Z · 저장 안 한 의존 글 · 팩 밖 파일), CTest
  `ide_headless_project` (mana_regen 오류 0) · `ide_headless_installed_package` (stash — 설치 패키지 inventory 오류 0).
