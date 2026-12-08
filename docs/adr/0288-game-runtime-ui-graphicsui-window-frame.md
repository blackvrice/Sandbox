# ADR-0288. 게임 런타임 UI 와 게임 창의 UI frame 을 GraphicsUI 로 — 게임 앱에서 ImGui 를 뺀다 (UI-R7-01)

- 상태: **Accepted** · 날짜: 2026-12-08
- 관련: [ADR-0287](0287-remove-imgui-studio-ui.md) (Studio ImGui 화면 삭제 — 결정 7 "ImGuiLayer 는 아직 프레임 운반" 을 이 ADR 이 대체),
  [ADR-0285](0285-imgui-free-graphics-ui-window.md) (ImGui 없는 GraphicsUI 창 — GuiWindowHost · TextureOverlayPass), [ADR-0282](0282-graphics-ui-gpu-layer-window-drawing.md)
  (GPU 층), [ADR-0196](0196-game-ui-format-keep-sandbox-documents.md) (게임 UI 형식 유지 — GraphicsUI 는 그리기), [ADR-0250](0250-client-game-layer-library.md) (게임 앱 층),
  [ADR-0262](0262-player-application-game-layer.md) (Player 앱), 문서 [FEATURE_MATRIX](../graphics-ui-refactor/FEATURE_MATRIX.md) 3장 ·
  [TASK_REGISTRY](../graphics-ui-refactor/TASK_REGISTRY.md)

## 맥락

ADR-0287 뒤에도 게임 앱 (GameApp — GenesyraClient · GenesyraStudio 의 프레임 루프) 은 ImGuiLayer 를 프레임 운반으로 썼다: 입력을 ImGui 에
먹이고 (wantMouse · wantKeyboard), 게임 UI (HUD · 메뉴 — `GameUiImGui`) · 스크립트 글자 (`ScriptOverlay`) · Player 화면 (`PlayerScreens` ·
"알림" 창) 은 ImGui 로 그리고, Studio 의 GraphicsUI 화면은 presenter 가 ImGui 배경 목록 위 이미지 (또는 과도기 브리지) 로 놓았다. 렌더러
(`ClientRenderer`) 는 ImGui 렌더러를 붙여 그 그리기 거리를 그렸다. 사용자 결정 (2026-12-08): ImGui 대체의 남은 단계를 끝까지 — 그 앞 단계가
게임 런타임 UI (UI-R7-01) 다. Vulkan · macOS 쪽도 GraphicsUI 로 그리는 길로 바꾸되 검증은 하지 않는다 (업스트림 검증 뒤).

## 결정

1. **게임 창의 UI frame = `appshell::GuiWindowHost` (게임 창 모드 — `GameLayer`)**. `GameConfig::ui` 는 `GuiWindowHost*` (예전
   `ImGuiLayer*` · `uiRendered` 는 없다). 글자 재기 = 글꼴 파일 (FontTextMeasure — `--font` → client.json fonts → OS 묶음, ImGui 와 같은 사슬),
   배율 = 창의 DPI 배율 × 사용자 uiScale (client.json — `GuiWindowHostDesc::uiScale`), 크기 = 창의 논리 크기. 만들 때 로그 한 줄
   "GraphicsUI 창 · 글꼴 … · 배율 × N" (예전 ImGui 줄 대신 — `client_safe_mode` 가 본다). GameLaunch 가 렌더러의 GPU 층
   (`IFrameRenderer::graphicsUi`) 으로 만들고, 렌더러가 없으면 (헤드리스 · `--no-render`) 합치기만.
2. **한 frame**: beginFrame → (호스트 캡처 · 게임 UI 길) → 게임 UI · 스크립트 글자 → 호스트 화면 (Studio 홈 · 설정 · 작업 공간, Player 화면 —
   `m_config.ui->add`) → endFrame (합성기 → GPU 층) → `IFrameRenderer::render(time, world, const GpuLayerFrame*)`. 먼저 넣은 것이 아래 —
   게임 UI 는 게임 화면 위 · 도구 패널 아래 (예전 주석의 뜻 그대로, 예전 배경 목록에서는 Studio 작업 공간 위에 그려졌다).
3. **렌더러**: `ClientRenderer` 는 ImGui 렌더러를 만들지 않는다. GPU 층은 처음 `graphicsUi()` 에서 ImGui 없이 만들고, `render` 가 월드 패스 뒤
   자기 패스 (Load) 에서 층 텍스처를 덮는다 (`render::TextureOverlayPass` — 곱하지 않은 알파, 통과 영역은 월드가 비친다). `IFrameRenderer` 의
   `attachImGui` · `detachImGui` 는 없다. `FrameRendererInfo::ui` = `FrameUiStats` (층 · 크기 · Draw — 통계 패널 "UI: GraphicsUI 층 …").
4. **입력**: 호스트 UI (지난 frame 배치 — `uiCapture`) 를 먼저 보고, 게임 UI 길 (`GameUiFrame::route`) 에 그 장치를 넘긴다 (`uiWantsMouse` ·
   `uiWantsKeyboard` = 호스트 캡처). 게임 입력 캡처 = 게임 UI ∪ 호스트, 월드의 `hasPointer` = 호스트가 마우스를 쓰지 않는다, 키 다시 묶기의
   포인터 막기 = 호스트만 (`rebindPointerBlocked`). 커서 = 앱 커서 그대로 (창 frame 이 바뀔 때만 OS 에).
