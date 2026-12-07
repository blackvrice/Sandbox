# ADR-0196. 게임 UI 문서 형식 — Sandbox 형식 (ui/ JSON) 을 정본으로 두고, GraphicsUI 는 그리기 · 입력 · 디자이너 화면만 (UI-R6-01)

- 상태: **Accepted** · 날짜: 2026-11-29
- 관련: [ADR-0079](0079-game-ui-runtime-declarative-documents-renderer-adapter.md) (게임 UI 문서 · 렌더러 어댑터),
  [ADR-0101](0101-core-links-gameui-for-project-check.md) (프로젝트 검사), [ADR-0145](0145-ui-designer-model-editor-services-uses-ui.md) (디자이너 모델),
  [ADR-0174](0174-graphics-ui-integration.md) (GraphicsUI 통합), [ADR-0175](0175-studio-gui-location-gxml-adoption.md) (GXML · GCSS 도입 — AOT)

## 맥락

UI-R6-01 은 게임 UI 를 GraphicsUI 의 GXML · GCSS 로 옮길지 정한다. 선택지: **(a)** GXML 로 옮기고 변환기를 준다, **(b)** Sandbox 형식을
유지하고 GraphicsUI 는 렌더 · 입력 (· 디자이너 화면) 만, **(c)** 둘 다 읽는다. 조건: 기존 프로젝트의 UI 데이터를 잃지 않는다.

조사 (Sandbox 지금 브랜치 · GraphicsUI `fa1e371` 벤더링 사본):

| | Sandbox 게임 UI 문서 (`ui/` — ADR-0079) | GraphicsUI 문서 (GXML · GCSS → Document / DocumentIr) |
|---|---|---|
| 노드 | 13 — panel · text · image · button · progress · list (바인딩 목록의 반복 틀) · checkbox · toggle · slider · textinput · dropdown · tabs · scroll | 8 — Window · Panel · StackPanel · Grid · FlexPanel · TextBlock · TextBox · Button (+ Component · Template · Use). 목록 · 스크롤 · 고르기 · 진행 · 이미지 노드 없음 (`document.hpp` `DocumentKind`) |
| 배치 | 화면 기준 앵커 (min · max 비율) + offset + 크기, 안쪽은 쌓기 (row · column · gap · align) · wrap · fit · list · scroll | 흐름 배치 (stack · grid · flex) · 너비 · 높이 · padding — 앵커 개념이 없다 |
| 데이터 | 바인딩 식 `var:` · `session:` · `component:<id>.<칸>` (U4 — 콘텐츠 칸을 검사), 글자 인자, 문자열 키 `@키` (번역 — v0.7 M4) | StateStore 필드 (`text_field` · `enabled_field`) · 계산 값 — 호스트가 필드를 등록 |
| 행동 | `signal` · `action` (서버가 권한 · 값을 확인) · `ui show/hide/toggle/theme` · `game start/restart/abort` | `command` 이름 → 호스트의 C++ 콜백 (Invoke · Edit) |
| 스타일 | `styles.json` (색 · 테두리 · 글자 크기 · 여백) + 테마 (덮기) | GCSS 규칙 (선택자 · 상태) · 토큰 |
| 검사 · 한도 | U1 ~ U8 (`sbx check` · 프로젝트 검사 · 팩 검사), 노드 512 · 깊이 16 · 문자열 1 KiB · 문서 256 KiB — 순수 데이터, 코드 없음 | 등록 스키마 · LSP 진단 (VS Code), IR 8 MiB 한도 · `loadDocumentIr` 는 콜백 없이 전체 검증 |
| 만드는 길 | 런타임에 JSON 을 읽는다 — Studio · `sbx` 에 별도 도구 없음. 디자이너 (UiDesignService) 가 같은 JSON 을 편집 (런타임과 다른 형식 없음) | `.gxml` · `.gcss` → Python 3.11 컴파일러 (`gxmlc`) → C++ 헤더 (AOT) 또는 `.guir`. 배포 빌드에 파서 · Python 이 없다 (ADR-0175) |
| 있는 데이터 | 예제 5 파일 (campfire · omok · rabbit_guard (+ styles) · tictactoe) + 사용자 프로젝트의 `presentation/ui/` | 없음 |
| 게임 런타임 | 클라이언트 `GameUiLayer` (배치 · 입력 · 바인딩) → `IUiRenderer` 어댑터 (지금 ImGui 그리기 목록) | GraphicsUI 게임 런타임 UI (P9-07 — HUD · 월드 UI · 게임패드 · 권한 · 쿼터) **미진행** (GUI-UP-11), API 0.0.1 개발 스냅숏 (GUI-UP-12) |

