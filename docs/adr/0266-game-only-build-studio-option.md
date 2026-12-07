# ADR-0266. 게임만 구성 — `SBX_BUILD_STUDIO` 와 제작 화면 라이브러리의 조건 `SBX_BUILD_AUTHORING_GUI`

- 상태: **Accepted** · 날짜: 2026-12-07
- 관련: [ADR-0244](0244-headless-server-tools-build.md) (서버 · 도구 전용 구성 — `SBX_BUILD_GUI`), [ADR-0263](0263-client-studio-separate-mains.md)
  (SandboxClient 는 Studio 앱 · 제작 코드를 링크하지 않는다), [ADR-0264](0264-per-program-release-bundles.md) (프로그램별 묶음),
  [BUILD_AND_PACKAGING](../platform-apps/BUILD_AND_PACKAGING.md), [PLATFORM_TEST_MATRIX](../platform-apps/PLATFORM_TEST_MATRIX.md) (APP-G-01)

## 맥락

SandboxClient 실행 파일은 제작 코드를 링크하지 않지만 (ADR-0263), 빌드 옵션은 `SBX_BUILD_CLIENT` 하나가 Client 와 Studio 를 함께 켜고, 편집기
(SandboxEditor) · 공용 컨트롤 (SandboxGuiKit) · Studio 화면 (SandboxStudioGui) · IDE · Hub 화면은 GUI 스택이 켜지면 늘 만든다. 그래서 "게임만"
(Client · Server · 도구) 빌드에도 제작 라이브러리를 컴파일한다 — 요청 15 장의 "한 프로그램만 빌드할 때 관계없는 것을 빌드하지 않는다" 와
PLATFORM_TEST_MATRIX 의 "프로그램별 독립 빌드" 가 ◐ 로 남은 까닭.

## 결정

1. **`SBX_BUILD_STUDIO`** (기본 ON) — SandboxStudio 와 Studio 앱 층 SandboxStudioApp. `SBX_BUILD_CLIENT` 가 켜졌을 때만 뜻이 있다 (Studio 는
   Client 의 게임 런타임 위에 선다). 시험 (`SBX_BUILD_TESTS`) 은 SandboxStudio 를 쓰므로 Studio 를 끈 채 시험을 켜면 구성이 멈춘다 (FATAL_ERROR —
   조용히 시험을 빼지 않는다).
2. **내부 값 `SBX_BUILD_AUTHORING_GUI`** (cmake/SbxOptions.cmake — 옵션 아님) — GUI 스택이 있고 (Client 와 Studio) · IDE · Hub · 시험 · 벤치 중 하나라도
   켜졌을 때 ON. 이 값이 OFF 면 편집기 · 공용 컨트롤 · Studio 화면 (editor/) · IDE 화면 (ide/gui) · Hub 화면 (hub/gui) 을 만들지 않는다. 서비스
   라이브러리 (EditorServices · IdeServices · HubServices — 창 없음) 는 그대로 (sbx · sandbox 가 쓴다).
3. **검사** — 루트 CMakeLists 끝: GUI 스택이 있는데 AUTHORING_GUI 가 OFF 인 구성에 제작 타깃 (SandboxEditor · GuiKit · StudioGui · StudioApp · Studio ·
   IdeGui · IDE · HubGui · Hub) 이 하나라도 생기면 `SBX game-only build violation` 으로 구성이 멈추고, 아니면 `SBX game-only build: no authoring
   targets` 를 알린다. CTest `arch_game_only_configure` (중첩 구성 — Studio · IDE · Hub · 시험 · 벤치 OFF) 가 그 메시지로 판정하고,
   `arch_studio_off_needs_tests_off` 가 1 의 멈춤을 확인한다.
4. **배포** — 프로그램별 묶음 타깃은 이미 타깃이 있는 것만 만든다 (ADR-0264): 게임만 구성의 `sbx_release_components` = client · server · sdk.

## 결과

- 얻는 것: 게임만 빌드 (Client · Server · sbx · sandbox · sbx_sim_check · sbx_net_probe) 가 제작 라이브러리를 컴파일하지 않는다.
  검증 (2026-12-07, Windows MSVC /WX Debug, `build/game-only`): 383 단계, 실행 파일 여섯, Client 헤드리스 · 서버에 접속 · `sandbox version` 호환,
  묶음 client · server · sdk.
- 구성 셋: 전체 (기본) · 게임만 (이 ADR) · 서버 · 도구 전용 (ADR-0244). 경계는 링크 금지 (`sbx_forbid_link`) · include 검사 · 위 구성 검사가 같이 지킨다.
- 남은 것: CI 에는 게임만 구성의 전체 빌드 잡이 없다 (중첩 구성 CTest 만 — 제작 타깃이 생기면 막는다). 링크 실패는 로컬 빌드에서만 드러난다.
  Studio 를 끄고 시험을 켜는 조합 (게임 쪽 시험만) 은 시험 등록을 나눠야 해서 하지 않았다.
