# ADR-0283. GraphicsUI 화면의 그림 (DrawImage) — 그림 저장소 · GPU 층 업로드 · 브리지 텍스처, 에셋 패널 (썸네일)

- 상태: **Accepted** · 날짜: 2026-12-08
- 관련: [ADR-0282](0282-graphics-ui-gpu-layer-window-drawing.md) (GPU 층 · 합성기 · presenter), [ADR-0146](0146-asset-browser-refs-move-trash-thumbnails-reload.md) (ImGui 에셋 창),
  [ADR-0271](0271-studio-project-explorer-panel.md) (프로젝트 탐색기) · [ADR-0272](0272-studio-panel-drag-drop.md) (패널 사이 끌어다 놓기),
  문서 [ARCHITECTURE](../graphics-ui-refactor/ARCHITECTURE.md) 3장 · [TASK_REGISTRY](../graphics-ui-refactor/TASK_REGISTRY.md) UI-R3-04

## 맥락

GraphicsUI 작업 공간에는 ImGui "에셋" 창 (썸네일 · 가져오기 · 옮기기 · 다시 읽기 · 지우기 · 끌기 원천 — ADR-0146) 에 맞는 패널이 없었다 (UI-R3-04
Blocked — "텍스처 핸들 → UI 이미지"). GraphicsUI Core 에는 `DrawImage` (논리 `ImageHandle` · UV · 틴트) 가 있고 SdkRenderer 는 같은 장치의 RGBA8
텍스처를 `registerExternalImage` 로 건다. 하지만 패널 (editor/gui) 은 GPU · ImGui · render 를 모르고 (경계 규칙), 화면은 GPU 층 (SdkRenderer) 또는
과도기 브리지 (ImDrawList) 어느 쪽으로도 그려진다 (ADR-0282). 핸들은 그리는 렌더러마다 뜻이 다르다.

## 결정

1. **그림 저장소 `uihost::GuiImageStore`** (Foundation · GraphicsUI Core) — CPU RGBA8 그림 + 논리 핸들 (owner = 저장소, value = put 마다 새 수).
   `put(key, version, pixels)` — 같은 판이면 같은 핸들, 내용이 바뀌면 새 핸들 (옛 것은 무효). `thumbnail(file, key, version, maxSide)` — 앱이 건
   loader 로 읽어 긴 변을 줄인다 (가장 가까운 픽셀), 실패도 (key, version) 으로 기억해 frame 마다 다시 읽지 않는다. `revision` 이 바뀔 때만 그리는
   쪽이 훑는다. 상한: 그림 1024 · 한 변 4096.
2. **패널은 논리 핸들만** — `PanelContext::images` (앱이 건다). 패널은 `DrawImage{자리, 논리 핸들}` 을 낸다.
3. **그리는 쪽이 핸들을 바꾼다** — `GraphicsUiPresenter::setImages(저장소)`.
   - GPU 층: `begin` 에서 `GraphicsUiGpuLayer::syncImages` — 새 그림을 SdkRenderer 에 올리고 (`GraphicsUiSdkRenderer::uploadImage` — GraphicsSDK 로
     직접: 텍스처 · 스테이징 · 영역 복사 · ShaderRead 전이 → 같은 그래픽 큐에 제출 → `registerExternalImage`), 없어진 것은 내린다. 합성기
     (`DisplayListComposer::setImageMap`) 가 묶음을 합칠 때 논리 → 렌더러 핸들로 바꾸고, 모르는 그림 (아직 못 올림) 은 버린다 (`droppedImages`).
     RHI 큐로 제출하지 않는다 — RHI 의 제출은 업로드 링의 프레임 구간을 그 펜스로 닫는다 (프레임 중간의 제출이 앞선 할당을 일찍 놓게 된다).
     SdkRenderer 의 프레임처럼 RHI 밖에서 같은 큐에 낸다. 기록 · 스테이징은 그 펜스가 끝날 때까지 쥔다.
   - 브리지: `GuiBridgeImages` — 그림마다 ImGui 사용자 텍스처 (ImGui 렌더러가 다음 Render 에서 올린다 — editor/ui 에셋 창의 썸네일과 같은 규칙),
     `drawDisplayList` 의 resolver 가 `AddImage` (UV · 틴트) 로 그린다.
4. **에셋 패널 `editor/gui/AssetBrowserPanel`** (작업 공간 "에셋" — 프로젝트 뒤 탭, 패널 id 22) — ImGui 창과 같은 일:
   - 목록: 썸네일 48 · 경로 · 크기 · 참조 수. 거르기 · 참조 수는 Editor Services `AssetBrowse` (ImGui 창에서 옮긴 같은 함수).
   - [가져오기 (n)] · [다시 훑기] · 고른 에셋의 id · 쓰는 곳 · 새 경로 + [옮기기] · [다시 읽기] · [지우기]. 쓰는 곳이 있으면 지우기 전에 한 번 더
     묻는 메뉴.
   - 파일 일은 core/asset. 옮기기 · 다시 읽기 · 지우기 · 가져오기 = `ProjectFilesChanged` 의도 (앱이 스프라이트 · 목록을 다시 — 탐색기와 같은 길,
     두 패널을 다시 훑는다).
   - 줄 끌기를 목록 밖에 놓으면 `DropProjectFile` (value = 끈 패널) — 작업 공간이 장면 · UI 디자이너로 보내고, 결과 줄은 끈 패널에 쓴다.
   - 썸네일은 보이는 줄만 읽는다 (저장소가 경로 · sha256 으로 기억).
5. **앱** — Studio 가 저장소 하나를 갖고 (presenter 보다 오래), loader = `render::loadPng` (에셋 매니저 · ImGui 창과 같은 디코더), 작업 공간과
   presenter 에 같은 저장소를 건다.

## 결과

- 얻는 것: GraphicsUI 화면이 그림을 그린다 (GPU 층 · 브리지 둘 다). UI-R3-04 Done — 작업 공간에서 ImGui 에셋 창 없이 에셋을 다룬다. 같은 저장소를
  UI 디자이너 미리보기의 image (R6-03) · 게임 UI (R7) 가 쓸 수 있다.
- 잃는 것: 그림마다 GPU 텍스처 하나 (썸네일 48 × 48 이면 약 9 KB — 계산값) 와 CPU 사본 (저장소). 처음 보이는 frame 에 GPU 층은 그 그림을 한 frame
  늦게 그릴 수 있다 (저장소 → 다음 begin 의 sync).
- 검증: `unit_uihost` 저장소 (핸들 · 판 · 썸네일 · 실패 기억 · revision) · 합성기 그림 지도, `unit_client` 브리지 (DrawImage → AddImage, 모르는 그림 ·
  resolver 없음), `render_tests_warp` (D3D12 WARP · Debug Layer — 저장소의 2 × 1 그림을 층에 올려 DrawImage 로 그리고 읽어 본다 · 내리기),
  `unit_client_dock` 에셋 패널 (썸네일 · DrawImage · 거르기 · 가져오기 · ↑↓ · 다시 읽기 · 옮기기 · 지우기 묻기 · 장면에 끌어 놓기) + app (앱이 준
  프로젝트 · 실제 PNG 의 썸네일). 실제 창은 사람 QA (Q-08).
