# ADR-0216. 제품 실행 경로의 레거시 시험 코드 정리 — 데모 삼각형 · Phase 6 디버그 입력 액션을 지우고, 일부러 죽이는 옵션은 SBX_ENABLE_TEST_HOOKS 로

- 상태: **Accepted** · 날짜: 2026-11-30 · 보충 (LC-02): `debug.escape` 는 제품의 취소 (선택 해제 · 편집기 취소 · 쥔 행동 놓기) 도 읽어 지우지 않고 `app.cancel` 로 이름만 바꿨다 (사용자 바인딩도 옮긴다) — 지운 액션은 6 개
- 관련: [audit/LEGACY-TEST-CODE](../audit/LEGACY-TEST-CODE.md) (전수 조사), [ADR-0113](0113-studio-autosave-recovery-local-save-hook.md) (자동 저장 · 복구 —
  `--abort-after-autosaves`), [qa/STUDIO-UX-AUDIT](../qa/STUDIO-UX-AUDIT.md) 10번

## 맥락

엔진 초기 단계의 검증 장치가 배포 실행 파일의 경로에 남아 있다.
- Phase 7A · 7B 의 색이 도는 바탕과 도는 삼각형: 월드가 없는 모든 화면 뒤에서 GPU 자원 5 개로 frame 마다 그린다.
- Phase 6 의 `debug.*` 입력 액션 7 개: F2 · F3 · F4 · Ctrl+C · Ctrl+V · Esc · Backspace. 사용자가 누르면 창의 IME · 마우스 캡처 · 커서 · 클립보드를
  바꾼다. Ctrl+C 는 시험 글자로 클립보드를 덮는다.
- `--crash-test` · `--abort-after-autosaves`: 충돌 보고 · 복구 CTest 가 쓰는 "일부러 죽이기" 옵션이 배포 실행 파일에도 있다.

정상 IME · 클립보드 · 캡처는 게임 UI · ImGui · GraphicsUI 가 각자의 경로로 한다. 이 액션을 보지 않는다.

## 결정

1. **지운다 (REMOVE).** `TriangleDemo` · `hsv` 바탕 (월드 없는 frame = 고정 바탕색 지우기), `debug.*` 7 액션 · `handleDebugActions` 의 시험 동작
   (`app.quit` 만 남긴다) · 입력 모니터 버퍼 (`m_text` · `typedText`) · 진단 제목의 F2 · F3 칸, 통계 패널의 ImGui 데모 창.
2. **옛 바인딩 이전.** 사용자 `input.json` · `--input` 에 남은 `debug.*` 는 읽은 뒤 뺀다 (`migrateLegacyBindings` — 로그 한 줄). 다음 저장에서
   파일에서도 빠진다.
3. **시험 훅 = `SBX_ENABLE_TEST_HOOKS`** (CMake 옵션, 기본값 = `SBX_BUILD_TESTS`). 켜지면 `SBX_TEST_HOOKS=1` 로 컴파일한다.
   - 시험 훅: `--crash-test` (클라이언트 · 서버) · `crash::crashForTest` · `--abort-after-autosaves`.
   - 꺼진 빌드의 실행 파일은 그 옵션을 모르는 옵션으로 거절한다. 도움말에도 없다.
   - 그 옵션을 쓰는 CTest (`crash_report_*` · `studio_recovery`) 는 켜진 빌드에서만 등록한다.
   - `sbx_release` 의 `BUILD.txt` 에 `test hooks: on|off` 를 적는다.
4. **지키는 것 (KEEP).**
   - 충돌 처리기 · 보고 묶음 · 자동 저장 · 복구 자체.
   - 헤드리스 창 · Stub 플랫폼 · Null 오디오 · Loopback · `--net-sim` · Studio 시험 세션 옵션.
   - 개발자 진단 제목 (`--console` · 개발자 창일 때만).
   - 시험 문 (`dropSpriteForTest` · 패키지 빌드 훅 — 부르지 않으면 비용 없음).
   - 시나리오 (골든 해시).

## 근거

- 이름이 아니라 참조로 정했다 (조사 2장): 지우는 것은 제품에서 부르는 곳이 그 장치뿐이고, 시험은 같은 것을 다른 경로로 이미 검사한다
  (`test_rhi_draw` — 같은 셰이더 · 파이프라인, IME · 클립보드 — 각 UI 의 시험).
- 일부러 죽이는 옵션을 지우면 충돌 · 복구 CTest 가 사라진다 — 지우지 않고 빌드 구성으로 나눈다. 새 실행 파일 (시험 전용 클라이언트) 을 만드는 것보다
  싸고, CTest 는 지금 그대로 같은 실행 파일을 쓴다.

## 결과

- 얻는 것: 메뉴 · 홈 화면에서 GPU 자원 5 개와 frame 마다의 그리기가 줄어든다. 사용자의 F2 · Ctrl+C 같은 키가 창 상태를 몰래 바꾸지 않는다.
  배포 구성에서 강제 종료 옵션이 없다.
- 포기하는 것: 빈 창에서 IME · 캡처를 손으로 보는 장치. 같은 확인은 게임 UI · 편집기 글자 칸에서 한다.
- 위험: CI 의 배포 묶음은 지금 시험 빌드 (훅 켜짐) 에서 만든다 — `BUILD.txt` 로 구분하고, 묶음 전용 구성은 [계획] (조사 LC-09).

## 대안

| 안 | 판단 |
|----|------|
| 그대로 두고 문서만 | 사용자 키가 창 상태를 바꾸는 문제가 남는다 |
| 훅을 환경 변수로만 켜기 | 배포 실행 파일에 코드가 남는다 |
| 시험 전용 실행 파일 | CTest 스크립트 · 배포 · 빌드 시간이 늘어난다 |

## 재검토 조건

- 배포 묶음 전용 CI 구성이 생기면 (LC-09) 기본값을 다시 본다.
- 충돌 · 복구 시험이 프로세스 밖 주입 (예: 디버거 · 신호) 으로 바뀌면 훅을 지운다.
