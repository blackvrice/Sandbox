# Genesyra CodeEditor ↔ GraphicsUI CodeEditorModel · TextDocument — 비교 (IDE-P6-01)

> 조사: 2026-12-02 · 대상: `external/graphics-ui/include/graphics-ui/core/{code_editor,text_document,syntax,language_service}.hpp` (벤더한 판 그대로)
> 와 `editor/gui/CodeEditor` · `CodeBuffer` (ADR-0202 ~ 0233). 결정은 [ADR-0236](../adr/0236-code-editor-keep-sandbox-control-graphicsui-adapters.md).

## 1. 무엇이 어디에 있나

| 기능 | Genesyra CodeEditor (editor/gui) | GraphicsUI CodeEditorModel · TextDocument | 비고 |
|------|----------------------------------|-------------------------------------------|------|
| 글 저장 | 줄 벡터 (`std::vector<std::string>`) | Piece Table (병합 벡터) · 불변 스냅샷 · 개정 번호 | GraphicsUI 가 큰 파일 · 스냅샷 (다른 스레드 분석) 에 유리 |
| 그래핌 경계 | `textBoundaries` (GraphicsUI) | 같은 `textBoundaries` | 같은 분절 — 캐럿 자리가 다르지 않다 |
| 되돌리기 | 편집 묶음 (이어 치기 · 이어 지우기 합침, 1000) · `assign` 한 단계 | 그룹 (중첩 · 명시 begin/end · 1024 · 16 MiB) | 둘 다 됨 |
| 편집 번호 · 바뀐 줄 | `revision` · `firstChangedSince` (최근 64) | `revision` · `TextDocumentEditResult` (첫 · 끝 줄) · stale 거부 | GraphicsUI 가 더 엄격 (옛 개정 편집을 거부) |
| 캐럿 · 선택 | 하나 | 하나 (`CodeEditorSelection`) | **다중 커서 — 둘 다 없음** (IDE-P5-04 의 남은 것) |
| 옮기기 | ← → (낱말) ↑ ↓ PgUp/Dn Home (빈칸 뒤 ↔ 처음) End · Ctrl+Home/End | left · right · up · down · line_start · line_end · document · page | 낱말 옮기기 · 스마트 Home 은 Genesyra 만 |
| 키 · 단축키 처리 | 컨트롤 안 (KeyHook 으로 화면에) | 없음 — 모델 API 만 (호스트가 키를 옮긴다) | |
| IME | 호스트의 확정 글자 (UiHost 글자 대상) | 조합 세션 (preedit · 토큰 · 취소 — 이력 오염 없음) | GraphicsUI 가 조합 미리보기를 그린다 — Genesyra 는 OS 창 IME 창 |
| 그리기 | 보이는 줄만 (PaintList) — 줄 번호 · 캐럿 줄 · 선택 · 구문 색 · 밑줄 · 중단점 · 멈춘 줄 · 접기 표시 | 보이는 줄 + overscan 배치 (`layoutViewport`) · 잘린 RenderCommand | GraphicsUI 는 구문 색 · 밑줄 · 장식을 그리지 않는다 |
| 구문 색 | `ICodeHighlighter` — GenesyraScript · JSON (Genesyra) | `SyntaxHighlighter` — C++ · GXML · GCSS · 글 (증분) | **어댑터** `GuiSyntaxHighlighter` 로 GXML · GCSS 를 Genesyra 편집기에 (ADR-0236) |
| 진단 밑줄 | `CodeMark` | 없음 (language_service 는 LSP 결과 자료형만) | |
| 접기 | 들여쓰기 기준 · 행 (ADR-0210) | 없음 | |
| 찾기 · 바꾸기 | 찾기 줄 · 모두 바꾸기 (ADR-0209) | 없음 | |
| 떠 있는 목록 · 설명 · 입력 칸 | CodePopup · CodeTip · openInput (ADR-0205 · 0206 · 0208) | 없음 | |
| 줄 옮기기 · 주석 · 짝 · 서식 | ADR-0233 · 0234 | 없음 | |
| 언어 서비스 | ScriptCodeAssist (진단 · 완성 · hover · 정의 · 참조 · 이름 바꾸기 · 빠른 수정 — 프로세스 안) | `LspClientSession` (프로세스 밖 LSP 서버 · UTF-16 위치 · 버전 검증) | GenesyraScript 는 LSP 서버가 없다 — 프로세스 안 서비스가 맞다 |
| 문서마다 상태 | `CodeEditorView` (ADR-0231) | 모델 하나 = 문서 하나 | |

## 2. 판단

- GraphicsUI CodeEditorModel 은 **편집 모델 + 보이는 줄 배치** 까지다. IDE 가 쓰는 장식 (구문 색 · 밑줄 · 중단점 · 접기) 과 떠 있는 것
  (목록 · 설명 · 입력 칸 · 찾기 줄) 이 없어, 지금 바꾸면 그것들을 그 위에 다시 만들어야 한다 — 얻는 것 (Piece Table · IME 조합 · 스냅샷) 보다 크다.
- 다중 커서는 어느 쪽에도 없다 — GraphicsUI 로 바꿔도 IDE-P5-04 가 끝나지 않는다.
- 그래서 **Genesyra 컨트롤을 두고, GraphicsUI 조각을 어댑터로 꽂는다** — 첫 어댑터는 구문 강조 (GXML · GCSS). 다음 후보: 큰 파일 저장소
  (CodeBuffer 뒤를 TextDocument 로 — 측정 뒤), IME 조합 미리보기, LSP 서버가 있는 언어.

## 3. 측정 (어댑터 — `unit_client` "gui syntax adapter" MESSAGE, Debug)

| 경우 | 시간 |
|------|------|
| 5,000 줄 GXML 처음 맞추기 + 40 줄 칠하기 | 65.9 ms |
| 가운데 한 글자 편집 뒤 (그 줄부터 끝까지 한 편집 · 증분 강조) + 40 줄 칠하기 | 13.8 ms |

Release 는 재지 않았다. 편집 뒤 맞추기는 바뀐 첫 줄부터 문서 끝까지를 바꾼다 (끝 쪽 같은 줄을 빼는 것은 [계획]).

## 4. GraphicsUI 에 바라는 것 (UPSTREAM — IDE-UP-01)

다중 커서 (선택 여럿 · 같은 편집), 줄 장식 (구문 색 구간 · 밑줄 · 줄 번호 칸 표시) 을 받는 그리기, 접기 (숨은 줄 · 행 사상), 떠 있는 것의
자리 (글자 자리 → 화면), 찾기 결과 칠하기. [UPSTREAM_REQUIREMENTS](UPSTREAM_REQUIREMENTS.md) IDE-UP-01.
