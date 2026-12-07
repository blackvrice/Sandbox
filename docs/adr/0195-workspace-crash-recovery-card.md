# ADR-0195. 작업 공간의 비정상 종료 복구 — 복구 제안은 알림 패널의 카드, 배치는 놓을 때마다 원자적으로 (UI-R8-06)

- 상태: **Accepted** · 날짜: 2026-11-29
- 관련: [ADR-0113](0113-studio-autosave-recovery-local-save-hook.md) (자동 저장 · 크래시 복구 — AutosaveService), [ADR-0178](0178-studio-dock-layout-persistence.md)
  (배치 저장), [ADR-0189](0189-workspace-status-bar-footer-notices-pane.md) (상태 표시줄 · 알림 패널), [ADR-0179](0179-workspace-in-world-passthrough-scene.md) (프로젝트 안 작업 공간)

## 맥락

UI-R8-06 은 GraphicsUI 작업 공간에서 비정상 종료 뒤 무엇이 남고 어떻게 되살리나다 — 자동 저장 (월드 · 저장하지 않은 문서) 과 배치.

- 자동 저장 · 복구 판단은 `AutosaveService` (v0.8 M6-T7) 가 이미 한다: 설정 폴더 `recovery/<해시>/`, 들어갈 때 clean = false, 주기 ·
  플레이 전 세이브, 다음 시작에 깨끗하지 않은 복구본 = `pending`. 고르는 화면은 ImGui "복구" 창 (`drawRecoveryPrompt` — 떠 있는 창, 복구 ·
  버리기) 하나였다. 프로젝트 안 작업 공간 (ADR-0179) 에서도 그 ImGui 창이 작업 공간 위에 떠 그려졌다 — 두 UI 를 겹쳐 그리지 않는다는
  규칙 (ADR-0179 · 0189) 에 어긋나고, 떠 있는 창 (오버레이) 은 GraphicsUI 에 아직 없다 (GUI-UP-03).
- 배치 (.guidock) 는 ADR-0178 대로 끌기를 놓은 뒤 · 탭이 바뀐 뒤 (revision) 곧바로 `LayoutService::saveDock` → `io::writeFileAtomic`
  으로 쓴다. 끝낼 때만 쓰는 것이 아니다 — 하지만 "끝내기 저장 없이" 되살아나는지는 시험하지 않았다.

## 결정

1. **복구 제안 = 알림 패널 위 카드.** `NoticesPanel` 이 `RecoveryOffer` (표시 시각 · tick · 월드 복구본 있나 · 문서 줄) 를 받으면 알림 목록 위에
   카드 — 머리 "비정상 종료 뒤 남은 작업" (경고색 띠) · ImGui "복구" 창과 같은 글 (자동 저장 시각, 월드 tick → worlds/recovered-<n>, 없으면
   경고 줄, 저장하지 않은 문서 — 화면 복구는 아직 없다) · **복구** (월드 복구본이 없으면 꺼짐) · **버리기**. 팝업이 필요 없다.
2. **원천 · 일은 하나.** 앱이 `AutosaveService::pending` → `makeGuiRecoveryOffer` (apps/client/ui/GuiStatsModel) 로 모델을, 의도
   `WorkspaceIntent::Recovery` (value 1 = 복구, 0 = 버리기) → ImGui 창과 같은 `restoreRecovery` · `discard`. 월드 안에서만 (ImGui 창과 같다 —
   복구 = 그 세이브를 연다). 작업 공간이 보이는 동안 ImGui "복구" 창은 그리지 않는다.
3. **놓치지 않게.** 제안이 처음 생기면 알림 탭을 앞으로 (같은 제안을 매 frame 넣어도 다시 빼앗지 않는다 — 사라졌다가 새로 생기면 다시),
   상태 표시줄의 알림 단추는 "복구" (· 알림 n) 를 붙이고 강조색 — 알림이 없어도 단추가 있다.
4. **배치는 그대로 (ADR-0178).** 놓을 때마다 원자적으로 쓰고, 읽을 수 없는 파일은 `.broken` 으로 옮기고 프리셋. 비정상 종료에 새로 할 일은
   없다 — 시험으로 고정한다 (작업 중에 쓴 파일만으로 다음 실행이 되살린다).
5. `--recover` (헤드리스 · 시험의 자동 복구) · 홈의 "복구 가능" 표시 (UI-R2-09) 는 그대로.

## 결과

- 시험: `unit_client` "recovery card" (글 · 탭 앞으로 · 다시 빼앗지 않음 · 복구 / 버리기 의도 · 월드 없음이면 복구 꺼짐 · 상태 표시줄 "복구" ·
  사라지면 다음 제안에 다시) + app (로컬 서버 · 깨끗하지 않은 복구본을 둔 프로젝트 — 카드 = pending 과 같은 값, 복구 → worlds/recovered-1 ·
  제안 사라짐, 다시 죽었다고 치고 버리기 → 복구본 지움) + UI-R2-07 app 시험이 끝내기 전에 뜬 .guidock 으로 다음 실행을 되살린다.
  실제 세이브 불러오기 (서버가 WorldHash 확인) 는 기존 `studio_recovery` (CTest) 가 본다 — 이 단위 시험의 서버는 세이브 폴더가 없다.
- 저장하지 않은 문서의 글을 화면으로 되살리는 길은 여전히 없다 (코드 편집기 — UI-R5-01, ImGui 와 같다).
- 실제 창에서 죽여 보는 확인은 사람 QA (실기).
