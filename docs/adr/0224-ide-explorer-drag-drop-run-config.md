# ADR-0224. SandboxIDE 탐색기 끌어다 놓기 · 테스트 세션 구성 (IDE-P4-06 · P8-02)

- 상태: **Accepted** · 날짜: 2026-12-01
- 관련: [ADR-0220](0220-ide-explorer-file-operations-context-menu.md) (탐색기 파일 조작), [ADR-0222](0222-ide-check-build-run.md) (실행),
  [ADR-0221](0221-ide-start-screen-settings-layout.md) (ide.json), [docs/ide](../ide/README.md)

## 맥락

ADR-0220 · 0222 뒤에 두 가지가 Partial 로 남았다.
- 탐색기에서 파일을 옮기려면 맥락 메뉴의 "옮기기…" 로 폴더 경로를 적어야 했다.
- 테스트 세션은 클라이언트 2 · 흉내 없음으로 고정이었다 (Studio 는 `--test-clients` · `--test-net-sim`).

## 결정

1. **끌어다 놓기 = GraphicsUI DragDropManager.**
   - IdeListPanel 은 목록 컴포넌트 하나를 놓을 곳으로 건다 (줄은 가상 목록이라 컴포넌트가 아니다). 놓을 때의 줄은 패널이 고른다.
   - 세션 · 페이로드 (줄 차례 — 같은 패널 안) · 취소 · 받아들임은 DragDropManager 가 한다.
   - 누른 채 4 px 넘게 움직이면 끌기. 끄는 동안 놓을 줄에 테두리를 그린다 (받아들이면 강조 색, 아니면 오류 색). 포인터 옆에는 이름을 보인다.
   - Esc = 그만. 목록 밖에서 떼면 놓지 않는다.
   - **누르기의 일 (열기) 은 끌지 않고 같은 줄에서 뗀 때로 바꾼다.** 전에는 누를 때 열었다. 탐색기 · 문제 · 찾기 결과 · 시작 화면 모두 —
     누르고 떼는 사용 모양은 그대로다.
   - 탐색기에서 놓는 자리:
     - 폴더 줄 = 그 폴더, 파일 줄 = 그 파일의 폴더, 빈 곳 = 맨 위.
     - 같은 폴더 · 자기 안 (폴더를 그 아래로) 은 놓지 않는다. 지킴 항목 (sandbox.project.json · 맨 위 content · assets · worlds) 은 끌 수 없다.
     - 옮기기는 ADR-0220 의 moveEntry 그대로 — ProjectFiles 규칙 · 열린 문서 따라가기 · 고친 문서면 거절.
2. **테스트 세션 구성 = IdeRunConfig** — 글 `"<클라이언트 1~4> [latency=…,jitter=…,loss=…]"`.
   - 범위는 planTestSession 과 같다: ms 0 ~ 2000, loss 0 ~ 0.5.
   - 빌드 › 실행 구성… 이 탐색기 칸에 묻는다. 사용자 설정 ide.json 의 `runConfig` 로 저장한다.
   - 메뉴 이름에 지금 구성을 보인다. 테스트 세션 계획 (서버 · 클라이언트의 `--net-sim`) 에 들어간다.
   - 흉내 글의 해석은 IDE 서비스가 한다 — 같은 해석 (SimulatedTransport) 은 Network 에 있고 IDE 는 Network 를 링크하지 않는다. 부동소수는
     strtod (macOS libc++ 에 부동소수 from_chars 가 없다 — 같은 규칙).

## 결과

- IDE-P4-06 Done.
- IDE-P8-02 는 Partial 로 남는다 — IDE 에서 진짜 게임 · 서버 프로세스를 띄우는 것은 사람이 확인한다 ([QA_CHECKLIST](../ide/QA_CHECKLIST.md)).
- 시험
  - `unit_ide` "ide explorer drag":
    - notes.md → docs 폴더 줄 · 끌었으면 열지 않는다 · 빈 곳 → 맨 위.
    - 끄는 동안 dragging · 놓을 줄 · 같은 폴더는 놓지 않는다 · Esc 그만.
    - 폴더를 자기 안으로 거절 · 지킴은 끌 수 없음 · 끌지 않고 떼면 열기.
  - `unit_ide` "ide run config": 글 읽기 · 범위 거절 6 · 세션 계획 (클라이언트 4 · 흉내 인자) · 실행 구성 저장 → 다음 실행 · 메뉴 이름.
  - 그 밖의 IDE 목록 시험 (탐색기 · 문제 · 찾기 결과 · 시작 화면 누르기) 은 떼기로 바꾼 뒤 그대로 통과.
