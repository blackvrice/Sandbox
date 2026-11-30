# ADR-0207. 작업 공간 스크립트 색인 — F12 정의로 · Shift+F12 참조 · Ctrl+. 빠른 수정, 작업 공간 파일 → id 는 서비스로 (UI-R5-02)

- 상태: **Accepted** (결정 3 의 "고친 것이 있으면 열지 않는다" 는 [ADR-0208](0208-workspace-script-drafts-rename-inline-input.md) 이 Superseded — drafts 에 남기고 연다) · 날짜: 2026-11-29
- 관련: [ADR-0206](0206-workspace-script-hover-signature-tip.md) · [ADR-0205](0205-workspace-script-completion-inline-popup.md) (같은 요청 · 답
  길 · 떠 있는 목록), [ADR-0136](0136-studio-script-navigation-drafts.md) (ImGui 의 색인)

## 맥락

ImGui 콘텐츠 창은 F12 (정의로 — 다른 파일이면 그 스크립트를 연다), Shift+F12 (참조 목록), F2 (이름 바꾸기 — 다른 파일은 drafts 에),
Ctrl+. (빠른 수정) 을 언어 색인 (`script::findDefinition` · `findReferences` · `renameSymbol` · `quickFixes`) 으로 한다. 작업 공간 파일
(`"scripts/a.ts"` · 의존 팩 `"@inv/scripts/b.ts"`) → 스크립트 id 바꾸기는 ImGui 패널 안의 숨은 함수였다. 작업 공간 콘텐츠 패널은 한 번에
한 항목만 고치고 drafts (다른 파일의 고친 글 보관) 가 없다.

## 결정

1. **id 바꾸기는 서비스로.** `scriptIdOfWorkspaceFile(ws, file, ownPack)` (editor/services/ScriptAssist) — ImGui 창도 이것을 부른다.
   `ScriptAssist.hpp` 가 `script/lang/LanguageIndex.hpp` 를 같이 낸다 (editor/gui 는 script/ 를 직접 include 하지 않는다).
2. **같은 요청 · 답 길.** 편집기의 KeyHook 으로 F12 · Shift+F12 · Ctrl+. (보기만 역할은 아님) → `scriptNavDue` (종류 · id · 글 · 캐럿
   바이트) → 앱 (`runGuiScriptAnalysis`) 이 ImGui 와 같은 색인 → `navigateTo` · `setReferences` · `setQuickFixes` · `setNavMessage`.
3. **정의로.** 이 항목이면 캐럿 · 포커스. 다른 스크립트면 — 고친 것이 없을 때만 — 그 항목을 열고 (`m_needLoad`) 글이 오면 그 자리로.
   고친 것이 있으면 열지 않고 알린다 (drafts 가 없어 고친 글을 잃지 않게 — ImGui 는 drafts 에 남긴다).
4. **참조.** 문제 칸에 "참조 'x' — n 곳" 과 "path:줄  미리보기" 줄 (새 참조면 그쪽으로 스크롤), 누르면 정의로와 같은 길. 목록은 다른
   스크립트로 옮겨 가도 남는다 (스크립트 종류를 떠나면 지운다).
5. **빠른 수정.** 이 파일만 고치는 것 (앱이 거른다) 을 편집기의 떠 있는 목록 (CodePopup) 으로 — ↑↓ · Enter/Tab · 누르기 = 넣기 (뒤
   편집부터 `replace`), Esc · 다른 키 · 고침 = 닫기. 없으면 안내.
6. **F2 이름 바꾸기는 [계획]** — 새 이름 칸과 다른 파일의 고친 글 보관 (drafts) 이 먼저다.

## 결과

- 시험: 콘텐츠 패널 + 앱 함수 (ContentLoader 로 읽은 팩 두 파일 — util 의 twice 를 tick 이 import): F12 같은 파일 (counter 쓰임 → 선언),
  Shift+F12 참조 둘 · 미리보기 · 줄 누르기, F12 다른 스크립트 (twice → rpg.util 을 열고 그 자리), 고친 것이 있으면 가지 않고 알림, Ctrl+.
  "twcie" → 떠 있는 목록의 "twice" 수정 · Enter, 수정이 없는 자리는 안내. ImGui 쪽 script assist · navigation 시험 그대로 통과.
- UI-R5-02 의 남은 것: F2 이름 바꾸기 · 포맷.
