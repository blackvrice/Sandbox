# ADR-0297. 입력 (키 표 · 입력 상태 · 게임패드 장치) 을 Afferoryta 바이너리 패키지로 — 옛 구현 삭제

- 상태: **Accepted** · 날짜: 2026-12-11
- 관련: [ADR-0017](0017-physical-keys-event-queue-headless-window.md) (물리 키 · 이벤트 큐 — 계약은 그대로),
  [ADR-0033](0033-x11-xlib-evdev-keys-xim-xinput2-raw.md) · [ADR-0034](0034-wayland-libdecor-xkbcommon-text-input-v3-runtime-select.md) ·
  [ADR-0036](0036-cocoa-window-appkit-objcxx-arc-unverified-build.md) (OS 별 키 표 — 표가 옮겨 간다), [ADR-0107](0107-gamepad-xinput-source-ui-navigation.md)
  (XInput 소스 — 장치가 옮겨 간다), [ADR-0292](0292-axiontela-foundation-package.md) · [ADR-0295](0295-sonoryta-audio-package.md) (같은 방식의
  SDK 연결), [ADR-0279](0279-ci-windows-only-until-linux-macos-devices.md) (Windows 만 CI), 문서 [07-PLATFORM](../07-PLATFORM.md) 4 · 5장,
  [15-BUILD](../15-BUILD.md) 5.7

## 맥락

