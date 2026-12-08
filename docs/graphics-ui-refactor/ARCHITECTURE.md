# GraphicsUI 통합 아키텍처

> 결정: [ADR-0174](../adr/0174-graphics-ui-integration.md). 모듈 경계의 정본은 [01-ARCHITECTURE](../01-ARCHITECTURE.md) 2장 —
> 이 문서는 GraphicsUI 통합 부분만 자세히 적는다. `[계획]` = 아직 없는 것.

## 1. 계층과 의존 방향

요청의 개념 구조 (Foundation → … → GraphicsUI Integration → GraphicsUI → GraphicsSDK) 를 실제 Genesyra 모듈에 맞춘 것:

```text
                     apps/client (GenesyraClient)                         apps/server (GenesyraServer)
                     ├─ studio/  StudioHome (ImGui)                                 ← GraphicsUI 를 모른다 (CMake 검사)
                     ├─ ui/      ImGui 패널 · GraphicsUiImGuiBridge (과도기 렌더)
                     └─ presentation/ (ECS → RenderWorld)
                          │            │                 │
             ┌────────────┘            │                 └──────────────┐
             ▼                         ▼                                ▼
   editor/ (GenesyraEditor — ImGui)   uihost/ (GenesyraUiHost)          render/ (GenesyraRender)
   editor/gui (GenesyraStudioGui —      ├─ UiHost (응용 호스트)            ├─ rhi · renderer · imgui
     GraphicsUI 화면: StudioHomeScreen) │
   editor/services (UI 무관)           │
                                       ├─ InputRouting                  └─ graphics_sdk ─► GraphicsSDK::Core (681f0b33)
                                       └─ ITextMeasure                                       (프로세스에 하나)
                                              │
                                              ▼
                                   GraphicsUI::Core (external/graphics-ui · 6a74c49)
                                   — GPU · OS 창 · SDK · ImGui 를 모른다
   foundation · script · ui (게임 UI 모델) · core · network · platform: GraphicsUI 를 모른다
```

| 모듈 | 링크해도 되는 것 | 안 되는 것 (검사) |
|---|---|---|
| `uihost/` (GenesyraUiHost) | Foundation · Platform (common 의 이벤트 · 키 타입) · GraphicsUI::Core | Core (ECS) · Network · Render · Editor · EditorServices · ImGui — `sbx_forbid_link` · check_includes (`uihost` 모듈 방향 · 금지 헤더) |
| `apps/client` | 전부 (uihost 포함) | — |
| Foundation · Script · GameUI · Core · Network · Platform · Render · EditorServices · Crash · Process · sbx · net_probe · Server | 그대로 | GenesyraUiHost · GraphicsUICore (`sbx_forbid_link`), `<graphics-ui/…>` 헤더 (check_includes `graphics-ui`) |
| `editor/gui/` (GenesyraStudioGui — UI-R2-01, ADR-0175) | Editor Services · uihost · GraphicsUI Core | ImGui · Render · Network · 나머지 editor/ (ImGui 패널) — check_includes 하위 경로 규칙 · sbx_forbid_link |
| `editor/` (그 밖 — ImGui 패널) | 그대로 (ImGui) | GraphicsUI 헤더 |

## 2. 프레임 · 스레드

UI 스레드 = 메인 스레드 (Application::frame). GraphicsUI Core 는 만든 스레드에서만 쓴다 (다른 스레드 = `wrong_thread`).

```text
Application::frame
  pollEvents → InputSystem.consume → ImGuiLayer.feed → ImGui::NewFrame                (기존)
  [홈 · --ui graphicsui]
    UiHost.feed(events)        직전 frame 의 LayoutFrame 으로 hitTest → InputDispatcher (그린 자리 = 누르는 자리)
    UiHost.frame(DisplaySize)  1. StateStore.drain()  — 작업자 StateSender 의 값 (도착 순서, 지난 세대 거절)
                               2. 화면.layout → LayoutCache.measure → arrangeLayout
                               3. 화면.paint → buildDisplayList
    drawDisplayList(…, ImGui::GetBackgroundDrawList())   과도기 렌더 (ImGui 창이 그 위에)
    GuiStudioHome.takeIntent → StudioHomeAction → ImGui 홈과 같은 처리
  ImGui::Render → 렌더러 (GraphicsSDK)                                                   (기존)
```

- 좌표: 배치 · 그리기 명령 · hit-test 는 **UI 단위** (= 창 논리 단위 ÷ 배율). 배율은 ImGui 와 같은 값 (contentScale × 사용자 uiScale —
  ImGuiLayer 의 FontScaleDpi) 이라 두 UI 가 같은 크기로 보인다. 창과 주고받는 것 (포인터 · 화면 크기 · IME 자리) 만 호스트가 바꾸고, 렌더
  어댑터가 배율을 곱해 그린다 (UI-R1-09).
