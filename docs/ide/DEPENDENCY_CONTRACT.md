# GenesyraIDE 의존 계약

검사: 링크는 루트 `CMakeLists.txt` 의 `sbx_forbid_link` (구성 단계), include 는 `tools/check_includes.py`.

| 타깃 | 링크해도 되는 것 | 링크하면 안 되는 것 |
|------|------------------|----------------------|
| GenesyraIDE | GenesyraIdeGui · GenesyraIdeServices · GenesyraAppShell · GenesyraPlatform · GenesyraRender · sbx_imgui (앱 셸의 대체 길로만 — 기본 길은 ImGui 없음, ADR-0285) | GenesyraNetwork · GenesyraEditor (ImGui 패널) · GenesyraStudioGui · 클라이언트 코드 |
| GenesyraIdeGui | GenesyraIdeServices · GenesyraGuiKit · GenesyraUiHost | GenesyraNetwork · GenesyraRender · GenesyraEditor · GenesyraStudioGui · GenesyraAppShell · imgui |
| GenesyraIdeServices | GenesyraEditorServices (→ Core · Script · Foundation) | GenesyraNetwork · GenesyraPlatform · GenesyraRender · GenesyraEditor · GenesyraUiHost · GraphicsUI · GenesyraGuiKit · GenesyraAppShell · imgui |
| GenesyraGuiKit | GenesyraEditorServices · GenesyraUiHost | GenesyraNetwork · GenesyraRender · GenesyraEditor · GenesyraStudioGui · imgui |
| GenesyraAppShell | GenesyraPlatform · GenesyraUiHost · GraphicsUI · imgui | GenesyraCore · GenesyraNetwork · GenesyraEditor · GenesyraEditorServices · GenesyraStudioGui · GenesyraGuiKit |
| GenesyraServer | (그대로) | 위 다섯 라이브러리 전부 |

| 경로 | include 해도 되는 것 |
|------|----------------------|
| `ide/services/` | foundation · script · core · editor/services · ide/services (GraphicsUI · platform · render · ImGui 금지) |
| `ide/gui/` | foundation · script · core · editor/services · editor/gui (공용 컨트롤만 — Studio 패널은 링크 경계가 막는다) · ide · uihost · platform/common · GraphicsUI |
| `apps/ide/` | apps 규칙 + ImGui · 창 · 그래픽 API 헤더 금지 (check_includes — 창 frame 은 apps/shell 의 GuiWindowHost, ADR-0285) |
| `apps/shell/` | apps 규칙 (전부) — 링크 경계가 좁힌다 |

순환 없음: ide → editor/services · editor/gui (GuiKit) → uihost → platform · foundation. editor 는 ide 를 모른다.
