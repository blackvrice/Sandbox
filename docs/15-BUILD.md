# 15. 빌드

> **참조 문서.** 툴체인, CMake 구조, 의존성, 실행 옵션, CI를 설명합니다. 근거: [ADR-0009](adr/0009-msvc-toolchain.md).
> 상태 (2026-10-26): 1~9장 모두 현재 빌드의 설명입니다 (Phase 1 에서 시작, 7장 실행 옵션은 GenesyraServer · GenesyraClient ·
> sbx_sim_check · sbx (v0.2 프로젝트 · 패키지, v0.3 SDK) · sbx_net_probe · sbx_bench 까지). `[계획]` 표시가 붙은 것만 아직 없습니다.

---

## 1. 툴체인

| 플랫폼  | 컴파일러                                                                      | 필수                                                         | 비고                                                                                   |
|---------|-------------------------------------------------------------------------------|--------------------------------------------------------------|----------------------------------------------------------------------------------------|
| Windows | MSVC (Visual Studio 2022 17.x 이상 또는 Build Tools, 최신 툴셋) 또는 clang-cl | Windows 10/11 SDK, CMake 3.28+, Ninja, Python 3(경계 테스트) | **MinGW 미지원**                                                                       |
| Linux   | **Clang 19+** 또는 GCC 13+                                                    | CMake 3.28+, Ninja, Python 3                                 | Clang 18 + libstdc++ 13 조합은 `std::expected`가 비활성화되어 구성 단계에서 거부됩니다 |
| macOS   | Apple Clang (Xcode 16+)                                                       | Xcode Command Line Tools, CMake, Ninja                       | Apple Silicon, macOS 13+                                                               |

구성 단계가 `std::expected`·`std::format`·`std::source_location`을 실제로 컴파일해 보고, 안 되면 원인 한 줄로 중단합니다 (`cmake/SbxCompilerSettings.cmake`).

Linux 의 Vulkan: 빌드에는 libxcb1-dev · libx11-xcb-dev · pkg-config (Graphics SDK 의 XCB 표면 — ADR-0170), 헤더는 벤더링,
로더는 실행 중에. 실행 · 시험에는
`libvulkan1` (로더) 과 드라이버 — GPU 가 없으면 `mesa-vulkan-drivers` 의 lavapipe, `--rhi-debug` 에는 `vulkan-validationlayers`.
내장 셰이더(그리기 시험 · 클라이언트 렌더러)는 `dxc` 가 PATH 에 있을 때만 (Vulkan SDK 또는 배포판 패키지 — 6장).

Linux 의 창 (Phase 13B): `libx11-dev` 가 필요하고 `libxi-dev` 가 있으면 커서 캡처에 XInput2 를 쓴다 (Debian/Ubuntu:
`sudo apt install libx11-dev libxi-dev`). 창 없이(서버 · 도구만) 빌드하려면 `-D SBX_ENABLE_X11=OFF`. 창 시험
(`platform_x11` · `client_x11_world_smoke`)은 `xvfb` 가 있으면 가상 화면에서 돈다. 한글 UI 글꼴은 `fonts-noto-cjk` 또는
`fonts-nanum` 을 찾는다.

Linux 의 Wayland 창 (Phase 13C): `libwayland-dev` · `wayland-protocols` · `libxkbcommon-dev` · `libdecor-0-dev` (Debian/Ubuntu:
`sudo apt install libwayland-dev wayland-protocols libxkbcommon-dev libdecor-0-dev`, 창 틀 플러그인 `libdecor-0-plugin-1-cairo`
또는 `-gtk` — GNOME 은 서버가 틀을 그려 주지 않는다). 확장 프로토콜 C 코드는 빌드 때 `wayland-scanner` 로 만든다 (C 컴파일러
필요). Wayland 없이 빌드하려면 `-D SBX_ENABLE_WAYLAND=OFF` (X11 만). 둘 다 켜면 실행 중에 고른다 (7장 `--platform`).
창 시험(`platform_wayland` · `client_wayland_world_smoke`)은 `weston` 이 있으면 화면 없는 컴포지터(`tools/wayland/run_headless.sh`)에서 돈다.

macOS 의 창 · Metal (Phase 14B · 14C, **구현 완료 · macOS 검증 대기**): 더 필요한 것 없음 — AppKit · QuartzCore · CoreGraphics ·
Metal 은 SDK 에 있다 (Xcode Command Line Tools). Objective-C++ (`platform/macos/CocoaWindow.mm`, Graphics SDK 의 Metal 백엔드, ARC).
배포 목표 macOS 13.4 (`CMAKE_OSX_DEPLOYMENT_TARGET`, 루트 CMakeLists 가 project() 앞에서 정한다 — 13.0 이면 Apple libc++ 의
std::format 이 쓰는 to_chars(double) 이 "unavailable" 로 컴파일 오류, 14C 에서 올렸다). GPU 는 Metal 3 (Apple Silicon · 최근
Intel/AMD Mac — 아니면 렌더러 없이 창만). 내장 셰이더 · MSL 은 PATH 의 `dxc` (Vulkan SDK) 가 있을 때만 — 없으면
Metal 은 지우기만 하고 월드를 그리지 않는다 (렌더 시험도 그리기 케이스가 빠진다). 이 코드는 개발 환경에 macOS 가 없어 빌드해
보지 않았다 — 오류가 나면 로그를 보고해 주십시오.

### 1.1 CLion 설정 (Windows)

```text
Settings → Build, Execution, Deployment → Toolchains → + → Visual Studio
  (RTS 에서 쓰던 MinGW 툴체인을 기본값으로 두지 않는다)
Settings → … → CMake → 프로필 목록에서 "Enable profile" 로 CMakePresets.json 의
  windows-msvc - Debug / RelWithDebInfo 를 켠다. 툴체인은 위의 Visual Studio.
```

명령줄은 **x64 Native Tools Command Prompt for VS**(또는 `vcvars64.bat`를 실행한 셸)에서 실행합니다.
Ninja 생성기는 `cl.exe`·Windows SDK 경로를 환경 변수에서 찾기 때문입니다.

## 2. CMake 프리셋

| configure 프리셋   | 대상                                                                             |
|--------------------|----------------------------------------------------------------------------------|
| `windows-msvc`     | Windows · MSVC (Developer 환경 필요)                                             |
| `windows-clangcl`  | Windows · clang-cl                                                               |
| `linux-clang`      | Linux · `clang++` (19 이상이어야 함 — 아니면 `-D CMAKE_CXX_COMPILER=clang++-19`) |
| `linux-gcc`        | Linux · GCC (보조)                                                               |
| `linux-clang-asan` | Linux · Clang + AddressSanitizer + UBSan                                         |
| `linux-clang-tsan` | Linux · Clang + ThreadSanitizer                                                  |
| `macos`            | macOS · Apple Clang                                                              |

생성기는 **Ninja Multi-Config**, 빌드 폴더는 `build/<프리셋>/`. 빌드·테스트 프리셋은 `<configure>-debug`,
`<configure>-relwithdebinfo`, `<configure>-release`(빌드만)입니다.

```powershell
cmake --preset windows-msvc
cmake --build --preset windows-msvc-debug
ctest --preset windows-msvc-debug
```

```bash
cmake --preset linux-clang -D CMAKE_CXX_COMPILER=clang++-19
cmake --build --preset linux-clang-debug && ctest --preset linux-clang-debug
```

실행 파일은 `build/<프리셋>/bin/<Config>/`에 모입니다 (예: `build/windows-msvc/bin/Debug/GenesyraServer.exe`).

## 3. 옵션

| 옵션                     | 기본        | 의미                                                                               | 상태                  |
|--------------------------|-------------|------------------------------------------------------------------------------------|-----------------------|
| `SBX_BUILD_SERVER`       | ON          | GenesyraServer                                                                      | 구현                  |
| `SBX_BUILD_TESTS`        | ON          | GenesyraTests + CTest 등록                                                          | 구현                  |
| `SBX_BUILD_TOOLS`        | ON          | 개발 도구 `sbx_sim_check` · `sbx_net_probe` (9) · `sbx` (v0.2)                     | 구현 (Phase 3)        |
| `SBX_WARNINGS_AS_ERRORS` | OFF (CI ON) | 경고 = 에러                                                                        | 구현                  |
| `SBX_ENABLE_TEST_HOOKS`  | = `SBX_BUILD_TESTS` | 시험 훅 — `--crash-test` (클라이언트 · 서버) · `--abort-after-autosaves` 와 그 CTest (`crash_report_*` · `studio_recovery`). 배포 구성은 OFF (옵션 없음 — 모르는 옵션, 묶음 `BUILD.txt` 의 `test hooks off`) — ADR-0216 | 구현 |
| `SBX_BOUNDARY_SELFTEST`  | OFF         | 내부: 경계 검사 실패 경로 시험 (테스트만 켬)                                       | 구현                  |
| `SBX_BUILD_CLIENT`       | ON          | GenesyraClient (+ CTest `client_*`, 스위트 client) — Studio 는 `SBX_BUILD_STUDIO` 와 함께 | 구현 (Phase 6)        |
| `SBX_BUILD_STUDIO`       | ON          | GenesyraStudio · GenesyraStudioApp (+ CTest `studio_*`). `SBX_BUILD_CLIENT` 가 켜졌을 때만. OFF 는 `SBX_BUILD_TESTS=OFF` 와 함께 (시험이 Studio 를 쓴다 — 아니면 구성이 멈춘다). Client · Server · 도구만 = 게임만 구성 (APP-G-01, ADR-0266) | 구현 |
| `SBX_BUILD_IDE`          | ON          | GenesyraIDE (+ CTest `ide_*`) — 스크립트 · 코드 개발 환경. IDE 라이브러리 (ide/) 와 스위트 ide 는 언제나 (ADR-0217) | 구현 |
| `SBX_BUILD_HUB`          | ON          | GenesyraHub (+ CTest `hub_*`) — 플랫폼 런처 (APP-E-01, ADR-0246). Hub 서비스 (hub/services) 와 스위트 hub 는 언제나, 화면 (hub/gui) 은 GUI 스택과 | 구현 |
| `SBX_BUILD_BENCH`        | OFF         | sbx_bench + CTest `bench_quick` (EnTT 기준선은 `[계획]`)                           | 구현                  |
| `SBX_BUILD_GUI`          | (내부 — 옵션 아님) | CLIENT · IDE · HUB · TESTS · BENCH 중 하나라도 ON 이면 ON. OFF (서버 · 도구 전용 구성) 면 Platform 창 · Render · GraphicsSDK · GraphicsUI · uihost · ImGui · 셰이더 (DXC 내려받기) · 편집기 / IDE 화면 라이브러리를 만들지 않고, 생기면 구성이 멈춘다 — Platform 은 crash · process 만, editor/ide 는 서비스만. CTest `arch_headless_configure` · CI `server-only` (APP-C-03, ADR-0244) | 구현 |
| `SBX_BUILD_AUTHORING_GUI`| (내부 — 옵션 아님) | GUI 스택이 있고 (CLIENT 와 STUDIO) · IDE · HUB · TESTS · BENCH 중 하나라도 ON 이면 ON. OFF (게임만 구성) 면 GenesyraEditor · GuiKit · StudioGui · IdeGui · HubGui 를 만들지 않고, 생기면 구성이 멈춘다 (`SBX game-only build violation`). 서비스 (EditorServices · IdeServices · HubServices) 는 그대로. CTest `arch_game_only_configure` (APP-G-01, ADR-0266) | 구현 |
| `SBX_ENABLE_VULKAN`      | ON(Linux)   | Graphics SDK 의 Vulkan 백엔드 (GFX_ENABLE_VULKAN). Windows 는 켜면 D3D12 와 함께 — `--rhi vulkan` | 구현 (ADR-0168) |
| `SBX_ENABLE_METAL`       | ON(macOS)   | Graphics SDK 의 Metal 백엔드 (GFX_ENABLE_METAL). macOS 만 — 다른 OS 는 늘 OFF      | 구현 (ADR-0168, 검증 대기) |
| `SBX_GRAPHICS_PACKAGE_DIR` | (빈 값)   | 풀린 GraphicsUI + GraphicsSDK 설치 prefix 를 그대로 쓴다 (업스트림을 고치며 시험 · Windows 밖). 비우면 고정 Graphics 패키지를 받는다 (5.1) | 구현 (ADR-0291) |
| `SBX_GRAPHICS_PACKAGE_ZIP` | (빈 값)   | 받지 않고 풀 고정 패키지 ZIP (오프라인 · 릴리스 전 시험 — SHA-256 이 같아야 한다) | 구현 (ADR-0291) |
| `SBX_GRAPHICS_CACHE`     | `.cache/graphics` | 받은 패키지를 푸는 곳 (프리셋끼리 같이 쓴다, .gitignore)               | 구현 (ADR-0291) |
| `SBX_AXIONTELA_MODE`     | PACKAGE     | Axiontela (범용 기반) 를 잇는 방식 — PACKAGE = `axiontela.lock.json` 의 판 · SHA-256 으로 받는다, SYSTEM = 설치된 SDK (`Axiontela_DIR`), SOURCE = 체크아웃을 함께 빌드 (SDK 를 고치며 시험할 때만) (5.2) | 구현 (ADR-0292) |
| `SBX_AXIONTELA_SOURCE_DIR` | `../Axiontela` | SOURCE 모드의 Axiontela 체크아웃                                             | 구현 (ADR-0292) |
| `AXIONTELA_CACHE_DIR`    | %LOCALAPPDATA%/axiontela/cache | 받은 Axiontela 패키지 (캐시 변수 또는 환경 변수 — 프로젝트 · 빌드 폴더끼리 같이 쓴다) | 구현 (ADR-0292) |
| `SBX_CYTORYTA_MODE`      | PACKAGE     | Cytoryta (ECS) 를 잇는 방식 — PACKAGE = `cytoryta.lock.json` 의 판 · SHA-256, SYSTEM = 설치된 SDK (`Cytoryta_DIR`), SOURCE = 체크아웃을 함께 빌드 (5.5) | 구현 (ADR-0295) |
| `SBX_CYTORYTA_SOURCE_DIR` | `../Cytoryta` | SOURCE 모드의 Cytoryta 체크아웃                                             | 구현 (ADR-0295) |
| `SBX_THESORYTA_MODE`     | PACKAGE     | Thesoryta (에셋 DB 훑기) 를 잇는 방식 — PACKAGE = `thesoryta.lock.json` 의 판 · SHA-256, SYSTEM = 설치된 SDK (`Thesoryta_DIR`), SOURCE = 체크아웃을 함께 빌드 (5.6) | 구현 (ADR-0296) |
| `SBX_THESORYTA_SOURCE_DIR` | `../Thesoryta` | SOURCE 모드의 Thesoryta 체크아웃                                          | 구현 (ADR-0296) |
| `SBX_DYNAMORYTA_MODE`    | PACKAGE     | Dynamoryta (물리 계산) 를 잇는 방식 — PACKAGE = `dynamoryta.lock.json` 의 판 · SHA-256, SYSTEM = 설치된 SDK (`Dynamoryta_DIR`), SOURCE = 체크아웃을 함께 빌드 (5.6) | 구현 (ADR-0296) |
| `SBX_DYNAMORYTA_SOURCE_DIR` | `../Dynamoryta` | SOURCE 모드의 Dynamoryta 체크아웃                                       | 구현 (ADR-0296) |
| `SBX_KINETORYTA_MODE`    | PACKAGE     | Kinetoryta (2D 스프라이트 애니메이션 계산) 를 잇는 방식 — PACKAGE = `kinetoryta.lock.json` 의 판 · SHA-256, SYSTEM = 설치된 SDK (`Kinetoryta_DIR`), SOURCE = 체크아웃을 함께 빌드 (5.8) | 구현 (ADR-0298) |
| `SBX_KINETORYTA_SOURCE_DIR` | `../Kinetoryta` | SOURCE 모드의 Kinetoryta 체크아웃                                       | 구현 (ADR-0298) |
| `SBX_COGNORYTA_MODE`     | PACKAGE     | Cognoryta (ai.behavior FSM 상태 수명) 를 잇는 방식 — PACKAGE = `cognoryta.lock.json` 의 판 · SHA-256, SYSTEM = 설치된 SDK (`Cognoryta_DIR`), SOURCE = 체크아웃을 함께 빌드 (5.9) | 구현 (ADR-0299) |
| `SBX_COGNORYTA_SOURCE_DIR` | `../Cognoryta` | SOURCE 모드의 Cognoryta 체크아웃                                         | 구현 (ADR-0299) |
| `SBX_NAVORYTA_MODE`      | PACKAGE     | Navoryta (격자 A* 탐색) 를 잇는 방식 — PACKAGE = `navoryta.lock.json` 의 판 · SHA-256, SYSTEM = 설치된 SDK (`Navoryta_DIR`), SOURCE = 체크아웃을 함께 빌드 (5.10) | 구현 (ADR-0300) |
| `SBX_NAVORYTA_SOURCE_DIR` | `../Navoryta` | SOURCE 모드의 Navoryta 체크아웃                                           | 구현 (ADR-0300) |
| `SBX_ENABLE_X11`         | ON(Linux)   | Linux X11 창 (platform/linux — libx11-dev, libx11-xcb-dev, +libxi-dev). 둘 다 OFF = 창 없음 | 구현 (Phase 13B · ADR-0170) |
| `SBX_ENABLE_WAYLAND`     | ON(Linux)   | Linux Wayland 창 (libwayland · libdecor · xkbcommon). X11 과 함께 = 실행 중 선택   | 구현 (Phase 13C)      |
| `SBX_ENABLE_TRACY`       | OFF         | Tracy 계측                                                                         | `[계획]`              |
| `SBX_BUILD_SHADERS`      | ON(Windows) | HLSL 을 DXC 로 빌드해 GenesyraRender 에 내장, 정의 `SBX_HAS_SHADERS`. Python 3 필요 | 구현 (Phase 7B)       |
| `SBX_DXC`                | (빔)        | dxc 경로. 비면 Windows 는 고정 버전을 `.cache/dxc/` 로, Linux 는 PATH 의 dxc       | 구현 (Phase 7B · 13A) |
| `SBX_SHADER_MSL`         | ON(macOS)   | 셰이더를 MSL 로도 내장 (호스트 도구 sbx_msl, 정의 `SBX_HAS_MSL`). 교차 빌드 불가   | 구현 (Phase 14A)      |
| `SBX_SHADER_HOT_RELOAD`  | ON(Debug)   | 런타임 DXC 호출 허용                                                               | `[계획]` Phase 8 이후 |