- 작업자 → UI: `UiHost::sender()` 의 `StateSender` 복사본만 다른 스레드로 넘긴다. 값은 다음 `frame()` 에서 적용된다.
- 시뮬레이션 (30 TPS, 별도 스레드) 과 무관하다 — UI 가 보는 월드 데이터는 지금과 같이 복제된 클라이언트 월드 · 서비스에서 읽는다.
  결정론 · 골든 WorldHash 에 닿지 않는다 (04 — UI 는 Simulation 밖).

## 3. 렌더 경로 — GPU 층과 과도기 브리지 (ADR-0282)

화면은 한 frame 의 묶음 (홈 · 설정 = DisplayList 하나, 작업 공간 = chrome · 패널마다 DisplayList (원점) · overlay) 을
`appshell::GraphicsUiPresenter` 에 넣는다. presenter 가 `uihost::DisplayListComposer` 로 DisplayList 하나로 합치고 (자르기 = 조각 노드의
clip_to_bounds), 창 렌더러의 GPU 층이 있으면 그것으로, 없으면 과도기 브리지로 그린다.

| | GPU 층 (UI-R1-10 — 기본) | 과도기 브리지 (폴백) |
|---|---|---|
| 그리기 | 합친 DisplayList → GraphicsUI SdkRenderer (Genesyra 의 gfx::Device · 그래픽 큐를 빌린다 — EXTERNAL) → 창 크기 RGBA8 텍스처 (투명으로 지우고) → ImGui 렌더러의 외부 텍스처 → ImGui 배경 그리기 목록에 이미지 하나 | 합친 DisplayList → ImDrawList → render/imgui (UIPass) |
| 언제 | 창 렌더러가 있고 SdkRenderer 가 장치의 백엔드를 받고 글꼴이 등록될 때 | 헤드리스 · Metal (업스트림 거절) · Windows 밖 (글리프 공급자 없음) · GPU 층 실패 (경고 한 번) · `GENESYRA_GUI_BRIDGE=1` |
| 백엔드 | D3D12 (검증) · Vulkan (연결만 — 사용자 결정, 업스트림 검증 뒤) | D3D12 · Vulkan · Metal |
| 글자 | DirectWrite (FontId 1 = 맑은 고딕 → Segoe UI). 측정은 ImGui 그대로, 그릴 때 em = 크기 × unitsPerEm / (asc − desc) (맑은 고딕 0.752) | ImGui 글꼴 아틀라스 (한글 대체 글꼴) — `GuiImGuiTextMeasure` |
| 합성 | SdkRenderer 의 곱하지 않은 RGBA × ImGui 의 알파 혼합 — 통과 영역 (월드) 이 비친다. 남은 ImGui 창은 그 위 | 같은 ImDrawList 순서 |
| GPU 자원 · 펜스 · 스왑체인 | 텍스처 하나 (창 크기, 크기가 바뀌면 다시 — 지연 해제). 펜스 · 스왑체인은 Genesyra 렌더러 것, SdkRenderer 는 같은 큐에 제출 | 새로 만들지 않는다 — ImGui 렌더러 것 |
| 장치 손실 | UI-R1-11 | ImGui 렌더러의 복구 (ADR-0173) |
| ImGui 없는 창 (ADR-0285) | GenesyraIDE · GenesyraHub — `GuiWindowHost`: 글자 재기 = 글꼴 파일 (`uihost::FontTextMeasure`, ImGui 와 같은 값), 층 텍스처를 창 렌더러가 바탕 위에 직접 덮는다 (`render::TextureOverlayPass`) | 층이 없는 곳 (Metal · `GENESYRA_GUI_BRIDGE`) 은 host 안에서 예전 ImGui 길 |
| ImGui 삭제 (ADR-0288 · 0289 — 2026-12-08) | Studio · Client 의 frame 도 ImGui 없이 (게임 렌더러가 층을 월드 위에), 대체 길 · ImGuiLayer · 브리지 · ImGui 렌더러 · 테마 · external/imgui 를 지웠다 — 층이 없으면 UI 없음 | 지웠다 |
| 그림 (`DrawImage` — ADR-0283) | 저장소의 그림을 GraphicsSDK 로 직접 올려 (같은 큐 · RHI 업로드 링 밖) `registerExternalImage` — 합성기가 논리 → 렌더러 핸들로 바꾼다, 못 올린 그림은 버린다 | 그림마다 ImGui 사용자 텍스처 (`GuiBridgeImages`) — resolver 가 `AddImage` |

**그림 (ADR-0283)**: 패널은 GPU 를 모르니 `uihost::GuiImageStore` (CPU RGBA8 + 논리 `ImageHandle`, `PanelContext::images`) 의 핸들만 낸다. 앱
(Studio) 이 저장소 하나를 갖고 loader (`render::loadPng`) 를 건 뒤 작업 공간 · presenter 에 같은 것을 준다. presenter 의 `begin` 이 GPU 층이면
`syncImages` (revision 이 바뀔 때만 — 새 것 올리기 · 없어진 것 내리기) + 합성기 `setImageMap`, 브리지면 `GuiBridgeImages::sync`.

