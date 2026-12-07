# ADR-0279. CI 는 Windows 만 — Linux · macOS 빌드는 장비가 생겨 그 플랫폼 개발을 시작할 때까지 하지 않는다

- 상태: **Accepted** · 날짜: 2026-12-07
- 관련: [ADR-0278](0278-windows-first-linux-macos-later.md) (개발 순서 — 이 ADR 이 그 결정 3 의 "CI 의 Linux · macOS 잡은 계속 돈다" 를 대체한다),
  [13-TESTING](../13-TESTING.md) 8장, `.github/workflows/ci.yml`

## 맥락

ADR-0278 은 Linux · macOS 개발을 Windows 개발 완료 · 장비 확보 뒤로 미루면서, CI 의 Linux · macOS 헤드리스 잡은 유지하고 깨지면
고치기로 했다. 그런데 PR #1 (GraphicsUI 통합) 에서 그 잡들이 GCC · Clang · Apple libc++ 에서만 나는 오류로 멈췄다. 고치려고 로컬
Docker 로 Linux 빌드를 재현하다 많은 시간 · 비용을 썼다 (Docker 엔진 멈춤 · 이미지가 CI 와 다름). 확인할 장비도 없는 플랫폼의 빌드를
계속 녹색으로 지키는 일이 Windows 개발을 늦춘다.

## 결정

1. **CI 는 Windows 만 빌드 · 시험한다.** `ci.yml` 의 `linux` (gcc · clang · clang-asan) · `macos` 잡은 `if: false` 로 끈다.
   - 정의는 지우지 않는다. 다시 켤 때 그 줄만 지운다.
2. **서버 전용 잡 (server-only, ADR-0244) 은 Windows 러너 (windows-2022 · MSVC · Ninja) 로 옮긴다.**
   - 클라이언트 · IDE · 시험 없이 구성 · 빌드되는지와 서버 · sbx 실행 검사는 그대로 남는다.
3. **Linux · macOS 빌드는 에이전트도 하지 않는다.** 로컬 Docker · WSL · 원격 빌드로 재현하지 않는다.
4. **그동안 지키는 것** (ADR-0278 의 나머지는 그대로).
   - 경계 규칙과 플랫폼 추상은 유지한다.
   - Windows 전용 코드는 플랫폼 층 안에만 둔다.
   - 다른 OS 에서도 안전한 기본을 둔다.
   - 플랫폼 전용 구현은 [계획] 으로 남긴다.
5. **다시 켜는 때**: 장비가 생겨 Linux · macOS 개발을 시작할 때.
   - 그 잡의 `if: false` 를 지운다.
   - 그동안 쌓인 GCC · Clang · Apple 전용 오류를 먼저 고친다. 첫 실행은 실패할 것으로 본다.

## 결과

- PR · master CI 는 windows-msvc · server-only 두 잡이다. 병합 판정도 이 둘로 한다.
- Linux · macOS 이식성 문제는 다시 켤 때까지 드러나지 않는다 — 13-TESTING 8장의 "Phase 1 부터 세 OS" 원칙은 이 기간 멈춘다.
- PR #1 에서 이미 고친 GCC · Clang · Apple libc++ 오류 (39105cb) 는 그대로 둔다 (다시 켤 때의 일을 줄인다).