옵션은 기능이 실제로 생기는 Phase 에 추가합니다. 쓰이지 않는 옵션을 미리 만들지 않습니다.

## 4. 타깃 구조

현재 (2026-10-26 — Phase 7B 의 표에 뒤 Phase · 버전의 타깃을 더해 왔다):

```text
sbx_warnings              INTERFACE  경고 수준. MSVC: /W4 /permissive- /utf-8 /Zc:__cplusplus /Zc:preprocessor
sbx_strict_conversions    INTERFACE  -Wconversion -Wsign-conversion (Foundation·Core 만)
sbx_simulation_flags      INTERFACE  /fp:precise · -ffp-contract=off -fno-fast-math  (04-DETERMINISM 4.6)
GenesyraFoundation         STATIC     include 루트 = 저장소 루트 + build/<preset>/generated. PUBLIC Threads::Threads (JobSystem, 5B)
sbx_nlohmann_json         INTERFACE  external/nlohmann_json (SYSTEM include, JSON_USE_IMPLICIT_CONVERSIONS=0)
sbx_doctest               INTERFACE  external/doctest (SYSTEM include), DOCTEST_CONFIG_USE_STD_HEADERS (5A, MSVC)
GenesyraScript             STATIC     PUBLIC Foundation, PUBLIC sbx_simulation_flags (v0.3 — 컴파일러 · 검증기 · VM · Host 표 · SDK 생성).
                                     Core · Network · Render · Platform · Editor 를 모른다 (sbx_forbid_link · check_includes.py — ADR-0056 9)
GenesyraScriptTools        STATIC     PUBLIC Script (APP-B-03, ADR-0268 — script/tools: 언어 서비스 · 색인 · 프로그램 캐시 · 서식). Editor Services 가
                                     PUBLIC 으로 링크 (Studio · IDE · 시험). Core · Network · Server · Client 런타임 · 게임 층 · GenesyraClient 는 링크하지 않는다
GenesyraCore               STATIC     PUBLIC Foundation, PUBLIC Script (v0.3), PUBLIC sbx_nlohmann_json, PUBLIC sbx_simulation_flags,
                                     PUBLIC Serivexa::Binary (컴포넌트 바이너리 와이어 — 헤더 템플릿, ADR-0294),
                                     PUBLIC Cytoryta::World · Cytoryta::Command (ECS — 헤더 템플릿, ADR-0295)
                                     PRIVATE Thesoryta::Registry (에셋 DB 훑기 엔진 — core/asset, ADR-0296)
                                     PUBLIC Cytoryta::World · Cytoryta::Command (ECS — 헤더 템플릿, ADR-0295),
                                     PRIVATE Dynamoryta::Physics (원 충돌 · 스윕 · 속도 명령 계산, ADR-0296),
                                     PRIVATE Cognoryta::StateMachine (ai.behavior FSM 상태 수명 — BehaviorSystem.cpp, ADR-0299),
                                     PRIVATE Navoryta::Pathfinding (격자 A* 탐색 — core/path/Pathfinder.cpp, ADR-0300)
GenesyraPlatform           STATIC     PUBLIC Foundation, PRIVATE sbx_nlohmann_json (ActionMap). 항상 빌드 (입력·오디오 단위 테스트)
                                     WIN32: platform/windows/* + user32 imm32, UNICODE, _WIN32_WINNT=0x0A00
                                     SBX_ENABLE_X11 (Linux, 13B): platform/linux/* + X11::X11 (+ X11::Xi → SBX_HAS_XINPUT2),
                                     PUBLIC SBX_HAS_X11. SBX_ENABLE_WAYLAND (Linux, 13C): WaylandWindow · WaylandInput +
                                     PkgConfig::SBX_WAYLAND + 생성한 프로토콜 C (cmake/SbxWayland.cmake), PUBLIC SBX_HAS_WAYLAND.
                                     APPLE (14B): OBJCXX + platform/macos (CocoaWindow.mm -fobjc-arc) + AppKit · QuartzCore ·
                                     CoreGraphics, PUBLIC SBX_HAS_COCOA. 그 밖(Linux 에서 둘 다 끔): platform/stub
                                     PUBLIC Afferoryta::{Keyboard,Mouse,Gamepad} · PRIVATE Afferoryta::{Event,Input,Platform} (5.7, ADR-0297)
GenesyraRender             STATIC     PUBLIC Platform, PRIVATE sbx_stb. 항상 빌드 (RHI 순수 로직·이미지 비교 단위 테스트). Core 를 모른다
                                     render/graphics_sdk/* + PRIVATE GraphicsSDK::Core (ADR-0168 — Graphics 패키지, ADR-0291).
                                     PUBLIC SBX_HAS_D3D12 (WIN32) · SBX_HAS_VULKAN (SBX_ENABLE_VULKAN) · SBX_HAS_METAL
                                     (SBX_ENABLE_METAL) — 백엔드는 rhi/RenderDeviceFactory 가 고르고 SDK 가 연다. 구성 때 shaders/*.hlsl 를
                                     generated/render/generated/GraphicsSdkHlslSources.hpp 로 (D3D12 런타임 FXC — ADR-0171)
                                     SBX_BUILD_SHADERS: sbx_add_shader 가 만든 generated/render/generated/*Shader.cpp 를 소스에 더하고
                                     PUBLIC SBX_HAS_SHADERS=1 (7B, cmake/SbxShaders.cmake). SBX_SHADER_MSL: + PUBLIC SBX_HAS_MSL=1 (14A)
sbx_stb_impl              OBJECT     render/asset/StbImpl.cpp — stb 구현 TU (sbx_warnings 밖)
GraphicsSDK::Core         IMPORTED   Graphics 패키지 (cmake/SbxGraphicsPackage.cmake — ADR-0291) 의 정적 라이브러리. D3D12 + Vulkan,
                                     Debug (GraphicsSDKCored.lib, /MDd) · Release (/MD — RelWithDebInfo · MinSizeRel 도). include 는 SYSTEM
sbx_gxml_core(<타깃> …)    함수       (THEMES — 테마마다 dark · light · high-contrast 변형: theme/design_tokens.json 의 GCSS 변수를 앞에 붙여
                                     document_<이름>_<테마>(), ADR-0176) GXML · GCSS → C++ 헤더 (빌드 때 패키지의 share/GraphicsUI/compilers/gxmlc.py --compile-core — UI-R2-02,
                                     ADR-0175, cmake/SbxGxml.cmake). Python ≥ 3.11 이 필요 (없으면 SBX_GXML_AVAILABLE=OFF — GXML 화면 없이 빌드,
                                     SBX_HAS_GXML 정의 없음). 생성물은 <빌드>/generated/gxml (커밋하지 않는다)
GraphicsUI::Core          IMPORTED   Graphics 패키지의 GraphicsUI Core (UI-R1, ADR-0174 · 0291) — C++23, include 는 SYSTEM (sbx_warnings 밖).
                                     GUI 구성에 늘 있다, 링크는 아래 둘 · 앱 · 시험만
GraphicsUI::SdkRenderer   IMPORTED   Graphics 패키지의 GPU UI 렌더러 (ADR-0256 · 0291) — 패키지의 GraphicsSDK::Core 로 빌드 (한 SDK), DirectWrite.
                                     INTERFACE SBX_HAS_GRAPHICS_UI_SDK=1 (구성이 붙인다). GenesyraAppShell · sbx_render_tests 만
GenesyraStudioGui          STATIC     PUBLIC EditorServices UiHost (UI-R2-01 — editor/gui, GraphicsUI Studio 화면). Network · Render · Editor ·
                                     ImGui 를 모른다 (ADR-0175)
GenesyraUiHost             STATIC     PUBLIC Foundation Platform GraphicsUI::Core (UI-R1 — uihost/). Core · Network · Render · Editor · ImGui 를
                                     모른다 (sbx_forbid_link · check_includes.py). Server 는 링크하지 않는다
sbx_spirv_cross           STATIC     external/spirv-cross (코어 · GLSL · MSL, 경고 끔). SBX_SHADER_MSL 일 때만 (14A)
sbx_msl                   EXECUTABLE tools/shader/sbx_msl.cpp — 빌드 때 SPIR-V → MSL 호스트 도구. 셰이더 생성이 의존한다 (14A)
GenesyraNetwork            STATIC     PUBLIC Core, PRIVATE Nexoryta::Transport · Simulation · Enet (Phase 9 · ADR-0293). Transport · Protocol ·
                                     ServerHost · ClientSession
GenesyraEditor             STATIC     PUBLIC Core Render (Phase 12A — ImGui 는 지웠다, ADR-0289). 항상 빌드 (툴 단위 테스트). Network 를 모른다
GenesyraServer             EXE        Network Core Crash (v0.5 M1-T1 — 충돌 처리기)
GenesyraIDE                EXE        IdeGui IdeServices AppShell Platform Render Process (SBX_BUILD_IDE=ON — ADR-0217 · 0222. Network · Editor · StudioGui 를 링크하지
                                     않는다). WIN32: GUI 서브시스템 · GenesyraIDE.manifest
GenesyraHub                EXE        HubGui HubServices AppShell Platform Process (SBX_BUILD_HUB=ON — 플랫폼 런처, APP-E-01 · ADR-0246. Network · Editor · StudioGui ·
                                     IdeGui · ClientApp 을 링크하지 않는다 — 다른 프로그램은 따로 띄운다). WIN32: GUI 서브시스템 · GenesyraHub.manifest
GenesyraClient             EXE        Editor Network Render Platform Core Crash UiHost StudioGui (SBX_BUILD_CLIENT=ON — 10B: 로컬 · 원격 서버의 복제본). WIN32: GUI 서브시스템 +
                                     /ENTRY:mainCRTStartup (MSVC), GenesyraClient.manifest (Per-Monitor DPI v2). 정의 SBX_DEFAULT_CONTENT_DIR ·
                                     SBX_DEFAULT_ASSETS_DIR (저장소의 content/ · assets/). Editor 는 Phase 12
GenesyraTests              EXE        Foundation Script Core Network Platform Render Editor (+ ServerOptions.cpp · SimCheckOptions.cpp · NetProbeOptions.cpp · SbxOptions.cpp · apps/client 의 Application ·
                                     ClientOptions · DefaultInput 직접 컴파일), sbx_doctest
sbx_sim_check             EXE        Core   (SBX_BUILD_TOOLS=ON)
sbx_net_probe             EXE        Network Core   (SBX_BUILD_TOOLS=ON, Phase 9 — 서버 접속 확인)
GenesyraCliCore            STATIC     Core EditorServices Process — sbx 명령 구현 (sbx · genesyra 가 같이, APP-E-03 · ADR-0245). 정의 SBX_DEFAULT_CONTENT_DIR …
sbx                       EXE        CliCore   (SBX_BUILD_TOOLS=ON, v0.2 — 게임 프로젝트 도구 new · check · build, v0.3 sdk, ADR-0043)
GenesyraAppServices        STATIC     Core Process — 프로그램들이 같이 쓰는 UI 없는 서비스: 게임 라이브러리 (player.json) · 서버 기록 (servers/) · 프로그램 찾기 · 판 ·
                                     띄우기 인자 (APP-E-01 · ADR-0246). 서버 · 도구 전용 구성에도. UI · 창 · 렌더 · 네트워크 · Editor 링크 금지
GenesyraHubServices        STATIC     AppServices IdeServices EditorServices Process — Hub 의 데이터 · 행동 (UI 없음 — 설정은 읽기만, ADR-0246)
GenesyraHubGui             STATIC     HubServices GuiKit UiHost — Hub 의 GraphicsUI 화면 (SBX_BUILD_GUI 일 때만)
genesyra                  EXE        CliCore AppServices Process   (SBX_BUILD_TOOLS=ON — 플랫폼 명령줄, APP-E-03 · ADR-0245). Network · Platform · Render · Editor · GUI 링크 금지
sbx_bench                 EXE        Core Network Render   (SBX_BUILD_BENCH=ON 일 때만 — 기본 OFF. Network 은 net.* 벤치, Phase 11)
sbx_render_tests          EXE        Render, sbx_doctest — SBX_BUILD_TESTS 와 (WIN32 · SBX_ENABLE_VULKAN · SBX_ENABLE_METAL) (tests/render).
                                     CTest render_tests_warp (Windows, --rhi dx12) · render_tests_lavapipe (Linux, --rhi vulkan — 13A) ·
                                     render_tests_metal (macOS, --rhi metal --skip-unsupported — 14C, Metal 3 가 없으면 건너뜀)

생성 헤더 build/<preset>/generated/foundation/BuildInfo.hpp
  kVersion*, kGitCommit, kCompilerId, kSystemName,
  kToolchainKey = "<CMAKE_SYSTEM_NAME>-<processor>-<CompilerId>-<major>"  (골든 해시 키, ADR-0012)
    processor 는 소문자, AMD64 → x86_64. MSVC 는 major.minor (19.44). 교차 컴파일에서 비어 있으면 호스트 값.
```

`sbx_simulation_flags`는 Core 가 **PUBLIC**으로 전파합니다. ECS·시스템 코드 상당수가 헤더 템플릿이라 Core 를 쓰는
모든 번역 단위(Network, Server, Tests, Client)에 같은 규칙이 걸려야 하기 때문입니다. Render 는 Core 를 링크하지 않으므로 자유롭습니다.

전역 설정: C++23, 확장 끔, `CMAKE_CXX_SCAN_FOR_MODULES OFF`(모듈 미사용 — 켜 두면 clang-scan-deps 가 없는 환경에서 전부 실패),
`compile_commands.json` 생성.

계획 (Phase 6 이후):

```cmake
add_library(GenesyraEditor   STATIC …)   # PUBLIC Core Render — Phase 12A 에 생겼다 (위 목록, ImGui 는 지웠다 — ADR-0289)
add_executable(GenesyraClient …)         # Editor Network Render Platform Core
if(WIN32) platform/windows   elseif(APPLE) OBJCXX + platform/macos   elseif(UNIX) platform/linux   # 렌더 백엔드는 모두 render/graphics_sdk (ADR-0168)
```

