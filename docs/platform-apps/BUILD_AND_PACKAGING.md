# 빌드 · 패키징 (APP-C-03 · F-01)

> 정본: [15-BUILD](../15-BUILD.md). 2026-12-02.

## 1. 타깃 · 옵션

| 실행 파일 | CMake 타깃 | 옵션 | 소스 |
|-----------|------------|------|------|
| Hub | SandboxHub | [계획] SBX_BUILD_HUB (APP-E-01) | apps/hub [계획] |
| Client · Studio | SandboxClient · SandboxStudio | SBX_BUILD_CLIENT | apps/client (공통 SandboxClientApp — ADR-0241) |
| IDE | SandboxIDE | SBX_BUILD_IDE | apps/ide · ide/ |
| Server | SandboxServer | SBX_BUILD_SERVER | apps/server |
| CLI | sbx (+ [계획] `sandbox` — APP-E-03) | SBX_BUILD_TOOLS 와 상관없이 tools/sbx | tools/sbx |

목표: **한 프로그램만 빌드할 때 관계없는 것을 빌드하지 않는다.** 서버만: `-D SBX_BUILD_CLIENT=OFF -D SBX_BUILD_IDE=OFF -D SBX_BUILD_TESTS=OFF` 로 구성하고
`--target SandboxServer` — 이때 GraphicsSDK · GraphicsUI · ImGui · 창 · 렌더 대상이 구성에도 빌드에도 없어야 한다 (APP-C-03 이 검증 · CI 잡).

## 2. 배포 유형 (요청 15 장)

| 유형 | 지금 | 계획 |
|------|------|------|
| 플랫폼 전체 · 개발자 전체 | ✅ `sbx_release` → sandbox-<버전>-<플랫폼>.zip (Client · Studio · IDE · Server · sbx · 데이터 · 문서) + 기호 zip + SHA256SUMS | — |
| Hub · Client · Studio · IDE · Server · SDK + CLI 단독 | ❌ | APP-F-01 — 같은 make_release 에 구성 (`--component`) 을 더해 묶음마다 필요한 실행 파일 · 데이터만 |
| 설치 프로그램 · 업데이트 · 롤백 | ❌ | APP-F-03 (PS-20-1) |
| 컨테이너 · 헤드리스 서버 | ◐ 서버는 헤드리스 실행 파일 | Dockerfile [계획] (APP-F-01 의 서버 묶음 뒤) |

OS 지원: Windows (MSVC · D3D12) ✅ 빌드 · 시험 (이 작업). Linux · macOS 는 CI 잡이 있으나 이 작업의 변경은 **리팩토링 뒤 한꺼번에 확인** (사용자 지시 — IDE-P12-01).
