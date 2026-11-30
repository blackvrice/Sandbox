# ADR-0213. 여러 파일 찾기 — Ctrl+Shift+F, 작업 공간 (팩 · 의존 팩 · drafts) 에서, 결과는 참조 목록과 같은 줄 (UI-R5-04 완료)

- 상태: **Accepted** · 날짜: 2026-11-30
- 관련: [ADR-0209](0209-code-editor-find-replace-bar.md) (파일 안 찾기 · 바꾸기), [ADR-0207](0207-workspace-script-index-navigation.md) (참조 목록 ·
  누르면 그 자리), [ADR-0208](0208-workspace-script-drafts-rename-inline-input.md) (drafts · 떠 있는 입력 칸)

## 맥락

UI-R5-04 (검색 · 치환 · 다중 파일 · Undo) 의 남은 칸은 다중 파일이었다. 파일 안 찾기 · 바꾸기 (한 되돌리기 단계) 는 ADR-0209 로 했다.
여러 파일의 글은 콘텐츠 DB (팩 · 오버레이) 와 패널의 drafts 에 있고, 그 묶음 = 진단 · 완성 · 색인이 쓰는 `scriptWorkspace` (그 스크립트의
팩 + 의존 팩의 스크립트, drafts 적용) 다. ImGui 편집기에는 여러 파일 찾기가 없다.

## 결정

1. **열기.** 스크립트 편집기에서 Ctrl+Shift+F (macOS Cmd+Shift+F) — 편집기는 Shift 가 있는 Ctrl+F · H 를 받지 않고 소비자에게 넘긴다.
   패널이 떠 있는 입력 칸 (ADR-0208) 을 연다 — 처음 글은 고른 한 줄 글, 없으면 캐럿의 이름.
2. **찾기는 앱이** (`runGuiScriptAnalysis` — 색인 물음 `Search`, 찾을 말은 `newName` 칸): `scriptWorkspace(…, drafts)` 의 파일마다 글 안에서
   (대소문자 무시는 ASCII — 편집기의 찾기와 같다, 줄을 넘는 말은 없음), 처음 500 곳. 결과 = `ScriptReference` (id · 경로 · 바이트 · 줄 ·
   미리보기) → `setSearchResults(말, 결과, 상한)`.
3. **보이기.** 참조 목록과 같은 자리 · 같은 누르기 (navigateTo — 다른 스크립트면 drafts 를 따라 연다): 머리 "찾기 'x' — n 곳 · 파일 m 개"
   (상한이면 "(처음 것만)"), 줄 "path:줄  미리보기". 없으면 안내 줄.
4. **[계획]** 여러 파일 바꾸기 · 정규식 · 낱말 단위 · 팩 밖 (작업 공간이 아닌 팩) 찾기 — ImGui 편집기에도 없다.

## 결과

- 시험 (`unit_client` "content panel (ADR-0213)", ContentLoader 로 읽은 팩 두 파일): Ctrl+F (Shift 없이) 는 파일 안 찾기 줄, Ctrl+Shift+F 의
  처음 글 = 캐럿의 이름 "twice", 4 곳 · 파일 2 개, 대소문자 무시, util 결과를 누르면 그 파일의 그 자리 (작은 문제 칸은 휠로 내려), 고친 util 을
  drafts 에 두고 tick 에서 찾으면 보관한 글에서 찾는다, 없으면 안내.
- 같이 고친 것: 색인 물음의 집합 초기화가 칸 하나를 빼먹고 있었다 (`ScriptNavRequest{kind, id, text, offset}`) — GCC 의
  -Wmissing-field-initializers (CI -Werror) 를 피하려 모두 채웠다.
- UI-R5-04 완료 (검색 · 치환 · 다중 파일 · Undo).
