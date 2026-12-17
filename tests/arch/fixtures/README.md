# check_includes.py 자체 시험용 픽스처

**컴파일되지 않습니다.** 일부러 경계를 어긴 파일들이며, `arch_include_lint_selftest`가 정확히 **45건**의 위반을 기대합니다.
파일을 추가·수정하면 `tests/CMakeLists.txt`의 `--expect` 값을 함께 고칩니다.

| 파일 | 기대 위반 |
|---|---|
| `core/BadGraphics.hpp` | banned-header(d3d12) + module-direction(render) = 2 |
| `foundation/BadDependency.hpp` | module-direction(core) = 1 |
| `render/rhi/BadApi.hpp` | banned-header(vulkan) = 1 |
| `network/transport/NexorytaOk.cpp` | 0 — transport 는 Nexoryta 허용 (ADR-0293) |
| `network/transport/BadEnet.cpp` | banned-header(enet) = 1 — ENet 은 Nexoryta 패키지 안에만, transport 도 직접 include 하지 않는다 |
| `network/session/BadEnet.cpp` | banned-header(enet) = 1 |
| `network/session/BadNexoryta.cpp` | banned-header(nexoryta) = 1 — Nexoryta 는 network/transport 밖에서 모른다 |
| `core/serialization/SerivexaOk.hpp` | 0 — core/serialization 은 Serivexa 허용 (BinaryCodec — ADR-0294) |
| `core/BadSerivexa.hpp` | banned-header(serivexa) = 1 — Serivexa 는 core/serialization 밖에서 include 하지 않는다 |
| `core/asset/ThesorytaOk.cpp` | 0 — core/asset 은 Thesoryta 허용 (에셋 DB 훑기 — ADR-0296) |
| `core/BadThesoryta.hpp` | banned-header(thesoryta) = 1 — Thesoryta 는 core/asset 밖에서 include 하지 않는다 |
| `core/systems/CollisionSystem.cpp` | 0 — 원 충돌 계산을 부르는 곳은 Dynamoryta 허용 (ADR-0296) |
| `core/BadDynamoryta.hpp` | banned-header(dynamoryta) = 1 — Dynamoryta 는 CollisionSystem · ScriptHost · SimulationWorld 의 .cpp 밖에서 include 하지 않는다 |
| `core/systems/BehaviorSystem.cpp` | 0 — ai.behavior FSM 을 돌리는 곳은 Cognoryta 허용 (ADR-0299) |
| `core/BadCognoryta.hpp` | banned-header(cognoryta) = 1 — Cognoryta 는 BehaviorSystem.cpp 밖에서 include 하지 않는다 |
| `core/path/Pathfinder.cpp` | 0 — 격자 A* 를 돌리는 곳은 Navoryta 허용 (ADR-0300) |
| `core/BadNavoryta.hpp` | banned-header(navoryta) = 1 — Navoryta 는 Pathfinder.cpp 밖에서 include 하지 않는다 |
| `apps/client/BadSfml.cpp` | banned-global(SFML) = 1 |
| `platform/common/BadImport.hpp` | objc-import(.mm 아님) + banned-header(Cocoa Foundation) = 2 |
| `platform/windows/Win32Ok.cpp` | 0 — platform/windows 는 windows.h 허용 |
| `platform/audio/SonorytaOk.cpp` | 0 — platform/audio 는 Sonoryta 허용 (IAudioBackend 어댑터 — ADR-0295) |
| `platform/common/BadSonoryta.hpp` | banned-header(sonoryta) = 1 — Sonoryta 는 platform/audio 밖에서 include 하지 않는다 |
| `script/BadCore.hpp` | module-direction(core) + banned-header(windows.h) = 2 — GenesyraScript 는 ECS · OS 를 모른다 (v0.3 M1-T1) |
| `ui/BadCore.hpp` | module-direction(core) + banned-header(imgui) = 2 — GenesyraGameUI 는 core · ImGui 를 모른다 (v0.7 M3-T1) |
| `editor/services/BadService.hpp` | banned-header(imgui) + subpath-direction(editor/Editor.hpp · render) = 3 — Studio 서비스는 UI · render 를 모른다 (v0.8 ST-06-1) |
| `editor/services/ServiceOk.hpp` | 0 — foundation · script · core · editor/services |
| `editor/ToolOk.cpp` | 0 — editor/ (툴 · 패널) 는 ImGui · render · services 를 쓴다 |
| `core/BadGraphicsUi.hpp` | graphics-ui = 1 — Core 는 GraphicsUI 를 모른다 (UI-R1, ADR-0174) |
| `uihost/BadHost.hpp` | module-direction(render) + banned-header(imgui) = 2 — 통합 계층은 GPU · ImGui 를 모른다 |
| `uihost/HostOk.hpp` | 0 — uihost 는 foundation · platform · GraphicsUI |
| `editor/gui/BadGui.hpp` | banned-header(imgui) + subpath-direction(render) = 2 — GraphicsUI Studio 화면은 ImGui · Render 를 모른다 (UI-R2-01, ADR-0175) |
| `editor/gui/GuiOk.hpp` | 0 — editor/gui 는 서비스 · uihost · GraphicsUI |
| `apps/client/presentation/BadRuntime.cpp` | banned-header(imgui) + subpath-direction(apps/client/ui · editor) = 3 — 게임 런타임은 제작 코드 · 앱 패널 · ImGui 를 모른다 (APP-B-01, ADR-0248) |
| `apps/client/presentation/RuntimeOk.cpp` | 0 — 게임 런타임은 엔진 모듈 · 런타임 파일 |
| `theme/BadTokens.hpp` | banned-header(imgui) + module-direction(core) + subpath-direction(theme/imgui) = 3 — 디자인 토큰은 Foundation 만 (APP-B-02, ADR-0249) |
| `apps/client/player/BadPlayer.cpp` | imgui(imgui.h · theme/imgui) + subpath-direction(editor/gui · apps/client/Application) = 4 — 게임 앱 층은 ImGui · 테마는 되고 제작 코드 · Studio 쪽 파일은 모른다 (APP-B-02, ADR-0250) |
| `script/vm/BadTools.hpp` | script-tools = 1 — 컴파일러 · VM 은 언어 도구를 모른다 (APP-B-03, ADR-0268) |
| `core/BadScriptTools.hpp` | script-tools = 1 — 게임 런타임 (Core) 은 언어 서비스 · 서식을 모른다 |
| `apps/ide/BadIdeMain.cpp` | banned-header(imgui) = 1 — GenesyraIDE · GenesyraHub 의 main 은 ImGui 를 모른다 (GuiWindowHost, ADR-0285) |
| `platform/common/AfferorytaOk.hpp` | 0 — platform/common 은 Afferoryta 허용 (Key · Gamepad · InputSystem — ADR-0297) |
| `uihost/BadAfferoryta.hpp` | banned-header(afferoryta) = 1 — Afferoryta 는 platform/common 밖에서 직접 include 하지 않는다 (ADR-0297) |
| `apps/shell/BadImGui.cpp` | imgui = 2 — 앱 셸에서도 ImGui 헤더 · 지운 ImGui 층은 안 된다 (UI-R10-03, ADR-0289 — 표에 빠져 있던 줄) |
| `apps/client/presentation/AnimationOk.cpp` | 0 — presentation/Animation 은 Kinetoryta 허용 (스프라이트 애니메이션 — ADR-0298) |
| `apps/client/presentation/BadKinetoryta.cpp` | banned-header(kinetoryta) = 1 — Kinetoryta 는 presentation/Animation 밖에서 include 하지 않는다 |
| **합계** | **45** |
