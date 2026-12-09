# ADR-0291. GraphicsSDK · GraphicsUI 를 소스 사본 대신 업스트림 바이너리 패키지로 (Windows x64 · D3D12 + Vulkan · Debug + Release)

- 상태: **Accepted** · 날짜: 2026-12-09
- 관련: [ADR-0169](0169-graphics-sdk-vendored-pinned-commit.md) (Graphics SDK 소스 사본 — 이 ADR 이 대체),
  [ADR-0174](0174-graphics-ui-integration.md) (GraphicsUI Core 소스 사본 — 공급 부분을 대체, 통합 계층 결정은 그대로),
  [ADR-0256](0256-graphics-ui-sdk-renderer-external.md) (SdkRenderer 를 Genesyra 가 빌드 — 공급 부분을 대체, EXTERNAL · 한 SDK 결정은 그대로),
  [ADR-0175](0175-studio-gui-location-gxml-adoption.md) (GXML AOT — 컴파일러 위치만 바뀐다), [ADR-0279](0279-ci-windows-only-until-linux-macos-devices.md) (Windows 만 CI),
  문서 [15-BUILD](../15-BUILD.md) 5장, [external/README.md](../../external/README.md)

## 맥락

Genesyra 는 GraphicsSDK (`external/graphics-sdk` — 코어 소스 + `external/vulkan-headers`) 와 GraphicsUI (`external/graphics-ui` — Core 소스 ·
SDK 렌더러 소스 · GXML 컴파일러) 를 고정 커밋 사본으로 두고 자기 CMake (`SbxGraphicsSdk` · `SbxGraphicsUi` · `SbxGraphicsUiSdk`) 로 함께
빌드했다. 업스트림의 빌드 정의 (소스 목록 · 정의 · 플래그) 를 `CORE_SOURCES.txt` · `SDK_RENDERER_SOURCES.txt` 로 따라 했고, 고정 커밋을
옮길 때마다 수백 파일의 사본 커밋 (`tools/vendor_graphics_*.py`) 과 API diff 가 따랐다. 새 빌드 폴더마다 두 라이브러리를 처음부터 컴파일한다.

두 업스트림은 이제 설치 패키지 (`find_package` · 내보낸 타깃) 를 낸다. 걸림은 셋이었다: (1) SDK 렌더러는 소비자와 같은 SDK 로 빌드해야
한다 (한 프로세스 한 SDK — EXTERNAL 모드) 는데 렌더러 패키지가 없었다, (2) Genesyra 는 Debug (`/MDd`) 로도 빌드하는데 패키지는 Release
하나였다 (LNK2038), (3) Genesyra 는 D3D12 와 Vulkan 을 한 실행 파일에 넣는데 SDK 배포 후보는 백엔드 하나였다.

사용자 결정 (2026-12-09): "바이너리로 바꾸도록 Graphics UI 와 SDK 같이 … 일단 Window 만". 패키지는 업스트림 저장소에서 만들고,
GitHub Release 로 받고, 소스 사본은 지우고, Windows 패키지에는 D3D12 + Vulkan.

## 결정

1. **업스트림이 패키지를 만든다.**
   - GraphicsSDK `tools/windows_combined_package.py` — D3D12 + Vulkan 한 `GraphicsSDK::Core`, Debug (`GraphicsSDKCored.lib`, `/MDd`, `/Z7`) +
     Release (`/MD`) 한 prefix, Vulkan-Headers 라이선스 · 출처 (`share/GraphicsSDK/package.json`), 다른 경로에 풀어 소비자 확인.
   - GraphicsUI `tools/package_windows_sdk_renderer.py` — 그 SDK ZIP 위에 GraphicsUI 를 EXTERNAL 모드로 빌드해 같은 prefix 에
     `GraphicsUI::Core` · `GraphicsUI::SdkRenderer` (`find_dependency(GraphicsSDK 0.0.1 EXACT)`) · `share/GraphicsUI/compilers` (gxmlc 와 그
     모듈) · 라이선스 · `share/GraphicsUI/package.json` (두 소스 커밋 · SDK ZIP 해시) 를 설치한다. 다른 경로 (공백 포함) 에 풀어 소비자가
     설치된 gxmlc 로 헤더를 만들고 렌더러 · SDK 를 링크해 Debug · Release 로 돈다.
