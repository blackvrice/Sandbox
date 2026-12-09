# ADR-0249. 디자인 토큰 · ImGui 테마 · 공통 위젯은 프로그램들이 같이 쓰는 theme/ 모듈 — Studio 쪽에서 꺼낸다

- 상태: **Accepted** · 날짜: 2026-12-03 · ImGui 테마 · 위젯 (GenesyraImGuiTheme) 부분은 [ADR-0289](0289-remove-imgui-libraries.md) 로 **Superseded** (토큰은 그대로)
- 관련: [ADR-0176](0176-studio-design-tokens-single-source.md) (토큰 정본 — 값 · 생성기는 그대로), [ADR-0118](0118-studio-shell-dockspace-design-system.md) (Studio 디자인 시스템),
  [ADR-0248](0248-client-runtime-library.md) (게임 런타임 — Player 화면을 B-02 로 넘김), [ADR-0243](0243-platform-program-separation-plan.md) (APP-B-02)

## 맥락

색의 정본 (디자인 토큰 — studio_tokens.json → StudioTokens) 은 Editor Services 에, ImGui 테마 (토큰 → ImGuiStyle) 와 공통 위젯 (제목 · 단추 · 배지 ·
카드) 은 SandboxEditor (editor/ui) 에 있었다. 그런데 쓰는 곳은 Studio 만이 아니다 — IDE · Hub 화면이 토큰을, Client 의 Player 화면 (게임 열기 ·
최근 게임 · 오류) 이 ImGui 테마 · 위젯을 쓴다. Player 화면 때문에 게임 쪽이 Editor 를 알아야 했고 (ADR-0248 이 Player 를 런타임에 넣지 못한
까닭), Hub · IDE 는 색 하나를 위해 Studio 서비스 헤더를 본다.

## 결정

1. **새 최상위 모듈 `theme/`** — 두 라이브러리:
   - `SandboxDesignTokens` (theme/DesignTokens · design_tokens.json): 토큰 표 · 테마 이름. Foundation 만 — 서버 · 도구 전용 구성에도 만든다
     (Studio 서비스가 쓴다). 생성기 (tools/gen_studio_tokens.py) · GXML 변수 (cmake/SbxGxml) · CTest studio_tokens_sync 는 새 경로로.
   - `SandboxImGuiTheme` (theme/imgui/ImGuiTheme · ImGuiWidgets): ImGui 테마 · 공통 위젯. 토큰 · ImGui 만 — GUI 스택이 있을 때만.
   - 이름공간 `sbx::theme` (토큰 · 테마), `sbx::theme::widgets` (위젯). 값 · 함수 · 모양은 그대로 (옮김만).
2. **옛 이름은 별칭으로** — `editor/services/StudioTokens.hpp` (using 선언), `editor/ui/StudioTheme.hpp` · `StudioWidgets.hpp` (이름공간 별칭
   `editor::theme` · `editor::ui`). Studio · IDE · Hub 코드는 바뀌지 않는다. 새 코드는 theme/ 를 바로 쓴다. Player 화면은 theme/imgui 로 —
   Editor 를 include 하지 않는다.
3. **경계** — include (check_includes): `theme` 모듈은 Foundation · theme 만, theme/ (토큰) 은 theme/imgui 를 모르고 ImGui 헤더 금지, theme/imgui 는
   ImGui 허용. editor · ide · hub 는 theme 를 include 해도 된다 (서비스 · 화면은 토큰만). 링크 (sbx_forbid_link): DesignTokens ↛ Core 이상 ·
   Platform · Render · Editor · EditorServices · UiHost · GraphicsUI · ImGui, ImGuiTheme ↛ Core 이상 · Platform · Render · Editor · EditorServices ·
   UiHost · GraphicsUI · StudioGui · AppShell · ClientApp. 서버 · 도구 전용 구성의 GUI 타깃 검사에 ImGuiTheme. 린터 픽스처 (theme/BadTokens ·
   theme/imgui/ThemeOk — 26 건).

## 결과

- 얻는 것: Player 화면 · Hub · IDE 가 Studio 코드 없이 같은 모양을 쓴다. 다음 조각 (Player 화면 · 게임 프레임을 게임 쪽으로 — B-02) 의 걸림이 빠졌다.
- 잃는 것: 별칭 헤더 셋이 남는다 (옛 이름 — 쓰는 곳을 고칠 때 하나씩 지운다). 이름 `StudioTheme` · `StudioColors` 는 그대로 (값 · 생성기 호환).
- 동작 · 색 · 형식은 같다 (토큰 생성 파일은 경로 · 이름공간만 다르다 — studio_tokens_sync 가 같은 값을 확인).
