# ADR-0240. 배포 묶음에 SandboxIDE (IDE-P15-01)

- 상태: **Accepted** · 날짜: 2026-12-02
- 관련: [ADR-0217](0217-sandbox-ide-separate-executable-shared-gui-libraries.md) (SandboxIDE 독립 실행 파일), [docs/15-BUILD](../15-BUILD.md) (sbx_release),
  [docs/ide](../ide/README.md)

## 맥락

배포 묶음 (`sbx_release` → `sandbox-<버전>-<플랫폼>.zip`, v0.5 M1-T4) 에는 SandboxClient · SandboxServer · sbx 만 있었다. SandboxIDE (ADR-0217) 는
빌드 폴더에만 있어 묶음을 받은 사람은 스크립트 · 데이터 편집기를 쓸 수 없었다.

## 결정

1. `tools/release/make_release.cmake` 가 `-DIDE=<exe>` 를 받으면 SandboxIDE 를 실행 파일 옆에 (PDB 는 기호 묶음으로) 넣는다. `sbx_release` 타깃은
   SandboxIDE 타깃이 있으면 넘기고 의존한다. BUILD.txt 에 "편집: SandboxIDE --project samples/rabbit_guard".
2. SandboxIDE 는 묶음 옆의 `assets/` · 샘플을 쓴다 (클라이언트와 같은 `io::dataDir` 규칙) — 따로 고칠 것이 없다.
3. CTest `release_bundle` 이 푼 묶음의 SandboxIDE 를 `--headless --project samples/mana_regen --open …/mana.ts` 로 돌려 "문서 1 · 분석 1 · 진단 오류 0" 과
   BUILD.txt 안내를 본다 (저장소 · 빌드 폴더와 무관한 폴더).
4. 이번에 하지 않는 것 — 묶음을 실제 창으로 여는 통합 QA (사용자 화면 — QA_CHECKLIST), 설치 프로그램 · 바로 가기, Linux · macOS 묶음 (IDE-P12).

## 결과

- 얻는 것: 배포 묶음 하나로 게임 (클라이언트 · 서버) · 도구 (sbx) · 편집기 (SandboxIDE).
- 잃는 것: 묶음이 SandboxIDE 만큼 커진다.
- IDE-P15-01 Partial — 묶음 ✅ (CTest), 통합 QA (실제 창) 남음.