2. **Genesyra 는 ZIP 하나를 받는다** (`cmake/SbxGraphicsPackage.cmake`, GUI 구성만 — 서버 · 도구 전용 구성은 받지 않는다).
   - 고정 = 이름 · URL (Genesyra 저장소의 GitHub Release) · SHA-256. `file(DOWNLOAD … EXPECTED_HASH)` 로 받아 `.cache/graphics/` 에
     푼다 (DXC 와 같은 자리 — 프리셋끼리 같이 쓴다, 동시 구성에 안전하게 임시 이름 → 이름 바꾸기).
   - `find_package(GraphicsSDK 0.0.1 EXACT)` · `find_package(GraphicsUI 1.0.0 EXACT COMPONENTS SdkRenderer)` — 그 prefix 만 본다.
   - 패키지는 Debug · Release 둘 — RelWithDebInfo · MinSizeRel 은 Release (`MAP_IMPORTED_CONFIG_*`).
   - `SBX_HAS_GRAPHICS_UI_SDK=1` 은 가져온 렌더러 타깃에 붙인다 (앱 셸이 본다 — 뜻은 그대로).
   - 선택: `SBX_GRAPHICS_PACKAGE_ZIP` (받지 않고 그 ZIP — 해시는 같아야) · `SBX_GRAPHICS_PACKAGE_DIR` (풀린 prefix 그대로 — 업스트림을
     고치며 시험할 때, Windows 밖. 이때 SdkRenderer 는 없어도 된다).
   - Windows x64 MSVC (clang-cl) 밖의 GUI 구성은 `SBX_GRAPHICS_PACKAGE_DIR` 이 없으면 멈춘다.
3. **소스 사본을 지운다** — `external/graphics-sdk` · `external/graphics-ui` · `external/vulkan-headers` (SDK 빌드에만 썼다),
   `tools/vendor_graphics_sdk.py` · `tools/vendor_graphics_ui.py`, `cmake/SbxGraphicsSdk.cmake` · `SbxGraphicsUi.cmake` · `SbxGraphicsUiSdk.cmake`,
   옵션 `SBX_SYSTEM_GRAPHICS_SDK` (→ `SBX_GRAPHICS_PACKAGE_DIR`).
4. **경계 규칙은 가져온 타깃 이름으로** — `GraphicsUI::Core` · `GraphicsSDK::Core` · `GraphicsUI::SdkRenderer` (sbx_forbid_link · 서버 전용 검사).
   중첩 구성 시험 (arch_*) 은 바깥 구성의 prefix 를 `SBX_GRAPHICS_PACKAGE_DIR` 로 넘긴다.
5. 고정 소스 커밋은 GraphicsSDK `681f0b33` 의 코드 + 패키지 커밋 `9df433f5` (Windows `DEBUG_POSTFIX d`), GraphicsUI `6a74c49` → `60f65b7e`
   (`31d5e932` + 패키지 설치 규칙) — 공개 API 는 더하기만 (Genesyra 코드는 바꾸지 않는다).

## 근거

- 업스트림의 빌드 정의를 따라 하지 않는다 — 소스 목록 · 정의 · 플래그를 업스트림이 자기 CMake 로 정하고, 바뀌어도 Genesyra 에 할 일이 없다.
- 새 빌드 폴더가 두 라이브러리를 컴파일하지 않는다 (받기 · 풀기 한 번, 프리셋끼리 같이).
- 한 SDK — 렌더러와 Genesyra 가 같은 `GraphicsSDK::Core` 를 링크하는 것을 패키지 소비자 시험이 확인하고, Genesyra 는 그 SDK 를 쓴다.

## 결과

- 얻는 것: 고정 갱신 = 패키지 이름 · URL · SHA-256 세 줄 (+ 문서). 저장소에서 241 파일 (소스 사본) 이 빠진다.
- 잃는 것 · 위험:
  - 구성이 처음 한 번 네트워크가 필요하다 (약 76 MB ZIP — 업스트림 패키지 측정값). 오프라인은 `SBX_GRAPHICS_PACKAGE_ZIP`.
  - 정적 라이브러리를 VS 2022 (MSVC 14.4x) 로 만들었다 — 링커가 그보다 오래되면 안 된다 (CI 는 windows-2022).
  - Debug 라이브러리는 `/Z7` (PDB 없음) — 디버거가 업스트림 소스 줄로 가려면 그 커밋의 소스가 필요하다.
  - Linux · macOS 패키지는 없다 — 그 OS 의 GUI 구성은 사용자가 만든 prefix 로만 (ADR-0279 — 지금 빌드하지 않는다).
  - Genesyra 의 경고 정책 (/WX) 은 업스트림 소스에 닿지 않는다 (가져온 타깃의 include 는 SYSTEM — 전과 같다).

## 대안

- 소스 사본 유지 — 위 맥락의 갱신 비용 그대로. 사용자 결정으로 버렸다.
- 패키지 둘 (SDK · UI 따로 받기) — UI 패키지가 어느 SDK ZIP 위에 빌드됐는지 Genesyra 가 맞춰야 한다. 결합 prefix 하나면 그 짝이 패키지 안에서 정해진다.
- FetchContent 로 업스트림 소스를 받아 빌드 — 컴파일 비용 · 빌드 정의 의존이 그대로.

## 재검토 조건

- Linux · macOS 검증 (ADR-0279 의 재검토) — 그 OS 의 업스트림 패키지를 같은 모양으로.
- 업스트림이 VS 2026 (MSVC 14.5x) 로 패키지를 만들면 CI 러너도 함께 올린다.