## 결정

**(b) — Sandbox 게임 UI 문서 (`presentation/ui/*.json` · `styles.json`) 가 계속 정본이다.** GraphicsUI 는 게임 UI 를 **그리고 입력을 받는 쪽** 과
**Studio 의 디자이너 화면** 에만 쓴다. GXML · GCSS 는 Studio 의 정적 화면 (ADR-0175) 의 형식으로 남고 사용자 게임 UI 형식이 되지 않는다.

1. **까닭.**
   - 표현력: GXML Core 노드로는 기존 문서를 옮길 수 없다 — list · scroll · checkbox · toggle · slider · dropdown · tabs · progress · image 와
     앵커 배치가 없다. (a) 의 변환기는 손실이 생긴다 (기존 데이터 보존 조건 위반).
   - 만드는 길: 제작자의 게임은 Sandbox 의 CMake 로 빌드되지 않는다 — 런타임에 읽는다. GXML 은 Python 3.11 컴파일러가 필요한데 배포 빌드
     (Studio · `sbx`) 에 Python 을 넣지 않는다 (ADR-0175). `.guir` 를 읽는 길은 있지만 만들 도구가 제작자 손에 없다.
   - 안전: 지금 문서는 순수 데이터 + 한도 (U7) + 서버가 확인하는 행동이다. GXML 의 command 는 호스트 C++ 콜백 이름이라 사용자 문서용 권한 ·
     쿼터 모델은 P9-07 (미진행) 의 일이다.
   - 검사 · 번역 · 테마 · 디자이너: U1 ~ U8 이 `sbx check` · 프로젝트 검사 · 팩 검사에 이미 묶여 있고 (ADR-0101), `@키` 번역 · 테마 · 디자이너
     (UiDesignService — 같은 JSON) 가 이 형식 위에 있다.
   - 안정성: GraphicsUI 는 0.0.1 개발 스냅숏이고 게임 런타임 UI 가 없다 — 사용자 데이터 형식을 거기에 묶지 않는다.
2. **(c) 둘 다 읽기는 하지 않는다** — 검사 · 바인딩 · 권한 · 디자이너가 두 벌이 된다. 다시 볼 조건: GraphicsUI 가 P9-07 (사용자 문서의 런타임
   로드 · 권한 · 쿼터 · 게임패드) 과 안정 API (P10-04 · 05) 를 내고, 문서 노드가 앵커 · 목록 · 입력 컨트롤을 덮을 때 — 그때 새 ADR (가져오기
   방향 · 왕복 시험).
3. **GraphicsUI 와의 이음매 = `ui::IUiRenderer`** (ADR-0079 4 — fillRect · strokeRect · text · image, clip). 배치 · 바인딩 · 입력 라우팅은
   `ui/` 그대로. GraphicsUI 쪽 어댑터는 `IUiRenderer` → GraphicsUI DrawCommand (FillRect · DrawText · clip — 테두리는 네 FillRect, image 는
   텍스처 경로 (UI-R1-10) 전까지 대체 색).
4. **디자이너 (UI-R6-03) = 작업 공간의 C++ 패널** (`editor/gui` — 다른 패널과 같은 IUiScreen) 이 UiDesignService (같은 JSON · 같은 검사 ·
   되돌리기) 를 부른다. 미리보기 = `ui/` 배치 엔진 → 위 어댑터로 그 패널의 PaintList 에. 이 어댑터는 게임 런타임 (UI-R7-01) 이 GraphicsUI
   렌더러를 쓰게 될 때 같은 것을 쓴다.

## 결과

- **기존 데이터는 바뀌지 않는다** — 형식 · 파일 · 검사 · contentHash 밖 (presentation/) 그대로, 마이그레이션이 없다.
- UI-R6-02 (변환기 · 왕복 시험) 는 **변환기 대신 왕복 시험** 으로 바뀐다: 예제 · 템플릿의 UI 문서 전부 — 읽기 (parseUiDocument) → 디자이너가
  다시 쓰기 → 다시 읽기가 같은 문서 · 편집하지 않은 저장은 바이트 그대로 (디자이너가 데이터를 잃지 않는다).
- UI-R6-03 은 막히지 않는다 (어댑터 · 패널 — GPU 텍스처가 필요한 이미지 미리보기만 UI-R1-10 뒤). UI-R7 은 여전히 GraphicsUI P9-07 · R1-10 을
  기다리지만 형식 결정 때문에 막히지 않는다.
- FEATURE_MATRIX 18 (UI 디자이너) · 게임 UI 문서 · 배치 줄의 "보류 — 형식 결정" 을 이 결정으로 바꾼다.
