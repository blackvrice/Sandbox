# 빌드 · 패키징 (APP-C-03 · F-01)

> 정본: [15-BUILD](../15-BUILD.md). 2026-12-02 (3 장 2026-12-04, 게임만 구성 2026-12-07).

## 1. 타깃 · 옵션

| 실행 파일 | CMake 타깃 | 옵션 | 소스 |
|-----------|------------|------|------|
| Hub | GenesyraHub (APP-E-01, ADR-0246) | SBX_BUILD_HUB (기본 ON — GUI 스택) | apps/hub · hub/ (서비스 · 화면) · appservices/ (공통) |
| Client · Studio | GenesyraClient · GenesyraStudio | SBX_BUILD_CLIENT · SBX_BUILD_STUDIO (Studio — ADR-0266) | apps/client (main 둘 — Client = 게임 층 GenesyraClientGame, Studio = GenesyraStudioApp, ADR-0263) |
| IDE | GenesyraIDE | SBX_BUILD_IDE | apps/ide · ide/ |
| Server | GenesyraServer | SBX_BUILD_SERVER | apps/server |
| CLI | genesyra (플랫폼 명령줄 — APP-E-03) · sbx (프로젝트 도구 — 같은 구현 GenesyraCliCore) | SBX_BUILD_TOOLS | tools/genesyra · tools/sbx |

목표: **한 프로그램만 빌드할 때 관계없는 것을 빌드하지 않는다.**

### 서버 · 도구 전용 구성 (APP-C-03 ✅, ADR-0244)

```text
cmake -S . -B build/server-only -G "Ninja Multi-Config" -D SBX_BUILD_CLIENT=OFF -D SBX_BUILD_IDE=OFF -D SBX_BUILD_HUB=OFF -D SBX_BUILD_TESTS=OFF
cmake --build build/server-only --config Debug        → GenesyraServer · sbx · genesyra · sbx_sim_check · sbx_net_probe
```

- 내부 값 `SBX_BUILD_GUI` (cmake/SbxOptions.cmake) 가 OFF — Client · IDE · 시험 · 벤치가 모두 꺼졌다. 그때 구성은 Platform 창 라이브러리 · Render ·
  GraphicsSDK · GraphicsUI (GraphicsUICore · uihost · GXML 컴파일) · ImGui · 셰이더 (DXC 내려받기 없음) · GuiKit · StudioGui · Editor · AppShell · IdeGui 를
  만들지 않는다. 남는 라이브러리: Foundation · Script · GameUI · Core · Network · Crash · Process · EditorServices · IdeServices (+ ENet).
- 루트 CMakeLists 끝의 검사: 이 구성에 GUI 타깃이 하나라도 생기면 `SBX headless build violation` 으로 구성이 멈춘다.
- 검증 (2026-12-02, Windows MSVC /WX Debug): 구성 9 초 · 빌드 191 단계 · `GenesyraServer --world random_walk_1k --port 0 --ticks 60 --exit` 와
  `--world tests/data/projects/minimal` 이 돌고 `sbx check` 통과. 빌드 폴더의 .lib 은 위 목록뿐 (GraphicsSDK · GraphicsUI · imgui 없음).
- 시험: CTest `arch_headless_configure` (중첩 구성만 — 판정은 `SBX headless build: no GUI targets`). CI 잡 `server-only` (ubuntu — ninja 만 설치,
  X11 · Wayland · Vulkan · Python 없이 구성 · 빌드 · 서버 실행) — **Linux 실행은 리팩토링 뒤 확인** (IDE-P12-01).
- Client · Studio · IDE 를 하나만 켜면 GUI 스택 (창 · 렌더 · GraphicsSDK · GraphicsUI · ImGui) 은 통째로. 제작 화면은 아래 게임만 구성처럼 따로 끈다.

### 게임만 구성 (APP-G-01 조각 1 ✅, ADR-0266)

```text
cmake -S . -B build/game-only -G "Ninja Multi-Config" -D SBX_BUILD_STUDIO=OFF -D SBX_BUILD_IDE=OFF -D SBX_BUILD_HUB=OFF -D SBX_BUILD_TESTS=OFF
cmake --build build/game-only --config Debug          → GenesyraClient · GenesyraServer · sbx · genesyra · sbx_sim_check · sbx_net_probe
```

- `SBX_BUILD_STUDIO` (기본 ON) 가 GenesyraStudio · GenesyraStudioApp 를 켠다 (`SBX_BUILD_CLIENT` 가 켜졌을 때만). 시험은 Studio 를 쓰므로 Studio 를 끄면
  `SBX_BUILD_TESTS=OFF` 도 (아니면 구성이 멈춘다).
