# ADR-0278. 개발 순서 — Windows 먼저, Linux · macOS 는 Windows 개발 완료 뒤 장비를 갖추고 차근차근

- 상태: **Accepted** (결정 3 의 "CI 의 Linux · macOS 잡은 계속 돈다" 는 [ADR-0279](0279-ci-windows-only-until-linux-macos-devices.md) 로 Superseded) · 날짜: 2026-12-07
- 관련: [16-ROADMAP](../16-ROADMAP.md) (Phase 13 Linux · Phase 14 macOS), [18-PLATFORM](../18-PLATFORM.md), [CURRENT_STATUS](../overview/CURRENT_STATUS.md) 4장 B2,
  [graphics-ui-refactor TASK_REGISTRY](../graphics-ui-refactor/TASK_REGISTRY.md) UI-R1-12 · UI-R3-10 · UI-R8-02 · UI-R8-03

## 맥락

Linux (X11 · Wayland · Vulkan) 와 macOS (Cocoa · Metal) 는 Phase 13 · 14 에서 구현했고 CI 가 헤드리스로 빌드 · 시험한다. 하지만 실기 장비가
없어 창 · GPU · 입력 · IME · 파일 끌어 놓기 같은 것은 사람이 확인하지 못했다. GraphicsUI 전환 같은 새 기능도 Windows 에서만 끝까지
구현했다 (예: 바깥 파일 놓기는 Win32 만 — ADR-0275). 두 플랫폼을 장비 없이 계속 따라가면, 확인할 수 없는 코드만 쌓이고 Windows 작업도 늦어진다.

## 결정

1. **Windows 를 먼저 끝낸다.** 새 기능 · 리팩터링 · 실기 QA 는 Windows (MSVC · D3D12 · Win32) 에서 끝까지 한다.
2. **Linux · macOS 개발은 나중에 한다.** Windows 쪽 개발이 끝나고 Linux · macOS 장비가 생긴 뒤 플랫폼 하나씩 차근차근 진행한다.
   - 플랫폼 전용 구현: X11 XDND · Wayland wl_data_device · Cocoa NSDraggingDestination 파일 놓기 같은 것은 [계획] 으로 남긴다.
   - 실기 매트릭스 · QA: UI-R8-02 Linux Vulkan · UI-R8-03 macOS Metal · UI-R1-12 의 macOS 창 · B2 (v0.1 의 Linux · macOS 실기) 가 여기에 든다.
3. **그동안 지키는 것.**
   - 경계 규칙 · 플랫폼 추상 (`IWindow` · `PlatformEvent` · RHI) 은 그대로 둔다. Windows 전용 코드는 플랫폼 층 안에만 둔다.
   - CI 의 Linux · macOS 잡 (헤드리스 빌드 · 시험) 은 계속 돈다. 공용 코드가 그 컴파일러 (GCC · Clang · Apple Clang) 에서 깨지면 고친다.
   - 새 플랫폼 이벤트 · 기능은 다른 OS 에서 "켜도 아무 일 없음" 으로 안전해야 한다 (ADR-0275 의 `setFileDropEnabled` 처럼).

## 결과

- 로드맵 · 현황의 Linux · macOS 실기 항목은 "Windows 개발 완료 + 장비 확보 뒤" 로 미룬다. 버그가 아니라 의도한 순서다.
- Linux · macOS 를 시작할 때 할 일: 장비마다 [18-PLATFORM](../18-PLATFORM.md) 1.1 의 명령과 MANUAL-QA Phase 13 · 14 줄 → UI-R8-02 · 03 실기
  매트릭스 → [계획] 으로 남긴 플랫폼 전용 구현.