경계 규칙은 아직 없는 타깃까지 루트 `CMakeLists.txt`에 미리 선언되어 있어, 타깃이 생기는 순간부터 검사됩니다
([01-ARCHITECTURE](01-ARCHITECTURE.md) 2.2).

## 5. 외부 의존성 (버전 고정)

| 라이브러리                             | 용도                 | 대상                        | 방식                                                                             |
|----------------------------------------|----------------------|-----------------------------|----------------------------------------------------------------------------------|
| nlohmann/json                          | 콘텐츠·세이브        | Core (PUBLIC — 헤더 템플릿) | vendored — **v3.12.0** (`external/nlohmann_json/`)                               |
| doctest                                | 테스트               | Tests                       | vendored — **v2.5.0** (`external/doctest/`)                                      |
| Nexoryta (ENet 1.3.18 포함)            | Transport            | Network (PRIVATE)           | 바이너리 패키지 — **v0.1.0** (`nexoryta.lock.json`, 5.3, ADR-0293)               |
| Serivexa                               | 컴포넌트 바이너리 와이어 | Core (PUBLIC — 헤더 템플릿) | 바이너리 패키지 — **v0.1.0** (`serivexa.lock.json`, 5.4, ADR-0294)               |
| Sonoryta                               | 오디오 (엔진 · WAV · WASAPI) | Platform (PRIVATE)    | 바이너리 패키지 — **v0.1.0** (`sonoryta.lock.json`, 5.5, ADR-0295)               |
| Cytoryta                               | ECS                  | Core (PUBLIC — 헤더 템플릿) | 바이너리 패키지 — **v0.1.0** (`cytoryta.lock.json`, 5.5, ADR-0295)               |
| Thesoryta                              | 에셋 DB 훑기         | Core (PRIVATE)              | 바이너리 패키지 — **v0.1.0** (`thesoryta.lock.json`, 5.6, ADR-0296)              |
| Dynamoryta                             | 원 충돌 · 스윕 계산  | Core (PRIVATE)              | 바이너리 패키지 — **v0.1.0** (`dynamoryta.lock.json`, 5.6, ADR-0296)             |
| Afferoryta                             | 입력 (키 · 패드 · 상태) | Platform (PUBLIC 열거 · PRIVATE 구현) | 바이너리 패키지 — **v0.1.0** (`afferoryta.lock.json`, 5.7, ADR-0297)    |
| Kinetoryta                             | 2D 스프라이트 애니메이션 | Client 런타임 (PUBLIC)  | 바이너리 패키지 — **v0.1.0** (`kinetoryta.lock.json`, 5.8, ADR-0298)             |
| Cognoryta                              | ai.behavior FSM 상태 수명 | Core (PRIVATE)         | 바이너리 패키지 — **v0.1.0** (`cognoryta.lock.json`, 5.9, ADR-0299)          |
| Navoryta                               | 격자 A* 탐색         | Core (PRIVATE)              | 바이너리 패키지 — **v0.1.0** (`navoryta.lock.json`, 5.10, ADR-0300)             |
| zstd                                   | 청크·스냅샷 압축     | Core/Network                | FetchContent (해시 고정)                                                         |
| stb_image, stb_truetype, stb_rect_pack | 디코드·폰트·아틀라스 | Render                      | vendored                                                                         |
| miniaudio                              | 오디오               | Platform                    | vendored                                                                         |
| D3D12 Memory Allocator                 | D3D12 메모리         | Render/dx12                 | vendored                                                                         |
| Graphics 패키지 (`GraphicsSDK::Core` · `GraphicsUI::Core` · `GraphicsUI::SdkRenderer` · GXML 컴파일러) | 그래픽 백엔드 (D3D12 · Vulkan) · UI 코어 · GPU UI 렌더러 | Render/graphics_sdk · uihost · 앱 셸 | 바이너리 — 고정 ZIP (이름 · URL · SHA-256 은 `cmake/SbxGraphicsPackage.cmake`, 5.1, ADR-0291). Vulkan-Headers 는 SDK 안에 컴파일됐다 (volk 는 더 쓰지 않는다 — ADR-0168) |
| Axiontela (`Axiontela::Base` · Diagnostics · Utility · Text · Math · Collections · IO · Platform · Task) | 범용 기반 — 타입 · Error · assert · 로그 · 해시 · 핸들 · 컨테이너 · Vec2 · 파일 IO · 콘솔 · 앱 경로 · Job · UTF-8 · SemVer (foundation/ 의 헤더가 sbx:: 로 전달) | Foundation (PUBLIC — 모든 타깃) | 바이너리 — 정적 lib, **v0.1.0** (`axiontela.lock.json` 의 URL · SHA-256, 5.2, ADR-0292) |
| DXC                                    | 셰이더 컴파일러      | 빌드 타임                   | NuGet Microsoft.Direct3D.DXC **1.9.2609.5** (SHA256 고정, 구성 때 `.cache/dxc/`) |
| SPIRV-Cross                            | MSL 변환 (Metal)     | 빌드 타임 (sbx_msl)         | vendored — **1.4.304.1** (`external/spirv-cross/`, 14A, ADR-0035)                |
| WinPixEventRuntime                     | PIX 마커             | Render/dx12                 | NuGet 패키지 버전 고정                                                           |
| Tracy                                  | 프로파일러           | 옵션                        | FetchContent                                                                     |
| EnTT                                   | 벤치 기준선만        | sbx_bench                   | FetchContent, `SBX_BUILD_BENCH`                                                  |

현재 vendored 목록과 버전: [external/README.md](../external/README.md).

### 5.1 Graphics 패키지 (ADR-0291)

GraphicsSDK · GraphicsUI 는 소스 사본 없이 업스트림이 만든 **Windows x64 바이너리 패키지 하나** (ZIP — 설치 prefix) 로 들어온다. GUI 구성이
처음 한 번 받아 (약 76 MB — 측정값) `.cache/graphics/<이름>/` 에 풀고 `find_package(GraphicsSDK 0.0.1 EXACT)` ·
`find_package(GraphicsUI 1.0.0 EXACT COMPONENTS SdkRenderer)` 로 그 prefix 만 본다. 서버 · 도구 전용 구성은 받지 않는다.

```text
안에 든 것   lib/GraphicsSDKCore{,d}.lib · GraphicsUICore{,d}.lib · GraphicsUISdkRenderer{,d}.lib  (d = Debug /MDd /Z7 — PDB 없음, 그 밖 /MD)
             include/graphics · include/graphics-ui/{core,c_api,sdk}, lib/cmake/{GraphicsSDK,GraphicsUI}
             share/GraphicsUI/compilers (gxmlc.py 와 모듈 — sbx_gxml_core 가 쓴다), 라이선스 · 출처 (share/*/package.json)
실행 전제    D3D12 · DXGI · DirectWrite, Vulkan 은 vulkan-1.dll 을 실행 중에 연다 (없으면 Vulkan 장치만 없다)
오프라인     -D SBX_GRAPHICS_PACKAGE_ZIP=<받아 둔 ZIP>     (해시가 같아야 한다)
업스트림 시험 -D SBX_GRAPHICS_PACKAGE_DIR=<풀린 prefix>   (고정과 다를 수 있다 — 결과에 그 prefix 의 package.json 을 적는다)

갱신
1. GraphicsSDK:  python tools/windows_combined_package.py build --output <폴더> --vulkan-headers <체크아웃>   (커밋한 소스만)
2. GraphicsUI:   python tools/package_windows_sdk_renderer.py build --sdk-zip <1 의 ZIP> --sdk-sha256 <값> --output <폴더>
                 → GraphicsUI-<판>-windows-x64-<UI 12자>-sdk-<SDK 판>-<SDK 12자>.zip · .sha256 · .manifest.json (두 소비자 Debug · Release PASS)
3. 두 업스트림 커밋을 push 한 뒤, 2 의 ZIP 을 이 저장소의 GitHub Release (태그 graphics-<UI 12자>-<SDK 12자>) 에 올린다 (사용자 확인 뒤)
4. cmake/SbxGraphicsPackage.cmake 의 이름 · URL · SHA-256 (판이 바뀌면 버전 두 줄도) — 공개 API 차이는
   graphics-ui-refactor/DEPENDENCY_CONTRACT.md 2장과 대조
5. 새 빌드 폴더로 전체 빌드 (ci-werror 포함) · ctest — 단독 커밋 "cmake: Graphics 패키지 <UI 12자> · <SDK 12자>"
```

### 5.2 Axiontela 패키지 (ADR-0292)

범용 기반 코드 (예전 foundation/ 의 types · assert · log · hash · handle · version · container · math · text · io · job) 의 구현은
[Axiontela](https://github.com/blackvrice/Axiontela) 바이너리 패키지다. `foundation/` 의 그 헤더는 `sbx::` 이름으로 전달만 하고 (Genesyra
고유 값 — `sbx::kLastErrorCode = RateLimited` · `ContentId` · `io::userConfigDir()` 의 "sandbox" 폴더 — 만 여기서 정한다),
GenesyraFoundation 에 남은 구현은 `diag/Scrub` · `diag/Report` 뿐이다 (WAV 디코드는 Sonoryta — ADR-0295). 모든 구성 (서버 전용 포함) 이 처음 한 번 받는다
(Windows 패키지 약 7.5 MB — GitHub Release 의 크기).

```text
잠금         axiontela.lock.json — 판 (EXACT) · 플랫폼마다 URL · SHA-256. 최신을 자동으로 받지 않는다
캐시         AXIONTELA_CACHE_DIR (기본 %LOCALAPPDATA%/axiontela/cache/Axiontela/<판>/<플랫폼>/) — 확인한 아카이브는 다시 받지 않는다
안에 든 것   lib/Axiontela<모듈>{,d}.lib (Debug · Release 만 — RelWithDebInfo · MinSizeRel 은 Release 로 맞춘다), include/axiontela,
             lib/cmake/Axiontela. 배포 묶음에는 들어가지 않는다 (정적 링크 · AXIONTELA_INSTALL OFF)
연결 도구    cmake/AxiontelaDependency.cmake — Axiontela 저장소의 같은 파일을 복사한 것 (고치려면 그쪽에서)
SDK 시험     -D SBX_AXIONTELA_MODE=SOURCE -D SBX_AXIONTELA_SOURCE_DIR=<체크아웃>   (결과에 그 커밋을 적는다)

갱신
1. Axiontela 에서 새 판을 릴리스 (플랫폼 패키지 · .sha256)
2. axiontela.lock.json 의 version · url · sha256 — ErrorCode 를 끝에 더했으면 sbx::kLastErrorCode 는 그대로 (와이어 · 세이브 검사)
3. 새 빌드 폴더로 전체 빌드 (ci-werror 포함) · ctest · 골든 WorldHash 같음 — 단독 커밋 "foundation: Axiontela <판>"
```

### 5.3 Nexoryta 패키지 (ADR-0293)

