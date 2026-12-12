# ADR-0298. 2D 스프라이트 애니메이션 계산을 Kinetoryta 바이너리 패키지로 — 옛 프레임 · 전이 계산 삭제

- 상태: **Accepted** · 날짜: 2026-12-11
- 관련: [ADR-0157](0157-2d-animation-clips-state-machine.md) (2D 애니메이션 — 클립 · 애니메이터 · 렌더 틱), [ADR-0296](0296-dynamoryta-physics-package.md)
  (Dynamoryta — 같은 방식: 고정 판 · SHA-256 · 바이너리 · Axiontela 판 맞춤), [ADR-0292](0292-axiontela-foundation-package.md) (Axiontela),
  [ADR-0279](0279-ci-windows-only-until-linux-macos-devices.md) (Windows 만 CI), 문서 [15-BUILD](../15-BUILD.md) 5.8

## 맥락

2D 애니메이션 (ADR-0157) 의 계산 — 시트 격자 칸 → UV, 렌더 틱 → 프레임 (반복은 감고 · 아니면 마지막에 멈춤), 클립 끝, 전이 선택 (정의 차례 첫째 ·
moving · still · end · always · "*") — 은 게임과 무관한 애니메이션 식이라 독립 애니메이션 SDK [Kinetoryta](https://github.com/blackvrice/Kinetoryta)
로 옮겼다. Kinetoryta v0.1.0 (Axiontela 0.1.0 위 — EXACT) 의 `kinetoryta/sprite/Sprite.hpp` 는 상태 없는 평가 경로를 가진다:
`SpriteClip::fromRegions` · `SpriteClip::sampleAtTick(ticks, tickRate)` (프레임 = floor(틱 × fps ÷ 틱률) — 이 엔진의 식과 연산 순서가 같다) ·
`selectSpriteTransition` (정의 차례 첫째 · 같은 상태로 가는 전이는 건너뜀 · 속도 ≥ 경계 = moving). Kinetoryta 의 시험
(`tests/test_sprite.cpp`) 이 fps 9 종 × 프레임 1 ~ 6 개 × 틱 −3 ~ 899 에서 floor(틱 × fps ÷ 30) 와 **정확히** 같은지, 30 억 틱에서도 같은지 견준다.

## 결정

1. **Kinetoryta 가 유일한 구현이다.** `apps/client/presentation/Animation.cpp` 의 옛 계산을 지운다:
   - `clipFrameAt` · `clipEnded` (프레임 · 끝) → `kinetoryta::SpriteClip::sampleAtTick(경과 틱, 30)` 의 `frame` · `ended`.
   - `stepAnimation` 의 전이 고르기 · `AnimCondition` · `AnimTransition` → `kinetoryta::selectSpriteTransition` · `SpriteCondition` ·
     `SpriteTransition` ("*" = `kinetoryta::kInvalidIndex`).
   - 격자 칸 → `sub` 식 → `kinetoryta::SpriteSheet` (격자 한 칸 = 1 인 열 수 × 행 수 시트) 의 영역 UV.
2. **결과를 바꾸지 않는다.** 엔진에 남는 것: 팩 `presentation/animations.json` 해석 · 거절 글 · 뒤 팩이 이김 · 클립 이름 풀기 (다른 팩),
   개체 상태 (`AnimationState` — 상태 · 시작 렌더 틱 · 뒤집기), 속도로 좌우 뒤집기, `ctx.playAnimation`. 렌더 틱 · 30 TPS · `kAnimMovingSpeed`
   그대로. 표시 쪽만이라 해시 · 세이브 · 복제와 무관하다 (ADR-0157).
3. **기본 PACKAGE** — `kinetoryta.lock.json` 의 판 (EXACT) · 플랫폼 URL · SHA-256 으로 받아 `KINETORYTA_CACHE_DIR` (기본
   `%LOCALAPPDATA%/kinetoryta/cache`) 에 두고 `find_package` (`cmake/KinetorytaDependency.cmake` — 패키지 `lib/cmake/Kinetoryta/consumer/`
   의 사본). SYSTEM · SOURCE 는 `SBX_KINETORYTA_MODE` 로. 잠금 파일의 `sdks.Axiontela` 는 `axiontela.lock.json` 과 같아야 한다 — 다르면
   구성이 멈춘다. 잠금 파일에는 Windows x64 패키지만 둔다.
4. `Kinetoryta::Sprite` 는 GenesyraClientRuntime 의 **PUBLIC** 의존이다 — `Animation.hpp` 의 `AnimationClip` · `Animator` 가 Kinetoryta 타입을
   들고 있고 단위 시험이 같은 헤더를 쓴다. `<kinetoryta/…>` 는 `apps/client/presentation/Animation.{hpp,cpp}` 에서만 include 한다
   (tools/check_includes.py — 픽스처 `AnimationOk.cpp` · `BadKinetoryta.cpp`). 패키지는 Debug · Release 만 — RelWithDebInfo · MinSizeRel 은
   Release lib 로 (`MAP_IMPORTED_CONFIG_*`). 서버 · Core 는 Kinetoryta 를 링크하지 않는다.

## 결과

- 표시 결과 (프레임 · 전이 · 뒤집기 · 시트 칸) 는 바뀌지 않는다 — `unit_client` 의 test_animation (옛 기대값 그대로, 클립 계산 부분은
  Kinetoryta API 로) 과 Kinetoryta 의 정확 일치 시험으로 확인한다.
- **배포 상태**: 잠금 파일의 URL 은 `github.com/blackvrice/Kinetoryta/releases/download/v0.1.0/…` 이다. 그 저장소 · 릴리스가 올라오기 전에는
  새 PC · CI 에서 PACKAGE 구성이 내려받기에서 멈춘다 — 캐시 (`<KINETORYTA_CACHE_DIR>/Kinetoryta/0.1.0/windows-x64-msvc/`) 에 같은 아카이브
  (SHA-256 이 맞아야) 를 두거나 `-D SBX_KINETORYTA_MODE=SOURCE`.
- 계산의 버그 · 기능은 Kinetoryta 저장소에서 고치고 새 판을 낸 뒤 잠금 파일을 올린다 (단독 커밋).
- **Linux · macOS**: Kinetoryta 릴리스 · 이 저장소의 그 플랫폼 빌드가 없어 잠금 파일에 두지 않는다 — `-D SBX_KINETORYTA_MODE=SOURCE`.
- 범위 밖: 3D 스켈레탈 · 블렌딩 · 트윈 (이 엔진에 옮길 옛 코드가 없다 — 쓰게 되면 새 ADR).
- 대안: (가) Kinetoryta 의 상태 있는 `SpriteAnimator` · `SpriteController` (델타 시간 누적) — 렌더 틱 절대 시간으로 어느 클라이언트에서나 같은 프레임을 내는 ADR-0157 의
  성질을 잃어 쓰지 않았다. (나) Kinetoryta 타입을 .cpp 에 숨기기 (PRIVATE) — 시험이 클립 내부 (프레임 · UV) 를 봐야 해 감쌀 타입이 하나 더
  필요하다. 들인 값보다 얻는 것이 적어 하지 않았다.
- 재검토: 스켈레탈 · 트윈을 쓰기 시작할 때, 또는 Kinetoryta 가 Linux · macOS 패키지를 낼 때.
