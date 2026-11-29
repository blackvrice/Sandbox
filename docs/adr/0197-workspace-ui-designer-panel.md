# ADR-0197. 작업 공간 "UI 디자이너" 패널 — 같은 UiDesignService, 미리보기는 게임과 같은 그리기, 속성은 키 하나씩 (UI-R6-03)

- 상태: **Accepted** · 날짜: 2026-11-29
- 관련: [ADR-0196](0196-game-ui-format-keep-sandbox-documents.md) (게임 UI 형식 유지 · IUiRenderer 이음매), [ADR-0145](0145-ui-designer-model-editor-services-uses-ui.md)
  (디자이너 모델), [ADR-0079](0079-game-ui-runtime-declarative-documents-renderer-adapter.md) 4 (IUiRenderer), [ADR-0191](0191-workspace-shown-panes-only-models.md) (보이는 패널만)

## 맥락

ADR-0196 이 게임 UI 형식을 그대로 두고 디자이너를 작업 공간의 C++ 패널로 옮기기로 했다. ImGui "UI 디자이너" 창 (v0.10 ST-06-4) 은 문서 고르기 ·
해상도 · 배율 · 계층 · 요소 더하기 · 미리보기 (노드 테두리 · 누르면 고르기 · 끌면 오프셋) · 노드 JSON 여러 줄 칸 · 검사 · 저장 · 에셋 끌어 놓기를 한다.
GraphicsUI 의 글 칸은 한 줄 (여러 줄 편집기 — GUI-UP-04) 이고 끌어다 놓기가 없다 (GUI-UP-05). ImGui 창의 도우미 (uiDocumentFiles · fitPreview ·
pickNode · dragOffset) 는 ImGui 파일에 있어 editor/gui 가 부를 수 없었다.

## 결정

1. **같은 서비스.** `editor/gui/GameUiDesignerPanel` (pane `kUiDesigner` = 19, 장면 그룹의 콘텐츠 뒤 탭, 세 프리셋) 이 앱의 `UiDesignService`
   (ImGui 창과 같은 것 — DocumentService · 되돌리기 한 줄 · 저장 전 검사 · 원자적 쓰기) 를 직접 부른다. 의도를 거치지 않는다 — 일이 모두 서비스
   안이고 앱이 더할 것이 없다 (ImGui 창도 같다). 앱은 보일 때만 (ADR-0191) 서비스 포인터와 문서 목록 (2 초쯤마다 — ImGui 창과 같은 주기) 을 준다.
2. **도우미는 Editor Services 로** — uiDocumentFiles · kUiPreviewSizes · fitPreview · pickNode · dragOffset 를 `UiDesignService.hpp` 로 옮기고 (동작
   그대로) ImGui 창은 using 으로 부른다 (ADR-0175 의 ProjectHome 과 같은 방식).
3. **미리보기 = 게임과 같은 그리기.** `UiDesignService::drawPreview` 가 layout() 과 같은 배치 (고정 폭 글자 재기) 를 `ui::drawLayout` (게임과 같은
   그리기 · 문서 옆 styles.json — 열 때 읽는다) 으로 `UiPaintRenderer` (IUiRenderer → GraphicsUI FillRect · DrawText, zoom · origin · clip — ADR-0196 의
   이음매) 에 그린다. ImGui 창은 테두리만 그렸다 — 이 패널은 그 위에 테두리 (흐리게) · 고른 노드 (강조, 끄는 중이면 옮긴 자리) 를 얹는다. 바인딩 ·
   목록 항목 · `@키` 는 풀지 않는다 (원문 · 목록 0 개 — layout() 과 같다). 이미지는 텍스처 경로 (UI-R1-10) 전까지 대체 색.
4. **속성은 키 하나씩.** 여러 줄 JSON 칸 대신 속성 목록 ("키 — 값 JSON") + 키 칸 · 값 칸 (한 줄) · 적용 (Enter = `setProperty` — 값이 JSON 이
   아니면 거절) · 키 지우기 (`removeProperty` — kind 는 못 지운다). 새 키는 키 칸에 적고 적용. children · item 은 계층에서.
5. 그 밖은 ImGui 창과 같은 규칙: 뿌리는 옮기기 · 지우기 없음, 요소 더하기는 panel · scroll 을 골랐을 때 (‹ 종류 › — 라이브러리 13 종), 지우면 부모를
   고른다, 저장은 검사 오류가 없을 때. 에셋 끌어 놓기 (image 의 material) 는 GUI-UP-05 뒤.

## 결과

- 시험: `unit_client` "ui paint renderer" (zoom · origin · clip · 테두리 넷 · 글자 상자 · 이미지 대체 색) · "ui designer panel" (rabbit_guard hud ·
  styles 복사 — 열기 · 스타일 · 그리기 명령, 계층 누르기 · ↑↓, 뿌리 지우기 없음, 미리보기 누르기 = 그 노드 · 끌기 = 오프셋 네 칸, gap 고치기 · JSON 아닌
  값 거절 · kind 못 지움 · align 지우기, text 더하기 · 위로 · 더하기 꺼짐 · 지우기, 해상도 · 배율, 저장한 글, 되돌리기를 패널이 봄) + app (로컬 서버 ·
  프로젝트의 tictactoe hud — 숨은 탭은 목록을 만들지 않음, 탭 → 문서 › → 열기 · 그리기 · 검사 문제 없음).
- 패널 19 개 — 옛 .guidock 은 복원 거절 → `.broken` + 프리셋 (ADR-0178).
- UI-R6-03 은 일부 — 에셋 끌어 놓기 (GUI-UP-05) 가 남는다. 실제 창에서 끌어 보는 확인은 사람 QA.
