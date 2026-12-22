#!/usr/bin/env python3
"""include 경계 린터. docs/01-ARCHITECTURE.md 2.2, AGENTS.md 4장.

검사하는 것
  1. 모듈 방향: 각 최상위 모듈은 허용된 모듈의 헤더만 "module/..." 형식으로 include 한다.
  2. 금지 헤더: 그래픽 API·OS 창·오디오 헤더가 금지된 위치에 나타나지 않는다. ImGui 는 어디에도 없다 (ADR-0289).
  1b. 하위 경로 방향: editor/services/ 는 foundation · script · ui · core · editor/services 만 (SUBPATH_ALLOWED). 게임 런타임
      (apps/client 의 CLIENT_RUNTIME) 은 엔진 모듈 · 런타임 파일만.
  3. 전역 금지: SFML, OpenGL (어디서도 쓰지 않는다).
  3b. GraphicsUI (<graphics-ui/...>) 는 통합 계층 uihost/ 와 apps/ · tests/ · bench/ · tools/ 만 (UI-R1, ADR-0174).
  4. Objective-C #import 는 .mm 에서만.

사용
  check_includes.py --root <저장소 루트>              위반 0건이면 종료 코드 0
  check_includes.py --root <픽스처> --expect N        정확히 N건이면 0 (린터 자체 시험)
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

SOURCE_SUFFIXES = {".hpp", ".h", ".cpp", ".cc", ".inl", ".ipp", ".mm"}
SKIP_DIRS = {"external", "build", "out", "docs", ".git", "fixtures", "cmake-build-debug", "cmake-build-release"}

ALL = {"foundation", "script", "ui", "theme", "core", "network", "platform", "render", "uihost", "editor", "ide", "appservices", "hub",
       "apps", "tests", "bench", "tools"}

# 모듈 → include 해도 되는 모듈 (docs/01-ARCHITECTURE.md 2장 의존 방향)
ALLOWED_MODULES = {
    "foundation": {"foundation"},
    "script": {"foundation", "script"},  # GenesyraScript — ECS 를 모른다 (ADR-0056 9)
    "ui": {"foundation", "ui"},  # GenesyraGameUI — core · render 를 모른다 (v0.7 M3-T1, ADR-0079)
    # 프로그램들이 같이 쓰는 모양 (APP-B-02, ADR-0249) — 디자인 토큰 (Foundation 만)
    "theme": {"foundation", "theme"},
    "core": {"foundation", "script", "ui", "core"},  # ui = 프로젝트 검사가 게임 UI 문서를 본다
    "network": {"foundation", "script", "core", "network"},
    "platform": {"foundation", "platform"},
    "render": {"foundation", "platform", "render"},
    # GraphicsUI 통합 계층 (UI-R1, ADR-0174) — 이벤트 · 키 타입 (platform/common) 만. GPU · ECS 를 모른다
    "uihost": {"foundation", "platform", "uihost"},
    # ui = Game UI Designer (ADR-0145), uihost = GraphicsUI Studio 화면 (editor/gui 만 — 하위 경로 규칙, ADR-0175)
    "editor": {"foundation", "script", "ui", "theme", "core", "platform", "render", "uihost", "editor"},
    # GenesyraIDE 라이브러리 (ADR-0217) — 하위 경로 규칙이 서비스 · 화면을 더 좁힌다
    "ide": {"foundation", "script", "theme", "core", "editor", "uihost", "platform", "ide"},
    # 프로그램들이 같이 쓰는 UI 없는 서비스 (APP-E-01, ADR-0246) — Core · 프로세스 띄우기 (platform/process) 만
    "appservices": {"foundation", "script", "core", "platform", "appservices"},
    # GenesyraHub 라이브러리 (ADR-0246) — 하위 경로 규칙이 서비스 · 화면을 더 좁힌다
    "hub": {"foundation", "script", "theme", "core", "editor", "ide", "uihost", "platform", "appservices", "hub"},
    "apps": ALL,
    "tests": ALL,
    "bench": ALL,
    "tools": ALL,
}

# 게임 런타임 (GenesyraClientRuntime — APP-B-01, ADR-0248): GenesyraClient · GenesyraStudio 가 같이 쓰는 apps/client 의 게임 쪽 파일.
# 제작 코드 (editor/ · Studio 화면) · 앱의 ImGui 패널 · Studio 쪽 파일을 모른다
CLIENT_RUNTIME = ("apps/client/AppStates", "apps/client/WorldControls", "apps/client/WorldStep", "apps/client/GameWorldFrame", "apps/client/WorldSession", "apps/client/NetworkSession", "apps/client/SessionFormat", "apps/client/DefaultInput",
                  "apps/client/PlayKeys", "apps/client/UserSettings", "apps/client/ReleaseFeed", "apps/client/ReplayViewer",
                  "apps/client/presentation/")
CLIENT_RUNTIME_ALLOWED = ("foundation/", "script/", "ui/", "core/", "network/", "platform/", "render/") + CLIENT_RUNTIME
# 게임 앱 층 (GenesyraClientGame — APP-B-02, ADR-0250): 런타임 위의 게임 화면. 런타임 · 앱 셸 · 테마 · 공통 서비스 · GraphicsUI 호스트
# (uihost — Player 화면 · 글자 재기, ADR-0288) 는 되고, 제작 코드 (editor/ · Studio 화면) · Studio 쪽 파일 · 앱의 다른 패널을 모른다.
# ImGui 는 없다 (UI-R7-01, ADR-0288)
CLIENT_GAME = ("apps/client/FrameRenderer", "apps/client/ClientRenderer", "apps/client/player/", "apps/client/ui/GameUiGraphics",
               "apps/client/ui/FontFallback", "apps/client/ui/KeysPanel", "apps/client/ui/GameUiFrame",
               "apps/client/ui/ActionPanel", "apps/client/GameApp",
               "apps/client/ClientOptions", "apps/client/GameLaunch", "apps/client/main")
CLIENT_GAME_ALLOWED = CLIENT_RUNTIME_ALLOWED + CLIENT_GAME + ("theme/", "apps/shell/", "appservices/", "uihost/")

# 모듈 안의 하위 경로가 더 좁게 include 할 수 있는 접두사 (가장 긴 접두사가 이긴다). 모듈 방향 검사 뒤에 본다.
#   editor/services — UI 를 모르는 Studio 서비스 (v0.8 ST-06-1, ADR-0089 3 · ADR-0108): 나머지 editor/ (툴 · 패널 — render · ImGui) 를
#   모른다. ui/ (게임 UI 문서 모델 · 배치 — Foundation 만) 는 된다 (v0.10 ST-06-4 — Game UI Designer 의 모델, ADR-0145)
SUBPATH_ALLOWED = [
    ("editor/services/", ("foundation/", "script/", "ui/", "core/", "editor/services/", "theme/DesignTokens")),  # ui = 순수 모델 · 배치 (ADR-0145)
    # editor/gui — GraphicsUI Studio 화면 (UI-R2-01, ADR-0175): 서비스 · 호스트 (uihost · platform/common 의 이벤트 타입) 만.
    # render 를 모른다 (예전 ImGui 패널 editor/ui 는 지웠다 — UI-R10-01, ADR-0287)
    ("editor/gui/", ("foundation/", "script/", "ui/", "core/", "editor/services/", "editor/gui/", "uihost/",
                     "platform/common/", "theme/DesignTokens")),
    # ide/services — UI 를 모르는 IDE 서비스 (ADR-0217): Editor Services 까지. ide/gui — 공용 컨트롤 (editor/gui) · uihost 위의 화면
    ("ide/services/", ("foundation/", "script/", "core/", "editor/services/", "ide/services/")),
    ("ide/gui/", ("foundation/", "script/", "core/", "editor/services/", "editor/gui/", "ide/", "uihost/", "platform/common/",
                  "theme/DesignTokens")),
    ("appservices/", ("foundation/", "script/", "core/", "platform/process/", "appservices/")),
    # hub/services — UI 를 모르는 Hub 서비스: Studio · IDE 의 최근 목록 읽기 (서비스) · 공통 서비스. hub/gui — 공용 컨트롤 · uihost 위의 화면
    ("hub/services/", ("foundation/", "script/", "core/", "editor/services/", "ide/services/", "appservices/", "platform/process/",
                       "hub/services/")),
    *[(prefix, CLIENT_RUNTIME_ALLOWED) for prefix in CLIENT_RUNTIME],
    *[(prefix, CLIENT_GAME_ALLOWED) for prefix in CLIENT_GAME],
    ("hub/gui/", ("foundation/", "script/", "core/", "editor/services/", "editor/gui/", "ide/services/", "appservices/", "hub/",
                  "uihost/", "platform/common/", "theme/DesignTokens")),
    # theme — 디자인 토큰은 Foundation 만 (엔진 · 제작 코드를 모른다 — ADR-0249)
    ("theme/", ("foundation/", "theme/DesignTokens")),
]

# 스크립트 언어 도구 (GenesyraScriptTools — APP-B-03, ADR-0268): 언어 서비스 · 색인 · 서식은 제작 프로그램 쪽. 게임 런타임 (Core · Network ·
# 게임 UI · 공통 서비스 · Server · Client 의 런타임 · 게임 층) 과 컴파일러 · VM (script/ 의 나머지) 은 include 하지 않는다
SCRIPT_TOOLS = "script/tools/"
SCRIPT_TOOLS_FORBIDDEN_IN = ("script/", "core/", "network/", "ui/", "appservices/", "apps/server/") + CLIENT_RUNTIME + CLIENT_GAME

# 그래픽 API · OS 창 · UI · 오디오 · 전송 헤더 (꺾쇠 include 기준, 소문자 비교)
PLATFORM_HEADERS = [
    r"d3d12", r"d3dx12", r"dxgi", r"d3dcompiler", r"dxcapi", r"pix3", r"vulkan/", r"vk_mem_alloc", r"volk\.h",
    r"metal/", r"quartzcore/", r"cocoa/", r"appkit/", r"foundation/foundation\.h",
    r"windows\.h", r"x11/", r"xcb/", r"wayland-", r"xkbcommon",
    r"miniaudio", r"^enet/", r"^nexoryta/",  # 앞에 붙여 둔다 — <nexoryta/enet/…> 가 enet 패턴에 걸리지 않게
    r"^dynamoryta/",  # Dynamoryta 물리 SDK — 원 충돌 계산 (CollisionSystem · ScriptHost · SimulationWorld) 만 (ADR-0296)
    r"^serivexa/",  # Serivexa 직렬화 SDK — 컴포넌트 바이너리 와이어 구현 (core/serialization) 만 (ADR-0294)
    r"^thesoryta/",  # Thesoryta 에셋 SDK — 에셋 DB 훑기 엔진 (core/asset) 만 (ADR-0296)
    r"^sonoryta/",  # Sonoryta 오디오 SDK — IAudioBackend 어댑터 (platform/audio) 만 (ADR-0295)
    r"^afferoryta/",  # Afferoryta 입력 SDK — 플랫폼 층 (platform/common 의 Key · Gamepad · InputSystem) 만 (ADR-0297)
    r"^kinetoryta/",  # Kinetoryta 애니메이션 SDK — 2D 스프라이트 애니메이션 (apps/client/presentation/Animation) 만 (ADR-0298)
    r"^cognoryta/",  # Cognoryta 의사결정 SDK — ai.behavior FSM 상태 수명 (core/systems/BehaviorSystem.cpp) 만 (ADR-0299)
    r"^navoryta/",  # Navoryta 내비게이션 SDK — 격자 A* 탐색 (core/path/Pathfinder.cpp) 만 (ADR-0300)
]
GLOBALLY_BANNED = [r"sfml/", r"gl/", r"opengl/", r"glad/", r"glfw"]
# ImGui (UI-R10-03, ADR-0289) — 라이브러리 · 렌더러 · 테마 · 앱 셸 층을 지웠다. 어디서도 include 하지 않는다 (<imgui.h> · "…/ImGuiLayer.hpp" …)
IMGUI_HEADER = re.compile(r"(^|/)imgui")
# GraphicsUI 공개 헤더 — 이 접두사 아래에서만 (편집기 화면 · 게임 UI 어댑터가 필요해지면 그 단계의 ADR 로 넓힌다)
GRAPHICS_UI_HEADER = re.compile(r"^graphics-ui/")
GRAPHICS_UI_ALLOWED = ("uihost/", "editor/gui/", "ide/gui/", "hub/gui/", "apps/", "tests/", "bench/", "tools/")

# (경로 접두사, 그 아래에서 허용되는 금지 헤더 패턴). 가장 긴 접두사가 이긴다.
# 접두사가 매칭되지 않으면 PLATFORM_HEADERS 전부 허용 (예: apps/, tests/).
RESTRICTED = [
    ("foundation/", set()),
    ("script/", set()),
    ("ui/", set()),
    ("core/", set()),
    ("core/serialization/", {r"^serivexa/"}),  # Serivexa 는 BinaryCodec (컴포넌트 바이너리 와이어) 안에서만 (ADR-0294)
    ("core/asset/", {r"^thesoryta/"}),  # Thesoryta 는 에셋 DB 훑기 (AssetDatabase.cpp) 안에서만 (ADR-0296)
    ("core/serialization/", {r"^serivexa/"}),
    # Dynamoryta 물리 SDK 는 원 충돌 계산을 부르는 세 .cpp 에서만 (ADR-0296)
    ("core/systems/CollisionSystem.cpp", {r"^dynamoryta/"}),
    ("core/script/ScriptHost.cpp", {r"^dynamoryta/"}),
    ("core/simulation/SimulationWorld.cpp", {r"^dynamoryta/"}),  # Serivexa 는 BinaryCodec (컴포넌트 바이너리 와이어) 안에서만 (ADR-0294)
    # Cognoryta 의사결정 SDK 는 ai.behavior FSM 을 돌리는 BehaviorSystem.cpp 에서만 (ADR-0299)
    ("core/systems/BehaviorSystem.cpp", {r"^cognoryta/"}),
    # Navoryta 내비게이션 SDK 는 격자 A* 를 돌리는 Pathfinder.cpp 에서만 (ADR-0300)
    ("core/path/Pathfinder.cpp", {r"^navoryta/"}),
    ("network/", set()),
    ("network/transport/", {r"^nexoryta/"}),  # Nexoryta 네트워크 SDK 는 전송 구현 안에서만 (ADR-0293). ENet 은 어디서도
    ("render/rhi/", set()),
    ("render/graphics_sdk/", set()),
    ("render/renderer/", set()),
    ("render/asset/", set()),
    ("render/shader/", set()),
    ("editor/", set()),
    ("editor/services/", set()),
    ("editor/gui/", set()),
    ("ide/", set()),
    ("appservices/", set()),
    ("hub/", set()),
    ("apps/ide/", set()),  # GenesyraIDE · GenesyraHub 의 main — 창 frame 은 GuiWindowHost (ADR-0285)
    ("apps/hub/", set()),
    ("platform/common/", {r"^afferoryta/"}),  # Afferoryta 입력 SDK 는 Key · Gamepad · InputSystem 안에서만 (ADR-0297)
    ("platform/audio/", {r"^sonoryta/"}),  # Sonoryta 오디오 SDK 는 IAudioBackend 어댑터 안에서만 (ADR-0295)
    ("uihost/", set()),
    ("theme/", set()),
    *[(prefix, set()) for prefix in CLIENT_RUNTIME],  # 게임 런타임 — 창 · 그래픽 API 헤더 없음 (ADR-0248)
    # Kinetoryta 애니메이션 SDK 는 스프라이트 애니메이션 (Animation.hpp · .cpp) 안에서만 (ADR-0298)
    ("apps/client/presentation/Animation", {r"^kinetoryta/"}),
    *[(prefix, set()) for prefix in CLIENT_GAME],  # 게임 앱 층 — 창 · 그래픽 API 헤더 없음 (ADR-0250 · 0288)
]

INCLUDE_RE = re.compile(r'^\s*#\s*(include|import)\s*([<"])([^>"]+)[>"]')


def restriction_for(rel: str):
    best = None
    for prefix, allowed in RESTRICTED:
        if rel.startswith(prefix) and (best is None or len(prefix) > len(best[0])):
            best = (prefix, allowed)
    return best


def subpath_rule_for(rel: str):
    best = None
    for prefix, allowed in SUBPATH_ALLOWED:
        if rel.startswith(prefix) and (best is None or len(prefix) > len(best[0])):
            best = (prefix, allowed)
    return best


def check_file(path: Path, rel: str) -> list[str]:
    problems: list[str] = []
    module = rel.split("/", 1)[0]
    allowed_modules = ALLOWED_MODULES.get(module)
    restriction = restriction_for(rel)

    try:
        text = path.read_text(encoding="utf-8")
    except UnicodeDecodeError:
        return [f"{rel}:1: encoding — UTF-8 이 아닙니다"]

    for lineno, line in enumerate(text.splitlines(), start=1):
        m = INCLUDE_RE.match(line)
        if not m:
            continue
        directive, delim, target = m.group(1), m.group(2), m.group(3)
        lower = target.lower()
        where = f"{rel}:{lineno}"

        if directive == "import" and path.suffix != ".mm":
            problems.append(f"{where}: objc-import — #import 는 .mm 에서만 허용 ({target})")

        if any(re.search(p, lower) for p in GLOBALLY_BANNED):
            problems.append(f"{where}: banned-global — SFML/OpenGL 은 사용하지 않습니다 ({target})")
            continue
        if IMGUI_HEADER.search(lower):
            problems.append(f"{where}: imgui — ImGui 는 지웠다, GraphicsUI 를 쓴다 (ADR-0289) ({target})")
            continue

        if GRAPHICS_UI_HEADER.search(lower) and not rel.startswith(GRAPHICS_UI_ALLOWED):
            problems.append(f"{where}: graphics-ui — GraphicsUI 는 {' · '.join(GRAPHICS_UI_ALLOWED)} 만 include 한다 ({target})")
            continue

        # 모듈 방향: "module/..." 형식의 프로젝트 include
        head = target.split("/", 1)[0]
        if delim == '"' and head in ALL and allowed_modules is not None and head not in allowed_modules:
            problems.append(f"{where}: module-direction — '{module}' 는 '{head}' 를 include 할 수 없습니다 ({target})")
            continue
        if (delim == '"' and target.startswith(SCRIPT_TOOLS) and rel.startswith(SCRIPT_TOOLS_FORBIDDEN_IN)
                and not rel.startswith(SCRIPT_TOOLS)):
            problems.append(f"{where}: script-tools — 게임 런타임 · 컴파일러 · VM 은 언어 도구 ({SCRIPT_TOOLS}) 를 모른다 ({target})")
            continue
        sub_rule = subpath_rule_for(rel)
        if delim == '"' and head in ALL and sub_rule is not None and not target.startswith(sub_rule[1]):
            problems.append(f"{where}: subpath-direction — '{sub_rule[0]}' 는 {' · '.join(sub_rule[1])} 만 include 한다 ({target})")
            continue

        # 금지 헤더
        if restriction is not None:
            prefix, allowed = restriction
            for p in PLATFORM_HEADERS:
                if re.search(p, lower) and p not in allowed:
                    # 프로젝트 자신의 "foundation/..." 경로가 Apple 의 <Foundation/Foundation.h> 패턴에 걸리지 않게
                    if delim == '"' and head in ALL:
                        break
                    problems.append(f"{where}: banned-header — '{prefix}' 아래에서 금지된 헤더 ({target})")
                    break
    return problems


def main() -> int:
    # Windows 콘솔·CTest 의 기본 인코딩(cp949 등)은 메시지의 '—' 같은 문자를 못 쓴다 → UnicodeEncodeError 로 죽는다.
    # 실행 옵션(-X utf8)에 기대지 않고 출력 인코딩을 직접 UTF-8 로 고정한다.
    for stream in (sys.stdout, sys.stderr):
        if hasattr(stream, "reconfigure"):
            stream.reconfigure(encoding="utf-8", errors="replace")
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--root", required=True, type=Path)
    ap.add_argument("--expect", type=int, default=None, help="정확히 이 수의 위반을 기대 (자체 시험용)")
    args = ap.parse_args()

    root: Path = args.root.resolve()
    if not root.is_dir():
        print(f"root 가 폴더가 아닙니다: {root}", file=sys.stderr)
        return 2

    problems: list[str] = []
    scanned = 0
    for path in sorted(root.rglob("*")):  # 정렬: 출력 순서를 플랫폼 독립으로
        if not path.is_file() or path.suffix not in SOURCE_SUFFIXES:
            continue
        rel_parts = path.relative_to(root).parts
        if any(part in SKIP_DIRS for part in rel_parts[:-1]):
            continue
        rel = "/".join(rel_parts)
        if rel_parts[0] not in ALL:
            continue
        scanned += 1
        problems.extend(check_file(path, rel))

    for p in problems:
        print(p)
    print(f"check_includes: {scanned} files, {len(problems)} violation(s)")

    if args.expect is not None:
        if len(problems) != args.expect:
            print(f"selftest FAILED: expected {args.expect}, found {len(problems)}", file=sys.stderr)
            return 1
        return 0
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
