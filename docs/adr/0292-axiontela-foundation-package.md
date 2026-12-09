# ADR-0292. 범용 기반 (foundation) 의 구현을 Axiontela 바이너리 패키지로 — 기본이자 유일한 길, 옛 구현 삭제

- 상태: **Accepted** · 날짜: 2026-12-09
- 관련: [ADR-0291](0291-graphics-binary-package.md) (Graphics 패키지 — 같은 방식: 고정 판 · SHA-256 · 바이너리),
  [ADR-0279](0279-ci-windows-only-until-linux-macos-devices.md) (Windows 만 CI), [ADR-0221](0221-ide-start-screen-settings-layout.md) (사용자 설정 폴더 userConfigDir),
  문서 [15-BUILD](../15-BUILD.md) 5.2, [01-ARCHITECTURE](../01-ARCHITECTURE.md) 2장, [04-DETERMINISM](../04-DETERMINISM.md)

## 맥락

`foundation/` 의 범용 코드 (types · Error · assert · log · FNV-1a · SHA-256 · Handle · SmallVector · FixedString · Vec2 · FileIo · Console ·
AppPaths · JobSystem · SemVer · Utf8 · TextPosition) 는 Genesyra 와 무관한 기반이라 독립 SDK [Axiontela](https://github.com/blackvrice/Axiontela)
로 옮겼다 (그쪽 docs/MIGRATION.md). PR #4 (feature/axiontela-integration — master 에 병합, c888949) 가 첫 단계를 냈다: 헤더 17 개를 `#if SBX_USE_AXIONTELA` 로 감싸
Axiontela 로 전달하고 원래 구현은 `#else` 에 남긴 채 기본 OFF, 연결은 `cmake/AxiontelaDependency.cmake` + `axiontela.lock.json`
(v0.1.0 — GitHub Release, 기본 PACKAGE). 그 PR 에서 ON · OFF 의 CTest 결과가 시험마다 같았다 (결정론 골든 · 리플레이 포함).

v0.1.0 릴리스는 공개됐다 (2026-12-08). 두 구현을 같이 두면 고칠 곳이 둘이고, 어느 쪽이 도는지 구성마다 다르다.

## 결정

1. **Axiontela 가 유일한 구현이다.** `SBX_USE_AXIONTELA` 옵션 · `#else` 의 옛 구현 · 그 .cpp 10 개 (types/Error · assert/Assert · log/Log ·
   hash/Sha256 · version/SemVer · text/TextPosition · io/FileIo · io/Console · io/AppPaths · job/JobSystem) 를 지운다. `foundation/` 의 그 헤더는
   `sbx::` 이름으로 전달만 한다 (호출하는 코드는 그대로 — `#include "foundation/..."` · `sbx::` 이름).
2. **기본 PACKAGE** — `axiontela.lock.json` 의 판 (EXACT) · 플랫폼 URL · SHA-256 으로 받아 `AXIONTELA_CACHE_DIR` 에 두고 `find_package`.
   SYSTEM (설치된 SDK) · SOURCE (체크아웃 — SDK 를 고치며 시험할 때만) 는 `SBX_AXIONTELA_MODE` 로 남긴다. 서버 전용 구성도 받는다 (모두가 Foundation 을 링크).
3. **Genesyra 고유 값은 전달 헤더에서 정한다**: `sbx::kLastErrorCode = ErrorCode::RateLimited` (Axiontela 가 끝에 더한 Timeout · Cancelled ·
   OutOfMemory · SystemError 를 와이어 · 세이브 범위 검사가 받지 않게 — 올리면 08-NETWORK 판도), `sbx::ContentId = FixedString<48>`,
   `io::userConfigDir()` = `axiontela::platform::userConfigDir("sandbox", "SBX_CONFIG_DIR")` (옛 설정 폴더 그대로).
4. 패키지는 Debug · Release 만 — RelWithDebInfo · MinSizeRel 은 Release lib 로 맞춘다 (`MAP_IMPORTED_CONFIG_*` — 정하지 않으면 CMake 가 Debug
   `/MDd` 를 골라 CRT 가 섞인다). 정적 링크 · `AXIONTELA_INSTALL OFF` — 배포 묶음에 Axiontela 파일이 없다.
5. GenesyraFoundation 에 남는 구현은 Genesyra 전용뿐: `audio/WavDecoder` · `diag/Scrub` · `diag/Report`.

## 결과

- 새 구성은 처음 한 번 Axiontela 패키지를 받는다 (Windows 약 7.5 MB — Release 의 크기). 오프라인이면 캐시에 같은 아카이브를 두거나 SYSTEM.
- 범용 기반의 버그 · 기능은 Axiontela 저장소에서 고치고 새 판을 낸 뒤 잠금 파일을 올린다 (15-BUILD 5.2 의 절차 — 단독 커밋, 골든 WorldHash 같음).
- 결정론: 시뮬레이션이 쓰는 기반 (FNV-1a · Handle · SmallVector · JobSystem 의 결과 순서 계약) 은 Axiontela 가 같은 계약으로 가진다. 판을 올릴 때
  골든 · 리플레이 시험이 검사한다 — 다르면 올리지 않는다.
- `core/random/CounterRng` · `ByteWriter/Reader` · `platform/process` 의 전달은 이 ADR 밖 (그대로 Genesyra 구현) `[계획]`.
- Linux · macOS 패키지는 잠금 파일에 있지만 이 저장소에서 검증하지 않는다 (ADR-0279).