## 4. 소유권 · 수명

- `UiHost` 가 ComponentTree · StateStore · InputDispatcher 를 소유하고, 파괴 때 입력 → 상태 → 트리 순으로 닫는다.
- 화면 (IUiScreen) 은 호스트보다 오래 살거나 `setScreen(nullptr)` 뒤에 사라진다 (핸들러가 화면을 가리킨다). Application 은 화면을
  호스트보다 먼저 선언한다 (역순 파괴 — 호스트가 먼저).
- 화면 바꾸기 = 빈 트리 게시 → 지난 세대의 포커스 · 캡처 · 구독 · 작업자 메시지가 무효 (`stale_handle`).
- `DisplayList` · `LayoutFrame` 은 다음 `frame()` 까지 유효 (호스트 소유).

## 5. 선택 실행 · 입력 중복 방지

- 기본 UI 는 GraphicsUI (ADR-0284 — 그 전에는 `--ui graphicsui` 선택 실행), `--ui imgui` 는 기존 ImGui 홈 · 셸 (UI-R10 까지). 홈 → 프로젝트에
  들어가면 GraphicsUI 작업 공간 (ADR-0179 — "기존 UI 로" 로 ImGui 셸, 같은 Application 흐름 — enterProject).
- GraphicsUI 홈이 그려지는 동안 ImGui 홈 창은 없다 — 같은 클릭을 두 UI 가 처리하지 않는다. 앱 단축키 (명령 · Ctrl+N 등) 는
  CommandService 로 그대로 (두 홈이 같은 명령을 쓴다).
- "기존 UI 로" → 트리를 비우고 ImGui 홈. GraphicsUI 오류 → 로그 + ImGui 홈 (사용자는 계속 쓸 수 있다).

## 6. 확장 지점 [계획]

| 단계 | 어디에 무엇을 |
|---|---|
| UI-R2 | Studio 화면을 editor/ 의 새 하위 경로로 (GraphicsUI 허용 — ADR), GXML/GCSS 생성물 · 테마 토큰 |
| UI-R4 | render 의 외부 렌더 타깃 (S-02) → GUI-UP-02 이미지 명령으로 합성 |
| UI-R7 | ui/ (게임 UI 모델) 는 그대로 두고, 그리기 · 입력 어댑터만 GraphicsUI 로 (P9-07 뒤) |

## 7. 전환 위험

| # | 위험 | 영향 | 대응 |
|---|---|---|---|
| W1 | GraphicsUI 가 안정 API 가 아니다 (0.0.1, P10 진행 중 — 작업 중에도 fa1e371 이 들어왔다) | API 변경이 Genesyra 전체로 번진다 | 공개 헤더만 · uihost 에서 흡수 · 갱신은 단독 커밋 (DEPENDENCY_CONTRACT 3장) |
| W2 | GraphicsSDK 고정 충돌 (9ae01bb7 vs 95967d2e) — **풀림** (2026-12-03, 둘 다 681f0b33 — ADR-0254) | SdkRenderer 를 가져오는 일만 남음 | 과도기 경로 · UI-R1-10 |
| W3 | P9-06 물리 GPU surface resize 메모리 증가 | 분리 창 · 반복 resize · Viewport | 고정 Viewport 시험으로 대신하지 않는다, UI-R4-05 · R8-05 를 GUI-UP-10 뒤로 |
| W4 | P9-07 게임 런타임 UI 미진행 | 게임 UI 전환 불가 | UI-R7 Blocked, ui/ 유지 |
| W5 | 코드 편집기 · 메뉴 · DnD · 이미지 명령 없음 | Studio 의 절반 이상이 막힌다 | GUI-UP-02 ~ 05, 그동안 ImGui 유지 (선택 실행) |
| W6 | 과도기 경로가 ImGui 에 기댄다 — GPU 층 (ADR-0282) 도 합성은 ImGui UI 패스 | ImGui 제거 (UI-R10) 가 남은 ImGui 창 · 창 패스 합성을 기다린다 | GPU 층이 기본, 브리지는 폴백 — UI-R10 에서 둘 다 정리 |
| W7 | 두 UI 공존 중 상태 · 입력 중복 | 같은 입력을 두 번 처리 | 화면 단위로 한쪽만 (5장) |
| W8 | 글자 측정 차이 (ImGui 아틀라스 vs DirectWrite) — GPU 층은 측정 ImGui · 그리기 DirectWrite | 글자 너비 · 기준선이 조금 다를 수 있다 | 같은 글꼴 · 같은 크기 기준 (em 배율 — ADR-0282), 사람 QA Q-08. 픽셀 기준 이미지는 측정을 GraphicsUI 글자 서비스로 바꾼 뒤 (GUI-UP-07) |