- 내부 값 `SBX_BUILD_AUTHORING_GUI` 가 OFF — 편집기 (GenesyraEditor) · 공용 컨트롤 (GuiKit) · Studio 화면 (StudioGui) · IDE 화면 (IdeGui) · Hub 화면
  (HubGui) 을 만들지 않는다. 서비스 (EditorServices · IdeServices · HubServices — sbx · genesyra 가 쓴다) 는 그대로. 루트 CMakeLists 끝의 검사가 제작
  타깃이 생기면 `SBX game-only build violation` 으로 멈춘다.
- 검증 (2026-12-07, Windows MSVC /WX Debug): 383 단계, .lib 은 Foundation · Script · GameUI · Core · Network · Crash · Process · Platform · Render ·
  UiHost · ClientRuntime · ClientGame · AppShell · AppServices · CliCore · DesignTokens · ImGuiTheme · EditorServices · IdeServices · HubServices
  (+ GraphicsSDK · GraphicsUI · imgui · ENet) — Editor · GuiKit · StudioGui · StudioApp · IdeGui · HubGui 없음. `GenesyraClient --headless` ·
  서버 (`--world random_walk_1k --ticks 600 --exit`) 에 `--connect` 로 접속 · `genesyra version` 호환 (Studio · IDE "없음"), `sbx_release_components` =
  client · server · sdk 묶음.
- 시험: CTest `arch_game_only_configure` (중첩 구성만 — 판정은 `SBX game-only build: no authoring targets`) · `arch_studio_off_needs_tests_off`.
  CI 에 게임만 빌드 잡은 없다 (구성 검사만 — 링크 실패는 로컬 빌드에서 드러난다).

## 2. 배포 유형 (요청 15 장)

| 유형 | 지금 | 계획 |
|------|------|------|
| 플랫폼 전체 · 개발자 전체 | ✅ `sbx_release` → genesyra-<버전>-<플랫폼>.zip (Hub · Client · Studio · IDE · Server · sbx · genesyra · 데이터 · 문서) + 기호 zip + SHA256SUMS | — |
| Hub · Client · Studio · IDE · Server · SDK + CLI 단독 | ✅ `sbx_release_<종류>` · `sbx_release_components` → genesyra-<종류>-<버전>-<플랫폼>.zip (APP-F-01, ADR-0264 — 3 장) | 설치 프로그램 (F-03), 구성 목록 components.json (F-02) |
| 설치 프로그램 · 업데이트 · 롤백 | ❌ | APP-F-03 (PS-20-1) |
| 컨테이너 · 헤드리스 서버 | ◐ 서버 묶음 (genesyra-server — GenesyraServer + content) ✅ | Dockerfile [계획] (서버 묶음 위에) |

## 3. 프로그램별 묶음 (APP-F-01 ✅, ADR-0264)

```text
cmake --build --preset windows-msvc-relwithdebinfo --target sbx_release_components   → <빌드>/release/<구성>/
  genesyra-hub-<버전>-<플랫폼>.zip      GenesyraHub                                            (데이터 없음)
  genesyra-client-…                     GenesyraClient                                         content assets
  genesyra-server-…                     GenesyraServer                                         content
  genesyra-studio-…                     GenesyraStudio + GenesyraClient · GenesyraServer (테스트 세션) content assets samples sdk docs
  genesyra-ide-…                        GenesyraIDE                                            content assets samples sdk docs
  genesyra-sdk-…                        sbx · genesyra                                         content assets samples sdk docs
  (+ 묶음마다 -symbols.zip, SHA256SUMS.txt 에 줄을 더한다)
하나만: --target sbx_release_<hub | client | server | studio | ide | sdk>   · 전체 묶음은 그대로 sbx_release
```

- zip 안의 폴더는 모두 `genesyra-<버전>-<플랫폼>/` — 같은 곳에 풀면 한 설치로 합쳐지고 Hub · `genesyra` 가 옆의 프로그램을 찾는다. 안내는 `BUILD-<종류>.txt`.
- 구성 목록 `components/<종류>.json` (APP-F-02, ADR-0265) — 묶음 · 데이터 · 실행 파일마다 sha256 · 그 파일의 `--version-json`. 판이 다른 묶음을
  합치면 `genesyra version` (종료 1) · Hub 가 형식 판이 다르다고 알린다 ([VERSION_COMPATIBILITY](VERSION_COMPATIBILITY.md)).
- 데이터는 그 실행 파일이 `io::dataDir` 로 읽는 것만 (ADR-0264 의 표). CI windows 잡이 전체 묶음과 함께 만들어 아티팩트로 올린다.
- 시험: CTest `release_components` — 묶음마다 실행 파일 · 데이터 폴더가 정확히 표와 같은지, 그 프로그램이 묶음 안에서 도는지, 합치면 전체 묶음과 같은지.

OS 지원: Windows (MSVC · D3D12) ✅ 빌드 · 시험 (이 작업). Linux · macOS 는 CI 잡이 있으나 이 작업의 변경은 **리팩토링 뒤 한꺼번에 확인** (사용자 지시 — IDE-P12-01).
