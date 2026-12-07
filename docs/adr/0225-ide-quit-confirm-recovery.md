# ADR-0225. SandboxIDE 끝내기 전 확인 · 작업 복구 — Studio AutosaveService 의 문서 부분 (IDE-P4-08)

- 상태: **Accepted** · 날짜: 2026-12-01
- 관련: [ADR-0113](0113-studio-autosave-recovery-local-save-hook.md) (Studio 자동 저장 · 크래시 복구), [ADR-0221](0221-ide-start-screen-settings-layout.md) (ide.json ·
  설정 폴더), [ADR-0220](0220-ide-explorer-file-operations-context-menu.md) (맥락 메뉴), [docs/ide](../ide/README.md)

## 맥락

SandboxIDE 는 저장하지 않은 문서가 있어도 Ctrl+Q · 창 닫기에 그냥 끝났다 (로그 경고만). IDE 가 충돌하면 고친 글은 사라졌다.
Studio 의 AutosaveService 는 이미 다음을 한다.
- 저장하지 않은 문서의 글을 사용자 설정 폴더의 복구본에 남긴다 (`documents/<n>.txt` + recovery.json).
- 깨끗이 끝나지 않은 복구본을 다음 시작에 제안한다.
- 깨끗이 끝나면 제안하지 않는다.

## 결정

1. **끝내기 전 확인.**
   - 고친 문서가 없으면 곧 끝난다. 있으면 고르기 메뉴 (맥락 메뉴 — 편집기 가운데) 를 연다: "모두 저장하고 끝내기" · "저장하지 않고 끝내기" · "취소".
   - 모두 저장에 실패하면 끝내지 않는다 (문제 패널). 바깥 누르기 · Esc 도 취소다.
   - 같은 길: Ctrl+Q · 파일 › 끝내기 · **창 닫기**. 앱은 CloseRequested 이벤트에서 `requestQuit` 을 부르고 `quitRequested` 일 때만 끝낸다.
     창의 shouldClose 표시는 보지 않는다 — 되돌리는 플랫폼 API 가 없고, 이벤트는 닫을 때마다 다시 온다.
2. **작업 복구 = AutosaveService 그대로** (월드 부분은 쓰지 않는다 — 주기 0).
   - 복구본 뿌리: 설정 파일 옆 `ide-recovery/` — Studio 의 `recovery/` 와 나눈다 (같은 프로젝트를 둘이 열어도 서로 덮지 않는다).
     설정이 없으면 (헤드리스 기본 · --no-settings) 꺼진다.
   - 3 초 (`kRecoveryInterval`) 마다 저장하지 않은 문서 (편집기 글 포함) 의 지문 (경로 · 글 — FNV-1a) 을 보고, 바뀌었을 때만 복구본에 쓴다.
   - 프로젝트를 열 때 깨끗이 끝나지 않은 복구본이 있으면 제안한다 (출력 + 고르기 메뉴 "복구" · "버리기" + 파일 메뉴 항목).
     복구 = 그 글로 문서를 연다 (고친 채 — 디스크는 그대로, 저장은 사용자가). 그 뒤 복구본은 지우고, 다시 지금 글로 쓴다.
   - 앱이 끝날 때 (`finish`):
     - "저장하지 않고 끝내기" 를 골랐으면 복구본을 지운다.
     - 고친 문서가 남았으면 (헤드리스 frame 끝 등) 복구본에 남긴다 — 다음에 제안한다.
     - 아니면 깨끗이 끝낸다.
   - 프로젝트를 닫거나 바꿀 때도 깨끗이 (고친 문서가 있으면 그 전에 거절된다).

## 결과

- 얻는 것: 끝낼 때 고친 것을 잃지 않는다. 충돌해도 3 초 안쪽의 글까지 되살린다. Studio 와 같은 복구본 형식이다.
- 포기하는 것: 창 닫기를 고르는 동안 창은 열려 있다 (취소하면 그대로 쓴다).
- 시험
  - `unit_ide` "ide quit": 고친 것 없음 → 곧 · 고르기 (항목 5) · 취소 · requestQuit (창 닫기 길) → 모두 저장 → 디스크 · 버리기 → 디스크 그대로.
  - `unit_ide` "ide recovery":
    - 3 초 뒤 복구본 (recovery.json · documents/0.txt) · 충돌 (finish 없이 없어짐).
    - 다시 열면 제안 (맥락 메뉴 · 파일 메뉴) · 복구 = 고친 채 · 디스크 그대로.
    - 저장 · finish → 제안 없음. 버리기로 끝내면 복구본 지움.
    - 남긴 채 finish → 제안 → 버리기 → 제안 없음.