입력 처리는 이 저장소 안의 여러 조각이었다: `platform/common/Key` (물리 키 열거 · 이름 표 · 수정자), OS 별 키 코드 표
(`Win32KeyMap` · `X11KeyMap` · `MacKeyMap`), `InputSystem` (이벤트 → pressed · released · repeated · 포커스 잃음 해제), XInput 게임패드
(`XInputMap` 표 · `Win32Gamepad` 소스). 모두 게임과 무관한 범용 코드다. 이를 독립 입력 SDK [Afferoryta](https://github.com/blackvrice/Afferoryta)
로 옮겼다. Afferoryta v0.1.0 (Axiontela 0.1.0 위) 은 Sandbox 의 `Key` 값 · 이름과 같은 열거 (뒤에 미디어 · 일본어 배열 키를 더함), Win32 ·
evdev · macOS · HID 키 표, 프레임 · 고정 틱 스냅샷, 액션 · 컨텍스트, IME 조립, 기록 · 재생, 가상 장치, Windows Win32Backend (Raw Input ·
IMM32 · WM_POINTER · XInput) 와 C ABI 를 갖는다.

## 결정

1. **Afferoryta 가 키 표 · 입력 상태 · 게임패드 장치의 유일한 구현이다.** `Key.cpp` · `Win32KeyMap` · `X11KeyMap` · `XInputMap` ·
   `Win32Gamepad.cpp` 를 지운다. `MacKeyMap` 은 Cocoa 수정자 플래그 해석 (`modifierKeyDown` · `modifiersFromFlags`) 만 남기고 표는 Afferoryta 를 부른다.
2. **공개 헤더는 그대로.** `Key.hpp` 는 `afferoryta::Key` · `MouseButton` · `Modifiers` · 이름 함수를 `sbx::platform` 에 별칭으로, `Gamepad.hpp` 는
   `GamepadButton` · `GamepadAxis` 를 별칭으로 둔다 (값이 같다). `InputState` · `InputSystem` · `GamepadState` · `IGamepadSource` 의 모양은 같다 —
   호출하는 코드 (GameApp · WorldControls · UiHost · 편집기 · 시험) 는 바뀌지 않는다.
3. **InputSystem** 은 `PlatformEvent` 를 Afferoryta 이벤트로 옮겨 `SnapshotBuilder` 에 적용하고, `InputState` 의 키 · 마우스 칸을 그 스냅샷에서
   채운다 (`raw()` · `downstream()` 때 — 바뀐 것이 있을 때만). 캡처 (I1) · 글자 (I4) · 게임패드 포커스 (I5) 규칙과 Sandbox 고유의 두 뜻
   (포커스 전부터 눌린 키의 반복은 pressed 가 아니다 · 이미 눌린 버튼의 Down 도 클릭 수를 바꾼다) 은 어댑터에 남는다.
4. **게임패드**: `createGamepadSource()` 는 Windows 에서 창 없는 Afferoryta `InputSystem` + `Win32Backend` (XInput 만 켬) 를 쓴다.
   스틱 · 트리거는 원값으로 오므로 `gamepadFromAfferoryta` (순수 — 모든 OS 에서 시험) 가 XInput 권장 죽은 영역 (7849 · 8689 / 32767, 트리거 30 / 255)
   을 축마다 빼고 다시 늘린다 (옛 `normalizeThumb` 와 같은 뜻). 그 밖의 OS 는 NullGamepadSource 그대로.
5. **남는 것**: `ActionMap` (settings/input.json 형식 · 덮어쓰기 · 충돌 · 다시 묶기) · 창 · `PlatformEvent` · `WaylandInput` (xkbcommon 글자 · 반복) —
   Sandbox 의 설정 형식 · 창 시스템이라 옮기지 않는다. Afferoryta 의 Action · Context · IME 조립은 이 결정에서 쓰지 않는다 (재검토 참고).
6. **기본 PACKAGE** — `afferoryta.lock.json` 의 판 (EXACT) · 플랫폼 URL · SHA-256 으로 받아 `AFFERORYTA_CACHE_DIR` 에 두고 `find_package`
   (`cmake/AfferorytaDependency.cmake` — 패키지 consumer/ 의 사본). SYSTEM · SOURCE 는 `SBX_AFFERORYTA_MODE`. 잠금 파일의 `sdks.Axiontela` 는
   `axiontela.lock.json` 과 같아야 한다. GenesyraPlatform 이 `Afferoryta::{Keyboard,Mouse,Gamepad}` 를 **PUBLIC** (Key.hpp · Gamepad.hpp 별칭),
   `Afferoryta::{Event,Input,Platform}` 을 **PRIVATE** 로 링크한다. `<afferoryta/…>` 는 platform/common 만 (tools/check_includes.py · 픽스처 2 개).

## 결과

- **뜻이 달라진 곳** (작다): 포커스를 잃는 프레임의 마우스 이동량은 0 이 된다 (Afferoryta 의 포커스 잃음 해제가 움직임도 비운다).
  패드 죽은 영역은 정수 대신 f32 로 계산한다 (경계 값은 같다 — 시험). 마우스 버튼 이름은 Sandbox 표 ("MouseLeft" …) 를 그대로 둔다
  (`mouseButtonBindingName` — Afferoryta 는 "Left" …). 포커스를 잃은 뒤에 온 누름 · 휠은 옛 뜻대로 상태에 들어간다 (어댑터가 그 앞에서
  빌더의 포커스만 되돌린다 — Afferoryta 자체는 포커스 없는 누름을 버린다). Afferoryta 가 더한 키 이름 (`VolumeUp` · `Lang3` …) 도 바인딩할 수 있다.
  시뮬레이션 · WorldHash · 세이브 · 와이어는 입력 상태에 닿지 않으므로 (I2) 바뀌지 않는다.
- **배포 전 조건**: Afferoryta v0.1.0 의 GitHub Release 가 아직 게시되지 않았다. 잠금 파일의 URL 은 그 릴리스 자리이고 SHA-256 은 로컬에서 만든
  패키지 (Afferoryta 커밋 ce8a9bb) 의 값이다 — 게시 전에는 캐시에 같은 아카이브를 둔 기계에서만 PACKAGE 구성이 된다 (CI 는 게시 뒤).
- **Linux · macOS**: Afferoryta 0.1 은 그 OS 의 패키지가 없다 — `-D SBX_AFFERORYTA_MODE=SOURCE` (키 표 · 상태 계산은 모든 OS 에서 같다,
  패드 장치는 없음). 이 저장소의 CI 는 Windows 만이라 (ADR-0279) 막히는 것은 없다. 이 변경의 Linux · macOS 소스 (X11Window · WaylandInput ·
  MacKeyMap) 는 이 기계에서 컴파일하지 못했다 — MacKeyMap 은 모든 OS 에서 컴파일되는 순수 함수라 Windows 빌드 · 시험이 확인한다.
- 입력 SDK 의 버그 · 기능은 Afferoryta 저장소에서 고치고 새 판을 낸 뒤 잠금 파일을 올린다 (15-BUILD 5.7 — 단독 커밋).
- 대안: (가) 옛 구현을 선택 옵션으로 남기기 — 두 구현을 같이 고쳐야 하고 사용자 요청이 옛 소스 삭제라 하지 않았다. (나) Afferoryta 의
  `InputSystem` · `ActionMap` 을 그대로 공개 — settings/input.json 형식 · 호출하는 코드 · 시험을 모두 바꿔야 해 이 단계에서 하지 않았다.
  (다) 창 메시지 처리까지 Afferoryta `Win32Backend` 로 — 창 · IME · 클립보드 · 파일 놓기가 한 WndProc 에 얽혀 있어 따로 한다.
- 재검토: Afferoryta 가 Linux · macOS 백엔드 · 패키지를 내면 잠금 파일에 더한다. 게임 키 (play.*) 를 Afferoryta Action · Context 로 옮기는
  것 (홀드 · 탭 · 조합 트리거, 입력 컨텍스트 ADR-0143) 과 Win32 창의 입력 메시지 처리를 `Win32Backend` 로 넘기는 것은 새 ADR.
