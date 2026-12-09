# GenesyraIDE — 독립 개발 환경

GenesyraIDE 는 스크립트 · 코드 개발 환경이다. GenesyraClient 와 따로 실행하고, 게임 월드 · 서버를 띄우지 않는다.

- 결정: [ADR-0217](../adr/0217-sandbox-ide-separate-executable-shared-gui-libraries.md) (독립 실행 파일 · 공용 라이브러리)
- 문서
  - [현황](CURRENT_STATUS.md)
  - [로드맵](ROADMAP.md)
  - [태스크 등록부](TASK_REGISTRY.md) — 상태의 단일 원천
  - [구조](ARCHITECTURE.md) — 조사 결과 · 목표 구조
  - [의존 계약](DEPENDENCY_CONTRACT.md)
  - [기능 표](FEATURE_MATRIX.md)
  - [GraphicsUI 에 바라는 것](UPSTREAM_REQUIREMENTS.md)
  - [IPC 설계 초안](IPC_DESIGN.md)
  - [코드 편집기 비교 (Genesyra ↔ GraphicsUI)](CODE_EDITOR_COMPARISON.md)
  - [이전 안내](MIGRATION_GUIDE.md)
  - [시험 계획](TEST_PLAN.md)
  - [QA](QA_CHECKLIST.md)
  - [성능 기준](PERFORMANCE_BASELINE.md)
  - [단계](phases/README.md)

```powershell
cmake --preset windows-msvc
cmake --build --preset windows-msvc-debug --target GenesyraIDE
.\build\windows-msvc\bin\Debug\GenesyraIDE.exe
.\build\windows-msvc\bin\Debug\GenesyraIDE.exe --project samples/mana_regen
.\build\windows-msvc\bin\Debug\GenesyraIDE.exe --project samples/mana_regen --open content/ecosystem/scripts/mana.ts
```