5. **게임 UI 그리기 (UI-R7-01)**: `ui::IUiRenderer` → `GameUiCommandRenderer` (`apps/client/ui/GameUiGraphics`) — 같은 clip 이 이어지면 PushClip 하나,
   테두리 = 안쪽 사각형 넷, 글자 = 잰 상자 (자르기는 clip), 이미지 = 머티리얼 이름 해시 색 (텍스처는 [계획] — 예전과 같다). 좌표는 논리 →
   UI 단위 (÷ 배율). 사슬에 없는 글자는 대체 글자 (GlyphCoverage — 이제 글꼴 파일의 cmap, `FontTextMeasure::hasGlyph`), 재기도 같은 글
   (`GameUiTextMeasure`). 스크립트 글자 (`ctx.label` · `drawText` · `ctx.print` 카드) = `scriptOverlayCommands` (글자 16 UI 단위).
   게임 UI 의 형식 · 배치 · 입력 · 바인딩 (ui/) 은 그대로 (ADR-0196).
6. **Player 화면**: `PlayerScreen` (uihost 화면 — GraphicsUI Core 의 Button · TextInput, 색 = 디자인 토큰 어두움) 이 홈 (경로 칸 · 열기 · 최근 게임 ·
   빼기 · 끝내기) · 오류 화면 (자세히 · 보고 묶음 · 다른 게임 열기) · 알림 카드 (게임 안에서도 — 닫기) 를 그린다. 같은 데이터 · 같은 행동
   (`PlayerAction` — `PlayerApplication::apply`). 홈 · 오류는 창 전체가 UI, 게임 안은 카드 위만 (`uiCapture`), 경로 칸의 IME · 클립보드는 창의 것.
   ImGui 테마를 쓰지 않는다.
7. **지운다**: `apps/client/ui/GameUiImGui` · `ScriptOverlay` (ImGui) · `NoticesPanel`, `PlayerScreens` 의 ImGui 그리기 (상태 · 행동 타입만 남는다),
   `drawActionPanel` · `drawKeysPanel` (호출이 없던 ImGui 창), 옮긴 이름 헤더 `apps/client/ui/ImGuiLayer.hpp` · `GraphicsUiImGuiBridge.hpp`.
   GenesyraClientGame · GenesyraStudioApp 은 sbx_imgui · GenesyraImGuiTheme 을 링크하지 않는다 (GenesyraDesignTokens · GenesyraUiHost 를).
   `tools/check_includes.py`: 게임 앱 층 (CLIENT_GAME) 은 ImGui 헤더 금지, uihost/ 는 된다.
8. **끝 보고**: "ImGui 창: …" 대신 "UI 화면: …" (`GuiWindowHost::markShown` — 그린 화면 이름, 처음 차례: Genesyra Player · 알림 · 게임 UI ·
   스크립트 글자 · Studio 홈 · Studio 설정 · Studio 작업 공간). `player_mode` 가 일반 Client 에 Studio · 진단 화면이 없는지 본다.
9. **대체 길이 없다**: 게임 창은 GPU 층을 만들 수 없으면 (글리프 공급자가 없는 OS) 또는 층이 그리지 못하면 UI 없이 그린다 (로그 한 줄).
   `GENESYRA_GUI_BRIDGE=1` (과도기 브리지) 는 게임 창에 뜻이 없다 — IDE · Hub 의 대체 길에만 남는다 (UI-R10-02 에 지운다).
   D3D12 밖 (Vulkan · Metal) 은 같은 길로 잇지만 미검증 (사용자 결정 — 업스트림이 검증한 뒤).

## 결과

- 얻는 것: GenesyraClient · GenesyraStudio 의 프레임이 ImGui 없이 돈다 — UI 하나 (GraphicsUI), 그리기 하나 (GPU 층), 글자 재기 하나 (글꼴 파일).
  게임 UI 가 Studio 작업 공간 아래에 온다.
- 잃는 것 · 바뀐 것:
  - 게임 창의 과도기 브리지 (`GENESYRA_GUI_BRIDGE`) — 층이 없으면 UI 가 없다.
  - Player 화면 · 알림은 새 화면 (같은 데이터 · 같은 행동 — 모양은 디자인 토큰). 스크립트 카드의 자리 · 너비가 UI 단위 (DPI 에 따라 커진다).
  - 통계 패널의 UI 줄 (ImGui 정점 · 텍스처 수 → GPU 층 크기 · Draw).
- 남는 것: ImGuiLayer · GraphicsUiPresenter · 브리지 · `render/imgui` · `theme/imgui` · `external/imgui` 는 IDE · Hub 의 대체 길 · 그 시험만 쓴다 →
  UI-R10-02 · 03 이 지운다.
- 시험: `unit_client` 의 새 `test_game_app_ui` (작업 공간 위 클릭은 월드에 가지 않는다 · F1 · 프레임 시간 고리 · 그린 화면 이름 · 게임 UI 명령 —
  clip 묶기 · 테두리 · 배율 · 대체 글자 · 머티리얼 색), `test_font_fallback` (실제 사슬 = 글꼴 파일 · 게임 창 모드의 배율 · 층 없음 · 화면 이름),
  `test_player_mode` (Player 홈 · 오류 · 알림 카드 — GraphicsUI 단추를 눌러 끝내기 · 다른 게임 열기 · 닫기), `test_client_script_session`
  (스크립트 글자 → 명령), 게임 UI 앱 시험 (`test_game_ui_layer`) · Studio 앱 시험 (`test_gui_*`) 은 헤드리스 창 frame 으로. 프로젝트 시험
  `player_mode` ("UI 화면:") · `client_safe_mode` ("× 2.00" — 창 frame 의 줄). 실제 창 (D3D12) 의 GPU 층 덮기는 사람 QA ([QA_CHECKLIST](../graphics-ui-refactor/QA_CHECKLIST.md) Q-09).
