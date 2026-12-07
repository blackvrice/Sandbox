# ADR-0220. SandboxIDE 탐색기 파일 조작 · 맥락 메뉴 (IDE-P4-05 · P4-06)

- 상태: **Accepted** · 날짜: 2026-11-30
- 관련: [ADR-0167](0167-studio-ux-creator-workflow-tasks.md) (ProjectFiles — Studio "프로젝트" 창의 파일 조작), [ADR-0215](0215-workspace-menu-bar-overlay-manager.md)
  (메뉴 바 — GraphicsUI OverlayManager), [ADR-0217](0217-sandbox-ide-separate-executable-shared-gui-libraries.md), [docs/ide](../ide/README.md)

## 맥락

SandboxIDE 탐색기는 트리를 보이고 파일을 열기만 했다. 파일을 만들거나 이름을 바꾸려면 다른 도구가 필요했다. Studio (ImGui "프로젝트" 창) 는
`editor/services/ProjectFiles` 로 새 폴더 · 이름 바꾸기 · 옮기기 · 복제 · 휴지통을 한다. 경로 규칙 (P4 이름 · '..' · 절대 경로 · 심볼릭 링크 ·
숨김) 과 지킴 (sandbox.project.json · 맨 위 content · assets · worlds), 에셋 .meta 동행 · 참조 고침이 거기 있다.

## 결정

1. **파일을 쓰는 일은 ProjectFiles 로만** — IDE 가 규칙을 다시 만들지 않는다. 새 빈 파일 함수 `createProjectFile` 을 ProjectFiles 에 더한다
   (새 폴더와 같은 이름 · 경로 규칙, 이미 있으면 거절, 원자적 쓰기).
2. **맥락 메뉴 = GraphicsUI OverlayManager** — DockWorkspace 의 메뉴 바와 같은 관리자 (`DockWorkspace::openContextMenu`).
   - 바깥 누르기 · Esc 닫기 · ↑↓ Enter 는 OverlayManager 가 한다.
   - 고른 항목은 메뉴 바와 같이 `takeMenuCommand` 로 온다. 소비자가 id 를 겹치지 않게 둔다 — IDE 는 같은 Command 표.
   - 메뉴 바가 없는 작업 공간도 맥락 메뉴를 열 수 있다.
3. **탐색기 (IdeListPanel · IdeWorkspace)**
   - 오른쪽 누르기 = 그 줄을 고르고 (열지 않는다) 맥락 메뉴를 그 자리에. 빈 곳이면 맨 위. Shift+F10 = 고른 줄 아래에.
   - 파일: 열기 · 새 파일 · 새 폴더 · 이름 바꾸기 (F2) · 옮기기 · 복제 · 휴지통 (Delete). 폴더: 열기 없이 같다. 빈 곳: 새 파일 · 새 폴더 · 새로 고침.
     지킴 항목의 이름 바꾸기 · 옮기기 · 휴지통은 꺼진 채 보인다. 파일 메뉴에도 새 파일 · 새 폴더.
   - 이름 · 폴더는 탐색기 머리글 아래 한 줄 글 칸 (TextField — 처음 글은 골라져 있다) 에 묻는다. Enter = 그 글, Esc · 목록 누르기 = 그만.
     대화 상자 (IDE-UP-02) 가 생기기 전의 방법이다.
4. **열린 문서**
   - 이름 바꾸기 · 옮기기 · 휴지통에 걸린 문서 (그 경로 · 그 폴더 아래) 가 고친 채면 거절한다. 출력에 그 문서를 적는다 — 저장하거나 닫은 뒤에.
   - 고치지 않았으면 닫고, 이름 바꾸기 · 옮기기는 새 경로로 다시 연다 (지금 문서였으면 지금 문서로). 휴지통이면 닫은 채.
   - 조작 뒤 트리 · 팩 색인 (pack.json) 을 다시 읽고 그 줄을 고른다. 새 파일은 연다.
5. 휴지통은 확인을 묻지 않는다 — `.sandbox/trash/<n>/` 로 옮기는 것이라 되살릴 수 있다. 출력에 옮긴 자리를 적는다.
6. **[계획]** 끌어다 놓기 (GraphicsUI DragDropManager — IDE-P4-06 의 남은 것), 휴지통에서 되살리기 UI, 경로 복사 (클립보드).

## 결과

- 얻는 것: IDE 에서 파일을 만들고 정리할 수 있다. 규칙은 Studio 와 한 곳이다. 맥락 메뉴는 GraphicsUI 의 것이다 (Sandbox 가 그리지 않는다).
- 포기하는 것: 이름은 대화 상자가 아니라 탐색기 칸에 묻는다.
- 시험
  - `unit_ide` "ide explorer (ADR-0220)":
    - 오른쪽 누르기 → context_menu 층 · 항목 수 · 줄 고르기.
    - 메뉴 누르기 → 이름 칸 (처음 글 · 치기 · Enter) · F2 · Esc 그만.
    - 새 파일 (열림 · 팩 스크립트면 언어 기능) · 이미 있음 · 탈출 거절. 새 폴더. 빈 곳 메뉴 → 맨 위 새 파일.
    - 열린 문서 이름 바꾸기 따라가기 · 고친 문서 거절 · 폴더 안 문서 옮기기 · 복제.
    - 지킴 거절 · 폴더 메뉴 · Esc 닫기. Delete → 휴지통 · 문서 닫힘.
  - `unit_editor` "project files …: 새 폴더 · 이름 바꾸기 …" 에 createProjectFile (이미 있음 · 마디 · 빈 이름 · 탈출 · 숨김 · 없는 폴더).