네트워크 전송 구현 (Loopback · Simulated · ENet — ENet 1.3.18 포함) 은 [Nexoryta](https://github.com/blackvrice/Nexoryta) 바이너리 패키지다.
`network/transport/` 의 헤더는 `sbx::net` 이름 그대로이고 세 클래스는 Nexoryta 객체를 감싼 어댑터 (pimpl) 다. GenesyraNetwork 의 PRIVATE
의존이라 다른 모듈 · 앱 · 시험은 Nexoryta 를 모른다.

```text
잠금         nexoryta.lock.json — Nexoryta 판 (EXACT) · 플랫폼 URL · SHA-256, 그리고 sdks.Axiontela (axiontela.lock.json 과 같아야 — 다르면 구성 실패)
캐시         NEXORYTA_CACHE_DIR (기본 %LOCALAPPDATA%/nexoryta/cache/Nexoryta/<판>/<플랫폼>/)
안에 든 것   lib/Nexoryta<모듈>{,d}.lib (Debug · Release 만 — RelWithDebInfo · MinSizeRel 은 Release 로), include/nexoryta, lib/cmake/Nexoryta,
             LICENSE · THIRD_PARTY_NOTICES.md (ENet MIT). 배포 묶음에는 들어가지 않는다 (정적 링크 · NEXORYTA_INSTALL OFF)
플랫폼       Windows x64 만 패키지가 있다. Linux · macOS 는 -D SBX_NEXORYTA_MODE=SOURCE -D SBX_NEXORYTA_SOURCE_DIR=<체크아웃>
연결 도구    cmake/NexorytaDependency.cmake — Nexoryta 패키지 lib/cmake/Nexoryta/consumer/ 의 사본 (고치려면 그쪽에서)

갱신
1. Nexoryta 에서 새 판을 릴리스 (플랫폼 패키지 · .sha256)
2. nexoryta.lock.json 의 version · url · sha256 (Axiontela 를 같이 올렸으면 두 잠금 파일을 함께)
3. 새 빌드 폴더로 전체 빌드 · ctest (unit_network · net_* · 골든 WorldHash 같음) — 단독 커밋 "network: Nexoryta <판>"
```

```text
규칙: 의존성 추가 = ADR 또는 이 표 갱신 + 라이선스 확인(external/<lib>/LICENSE 보존).
      버전 업그레이드는 단독 커밋.
```

### 5.4 Serivexa 패키지 (ADR-0294)

컴포넌트 값의 바이너리 와이어 (`core/serialization/BinaryCodec.hpp` — 복제 · 세이브, 09 5장) 는 [Serivexa](https://github.com/blackvrice/Serivexa)
바이너리 패키지의 Genesyra legacy 코덱 (`serivexa::binary::legacy`) 이다. BinaryCodec.hpp 는 reflect 방문을 Serivexa Archive 로 넘기는 다리 ·
EntityId 변환 · Vec2 어댑터만 갖는다. 헤더 템플릿이라 GenesyraCore 의 PUBLIC 의존이지만 `<serivexa/…>` 는 core/serialization 만 include 한다.

```text
잠금         serivexa.lock.json — Serivexa 판 (EXACT) · 플랫폼 URL · SHA-256, 그리고 sdks.Axiontela (axiontela.lock.json 과 같아야 — 다르면 구성 실패)
캐시         SERIVEXA_CACHE_DIR (기본 %LOCALAPPDATA%/serivexa/cache/Serivexa/<판>/<플랫폼>/)
안에 든 것   lib/Serivexa<모듈>{,d}.lib (Base · DataModel · Binary · Json — Debug · Release 만, RelWithDebInfo · MinSizeRel 은 Release 로),
             include/serivexa, lib/cmake/Serivexa, LICENSE · THIRD_PARTY_NOTICES.md. 배포 묶음에는 들어가지 않는다 (정적 링크)
플랫폼       잠금 파일에는 Windows x64 만 (ADR-0279). Linux · macOS 는 -D SBX_SERIVEXA_MODE=SOURCE -D SBX_SERIVEXA_SOURCE_DIR=<체크아웃>
연결 도구    cmake/SerivexaDependency.cmake — Serivexa 패키지 lib/cmake/Serivexa/consumer/ 의 사본 (고치려면 그쪽에서)

갱신
1. Serivexa 에서 새 판을 릴리스 (플랫폼 패키지 · .sha256)
2. serivexa.lock.json 의 version · url · sha256 (Axiontela 를 같이 올렸으면 세 잠금 파일을 함께)
3. 새 빌드 폴더로 전체 빌드 · ctest (test_serivexa_binary — 옛 코덱 기준과 같은 바이트 · det_*_golden · det_replay_* 같음) — 단독 커밋 "core: Serivexa <판>"
```

### 5.5 Sonoryta 패키지 (ADR-0295)

오디오 (믹스 · 리샘플 · 버스 · 마스터 리미터 · WAV 디코드 · Windows WASAPI 출력) 는 [Sonoryta](https://github.com/blackvrice/Sonoryta) 바이너리
패키지다. `platform/audio/SonorytaAudioBackend` 가 IAudioBackend (07 7장) 로 감싸고, `<sonoryta/…>` 는 platform/audio 만 include 한다
(GenesyraPlatform 의 PRIVATE 의존).

```text
잠금         sonoryta.lock.json — Sonoryta 판 (EXACT) · 플랫폼 URL · SHA-256, 그리고 sdks.Axiontela (axiontela.lock.json 과 같아야 — 다르면 구성 실패)
캐시         SONORYTA_CACHE_DIR (기본 %LOCALAPPDATA%/sonoryta/cache/Sonoryta/<판>/<플랫폼>/)
안에 든 것   lib/Sonoryta{DSP,Core,Audio}{,d}.lib (Debug · Release 만, RelWithDebInfo · MinSizeRel 은 Release 로), include/sonoryta,
             lib/cmake/Sonoryta, LICENSE · THIRD_PARTY_NOTICES.md. 배포 묶음에는 들어가지 않는다 (정적 링크)
플랫폼       잠금 파일에는 Windows x64 만 (ADR-0279). Linux · macOS 는 -D SBX_SONORYTA_MODE=SOURCE -D SBX_SONORYTA_SOURCE_DIR=<체크아웃>
             (Sonoryta 0.1 에는 그 OS 의 출력 장치가 없다 — 앱은 Null)
연결 도구    cmake/SonorytaDependency.cmake — Sonoryta 저장소 cmake/ 의 사본 (고치려면 그쪽에서)

갱신
1. Sonoryta 에서 새 판을 릴리스 (플랫폼 패키지 · .sha256)
2. sonoryta.lock.json 의 version · url · sha256 (Axiontela 를 같이 올렸으면 모든 잠금 파일을 함께)
3. 새 빌드 폴더로 전체 빌드 · ctest (test_audio_output — 디코드 · 믹스 · 패닝 · 수명) — 단독 커밋 "platform: Sonoryta <판>"
### 5.5 Cytoryta 패키지 (ADR-0295)

ECS 의 엔티티 · 컴포넌트 풀 · Registry (= `cytoryta::World` + Genesyra 이름) · 쿼리 · 명령 버퍼는 [Cytoryta](https://github.com/blackvrice/Cytoryta)
바이너리 패키지다. `core/ecs/` 의 헤더는 `sbx::ecs` 이름으로 전달만 하고, 남은 구현은 게임 전용 (ComponentCatalog · DynamicComponent) 이다.

```text
잠금         cytoryta.lock.json — Cytoryta 판 (EXACT) · 플랫폼 URL · SHA-256, 그리고 sdks.Axiontela (axiontela.lock.json 과 같아야 — 다르면 구성 실패)
캐시         CYTORYTA_CACHE_DIR (기본 %LOCALAPPDATA%/cytoryta/cache/Cytoryta/<판>/<플랫폼>/)
안에 든 것   lib/Cytoryta<모듈>{,d}.lib (Base · Entity · Component · Storage · Query · World · Command · System · Scheduler · Determinism ·
             Simulation · Diagnostics — Debug · Release 만), include/cytoryta, lib/cmake/Cytoryta, docs, LICENSE · THIRD_PARTY_NOTICES.md
플랫폼       잠금 파일에는 Windows x64 만. Linux · macOS 는 -D SBX_CYTORYTA_MODE=SOURCE -D SBX_CYTORYTA_SOURCE_DIR=<체크아웃>
연결 도구    cmake/CytorytaDependency.cmake — Cytoryta 패키지 lib/cmake/Cytoryta/consumer/ 의 사본 (고치려면 그쪽에서)
오프라인     캐시 폴더에 같은 SHA-256 의 ZIP 을 두면 받지 않고 쓴다

갱신
1. Cytoryta 에서 새 판을 릴리스 (플랫폼 패키지 · .sha256)
2. cytoryta.lock.json 의 version · url · sha256 (Axiontela 를 같이 올렸으면 잠금 파일을 함께)
3. 새 빌드 폴더로 전체 빌드 · ctest (unit_ecs · property_ecs · det_*_golden · det_replay_* · 표본 WorldHash 같음) — 단독 커밋 "core: Cytoryta <판>"

### 5.6 Thesoryta 패키지 (ADR-0296)

프로젝트 에셋 DB 의 훑기 (`core/asset/AssetDatabase.cpp` — 폴더 걷기 · SHA-256 · `.meta` 짝짓기 · 같은 id 의 사본/충돌 · 짝 없는 `.meta`) 는
[Thesoryta](https://github.com/blackvrice/Thesoryta) 바이너리 패키지의 `thesoryta::scanDirectory` 다. `.meta` JSON 은 외부 사이드카 훅에서
Genesyra 가 읽고, 문제 코드 A1 ~ A5 · 프로젝트 경로 규칙 · 라벨 · groups.json 은 Genesyra 에 남는다. GenesyraCore 의 PRIVATE 의존이고
`<thesoryta/…>` 는 core/asset 만 include 한다.

```text
잠금         thesoryta.lock.json — Thesoryta 판 (EXACT) · 플랫폼 URL · SHA-256, 그리고 sdks.Axiontela (axiontela.lock.json 과 같아야 — 다르면 구성 실패)
캐시         THESORYTA_CACHE_DIR (기본 %LOCALAPPDATA%/thesoryta/cache/Thesoryta/<판>/<플랫폼>/)
안에 든 것   lib/Thesoryta<모듈>{,d}.lib (Core · VFS · Registry · Dependency · Cache · Package · Watcher · Manager — Debug · Release 만),
             include/thesoryta, lib/cmake/Thesoryta, LICENSE · THIRD_PARTY_NOTICES.md. 배포 묶음에는 들어가지 않는다 (정적 링크)
플랫폼       잠금 파일에는 Windows x64 만 (ADR-0279). Linux · macOS 는 -D SBX_THESORYTA_MODE=SOURCE -D SBX_THESORYTA_SOURCE_DIR=<체크아웃>
연결 도구    cmake/ThesorytaDependency.cmake — Thesoryta 패키지 lib/cmake/Thesoryta/consumer/ 의 사본 (고치려면 그쪽에서)

갱신
1. Thesoryta 에서 새 판을 릴리스 (플랫폼 패키지 · .sha256)
2. thesoryta.lock.json 의 version · url · sha256 (Axiontela 를 같이 올렸으면 네 잠금 파일을 함께)
3. 새 빌드 폴더로 전체 빌드 · ctest (test_asset_database · test_asset_groups · 에셋 브라우저 · 패키지 시험) — 단독 커밋 "core: Thesoryta <판>"
```

### 5.6 Dynamoryta 패키지 (ADR-0296)

원-원 겹침 밀어내기 · 원-타일 밀어내기 (CollisionSystem), 원 스윕 · 원 겹침 (ScriptHost raycast · shapeCast · overlap), 물리 명령의 속도 갱신
(SimulationWorld applyPhysicsCommands) 의 계산은 [Dynamoryta](https://github.com/blackvrice/Dynamoryta) 바이너리 패키지
(`dynamoryta/collision/Circle2D.hpp` · `dynamoryta/dynamics/VelocityCommand2D.hpp`) 다. 이웃 찾기 · layer/mask · 트리거 · 접촉 쌍은 엔진에 남는다.

```text
잠금         dynamoryta.lock.json — Dynamoryta 판 (EXACT) · 플랫폼 URL · SHA-256, 그리고 sdks.Axiontela (axiontela.lock.json 과 같아야 — 다르면 구성 실패)
캐시         DYNAMORYTA_CACHE_DIR (기본 %LOCALAPPDATA%/dynamoryta/cache/Dynamoryta/<판>/<플랫폼>/)
안에 든 것   lib/DynamorytaPhysics{,d}.lib (Debug · Release 만), include/dynamoryta, lib/cmake/Dynamoryta, LICENSE · THIRD_PARTY_NOTICES.md ·
             docs/API.md. 배포 묶음에는 들어가지 않는다 (정적 링크)
플랫폼       잠금 파일에는 Windows x64 만 (ADR-0279). Linux · macOS 는 -D SBX_DYNAMORYTA_MODE=SOURCE -D SBX_DYNAMORYTA_SOURCE_DIR=<체크아웃>
연결 도구    cmake/DynamorytaDependency.cmake — Dynamoryta 패키지 lib/cmake/Dynamoryta/consumer/ 의 사본 (고치려면 그쪽에서)

갱신
1. Dynamoryta 에서 새 판을 릴리스 (플랫폼 패키지 · .sha256) — 그쪽 호환 시험 (test_sandbox_circle — 옛 식과 비트 단위 같음) 통과
2. dynamoryta.lock.json 의 version · url · sha256 (Axiontela 를 같이 올렸으면 잠금 파일을 모두 함께)
3. 새 빌드 폴더로 전체 빌드 · ctest (det_*_golden · det_replay_* 같음) — 단독 커밋 "core: Dynamoryta <판>"
```

### 5.7 Afferoryta 패키지 (ADR-0297)

입력 — 물리 키 · 마우스 버튼 · 수정자 · 게임패드 열거와 이름, 키 코드 표 (Win32 스캔 코드 · evdev · macOS), 입력 상태 계산
(InputSystem 의 pressed · released · repeated · 포커스 잃음 해제), Windows XInput 게임패드 장치 — 는 [Afferoryta](https://github.com/blackvrice/Afferoryta)
바이너리 패키지다. `platform/common/Key.hpp` · `Gamepad.hpp` 는 Afferoryta 의 열거를 별칭으로 보여 주고 (PUBLIC — 그래서 Key.hpp 를 쓰는
모듈에 Afferoryta 헤더가 보인다), InputSystem · GamepadSource 의 .cpp 가 구현을 쓴다. `<afferoryta/…>` 는 platform/common 만 include 한다.
ActionMap (settings/input.json) · 창 · PlatformEvent 는 Sandbox 에 남는다.

```text
잠금         afferoryta.lock.json — Afferoryta 판 (EXACT) · 플랫폼 URL · SHA-256, 그리고 sdks.Axiontela (axiontela.lock.json 과 같아야 — 다르면 구성 실패)
캐시         AFFERORYTA_CACHE_DIR (기본 %LOCALAPPDATA%/afferoryta/cache/Afferoryta/<판>/<플랫폼>/)
안에 든 것   lib/Afferoryta<모듈>{,d}.lib 21 개 (Debug · Release 만, RelWithDebInfo · MinSizeRel 은 Release 로), bin/afferoryta_c{,d}.dll (C ABI —
             Sandbox 는 쓰지 않는다), include/afferoryta, lib/cmake/Afferoryta, LICENSE · THIRD_PARTY_NOTICES.md. 배포 묶음에는 들어가지 않는다 (정적 링크)
플랫폼       잠금 파일에는 Windows x64 만 (ADR-0279). Linux · macOS 는 -D SBX_AFFERORYTA_MODE=SOURCE -D SBX_AFFERORYTA_SOURCE_DIR=<체크아웃>
             (Afferoryta 0.1 에는 그 OS 의 패드 장치가 없다 — NullGamepadSource)
연결 도구    cmake/AfferorytaDependency.cmake — Afferoryta 패키지 lib/cmake/Afferoryta/consumer/ 의 사본 (고치려면 그쪽에서)

갱신
1. Afferoryta 에서 새 판을 릴리스 (플랫폼 패키지 · .sha256)
2. afferoryta.lock.json 의 version · url · sha256 (Axiontela 를 같이 올렸으면 모든 잠금 파일을 함께)
3. 새 빌드 폴더로 전체 빌드 · ctest (test_input · test_gamepad · test_action_map) — 단독 커밋 "platform: Afferoryta <판>"
### 5.8 Kinetoryta 패키지 (ADR-0298)

2D 스프라이트 애니메이션 (ADR-0157 — `apps/client/presentation/Animation`) 의 계산 — 시트 격자 칸 UV, 렌더 틱 → 프레임 · 끝, 전이 선택 — 은
[Kinetoryta](https://github.com/blackvrice/Kinetoryta) 바이너리 패키지 (`kinetoryta/sprite/Sprite.hpp` — `SpriteClip::sampleAtTick` ·
`selectSpriteTransition` · `SpriteSheet`) 다. animations.json 해석 · 이름 풀기 · 개체 상태 · 좌우 뒤집기는 엔진에 남는다.

```text
잠금         kinetoryta.lock.json — Kinetoryta 판 (EXACT) · 플랫폼 URL · SHA-256, 그리고 sdks.Axiontela (axiontela.lock.json 과 같아야 — 다르면 구성 실패)
캐시         KINETORYTA_CACHE_DIR (기본 %LOCALAPPDATA%/kinetoryta/cache/Kinetoryta/<판>/<플랫폼>/)
안에 든 것   lib/Kinetoryta*{,d}.lib (모듈별 — 여기서 쓰는 것은 KinetorytaSprite · KinetorytaCore, Debug · Release 만), include/kinetoryta,
             lib/cmake/Kinetoryta, LICENSE · THIRD_PARTY_NOTICES · docs. 배포 묶음에는 들어가지 않는다 (정적 링크)
링크         GenesyraClientRuntime 의 PUBLIC 의존 (Animation.hpp 가 Kinetoryta 타입을 든다). 서버 · Core 는 링크하지 않는다
플랫폼       잠금 파일에는 Windows x64 만 (ADR-0279). Linux · macOS 는 -D SBX_KINETORYTA_MODE=SOURCE -D SBX_KINETORYTA_SOURCE_DIR=<체크아웃>
연결 도구    cmake/KinetorytaDependency.cmake — Kinetoryta 패키지 lib/cmake/Kinetoryta/consumer/ 의 사본 (고치려면 그쪽에서)

갱신
1. Kinetoryta 에서 새 판을 릴리스 (플랫폼 패키지 · .sha256) — 그쪽 test_sprite (floor(틱 × fps ÷ 30) 정확 일치) 통과
2. kinetoryta.lock.json 의 version · url · sha256 (Axiontela 를 같이 올렸으면 잠금 파일을 모두 함께)
3. 새 빌드 폴더로 전체 빌드 · ctest (unit_client 의 test_animation) — 단독 커밋 "client: Kinetoryta <판>"
```

### 5.9 Cognoryta 패키지 (ADR-0299)

Stage 7 `BehaviorSystem` 의 상태 기계 수명 — 시작 (initial · onEnter), 전이 고르기 ((priority 내림, 정의 순) 한 목록 · "*" · 지금 상태로 가는 전이
건너뛰기), onExit → onEnter 순서, 틱당 전이 1 — 은 [Cognoryta](https://github.com/blackvrice/Cognoryta) 바이너리 패키지
(`cognoryta/statemachine/StateMachine.hpp` — `StateMachine` · `TransitionOrder::Unified`) 다. 조건 평가 · 행동 노드 · 난수 · 이동 목표 · 경로와
`ai.behavior` 의 state · enteredTick 은 엔진에 남는다 (매 틱 restore → tick).

```text
잠금         cognoryta.lock.json — Cognoryta 판 (EXACT) · 플랫폼 URL · SHA-256, 그리고 sdks.Axiontela (axiontela.lock.json 과 같아야 — 다르면 구성 실패)
캐시         COGNORYTA_CACHE_DIR (기본 %LOCALAPPDATA%/cognoryta/cache/Cognoryta/<판>/<플랫폼>/)
안에 든 것   lib/Cognoryta<모듈>{,d}.lib (여기서 쓰는 것은 StateMachine · Action · Core, Debug · Release 만), bin/cognoryta_c{,d}.dll (C ABI —
             Sandbox 는 쓰지 않는다), include/cognoryta, lib/cmake/Cognoryta, deps/Axiontela (Sandbox 는 자기 Axiontela 를 쓴다), SBOM ·
             checksums · docs. 배포 묶음에는 들어가지 않는다 (정적 링크)
링크         GenesyraCore 의 PRIVATE 의존. <cognoryta/…> 는 core/systems/BehaviorSystem.cpp 만 (헤더의 캐시는 PIMPL)
릴리스       https://github.com/blackvrice/Cognoryta/releases/tag/v0.1.0 (공개 — 인증 없이 받는다)
플랫폼       잠금 파일에는 Windows x64 만 (ADR-0279). Linux · macOS 는 -D SBX_COGNORYTA_MODE=SOURCE -D SBX_COGNORYTA_SOURCE_DIR=<체크아웃>
연결 도구    cmake/CognorytaDependency.cmake — Cognoryta 패키지 lib/cmake/Cognoryta/consumer/ 의 사본 (고치려면 그쪽에서)

갱신
1. Cognoryta 에서 새 판을 릴리스 (플랫폼 패키지 · .sha256) — 그쪽 test_statemachine (전이 순서 Unified) 통과
2. cognoryta.lock.json 의 version · url · sha256 (Axiontela 를 같이 올렸으면 잠금 파일을 모두 함께)
3. 새 빌드 폴더로 전체 빌드 · ctest (test_ai_systems · det_*_golden · det_replay_*) — 단독 커밋 "core: Cognoryta <판>"
```

### 5.10 Navoryta 패키지 (ADR-0300)

Stage 8 경로 Job 의 격자 A* 탐색 — 이진 힙 열린 집합 · (f, h, 넣은 순번) 동점 · 닫힌 노드 재개방 없음 · 확장 한도 · 최소 h 부분 경로 — 은
[Navoryta](https://github.com/blackvrice/Navoryta) 바이너리 패키지 (`navoryta/pathfinding/Search.hpp` — `searchPath` · `TieBreak::InsertionOrder`)
다. 탐색 도메인 (이웃 순서 · 간선 비용 10 · 14 × moveCost · 코너 컷 금지 · 옥타일 휴리스틱), `PathGridSnapshot`, 직선 검사 · 경유점,
경로 Job 계약은 엔진에 남는다.

```text
잠금         navoryta.lock.json — Navoryta 판 (EXACT) · 플랫폼 URL · SHA-256, 그리고 sdks.Axiontela (axiontela.lock.json 과 같아야 — 다르면 구성 실패)
캐시         NAVORYTA_CACHE_DIR (기본 %LOCALAPPDATA%/navoryta/cache/Navoryta/<판>/<플랫폼>/)
안에 든 것   lib/Navoryta<모듈>{,d}.lib (여기서 쓰는 것은 Pathfinding · Grid · Graph · Core, Debug · Release 만), lib/navoryta_c_static (C ABI —
             Sandbox 는 쓰지 않는다), include/navoryta, lib/cmake/Navoryta, deps/Axiontela (Sandbox 는 자기 Axiontela 를 쓴다), SBOM ·
             checksums · docs. 배포 묶음에는 들어가지 않는다 (정적 링크)
링크         GenesyraCore 의 PRIVATE 의존. <navoryta/…> 는 core/path/Pathfinder.cpp 만
릴리스       https://github.com/blackvrice/Navoryta/releases/tag/v0.1.0 (CI 가 태그에서 만든 패키지 · .sha256)
플랫폼       잠금 파일에는 Windows x64 만 (ADR-0279). Linux · macOS 는 -D SBX_NAVORYTA_MODE=SOURCE -D SBX_NAVORYTA_SOURCE_DIR=<체크아웃>
연결 도구    cmake/NavorytaDependency.cmake — Navoryta 패키지 lib/cmake/Navoryta/consumer/ 의 사본 (고치려면 그쪽에서)

갱신
1. Navoryta 에서 새 판을 릴리스 (플랫폼 패키지 · .sha256) — 그쪽 test_pathfinding (TieBreak 두 모드) 통과
2. navoryta.lock.json 의 version · url · sha256 (Axiontela 를 같이 올렸으면 잠금 파일을 모두 함께)
3. 새 빌드 폴더로 전체 빌드 · ctest (test_pathfinding · det_*_golden · det_replay_*) — 단독 커밋 "core: Navoryta <판>"
```

### 5.11 Semantoryta 패키지 (ADR-0301)

스크립트 언어 (렉서 · 파서 · 검사기 · 코드 생성 · 바이트코드 · 검증기 · VM · 디버그 · d.ts 생성기) 는 [Semantoryta](https://github.com/blackvrice/Semantoryta)
바이너리 패키지 (`Semantoryta::SandboxScriptLanguage` — `<semantoryta/sbs/…>`) 다. 게임 API 표 (`script/profile`) · 언어 도구 (`script/tools`) ·
바인딩 (`core/script`) 은 엔진에 남는다.

```text
잠금         semantoryta.lock.json — Semantoryta 판 (EXACT) · 플랫폼 URL · SHA-256, 그리고 sdks.Axiontela (axiontela.lock.json 과 같아야 — 다르면 구성 실패)
릴리스       https://github.com/blackvrice/Semantoryta/releases/tag/v0.1.0 (공개 — 인증 없이 받는다)
캐시         SEMANTORYTA_CACHE_DIR (기본 %LOCALAPPDATA%/semantoryta/cache/Semantoryta/<판>/<플랫폼>/)
안에 든 것   lib/Semantoryta*{,d}.lib (여기서 쓰는 것은 SemantorytaSandboxScriptLanguage, Debug · Release 만), include/semantoryta,
             lib/cmake/Semantoryta, LICENSE · THIRD_PARTY_NOTICES · docs. 배포 묶음에는 들어가지 않는다 (정적 링크)
링크         GenesyraScript (INTERFACE) = Foundation + Semantoryta::SandboxScriptLanguage + GenesyraScriptProfile (WHOLE_ARCHIVE — 정적 초기화로 표 등록)
플랫폼       잠금 파일에는 Windows x64 만. Linux · macOS 는 -D SBX_SEMANTORYTA_MODE=SOURCE -D SBX_SEMANTORYTA_SOURCE_DIR=<체크아웃>
연결 도구    cmake/SemantorytaDependency.cmake — Semantoryta 패키지 lib/cmake/Semantoryta/consumer/ 의 사본 (고치려면 그쪽에서)

갱신
1. Semantoryta 에서 새 판을 릴리스 (플랫폼 패키지 · .sha256) — 그쪽 시험 (SandboxScript · 진단 표 = 소스) 통과
2. semantoryta.lock.json 의 version · url · sha256 (Axiontela 를 같이 올렸으면 잠금 파일을 모두 함께)
3. 새 빌드 폴더로 전체 빌드 · ctest (unit_script) · ScriptBench — 단독 커밋 "script: Semantoryta <판>"
```

## 6. 셰이더 빌드

```cmake
sbx_add_shader(TARGET GenesyraRender SOURCE shaders/sprite.hlsl STAGES vs:VSMain ps:PSMain
               OUTPUT_HEADER render/generated/SpriteShader.hpp)
```

플랫폼별 산출물과 명령은 [06-RENDERING](06-RENDERING.md) 6장. 산출물은 `build/<preset>/shaders/`에 생기고 실행 파일 옆으로 복사됩니다.

## 7. 실행

현재 구현 (Phase 1 + 3):

```text
GenesyraServer --help | --version | --version-json | --log-level <trace|debug|info|warn|error|off>
GenesyraServer --scenario <random_walk_1k|random_walk_10k> [--ticks N] [--seed N] [--realtime]
    헤드리스로 시나리오를 돌리고 "tick N hash 0x… entities … avg tick … ms" 한 줄을 출력한다.
    --realtime: 30 Hz × speed 로 페이싱, 3틱 넘게 밀리면 기준점을 다시 잡고 overruns 에 센다 (03-SIMULATION 3장).
    네트워크 없이 시나리오만 — 결정론 · 성능 확인용으로 남긴다.
GenesyraServer --world <시나리오|게임 프로젝트|세이브 폴더> [--port 7777] [--bind addr] [--max-clients 16] [--default-role editor]
              [--threads N] [--seed N] [--content-root d] [--snapshot-kbps 256] [--ticks N --exit]  (Phase 9 · 10A)
    네트워크 서버: ServerHost (Simulation 스레드 + Net IO 스레드) + ENet UDP. 시작하면 "listening udp *:<port> world …"
    (--port 0 = 빈 포트), 끝나면 "tick N hash 0x… entities … accepted … rejected … overruns … replication X ms"
    (replication = 스냅숏 만들기 평균, Phase 10A). 세이브 폴더는 world.json 의 팩을 읽는다. 스크립트 시스템이 있으면 그 아래
    시스템마다 "스크립트 <id>: 호출 · 트랩 · 예산 · 건너뜀 · 연료 합 · 최대 (· 꺼짐)" 한 줄 (v0.3 M4-T3 — sbx_sim_check 도 같다).
    (v0.2 M1-T2) 게임 프로젝트 폴더(sandbox.project.json): 프로젝트 검사(18 5.2 — 매니페스트 · 이 엔진 버전 · 팩 · 시작 월드)를
    통과해야 연다 (오류면 문제 목록과 종료 코드 2, 경고는 로그). 팩은 <프로젝트>/content (--content-root 는 쓰지 않는다),
    월드는 entryWorld 세이브 그대로 (틱 · 일시정지 포함), 월드 이름 = 매니페스트 name. 원격 클라이언트는
    --content <프로젝트>/content 로 같은 팩을 읽는다 (ADR-0041).
    --snapshot-kbps: 클라이언트당 복제 예산 KB/s (기본 256, 0 = 제한 없음 — 08 6.3, ADR-0025). 넘는 엔티티는 다음 스냅숏으로.
    --net-sim "latency=80,jitter=10,loss=0.05,kbps=512" (v0.8 ST-06-9): 보내는 쪽 지연 · 손실 흉내 (SimulatedTransport — 클라이언트
    --connect 도 같은 옵션). Studio 테스트 세션이 양쪽에 같은 값을 준다
    0 은 측정용 — 10k 월드의 스냅숏이 1 MB 를 넘어 UDP 받기 버퍼에서 조각을 잃고 클라이언트가 거의 못 받는다 (10B 측정).
    역할: 일시정지 · 한 틱 · 속도는 admin 부터 (10-EDITOR 7장) — 혼자 시험할 때는 --default-role admin.
    (v0.5 M1-T1) 충돌하면 보고 묶음을 남긴다 — <보고 폴더>/<UTC 시각>-GenesyraServer/ (report.json · log.txt · Windows crash.dmp),
    stderr 에 "충돌 보고: <폴더>". 보고 폴더 = SBX_REPORTS_DIR, 아니면 %LOCALAPPDATA%/sandbox/reports (Windows) ·
    $XDG_STATE_HOME/sandbox/reports. 소유자 열쇠 · 사용자 폴더 · 사용자 이름 · IP 주소는 거른다 (덤프는 거르지 않는다).
    [--crash-test] (시험 훅 — SBX_ENABLE_TEST_HOOKS, ADR-0216): 일부러 충돌 — --world 면 월드를 연 뒤 (묶음 문맥 game · package · packs, M1-T2), 클라이언트는
    처리기를 단 뒤 (20-CREATOR-ALPHA 7.1). 묶음은 sbx report 로 본다 (콜스택 · 마지막 로그).
    (12C) [--owner-key <k>]: 클라이언트가 같은 --owner-key 로 들어오면 owner — "접속자" 패널에서 다른 사람의 역할을 바꾼다
    (owner = 누구든, admin = admin 아래인 사람을 editor 이하로). 틀린 열쇠는 접속 거절. 평문이다 (LAN · 신뢰하는 환경).
    (12D) [--saves <dir>]: 세이브 · 리플레이 폴더 (기본 saves — 서버 작업 폴더 기준, 게임 프로젝트면 <프로젝트>/worlds — v0.2
    M1-T5, ADR-0044). 클라이언트 "월드" 패널의 저장 · 불러오기 ·
    기록 · 재생이 여기에 <이름>/ 으로 (admin 부터, 목록은 모두 — 09 4.1, ADR-0031). 기록 중에 Ctrl+C 로 끝내면 리플레이를 쓴다.
    (v0.2 M6-T1) --exit 는 --ticks 에 닿거나 게임이 끝나면 (Finished — 자동 재시작 모드 말고) 끝낸다 — Finished 는 틱을 멈춘다.
    끝날 때 게임 세션이 있으면 "게임 결과: 게임 <상태> · <결과> · team · rule · 점수 · tick · hash" 한 줄을 더 쓴다.
    (v0.8 M6-T1) --world · --connect 없이 열면 Studio 홈 (새 프로젝트 · 열기 · 최근 — 최근은 설정 폴더 studio.json, 안전 모드면 저장 안 함).
    --new-project <폴더> --game-id <id> [--template <empty|시나리오>] [--project-name <이름>]: 시작하자마자 홈의 새 프로젝트 명령 → 그 프로젝트로
    들어간다 (실패면 종료 코드 1 — 헤드리스 시험 studio_new_project)
    (v0.8 M6-T3) --world <프로젝트 폴더> (또는 홈에서 들어간 프로젝트) 면 "빌드" 창 — [검사] [빌드] (sbx check · build 와 같은 길, 일꾼 스레드).
    --run-command <id> (여러 번 — studio.build · studio.check …) · --quit-after-commands: 들어간 뒤 명령, 끝나면 끝낸다 (실패면 종료 코드 1 —
    헤드리스 시험 studio_build)
    (v0.8 M6-T7) 프로젝트면 자동 저장 (설정 폴더 recovery/<해시>/ — 기본 180 초 · 플레이 시작 전, 안전 모드 · 원격은 끔). --autosave-seconds <s>
    (0 = 주기 끔), 앞 실행이 비정상으로 끝났으면 "복구" 창 (--recover = 바로 복구 → worlds/recovered-<n> 을 연다). (시험 훅 —
    SBX_ENABLE_TEST_HOOKS, ADR-0216) --abort-after-autosaves <n> = n 번째 자동 저장 뒤 정리 없이 끝 (종료 코드 3 — studio_recovery)
    (v0.8 ST-06-9) 프로젝트면 "테스트" 창 · 명령 studio.test-start · studio.test-stop — GenesyraServer + GenesyraClient 1 ~ 4 를 프로세스로
    (127.0.0.1:<포트>, 저장한 프로젝트, 로그 <임시>/sbx-test-<포트>/). --test-clients <n> (기본 2) · --test-net-sim <글> · --test-port <p>
    (기본 7790) · --test-headless-frames <n> (클라이언트 헤드리스 n 프레임 · 클라이언트가 모두 끝나면 서버 멈춤 파일 <로그>/server.stop 으로 서버도 끝 —
    --quit-after-commands 가 기다린다, 실패면 1). 프로젝트에 content/ 가 있으면 클라이언트에 --content <프로젝트>/content (APP-G-01, ADR-0267)
    (v0.8 M5-T1) --replay <기록 폴더> (start/ + replay.sbxr): 로컬 서버로 재생 — <프로젝트>/worlds/<이름> 이면 그 프로젝트로, 아니면 start/
    세이브로 연다. 헤드리스면 끝 줄 "리플레이 끝: <이름> — 재생 끝 — N call, 해시 K개 일치" 를 쓰고 끝 (기록과 다르거나 다른 콘텐츠면
    "리플레이 실패" · 종료 코드 1, replay.sbxr 가 없으면 2). --world · --connect · --saves · --script 와 같이 쓰지 않는다
    (v0.8 NG-03) Player 모드: --play <패키지> (또는 .sbpkg 경로 하나만 — 파일 연결) — Studio 창 없이 게임만, 열지 못하면 사람 말 오류 화면 (헤드리스는
    종료 코드 2), 최근 게임 = 설정 폴더 player.json. --player = 최근 게임 화면
    (v0.8 M5-T3) --record <이름> (--world): 첫 틱부터 세이브 폴더의 <이름> 에 기록 — 끝내면 replay.sbxr (서버도 GenesyraServer --record).
    --report-on-exit: 끝낼 때 보고 묶음 (보고 폴더 — SBX_REPORTS_DIR) 에 로그 · --record 의 리플레이 (replay/) — sbx report <묶음> 으로 본다
    (v0.8 M5-T2) --replay-seek <call>: 끝 앞 → 그 call (뒤로 — 시작 세이브에서 다시) → 끝 으로 탐색하며 각 걸린 시간을 쓴다 (시험 · 측정).
    창에서는 "월드" 창의 재생 타임라인을 끌어 놓는다
    (v0.8 UI-3) "콘솔" 창 (아래 도크 — 로그의 최근 256 줄 · 수준 · 거르기 · 지우기 · 복사), 목록의 오른쪽 클릭 (이것만 선택 · 카메라 맞추기 ·
    지우기), 툴은 툴바 (편집 창은 지금 툴의 설정). 창 제목은 "<프로젝트> — Genesyra Studio" (개발자 창 · --console 이면 진단 줄)
    (v0.8 UI-2) --world 없이 열면 Studio 홈 (창 전체) — 프로젝트 카드 · 검색 · 프로젝트 열기 (경로) · 새 프로젝트 (템플릿 → 이름 · gameId → 위치) ·
    예제 (samples/ 를 복사해서 연다 — 배포 묶음은 실행 파일 옆 samples/) · 복구 가능 표시 (깨끗이 끝나지 않은 프로젝트)
    (v0.8 UI-1) 월드에 들어가면 Studio 셸 — 메뉴 (파일 · 편집 · 보기 · 프로젝트 · 도움말) · 툴바 (툴 · 되돌리기 · 플레이/멈춤 · 일시정지 ·
    저장 · 빌드 · 서버 + 클라이언트) · 상태 막대 · 도크 공간 (가운데 = 월드). 진단 창 (시뮬레이션 · 통계 · 네트워크 · 스크립트 프로파일 ·
    접속자 · 키 · 레이아웃) 은 보기 › 개발자 창 (studio.json "developerPanels"), 간격은 보기 › 보통/촘촘 ("density"). F1 = 모두 숨김
    (v0.13 ST-08-2) 처음 창은 적게 (목록 · 인스펙터 · 편집 · 콘솔 · 프로젝트 — v0.13 ST-08-3 파일 트리) — 나머지는 보기 메뉴 · 배치, 모든 도킹 창에 X. 켜진 창은
    작업 공간 배치에 남는다 (다음 실행도 같다 — 예전 studio.json "windows" 는 시작 때 지운다, ADR-0290)
    (v0.8 M6-T6) 창 배치는 설정 폴더 studio/layouts/<이름>.guidock (놓은 뒤 · 끝낼 때 저장, 안전 모드는 끔 — 예전 ImGui <이름>.ini 는 시작 때
    <이름>.ini.old 로, ADR-0290) — 명령
    studio.save-layout · studio.reset-layout. --layout <이름> = 그 배치로 시작하고 기억 (studio.json layout — 틀린 이름은 종료 코드 2).
    studio.json 의 autosaveSeconds 가 자동 저장 기본 주기 (--autosave-seconds 가 이긴다)
    (v0.2 M6-T1) [--script <파일>]: 자동 플레이 스크립트 (13 5.1 — 서버 러너가 정한 단계에 명령). 게임이 끝나거나 maxTicks 면
    결과 한 줄을 쓰고 끝낸다, expect 와 다르면 종료 코드 1. --start-game 과는 같이 쓰지 않는다. 클라이언트도 같은 옵션
    (GenesyraClient --world <…> --script <파일> — 헤드리스면 끝날 때 같은 결과 줄을 쓰고 끝, 창이면 끝난 판을 본다).
    데모: GenesyraServer --world samples/rabbit_guard --script samples/rabbit_guard/playthrough.json --port 0
    스크립트 데모 (v0.3 M6-T1): GenesyraServer --world samples/mana_regen --script samples/mana_regen/playthrough.json --port 0
    패키지 데모 (v0.4 M6-T1): sbx install samples/stash 다음 GenesyraServer --world samples/stash --script
    samples/stash/playthrough.json --port 0 (설치하지 않으면 P8 — 설치 폴더 .sandbox 는 저장소 밖)
    (v0.2 M2-T3) [--start-game]: 게임 모드가 있는 프로젝트(매니페스트 gameMode)는 Lobby 로 열려 틱이 오르지 않는다 — admin 이
    클라이언트 "게임" 패널에서 시작하거나, 이 옵션으로 서버가 첫 틱에 시작한다 (헤드리스 · CI: --start-game --ticks N --exit).
    게임 모드가 없는 월드에 주면 종료 코드 2. 재시작(WorldOp Restart · GameMode.restart auto)은 시작 월드를 다시 연다 (ADR-0046).
    Ctrl+C: 접속자에게 Disconnect{ServerShutdown} 을 보내고 끝낸다. 암호화 없음 — LAN · 신뢰하는 환경 전용 (R6).
    Windows 방화벽이 처음 실행 때 UDP 허용을 묻는다 (같은 PC 안 127.0.0.1 은 묻지 않아도 된다).
종료 코드: 0 정상 · 1 실행 오류 · 2 잘못된 인자 (모르는 월드 포함)

sbx new <폴더> --id <gameId> [--name 이름] [--from <시나리오>] [--mode <GameMode id>] [--content-root d] [--seed n]
                                                                                            (v0.2 M1-T4, ADR-0043)
sbx new <폴더> --template <id> --id <gameId> [--name 이름] [--pack-id <팩>]                 (v0.10 M6-T2, ADR-0144)
  게임 템플릿 — samples/ 의 template.json 이 있는 예제 (minigame = 노코드 미니게임 + HUD · board = 스크립트 보드게임 (틱택토) ·
  survival = 생존 (모닥불 지키기) · physics = 물리 미니게임 (구슬 모으기 — v0.11 NG-19) · dungeon = 2D 타일맵 (보석 동굴 — v0.12
  NG-20)) 를 복사하고
  gameId · 이름 · 판 0.1.0 · 엔진 범위 · 세이브 결속 · SDK 를 새로 쓴다 (--from · --mode 와 같이 쓰지 않는다). 검사 오류 · 경고 0 을
  통과해야 제자리로. sbx templates 가 "--template <id> 제목 — 설명" 줄로 보인다.
  --pack-id <팩> (v0.12, ADR-0166): 템플릿의 팩 (하나) 이름을 바꾼다 — 폴더 · pack.json id · 팩 안 글 · 자동 플레이 · 시작 월드의
  "<옛>." · "<옛>/" · "<옛>" 낱말 · 매니페스트 (팩 · 게임 모드), 시작 월드를 옛 해시 없이 열어 다시 저장, 자동 플레이의 expect.hash
  는 뺀다 (id 가 바뀌어 같은 판도 해시가 다르다). 소문자 · 숫자 · '_' (core 아님)
sbx resave <폴더> [--resume]                                                               (v0.10 M6-T2)
  시작 월드 (worlds/<이름>) 를 지금 프로젝트 콘텐츠로 다시 저장 — Studio 의 Ctrl+S 와 같다 (개체 · 지형 · 틱 그대로, 세이브의 게임
  결속 그대로). 팩을 더하거나 고친 뒤의 P4 경고 ("콘텐츠가 저장 당시와 다르다") 를 창 없이 없앤다. --resume = 일시정지를 풀고 저장
  (편집 단계로 명령만 적용 — 틱은 나아가지 않는다) — 바로 도는 게임의 시작 월드. 시작 월드가 worlds/ 밖이면 거절
sbx ui list|add|set|remove <폴더> <UI 문서> …                                          (v0.10 NG-18, ADR-0147)
  UI 문서 (예: content/<팩>/presentation/ui/hud.json) 를 UI 디자이너의 모델 (editor/services/UiDesignService) 로 화면 없이 고친다.
  경로 "/" = root · "/0/2" = 자식 번호. list = 노드 (경로 · 종류 · id · 글자) · 검사, add <부모> <종류> = 라이브러리 기본값을 끝에 (새
  경로를 쓴다), set <경로> <키> <JSON 값> = 속성 하나 (children · kind 는 거절), remove <경로>. 고친 뒤 저장 — 검사 오류면 저장하지
  않고 종료 코드 1. 신호 · 머티리얼이 콘텐츠에 있는지는 sbx check 가 본다 (U6)
sbx check <폴더 | 파일.sbpkg>  ·  sbx build <폴더> [--out 파일.sbpkg] [--profile <이름>]  ·  sbx templates  ·  sbx sdk [<폴더>]  ·  sbx --version
  (sdk — GenesyraScript SDK 선언 sandbox.d.ts 를 쓴다, v0.3 M2-T2. 저장소의 sdk/ 를 갱신: sbx sdk sdk — 19 14장)
  (v0.4 M5-T2, ADR-0077 — 라이선스 요약) build 는 "  팩 n — <라이선스> <수> · …" 한 줄 (라이선스가 없는 팩은 "라이선스 없음"),
  check <파일.sbpkg> 는 팩마다 "  팩 <id> <version> · <license> · <폴더> · digest <앞 16>…" (형식 1 패키지면 요약이 없다고)
sbx digest <팩 폴더> [--cache | --cache-dir <폴더>]   (v0.4 M2-T1, ADR-0071 — 09 10장)
  "팩 <id> <version> — 파일 n · m 바이트" · "digest <64 글자>" (링크 · 경로 · 크기 거절은 종료 코드 2). --cache 는 사용자 캐시에,
  --cache-dir 는 그 폴더에 넣고 "캐시 <폴더> (넣음 | 이미 있음)"
sbx resolve <프로젝트> [--cache-dir <폴더>]   (v0.4 M3-T1 — 09 11장)
  매니페스트 dependencies 에서 출발해 소스를 받아 그래프를 푼다: "의존 그래프: 팩 n · 오류 m" · 팩마다 "  <id> <version> · <license>
  · <소스> · digest <앞 16>… ← <요구자들>" · "  오류: …" (충돌 · 범위 · 순환 — 있으면 종료 코드 1)
sbx new --pack <폴더> --id <팩 id> [--license <SPDX>]   (v0.4 M4-T2, ADR-0076)
  패키지 (팩) 틀 — pack.json (0.1.0 · license — 없으면 LicenseRef-proprietary) · scripts/main.ts (컴포넌트 <팩>.counter · export
  function bump) · scripts/tick.ts (시스템 <팩>.tick) · prefabs/thing.json. 검사를 통과해야 제자리로 (비지 않은 폴더는 종료 2).
  게임에서: sbx add <게임> <팩> --path <폴더>, 스크립트는 import { Counter } from "@<팩>/main"
sbx test <프로젝트>   (v0.4 M4-T2, ADR-0076 — 13 5.1)
  검사 → playthrough.json · tests/*.json 을 같은 프로세스에서 끝까지 · expect. "통과 | 실패 <파일> — <결과>" · "시험: 통과 n ·
  실패 m". 검사 오류 · 실패가 하나라도 있으면 종료 1
genesyra <명령>   (APP-E-03, ADR-0245 — 플랫폼 명령줄. sbx 명령은 그대로 · 같은 구현)
  create · validate · package = sbx new · check · build. open <폴더> [--ide] (GenesyraStudio --world · GenesyraIDE --project) · run <폴더 | .sbpkg>
  (GenesyraClient --world) — 따로 띄운다, --dry-run 은 명령줄만. server start <폴더 | .sbpkg> [--name n] [--port p] → GenesyraServer --ready-file ·
  --stop-file, 준비 파일을 30 초 기다려 기록 <사용자 설정>/servers/<n>.json. server stop [<n>] (멈춤 파일 → 깨끗이 · 20 초) · server list.
  version [--json] = 이 판 + 옆 프로그램마다 --version-json (없으면 --version 첫 줄) · 형식 판 호환 검사 — 다르면 "호환 안 됨" · 종료 1
  (APP-F-02, ADR-0265). publish = "플랫폼 서비스 없음" 종료 3. 종료 코드는 sbx 와 같다 (0 · 1 · 2)
cmake --build --preset <구성> --target sbx_release_components   (APP-F-01, ADR-0264 — 프로그램별 묶음)
  같은 폴더에 genesyra-<hub | client | server | studio | ide | sdk>-<버전>-<플랫폼>.zip (+ -symbols.zip) — 그 프로그램의 실행 파일과 그것이 읽는
  데이터만 (Studio 는 테스트 세션의 Client · Server 를 같이). zip 안의 폴더는 모두 genesyra-<버전>-<플랫폼>/ — 같은 곳에 풀면 합쳐진다.
  하나만은 --target sbx_release_<종류>. SHA256SUMS.txt 는 묶음마다 줄을 더한다. CI windows 잡이 전체 묶음과 같이 올린다
cmake --build --preset <구성> --target sbx_release   (v0.5 M1-T4 — 배포 묶음, 20 7.7)
  <빌드>/release/<구성>/ 에 genesyra-<버전>-<플랫폼>.zip (실행 파일 — GenesyraClient · GenesyraStudio (ADR-0241) · GenesyraIDE (ADR-0240) · GenesyraServer · sbx · genesyra (ADR-0245) · content · assets ·
  samples · sdk · docs · BUILD.txt) ·
  -symbols.zip (PDB) · SHA256SUMS.txt (sha256sum -c 형식). 실행 파일은 옆의 content/ · assets/ 를 먼저 찾고, 없으면 빌드한
  저장소의 것 (개발 빌드). 서버 로그 "콘텐츠 루트 <폴더>" 가 고른 곳. CI windows 잡이 RelWithDebInfo 로 만들어 아티팩트로 올린다
sbx doctor <프로젝트 | 패키지.sbpkg>   (v0.5 M1-T2 — 20 7.3)
  진단 — "[영역] 수준 문장" 줄마다 "→ 고치는 법": 엔진 · 환경 (지원 매트릭스) · 패키지 (깨짐 · 형식 · 라이선스) · 매니페스트 ·
  엔진 범위 (새 엔진 · 옛 엔진) · 의존 · 설치 (→ sbx install) · 콘텐츠 · 시작 월드 · 도구. 끝 줄 "진단: 오류 n · 경고 m",
  오류가 있으면 종료 1
sbx report [<묶음 | 이름>] [--lines <n>] [--reports-dir <d>]   (v0.5 M1-T2 — 20 7.2)
  충돌 보고 묶음 — 없으면 보고 폴더의 목록 (새것부터), 있으면 요약 · 콜스택 · 마지막 로그 (기본 40 줄) · 파일 · 덤프 알림
sbx install <프로젝트> · update <프로젝트> [<팩>] · add <프로젝트> <팩> [--path <p> | --git <URL> --rev <r>] [--version <범위>]
    · remove <프로젝트> <팩>   (모두 [--cache-dir <폴더>] — v0.4 M3-T3, ADR-0074 · 09 12장)
  install 은 잠금 sandbox.lock 그대로 (캐시의 digest → 없으면 소스가 잠금과 같을 때만, 잠금이 없으면 해결해서 만든다), update 는
  다시 해결 (팩을 주면 그 팩만 바뀔 수 있다), add 는 매니페스트 dependencies 에 더하고 설치 (소스가 없으면 content/ 의 팩), remove 는
  빼고 다시 설치. 설치는 트랜잭션 — 실패하면 매니페스트 · 잠금 · .sandbox/packages 모두 그대로. 출력 "설치: .sandbox/packages 에
  팩 n · 잠금 sandbox.lock 팩 m [· 매니페스트 갱신] [· tsconfig.json paths 갱신]" 과 팩마다 "  <id> <version> · <license> ·
  <소스> [· digest <앞 16>…]". (v0.4 M4-T1, ADR-0075) 만든 그대로의 tsconfig.json 이면 스크립트 팩마다 "@<팩>/*" paths 를 맞춘다.
  실패는 종료 코드 2 (매니페스트 형식 오류는 1)
sbx fetch --git <URL> --rev <태그 · 커밋> [--id <팩>] [--cache-dir <폴더>]   (v0.4 M2-T2, ADR-0072)
  시스템 git 으로 저장소 (뿌리 = 팩) 를 받아 rev 를 꺼내 캐시에 — "팩 …" · "commit <40 글자>" · "digest …" · "캐시 …". git 이 없거나
  받기 · 꺼내기가 실패하면 종료 코드 2 (git 의 말을 붙인다)
    new: 빈 폴더에만 새 게임 프로젝트 (sandbox.project.json + worlds/main). --from 이 없으면 빈 월드(내장 콘텐츠 · 16 × 16 청크 ·
    일시정지), 있으면 그 시나리오의 팩을 content/ 로 복사하고 첫 틱의 월드로. 옆의 <폴더>.sbx-new 에 만들어 검사(오류 · 경고 0)를
    통과해야 제자리로 — 실패하면 아무것도 남기지 않는다. 엔진 범위는 ">=<이 엔진> <1.0.0". (v0.3 M5-T1, ADR-0065) 스크립트
    SDK sdk/sandbox.d.ts · tsconfig.json 도 만든다 (팩의 scripts/*.ts — IDE 자동 완성 · tsc 검사).
    asset import <프로젝트> (v0.6 M6-T9): assets/ 의 id 없는 원본마다 <파일>.meta (새 id — 겹치지 않게) 를 쓰고 훑기 요약 "에셋: id N · id
    없음 M". asset newid <프로젝트> <assets/경로>: 그 파일의 .meta 에 새 id (importer · settings 그대로 — 복사한 그림의 A3 를 고친다).
    build 는 에셋이 있으면 형식 3 (09 9장), id 없는 원본 · A3 · A5 가 있으면 만들지 않는다.
    check: 프로젝트 검사 (18 5.2 — 매니페스트 · 엔진 범위 · 팩 · 시작 월드 열기 · SDK 파일 P6 — .sbpkg 이면 P6 없음 · 에셋 A1 ~ A5 — assets/ 가 있으면
    "에셋: id N · id 없음 M"). "프로젝트 검사: 오류 N, 경고 M (…)".
    (v0.4 M1-T2) 매니페스트 dependencies 가 있으면 "의존: n" 과 "  <팩> <범위> → <찾은 version> · <license> [· path … | · git …@…]"
    줄 끝에 읽은 폴더 "(content/<팩>)" 또는 "(.sandbox/packages/<팩>)" (v0.4 M3-T2). 범위 밖이면 P7, 설치가 잠금
    sandbox.lock 과 다르면 · 잠금이 매니페스트와 어긋나면 · path · git 의존을 설치하지 않았으면 P8 오류 (18 5.2 — sbx install).
    스크립트가 있으면 "스크립트: 팩 n · 컴포넌트 n · 시스템 n · SDK sdk/sandbox.d.ts 최신|다름|없음" 과 "  시스템 <id> — <파일> ·
    onTick (n 틱마다) · onEvent (…)" (v0.3 M5-T1). 스크립트 진단은 문제 목록 ("content/<팩>/scripts/a.ts:줄:열: 오류 S426 — …").
    (T1 의 sbx_sim_check --validate-project 를 옮겼다.) 종료 코드: 0 · 1 검사 오류 · 2 잘못된 인자 · 만들기 실패
    실행은 GenesyraServer --world <폴더> · GenesyraClient --world <폴더>.
    --mode (v0.2 M3-T3, ADR-0049): 매니페스트 schemaVersion 2 · gameMode — 템플릿 콘텐츠에 없는 모드면 종료 코드 2 와 있는 모드.
    build (v0.2 M5-T2, ADR-0054): 게임 패키지 하나 (09 9장) — 기본 <폴더>/build/<gameId>-<version>.sbpkg. 검사 오류면 만들지
    않는다. 같은 프로젝트의 두 빌드는 같은 바이트. check <파일.sbpkg> = 파일마다 SHA-256 · digest 확인 (고친 패키지면 종료 코드 1)
    → 풀어서 프로젝트 검사. GenesyraServer · GenesyraClient --world <파일.sbpkg> 도 같은 검증 뒤 연다 (세이브 = <이름>-saves).
    데모 "토끼 지키기":  sbx new Demo --id studio.demo --from ecosystem_small --mode eco.protect
                         GenesyraClient --world Demo  →  "게임" 패널 시작  →  Q 먹이 주기 · E 덫 놓기 (커서 자리)

sbx_net_probe [--connect host:port] [--name n] [--content-root d] [--seconds s] [--timeout s]
              [--pause] [--resume] [--step n] [--speed x] [--create x,y]       (Phase 9 — 화면 없는 접속 확인 도구)
    접속 → "접속 client #1 role … world … tick …" → 명령 결과 "결과 #n <명령> 수락 tick … | 거절 <ErrorCode> — 사유" →
    "서버 tick … · 개체 … · 틱 … ms · TPS · 접속 …" → (Phase 10A) "복제 개체 N · 스냅숏 M (다시 맞춤 R) · 지형 청크 C · 받은 X KB"
    → "probe 끝: 명령 N 수락 a 거절 r". 복제 개체 수는 --seconds 동안 따라온 만큼 (예산이 걸리면 큰 월드는 늦게 다 온다).
    콘텐츠가 다르다고 거절되면 서버가 알려 준 팩을 --content-root 에서 읽어 한 번 다시 접속한다.
    종료 코드: 0 · 1 접속 실패/거절 · 2 잘못된 인자 · 3 거절된 명령 있음

sbx_sim_check --help      결정론 하네스. 옵션은 13-TESTING 4장

sbx_bench [--quick] [--out result.json] [--machine name] [--threads n] [--only <이름 접두사>]   (14-PERFORMANCE 2장)
    기본 구성에는 없다: -DSBX_BUILD_BENCH=ON 으로 구성해야 타깃이 생긴다 (CLion 은 프로필의 CMake options 에).
    예: --only net. → net.snapshot (50k, 클라이언트 1 · 4 · 16, 관심 = 월드 전체 · 화면) · net.late_join (Phase 11).
    --quick 은 10k · 클라이언트 4 까지. 숫자는 Release 로

GenesyraClient · GenesyraStudio (Phase 6 — 빈 창 + 앱 상태기계, --help 에 전체 목록). GenesyraClient 는 게임 — 늘 Player 모드, 아래의 제작 옵션
    (--new-project · --template · --project-name · --game-id · --recover · --autosave-seconds · --abort-after-autosaves · --run-command ·
    --quit-after-commands · --test-* · --layout · --ui) 은 GenesyraStudio 만 받는다 (ADR-0242). GenesyraStudio 는 --play · --player 를 받지 않는다 (ADR-0241)
    [--console] [--headless] [--frames N] [--fps HZ] [--width W] [--height H] [--input settings.json] [--log-input]
    [--log-level L] [--version]
    (Phase 7A) [--no-render] [--rhi-debug] [--rhi-gbv] [--rhi-warp] [--rhi-fl11] [--vsync on|off] [--frames-in-flight 2|3]
    렌더러가 있으면 화면을 천천히 색이 바뀌는 어두운 색으로 지우고, 제목 줄 끝에 "D3D12 60 fps VSync 켬" 이 붙는다.
    (Phase 13A) [--rhi auto|dx12|vulkan] — 빌드에 든 백엔드만 (Windows 는 -D SBX_ENABLE_VULKAN=ON 으로 구성하면 vulkan).
    (Phase 14C) [--rhi metal] — macOS ("window Cocoa, render Metal"). --rhi-warp 는 Metal 에서 경고 후 기본 GPU.
    --version 의 render 는 기본 백엔드 + 빌드에 든 다른 백엔드 ("render D3D12 (+Vulkan)").
    (Phase 13B) Linux: X11 창 + Vulkan ("window X11, render Vulkan"). DISPLAY 가 없으면 창을 만들지 못하고 종료 코드 1 —
    --headless 로.
    (Phase 13C) [--platform auto|x11|wayland] — Linux 창 시스템. auto = WAYLAND_DISPLAY 가 있으면 Wayland, 안 되면 X11
    (Xwayland). 강제한 쪽이 안 되면 종료 코드 1. 로그 "창 Wayland" = 실제로 고른 것, --version 은 빌드에 든 것
    ("window Wayland · X11"). Wayland 창은 libdecor 틀 · 정수 배율(wl_output.scale) · text-input-v3 입력기.
    (Phase 10B) [--world <시나리오|게임 프로젝트|세이브 폴더>] [--connect host:port] [--name <이름>] [--seed N] [--threads N]
                [--content <dir>] [--assets <dir>]       (8A 의 --direct-sim 은 지웠다 — ADR-0026)
    --world: 싱글플레이 — 같은 프로세스의 서버(LocalServerHost: ServerHost + Loopback, 역할 owner)로 시나리오 · 게임 프로젝트
    (v0.2, 서버와 같은 규칙) 또는 세이브를 돌리고 접속한다. 창에서는 서버의 Simulation · Net IO 스레드, --headless 는 프레임 안에서 (틱 수 고정).
    --threads 는 그 Worker 수 (기본 코어 수 - 2 를 1~4, 결과는 같다 — D5).
    --connect: GenesyraServer 에 접속 (포트 기본 7777). 콘텐츠가 다르다고 거절되면 서버 팩을 --content 에서 읽어 다시.
    (v0.2 M1-T3) 게임 프로젝트 서버면 "월드" 패널 · --headless 끝 줄(game …)에 게임 이름 · gameId · 버전. 그 팩은
    --content <프로젝트>/content 로 (못 읽으면 실패 문구가 안내한다 — ADR-0042).
    일시정지 · 한 틱 · 속도는 서버 명령 — 원격 서버의 기본 역할 editor 는 거절된다 (서버 --default-role admin).
    (12C) --owner-key <k>: 서버의 --owner-key 와 같으면 owner 로 접속 (--connect 만 — 싱글플레이는 언제나 owner).
    (12D) --saves <dir>: 싱글플레이(--world)의 세이브 · 리플레이 폴더 (기본 saves — 작업 폴더 기준). --connect 는 서버의 --saves.
    (v0.2 M1-T5) 게임 프로젝트면 기본 <프로젝트>/worlds, "월드" 창 · Ctrl+S 의 처음 이름 = 시작 월드 (ADR-0044).
    접속하고 첫 스냅숏을 받을 때까지 Connecting, 거절 · 끊김이면 오류를 남기고 종료 코드 1.
    (Phase 11) 화면에 보이는 영역 + 1 청크만 받는다 (관심 영역 — 줌 아웃해 월드 전체가 보이면 전부). --connect 에서 네트워크가
    끊기면(시간 초과) 같은 세션 토큰으로 2 초마다 다시 접속하고 60 초 넘으면 끝낸다 — 그동안 마지막 화면이 남고 상태 줄에
    "다시 접속 중 N 초". 서버가 Ctrl+C 로 끝났거나 쫓아냈으면 바로 끝낸다.
    제목 줄에 "<월드> tick · 개체 · TPS · 틱 ms (· RTT)" 와 "fps · 월드 · 추출 · 렌더 ms". 끝날 때
    "world <이름> tick N 개체 M 스냅숏 S (다시 맞춤 R) · 받기 · 적용 X ms" + 프레임 평균 (+ 로컬 서버 틱 · 스냅숏 만들기).
    성능을 볼 때는 RelWithDebInfo/Release 로 (Debug 는 틱 · 적용이 5 ~ 10 배 느리다 — 14-PERFORMANCE 7.7 · 7.10).
    월드 조작: WASD/화살표 이동 · 휠 확대(커서 기준) · 가운데 끌기 · Home 맞춤 · Space 일시정지 · . 한 틱 · = / - 속도
    (8B) 왼쪽 클릭 선택 · 왼쪽 끌기 박스 선택 · Shift 더하기/빼기 · Esc 해제 · G 격자 · V 선택한 개체의 감지 반경 · 경로.
    (12A) 에디터 툴: 1 선택 · 2 이동 · 3 배치 · 4 지형 · 5 지우기 (왼쪽 = 툴, 지형은 오른쪽 = 바탕으로 지우기), Delete = 선택
    지우기. 패널 "편집"(오른쪽 아래): Prefab 목록 · 머티리얼 · 브러시 · 격자 맞춤. 제목 줄에 "툴 …" (10-EDITOR 3장, ADR-0028)
    (12B) Ctrl+Z 되돌리기 · Ctrl+Y 다시 하기 (편집 패널의 단추에 무엇을), F 선택으로 카메라. 패널 "인스펙터"(선택한 개체의 컴포넌트
    값 — 바꾸면 서버로, "(서버)" = 서버 전용 값) · "목록"(관심 영역 안의 개체, 거르기, 두 번 클릭 = 카메라) (10-EDITOR 4 · 6.2장)
    (12C) 패널 "접속자"(접속자 · 역할, owner · admin 은 역할 콤보) · "콘텐츠" 창("편집" 패널의 "콘텐츠 창" 단추 — 규칙 · 행동 ·
    Prefab 의 JSON 을 고쳐 "검사" · "적용", 모두에게 · 세이브에 남는다). 역할이 막는 툴은 숨는다 (10-EDITOR 7 · 8장, ADR-0030)
    (12D) 패널 "월드"(처음엔 접혀 있다 — 제목 줄 "월드 — 보통"을 눌러 펼친다): 이름 · 저장 · 기록 시작/끝 · 새로고침, 서버의
    세이브 · 리플레이 목록 → 불러오기 · 재생, 기록 · 재생 상태 (call · 해시 일치). Ctrl+S = 그 이름으로 저장. 불러오기 · 재생은 모든 접속자의 월드를 바꾸고 되돌리기 기록을 비운다. 재생
    중에는 편집이 거절되고 Space · . · = / - 가 재생을 멈추고 · 한 call · 배율 — 끝나면 그 월드에서 일시정지 (10-EDITOR 9장)
    제목 줄 끝에 "GPU … ms (지형 · 스프라이트 · 격자 · 선)" — 패스별 GPU 시간 (타임스탬프, ADR-0022)
    (Phase 8C) [--font <ttf|ttc>] [--no-ui]
    ImGui 패널 "시뮬레이션" · "통계" (F1 로 숨김). 폰트: --font → Windows 맑은 고딕 · Linux Noto Sans CJK · 나눔고딕 (13B)
    → 내장 영문 (ADR-0023).
    (10B) 패널 "네트워크": 서버 · 역할 · RTT · 스냅숏(epoch · 다시 맞춤) · 받은 KB/s · 적용 ms · 보간 지연 · 거절된 명령.
    (11) + "관심 영역" (월드 전체 | 청크 x0..x1 × y0..y1) · "다시 접속" (횟수 | 중…).
    Linux · Wine 시험에서 한글: --font /usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc (Wine 은 Z:/usr/…)
    (v0.5 M1-T3) 사용자 설정 폴더 (SBX_CONFIG_DIR · %APPDATA%\sandbox · macOS ~/Library/Application Support/sandbox · XDG —
    07 8장) 의 client.json {"uiScale": 0.5~3, "updateCheck": bool, "updateFeed": "<파일>", "locale": "<BCP 47>" (v0.7), "fonts": ["<파일>", …] (v0.7 M4-T2 — 대체 폰트, --font 뒤 · OS 기본 앞), "gameUiScale": 0.75~2 (v0.7 M4-T4 — 게임 UI 배율, [--game-ui-scale <s>] 가 이긴다), "audio": {"master" · "sfx" · "ambient" · "ui": 0~1} (v0.12 RT-06-15 — 버스 볼륨 시작 값)} · input.json (키 바인딩 — 기본 위,
    --input 아래 — "키" 패널이 기본과 다른 것만 저장, v0.7 M4-T3). 깨진 파일은 "<이름>.broken-<UTC>" 로 옮기고 "알림" 창 · 로그 "알림: …" 에 알린 뒤 기본값으로 시작한다.
    [--safe-mode]: 두 파일 · UI 배율 · 패키지 캐시 (임시 폴더 sbx-packages-safe — 매번 빈 것) 를 쓰지 않는다.
    [--update-feed <파일 | https://URL>]: 릴리스 피드 (GitHub Releases "List releases" JSON) — 이 클라이언트보다 새 버전이면
    알림만 (받기 · 설치는 직접). URL 은 시스템 curl 로 백그라운드에서 (https 만 · 5 초 — M1-T4, ADR-0084). 예:
    --update-feed https://api.github.com/repos/<소유자>/<저장소>/releases. 피드가 없거나 · 오프라인 · 깨졌으면 조용히 (20 7.5 · 7.6)
    [--locale <ko | en | en-US …>] (v0.7 M4-T1): 게임 UI 문자열 표의 로케일 — --locale → client.json locale → OS 로케일. 꼴이
    아니면 (english · C) 명령줄 오류. 표가 없는 로케일이면 팩의 기본 표 (20 5장)

sbx_render_tests [--rhi auto|dx12|vulkan] [--warp] [--debug] [--gbv] [--fl11] [--update-references] [--references <dir>]
                 [--out <dir>] [doctest 옵션]
    기준 이미지 tests/render/references/*.png (백엔드 공통). 실패하면 --out 에 <name>.actual.png · <name>.diff.png
    (13A) --rhi: 빌드에 든 백엔드 (auto = 플랫폼 기본). Vulkan 의 --warp = CPU 장치(lavapipe), --gbv = 동기화 검증.
    GPU 가 있는 Linux 에서 lavapipe 로만: VK_DRIVER_FILES=/usr/share/vulkan/icd.d/lvp_icd.json (CTest 가 그렇게 한다)
    Windows 는 GUI 서브시스템 실행 파일이라 PowerShell 에서 실행해도 로그가 안 보인다 → --console (부모 콘솔에 붙는다).
    CLion 실행 창·CTest 처럼 출력이 이미 연결된 곳에서는 그대로 보인다.
    창이 없는 빌드(macOS · SBX_ENABLE_X11 · SBX_ENABLE_WAYLAND 둘 다 OFF)에서는 --headless 로만 돈다. 끝날 때 "ImGui 창: <그린 최상위 창 · 로 이음 | 없음>" (APP-C-05 — 시험이 개발 창이 없는지 본다) 과 "GenesyraClient 끝: frames N state Shutdown".
    (v0.3 M5-T3) 콘텐츠에 client 스크립트 시스템이 있으면 그 앞에 시스템마다 "클라이언트 스크립트 <id>: 호출 · 트랩 · 예산 · 건너뜀 ·
    연료 합 · 최대 · 시간 · 최대 ms" 와 "클라이언트 스크립트 마지막 프레임 N: 글자 n · 줄 m" · 그 줄들 (19 21 · 22장).
    (v0.3 M5-T4) GenesyraServer 끝의 "스크립트 <id>: …" 줄에도 " · 시간 <합> ms · 최대 <호출 하나> ms" (서버의 진단 시계 —
    sbx_sim_check 의 끝 줄에는 없다). sbx_net_probe 는 1 초마다 받은 서버 스크립트 표를 "  스크립트 <id>: 창 … | 누적 …" 으로.
    창 안 단축키(수동 QA): F2 글자 입력 · F3 마우스 캡처 · F4 커서 모양 · Ctrl+C/V · Esc · Ctrl+Q (qa/MANUAL-QA Phase 6)
종료 코드: 0 정상 · 1 실행 오류(창 생성·설정 파일 · 서버 접속 실패 · 끊김) · 2 잘못된 인자 (없는 월드 포함)

(Phase 5A) 콘텐츠 루트: GenesyraServer --content-root · sbx_sim_check --content-root. 생략하면 빌드 때 컴파일된
저장소의 content/ (SBX_DEFAULT_CONTENT_DIR — 개발용 기본값, 배포 경로 정책은 Phase 9)
```

계획:

```text
GenesyraServer … [--autosave 300] [--record-replay] [--metrics-csv path]      (Phase 9 에서 나머지는 구현)

GenesyraClient (--world · --connect · --name 은 Phase 10B 구현)
              [--rhi metal] (14) [--rhi-capture N]
```

## 8. CI

[13-TESTING](13-TESTING.md) 8장의 매트릭스. 워크플로: `.github/workflows/ci.yml` — Windows MSVC, Linux clang-19/gcc-13/asan, macOS.
Linux 잡은 (Phase 13C) Vulkan 로더 · lavapipe · Validation 레이어 + X11 · Wayland 개발 파일 + Xvfb · weston 을 설치해 창 시험
(`platform_x11` · `platform_wayland` · `client_*_world_smoke`)까지 화면 없이 돈다. 원격 저장소에 push 하면 실행됩니다.

```text
- Core·Server·Tests 는 Phase 1 부터 Windows/Linux/macOS 세 OS 에서 빌드.
- 아티팩트: 실패 시 sbx_sim_check 진단 로그, 렌더 diff 이미지.
- 캐시: FetchContent 다운로드, DXC 바이너리.
```

## 9. 알려진 함정

```text
- MinGW 로 구성된 기존 CLion 프로필(RTS)을 재사용하지 말 것. 새 프로필을 Visual Studio 툴체인으로.
  MinGW 로 구성하면 CMake 가 경고를 낸다 (막지는 않는다). Phase 2 까지의 코드는 MinGW GCC 13·15 에서도 빌드된다.
- IDE(CLion)는 Ninja 를 PATH 가 아니라 CMAKE_MAKE_PROGRAM 으로 넘긴다. CMake 를 중첩 호출하는 테스트
  (arch_link_boundary_selftest)는 CMAKE_MAKE_PROGRAM·CMAKE_TOOLCHAIN_FILE 을 그대로 전달해야 한다 (Phase 3 에서 수정).
  같은 이유로 CLion 은 vcvars 환경(LIB·INCLUDE·LIBPATH)을 CTest 에 주지 않아 중첩 구성의 링크가 LNK1104(kernel32.lib)로
  실패했다 → MSVC 면 구성 시점의 값을 테스트 환경으로 넘기고, 그래도 컴파일러를 못 쓰면 SKIP (Phase 5A).
- Windows 콘솔·CTest 의 기본 인코딩은 cp949 다. Python 도구는 출력 인코딩을 UTF-8 로 직접 고정한다 (check_includes.py,
  테스트는 -X utf8 도 붙인다). C++ 도구(sbx_sim_check · GenesyraServer)는 시작할 때 콘솔 출력 코드 페이지를 UTF-8 로 바꾼다 (foundation/io/Console, 5B 후속). CTest 로그 파일은 여전히 UTF-8 바이트다.
- doctest 는 MSVC 에서 std 앞선언 때문에 std::string_view 를 문자열화하지 못한다 → sbx_doctest 가
  DOCTEST_CONFIG_USE_STD_HEADERS 를 켠다 (Phase 5A, 사용자 PC 에서 발견).
- Python 3 이 없으면 arch_include_lint 가 등록되지 않는다 (구성 경고). Windows 에서는 python.org 설치본을 PATH 에 두면 잡힌다.
- 골든 해시는 툴체인별이다. 새 컴파일러에서 det_*_golden 이 SKIP 이면 tests/golden/ 의 각 파일에 대해
  sbx_sim_check --record-golden tests/golden/<이름>.json 으로 기록해 커밋한다 (ADR-0012).
  simVersion 이 오른 커밋 뒤에는 기존 항목도 다시 기록해야 한다 (Phase 4 에서 1 → 2).
  지금 골든 4개: random_walk_1k · world_save_load · eco_lifecycle · ecosystem_small (kSimVersion 4).
  상대 경로는 현재 폴더 기준이다 — 저장소 루트에서 실행한다 (예: .\cmake-build-debug\bin\sbx_sim_check.exe --record-golden tests\golden\eco_lifecycle.json).
  골든 파일이 없으면 --record-golden 은 --scenario 없이 실행을 거절한다 (기본 시나리오를 엉뚱한 파일에 기록하지 않게).
- tests/data/saves/ 의 청크 파일(*.chunk)은 바이너리다 (.gitattributes). 샘플 세이브는 고치지 않는다 (09 3.5).
- GCC 13 -O2 의 -Warray-bounds 는 인라인 버퍼(SmallVector)에 대한 memmove 를 오진한다. 우회는 SmallVector::relocate 의 명시적 루프.
- Windows 경로 길이: 저장소를 짧은 경로(D:\Game\Sandbox)에 둔다. FetchContent 깊은 경로 주의.
- sbx_simulation_flags 는 Core 가 PUBLIC 으로 전파한다(4장). Render 는 Core 를 모르므로 /fp:fast 허용.
- MSVC 는 /utf-8 이 필수다. 소스에 한국어 주석이 있어 빠지면 C4819 와 잘못된 컴파일이 난다 (sbx_warnings 가 넣는다).
- (Phase 5B) MinGW 교차 빌드는 std::thread 때문에 posix 스레드 모델 컴파일러(x86_64-w64-mingw32-g++-posix)를 쓴다.
- 메모리가 작은 머신(8 GB 이하)에서는 -j 를 코어 수 이하로. nlohmann/json 을 쓰는 번역 단위는 컴파일러 하나가 0.5 GB 안팎을
  쓴다 (클라우드 2코어 컨테이너에서 -j16 이 OOM 으로 실패한 적이 있다).
- Ubuntu 24.04 의 기본 clang++ 는 18 이다. linux-clang 프리셋에는 -D CMAKE_CXX_COMPILER=clang++-19 를 붙인다.
- 열거형 → 문자열 함수를 toString 이라 부르지 않는다 (doctest 가 ADL 로 잡아 컴파일 오류). 12-CODING-STANDARDS 2장.
- 셰이더 산출물을 저장소에 커밋하지 않는다.
- (Phase 7B) Windows 의 첫 구성은 DXC 패키지(약 53 MB)를 내려받는다 — 인터넷이 필요하다. 이후에는 `<저장소>/.cache/dxc/`
  를 프리셋끼리 공유한다. 오프라인이면 -D SBX_DXC=<dxc.exe> (Windows SDK 의 bin\<버전>\x64\dxc.exe 도 된다 — 단 같은 폴더에
  dxil.dll 이 있어야 한다. 없으면 DXIL 이 서명되지 않아 생성기가 빌드를 멈춘다. 서명 없는 DXIL 은 실제 D3D12 가 거부한다).
- (Phase 7B) SBX_BUILD_SHADERS=ON 이면 Python 3 이 필수다 (없으면 구성 오류). 셰이더 없이 빌드하려면 -D SBX_BUILD_SHADERS=OFF
  — 그러면 sbx_render_tests 의 그리기 케이스와 GenesyraClient 의 삼각형이 빠진다.
- (Phase 7B) 클라우드에서 DXIL 그리기 시험: Ubuntu 24.04 의 wine 9.0(vkd3d 1.10)은 DXIL 을 컴파일하지 못한다
  ("vkd3d result -4"). WineHQ 의 wine-devel(11.19 에서 확인)을 dpkg -x 로 풀고 tools/wine/run.sh 에 WINE=<풀어 둔 곳>/opt/wine-devel/bin/wine
  을 준다. 새 Wine 은 접두사를 따로 둔다 (WINEPREFIX). 셰이더 컴파일(tools/wine/dxc.sh 로 Windows dxc.exe)은 wine 9 로도 된다.
- (Phase 6) GenesyraClient 는 Windows GUI 서브시스템이다. PowerShell 에서 그냥 실행하면 로그가 보이지 않는다 → --console.
  MSVC 는 /ENTRY:mainCRTStartup 으로 main 을 진입점으로 쓴다. Windows CRT 는 파이프로 넘긴 stderr 를 버퍼링해 강제 종료 때
  마지막 로그를 잃었다 → 기본 로그 싱크가 줄마다 flush 한다.
- (Phase 7A) D3D12 Debug Layer(--rhi-debug, sbx_render_tests --debug)는 Windows 선택적 기능 "그래픽 도구" 가 있어야 켜진다.
  없으면 경고만 하고 Debug Layer 없이 돈다 (render_tests_warp 도 통과하지만 Debug Layer 검사는 빠진다).
- (Phase 7A) 클라우드의 D3D12 시험: MinGW 교차 빌드 → tools/wine/run.sh (Wine d3d12 = vkd3d → lavapipe). vkd3d 는 FL 11_1 까지라
  --fl11 / --rhi-fl11 이 필요하고, lavapipe 의 viewportSubPixelBits 를 올리는 시험용 Vulkan 레이어를 함께 쓴다 (ADR-0018).
  Wine 이 보고하는 어댑터 이름(예: "NVIDIA GeForce GTX 470")은 가짜다.
- (Phase 13A) Linux 에는 고정 버전 DXC 를 내려받지 않는다 — PATH 의 dxc(Vulkan SDK · 배포판)가 없으면 SBX_BUILD_SHADERS 가
  OFF 로 구성되고 (구성 메시지) render_tests_lavapipe 는 7A 케이스만 돈다. 다른 dxc 는 -D SBX_DXC=<dxc>. 클라우드에서는
  tools/wine/dxc.sh (Windows dxc.exe 를 Wine 으로) 를 SBX_DXC 로 준다. dxc 버전이 달라도 기준 이미지는 같아야 한다.
- (Phase 14A) MSL 생성 시험은 macOS 가 아니어도 된다: -D SBX_SHADER_MSL=ON (SBX_BUILD_SHADERS 필요) 이면 sbx_msl 을 빌드해
  셰이더마다 .metal 을 만들고 (<빌드>/shaders/<이름>/<이름>.<vs|ps>.metal) unit_render 가 번호를 확인한다. 처음 빌드에
  SPIRV-Cross 컴파일이 약 30 초 더 든다 (클라우드 측정). 교차 빌드(MinGW)에서는 켤 수 없다 — 호스트 도구를 실행한다.
- (Phase 14B) macOS 가 없는 개발 환경의 Objective-C++ 검사: GNUstep 헤더(libgnustep-gui-dev)로 clang -fsyntax-only
  -fobjc-arc -fobjc-runtime=gnustep-2.0 을 돌린다. GNUstep 에 없는 Apple API(CAMetalLayer · CoreGraphics 일부 · 10.12 이후
  이름)는 검사용 머리 파일에 적어 -include 한다 (저장소 밖 — 클라우드 /tmp). gcc 의 objc/runtime.h 는 ARC 에서 오류가 나 고친
  사본을 쓴다. 문법 · C++ 형 · ARC 규칙만 보고 Apple API 이름은 확인하지 못한다 — 실제 확인은 CI 의 macOS 잡 (ADR-0036).
- (Phase 14B) 저장소의 .clang-format 은 Objective-C 를 지원하지 않는다 ("Configuration file(s) do(es) not support
  Objective-C") — .mm 에 clang-format 을 돌리면 빈 출력이 나온다. .mm 은 손으로 같은 모양을 맞춘다. (14C) 같은 설정에
  `Language: ObjC` · `ObjCBlockIndentWidth: 4` 를 붙인 임시 파일을 --style=file:<경로> 로 주면 .mm 도 같은 모양으로 맞출 수 있다.
- (Phase 14C) Metal 백엔드의 문법 검사도 14B 와 같은 방법 — 검사용 머리 파일에 쓰는 Metal 선언(프로토콜 · 서술자 · 열거)을
  Apple SDK 의 모양대로 적고 -fblocks (완료 처리기 블록, GNUstep 의 objc/blocks_runtime.h 는 선언만 둔 사본)를 더한다.
  MTL_DEBUG_LAYER 는 오류에서 프로세스를 멈춘다 (기본 assert) — 로그만 원하면 실행 전에 MTL_DEBUG_LAYER_ERROR_MODE=nslog.
- (Phase 13A) Linux 파일 시스템은 대소문자를 가린다. 에셋 경로는 소문자로 정규화돼 열리므로 (AssetId) 에셋 파일 이름은
  소문자로 둔다.
- (Phase 13A) Vulkan Validation 레이어가 없으면 --rhi-debug · --debug 는 경고만 하고 계속한다 (Linux: vulkan-validationlayers,
  Windows: Vulkan SDK). Wine 의 winevulkan 은 Windows 쪽 레이어를 보지 않는다 — Validation 은 Linux 빌드에서 본다.
- (Phase 13A) 클라우드의 Windows Vulkan 시험: MinGW 를 -D SBX_ENABLE_VULKAN=ON 으로 구성하고 tools/wine/run.sh 로
  sbx_render_tests.exe --rhi vulkan · GenesyraClient.exe --rhi vulkan (Wine 의 winevulkan → 호스트 lavapipe — vkd3d 가 없어도 된다).
- (Phase 13C) Wayland 표면은 버퍼를 붙여 커밋해야 지도에 오른다 — 그 전에는 창이 안 보이고 입력도 없다. 그래서
  --no-render 에서도 wl_shm 어두운 버퍼를 붙인다. libdecor 장식(제목 줄 · 테두리)도 우리 wl_pointer 로 이벤트가 온다 —
  우리 표면의 것만 낸다 (안 그러면 닫기 단추를 누른 것이 게임 클릭으로 샌다).
- (Phase 13C) Wayland 는 다른 클라이언트에 입력을 보낼 수 없다 (XSendEvent · XTEST 같은 것이 없다). 클라우드의 사람 손 시험 =
  Xvfb 위에 weston --backend=x11-backend.so 를 띄우고 xdotool 로 weston 창에 입력 (weston 이 Wayland 입력으로 옮긴다) ·
  wl-copy · wl-paste (wl-clipboard). wl-copy 는 잠깐 포커스를 가져가므로 창을 누르기 전에 한다.
- (Phase 13C) 클립보드 쓰기(set_selection)는 마지막 입력의 serial 이 필요하다 — 입력이 한 번도 없는 창은 서버가 거절한다.
- (Phase 13C) CMake 의 Wayland 블록은 C 언어를 켠다 (wayland-scanner 가 만든 .c). 프리셋은 C++ 컴파일러만 고르므로 C 는
  시스템 cc 다 — 경고 없이(-w) 컴파일하고 산출물은 C 링크라 섞여도 된다.
- (Phase 6) Win32 코드는 클라우드에서 MinGW 교차 빌드 + Wine(Xvfb) + xdotool 로 실행 시험을 한다. Wine 은 Per-Monitor DPI 를
  지원하지 않아 "DPI 를 켜지 못했습니다" 경고가 나온다 — 실제 Windows 에서는 나오지 않아야 한다.
```
