# UI-R10 — 기존 UI 제거 · 최종 전환 [진행 — R10-01 ~ 04 ✅]

> 작업: [TASK_REGISTRY](../TASK_REGISTRY.md) UI-R10-01 ~ 05. **모든 필수 기능의 동등성 · 안정성이 확인된 뒤에만.**

선행 (전부): FEATURE_MATRIX 2장의 26 화면 GraphicsUI 동등 · 같은 자동 시험 통과 · QA_CHECKLIST 전부 · GUI-UP-01 (과도기 경로가
ImGui 에 기댄다 — 이것 없이 ImGui 를 지울 수 없다) · GraphicsUI 제품 gate (P9-06 · P10-03 ~ 07).

순서: R10-01 ImGui Studio UI → R10-02 과도기 브리지 · render/imgui → R10-03 sbx_imgui · CMake → R10-04 설정 마이그레이션 (imgui ini ·
studio.json) → R10-05 전체 회귀 · 사용자 시나리오 · 배포 빌드. GraphicsUI 판이 기존 기능을 대체하지 못한 상태에서 기존 구현을 지우지 않는다.

진행 (사용자 결정 2026-12-08 — 선행을 다 채우기 전에 지운다, 잃는 것은 FEATURE_MATRIX 2장):

- R10-01 ✅ ImGui Studio UI 제거 ([ADR-0287](../../adr/0287-remove-imgui-studio-ui.md)). 그 앞 단계로 게임 창 UI 를 GraphicsUI 로 (UI-R7-01,
  [ADR-0288](../../adr/0288-game-runtime-ui-graphicsui-window-frame.md)).
- R10-02 · 03 ✅ ImGui 라이브러리 삭제 ([ADR-0289](../../adr/0289-remove-imgui-libraries.md)) — ImGuiLayer · 브리지 · presenter · ImGuiRenderer ·
  imgui 셰이더 · theme/imgui · external/imgui · sbx_imgui. 대체 길은 없다 (GPU 층이 없으면 UI 없음).
- R10-04 ✅ 예전 ImGui 설정 옮기기 ([ADR-0290](../../adr/0290-migrate-legacy-imgui-settings.md)) — Studio 시작 때 한 번 studio/layouts/*.ini →
  *.ini.old (지우지 않는다), studio.json "windows" 지움. LayoutService 는 .guidock 만.
- R10-05 전체 회귀 · 사용자 시나리오 · 배포 빌드 — 남음 (실제 창 QA Q-08 · Q-09 · Vulkan · Metal 은 업스트림 검증 뒤).
