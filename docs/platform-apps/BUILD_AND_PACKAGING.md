# 빌드 · 패키징 (APP-C-03 · F-01)

> 정본: [15-BUILD](../15-BUILD.md). 2026-12-02.

## 1. 타깃 · 옵션

| 실행 파일 | CMake 타깃 | 옵션 | 소스 |
|-----------|------------|------|------|
| Hub | SandboxHub (APP-E-01, ADR-0246) | SBX_BUILD_HUB (기본 ON — GUI 스택) | apps/hub · hub/ (서비스 · 화면) · appservices/ (공통) |
| Client · Studio | SandboxClient · SandboxStudio | SBX_BUILD_CLIENT | apps/client (main 둘 — Client = 게임 층 SandboxClientGame, Studio = SandboxStudioApp, ADR-0263) |
| IDE | SandboxIDE | SBX_BUILD_IDE | apps/ide · ide/ |
| Server | SandboxServer | SBX_BUILD_SERVER | apps/server |
| CLI | sandbox (플랫폼 명령줄 — APP-E-03) · sbx (프로젝트 도구 — 같은 구현 SandboxCliCore) | SBX_BUILD_TOOLS | tools/sandbox · tools/sbx |

목표: **한 프로그램만 빌드할 때 관계없는 것을 빌드하지 않는다.**

### 서버 · 도구 전용 구성 (APP-C-03 ✅, ADR-0244)

```text
cmake -S . -B build/server-only -G "Ninja Multi-Config" -D SBX_BUILD_CLIENT=OFF -D SBX_BUILD_IDE=OFF -D SBX_BUILD_HUB=OFF -D SBX_BUILD_TESTS=OFF
cmake --build build/server-only --config Debug        → SandboxServer · sbx · sandbox · sbx_sim_check · sbx_net_probe
```

- 내부 값 `SBX_BUILD_GUI` (cmake/SbxOptions.cmake) 가 OFF — Client · IDE · 시험 · 벤치가 모두 꺼졌다. 그때 구성은 Platform 창 라이브러리 · Render ·
  GraphicsSDK · GraphicsUI (GraphicsUICore · uihost · GXML 컴파일) · ImGui · 셰이더 (DXC 내려받기 없음) · GuiKit · StudioGui · Editor · AppShell · IdeGui 를
  만들지 않는다. 남는 라이브러리: Foundation · Script · GameUI · Core · Network · Crash · Process · EditorServices · IdeServices (+ ENet).
- 루트 CMakeLists 끝의 검사: 이 구성에 GUI 타깃이 하나라도 생기면 `SBX headless build violation` 으로 구성이 멈춘다.
- 검증 (2026-12-02, Windows MSVC /WX Debug): 구성 9 초 · 빌드 191 단계 · `SandboxServer --world random_walk_1k --port 0 --ticks 60 --exit` 와
  `--world tests/data/projects/minimal` 이 돌고 `sbx check` 통과. 빌드 폴더의 .lib 은 위 목록뿐 (GraphicsSDK · GraphicsUI · imgui 없음).
- 시험: CTest `arch_headless_configure` (중첩 구성만 — 판정은 `SBX headless build: no GUI targets`). CI 잡 `server-only` (ubuntu — ninja 만 설치,
  X11 · Wayland · Vulkan · Python 없이 구성 · 빌드 · 서버 실행) — **Linux 실행은 리팩토링 뒤 확인** (IDE-P12-01).
- Client · Studio · IDE 를 하나만 켜면 GUI 스택은 통째로. Client 실행 파일은 제작 코드를 링크하지 않지만 (APP-C-02 ✅ — ADR-0263) 빌드 옵션은
  아직 `SBX_BUILD_CLIENT` 하나가 둘을 켠다 (Studio 만 끄기는 [계획] — G-01).

## 2. 배포 유형 (요청 15 장)

| 유형 | 지금 | 계획 |
|------|------|------|
| 플랫폼 전체 · 개발자 전체 | ✅ `sbx_release` → sandbox-<버전>-<플랫폼>.zip (Hub · Client · Studio · IDE · Server · sbx · sandbox · 데이터 · 문서) + 기호 zip + SHA256SUMS | — |
| Hub · Client · Studio · IDE · Server · SDK + CLI 단독 | ❌ | APP-F-01 — 같은 make_release 에 구성 (`--component`) 을 더해 묶음마다 필요한 실행 파일 · 데이터만 |
| 설치 프로그램 · 업데이트 · 롤백 | ❌ | APP-F-03 (PS-20-1) |
| 컨테이너 · 헤드리스 서버 | ◐ 서버는 헤드리스 실행 파일 | Dockerfile [계획] (APP-F-01 의 서버 묶음 뒤) |

OS 지원: Windows (MSVC · D3D12) ✅ 빌드 · 시험 (이 작업). Linux · macOS 는 CI 잡이 있으나 이 작업의 변경은 **리팩토링 뒤 한꺼번에 확인** (사용자 지시 — IDE-P12-01).
