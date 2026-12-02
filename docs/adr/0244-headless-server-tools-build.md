# ADR-0244. 서버 · 도구 전용 구성 — SBX_BUILD_GUI 가 꺼지면 GUI 스택을 만들지 않고, 생기면 구성이 멈춘다

- 상태: **Accepted** · 날짜: 2026-12-02
- 관련: [ADR-0243](0243-platform-program-separation-plan.md) (플랫폼 프로그램 분리 — APP-C-03), [BUILD_AND_PACKAGING](../platform-apps/BUILD_AND_PACKAGING.md),
  [15-BUILD](../15-BUILD.md) 3 장, [ADR-0174](0174-graphics-ui-integration.md) (GraphicsUI 통합)

## 맥락

서버와 CLI 는 GUI 의존이 없어야 한다 (플랫폼 분리 요청). 링크 금지 규칙 (`sbx_forbid_link`) 이 SandboxServer · sbx 의 링크 목록은 막았지만, 구성은
옵션과 상관없이 Platform 창 · GraphicsUI · Render (GraphicsSDK · DXC 내려받기 · 셰이더) · ImGui · 편집기 / IDE 화면을 늘 만들었다 — 시험 · 벤치가
그것을 헤드리스로 쓰기 때문이다. 그래서 "서버만" 빌드하는 기계에도 GPU SDK · 창 개발 파일 · Python (GXML) 이 필요했다.

## 결정

1. **내부 값 `SBX_BUILD_GUI`** (옵션이 아니다 — cmake/SbxOptions.cmake): `SBX_BUILD_CLIENT` · `SBX_BUILD_IDE` · `SBX_BUILD_TESTS` · `SBX_BUILD_BENCH`
   중 하나라도 ON 이면 ON. 시험 · 벤치는 GUI 라이브러리를 헤드리스로 쓰므로 그 둘도 넣는다.
2. OFF 면 **GUI 스택을 만들지 않는다**: Platform 창 라이브러리 (crash · process 하위 라이브러리만 — 서버 · sbx 가 쓴다), uihost · GraphicsUICore ·
   GXML, Render · GraphicsSDK, ImGui, GuiKit · StudioGui · Editor, IdeGui. 셰이더 기본값도 OFF (DXC 를 내려받지 않는다). EditorServices · IdeServices
   (UI 없는 서비스) 는 남는다.
3. **구성이 막는다**: 그 구성에 GUI 타깃이 하나라도 생기면 루트 CMakeLists 끝의 검사가 `SBX headless build violation` 으로 멈춘다 — 새 라이브러리를
   조건 없이 더하면 바로 드러난다.
4. **시험**: CTest `arch_headless_configure` (중첩 구성만 — 빠르다), CI 잡 `server-only` (ubuntu — ninja 말고 설치하지 않고 구성 · 빌드 · 실행).

## 결과

- 얻는 것: 서버 · 도구만 빌드하는 기계 (서버 호스트 · 컨테이너) 에 GPU · 창 · Python 의존이 없다. 서버 · CLI 의 GUI 독립이 구성 단계에서 증명된다.
- 잃는 것: 프로그램별 GUI 일부 끄기 (예: IDE 만 켜고 Render 빼기) 는 아직 없다 — GUI 프로그램 하나라도 켜면 스택 전체 (Client 분리 APP-C-02 뒤).
- CI 잡의 Linux 실행은 리팩토링 뒤 확인 (사용자 지시 — IDE-P12-01).
