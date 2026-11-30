# SandboxIDE 의존 계약

검사: 링크는 루트 `CMakeLists.txt` 의 `sbx_forbid_link` (구성 단계), include 는 `tools/check_includes.py`.

| 타깃 | 링크해도 되는 것 | 링크하면 안 되는 것 |
|------|------------------|----------------------|
| SandboxIDE | SandboxIdeGui · SandboxIdeServices · SandboxAppShell · SandboxPlatform · SandboxRender · sbx_imgui (과도기) | SandboxNetwork · SandboxEditor (ImGui 패널) · SandboxStudioGui · 클라이언트 코드 |
| SandboxIdeGui | SandboxIdeServices · SandboxGuiKit · SandboxUiHost | SandboxNetwork · SandboxRender · SandboxEditor · SandboxStudioGui · SandboxAppShell · imgui |
| SandboxIdeServices | SandboxEditorServices (→ Core · Script · Foundation) | SandboxNetwork · SandboxPlatform · SandboxRender · SandboxEditor · SandboxUiHost · GraphicsUI · SandboxGuiKit · SandboxAppShell · imgui |
| SandboxGuiKit | SandboxEditorServices · SandboxUiHost | SandboxNetwork · SandboxRender · SandboxEditor · SandboxStudioGui · imgui |
| SandboxAppShell | SandboxPlatform · SandboxUiHost · GraphicsUI · imgui | SandboxCore · SandboxNetwork · SandboxEditor · SandboxEditorServices · SandboxStudioGui · SandboxGuiKit |
| SandboxServer | (그대로) | 위 다섯 라이브러리 전부 |

| 경로 | include 해도 되는 것 |
|------|----------------------|
| `ide/services/` | foundation · script · core · editor/services · ide/services (GraphicsUI · platform · render · ImGui 금지) |
| `ide/gui/` | foundation · script · core · editor/services · editor/gui (공용 컨트롤만 — Studio 패널은 링크 경계가 막는다) · ide · uihost · platform/common · GraphicsUI |
| `apps/ide/` · `apps/shell/` | apps 규칙 (전부) — 링크 경계가 좁힌다 |

순환 없음: ide → editor/services · editor/gui (GuiKit) → uihost → platform · foundation. editor 는 ide 를 모른다.
