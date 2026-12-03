# ADR-0253. GraphicsUI Core 를 1.0.0 (4d54489) 으로 다시 가져온다 — Windows GA

- 상태: **Accepted** · 날짜: 2026-12-03
- 관련: [ADR-0174](0174-graphics-ui-integration.md) (Core 만 고정 커밋으로 — 이 ADR 이 고정 커밋을 1e071e6 → 4d54489 로 옮긴다),
  [ADR-0214](0214-graphics-ui-core-1e071e6-revendor.md) (앞선 다시 가져오기), [ADR-0175](0175-studio-gui-location-gxml-adoption.md) (GXML 컴파일러 Core 모드),
  문서 [DEPENDENCY_CONTRACT](../graphics-ui-refactor/DEPENDENCY_CONTRACT.md)

## 맥락

GraphicsUI 가 1.0.0 (`4d54489f`, 2026-12-03 — "release GraphicsUI 1.0.0 Windows GA") 을 냈다. Sandbox 는 0.0.1 (`1e071e6`, 2026-11-30) 에 고정해
있었고 그 사이 58 커밋이다. 사용자가 1.0.0 을 Windows 에서 쓸 수 있게 올렸다며 Core 만 다시 가져오기를 골랐다 (2026-12-03 — SDK 렌더러 전환은
나중). 업스트림 1.0.0 은 GraphicsSDK 0.5.0 (`681f0b33`) 에 맞춰져 있다 — SDK 는 따로 올린다 (다음 커밋).

## 결정

1. **고정 커밋 4d54489** (`4d54489f28248f5452f0ab1b13b5cbd25fe3cc78`, GraphicsUI 1.0.0) — `tools/vendor_graphics_ui.py` 로 Core 와 GXML 컴파일러
   Core 모드만 (`git archive` — 업스트림 작업 트리의 커밋하지 않은 docs/ROADMAP.md 는 들어오지 않는다). Core 소스 29 → 42 (`CORE_SOURCES.txt`),
   파일 102. 수정 없음.
2. **새 Core 모듈** (아직 Sandbox 는 쓰지 않는다 — 쓰는 작업마다 ADR): command_bars · dialog_tooltip · semantic_tree · resources · ide_workspace ·
   workspace_index · build_pipeline · terminal_git · debugger_dap · profiler · package_catalog · designer_engine · game_runtime. 바뀐 공개 헤더는
   더하기와 주석 (document.hpp `DocumentKind` 의 값 · layout.hpp 등) — Sandbox 코드는 고치지 않아도 빌드된다.
3. **도구.** 업스트림 gxmlc.py 가 컴파일러 입력 목록을 `cache_path` 안의 `compiler_inputs` 에서 모듈 상수 `_COMPILER_INPUT_NAMES` 로 옮겼다 (같은
   6 파일). 가져오기 도구의 검사가 두 이름을 모두 읽는다 — 목록이 다르면 여전히 멈춘다.
4. SDK 렌더러 (SdkRenderer) 는 여전히 가져오지 않는다 — 과도기 ImGui 브리지 그대로 (GUI-UP-01).

## 결과

- 검증: Debug · /WX (ci-werror) 빌드, 서버 · 도구 전용 구성, 전체 CTest (GXML 화면 · client_graphicsui_home_headless · 골든 WorldHash 포함 — GraphicsUI
  는 시뮬레이션 밖), check_includes · check_docs.
- 다음: GraphicsSDK 를 0.5.0 (`681f0b33`) 으로 — 업스트림 1.0.0 의 SDK 고정과 같게. SdkRenderer 전환은 그 뒤 (GUI-UP-01).
