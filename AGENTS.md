# AGENTS.md

이 저장소에서 일하는 모든 AI 에이전트(및 사람)가 따르는 규칙입니다.
`docs/`가 설계·규칙·절차의 단일 진실원입니다. 이 파일은 그 문서들로 가는 입구와 작업 절차입니다.

---

## 1. 작업 전에 읽을 것

```text
항상            docs/README.md (문서 지도) → docs/overview/CURRENT_STATUS.md (현황) → docs/18-PLATFORM.md 0장 (지금 버전 · 다음 태스크 "v0.N Mk-Tn")
                지금 버전의 작업 체크리스트는 docs/roadmap/versions/v0.N.md
                (Phase 0~15 = v0.1 의 이력 · 남은 실기 검증은 docs/16-ROADMAP.md)
코드를 쓰기 전  docs/12-CODING-STANDARDS.md (리뷰 체크리스트 포함)
Simulation 코드 docs/04-DETERMINISM.md  ★ 다른 모든 문서보다 우선한다
스크립트 코드   docs/19-SANDBOXSCRIPT.md (언어 · 컴파일러 · VM · Host API) — 시뮬레이션에 닿으면 04 도
경계를 넘는 변경 docs/01-ARCHITECTURE.md 의 의존성 규칙
```

## 2. 작업 절차 (모든 작업에 적용)

```text
1. 현재 구조 확인      실제 저장소를 조사한다. 존재하지 않는 클래스·파일을 추측해서 고치지 않는다.
2. 문제 분석
3. Architecture 결정  문서와 충돌하면 문서를 먼저 고치거나 ADR 을 추가한다.
4. 변경 파일 목록 작성
5. 구현               컴파일 가능한 작은 단위로. 대규모 Rewrite 를 한 번에 하지 않는다.
6. Compile
7. Test               ctest --preset <preset>
8. Runtime Verification  실행 파일을 실제로 돌려 본다 (Server 는 --ticks N --exit 로 헤드리스 확인)
9. Benchmark          성능에 영향이 있는 변경이면 sbx_bench 결과를 남긴다
10. Documentation Update  같은 커밋에서
11. Commit & Push      5장. 파일을 고친 작업은 커밋하고 push 해야 끝난다
```

## 3. 빌드 툴체인

- Windows는 **MSVC**(Visual Studio Build Tools) 또는 clang-cl을 씁니다. MinGW는 지원하지 않습니다. 근거: [ADR-0009](docs/adr/0009-msvc-toolchain.md)
- 반드시 `CMakePresets.json`의 프리셋으로 구성·빌드합니다. 컴파일러 경로를 하드코딩하지 않습니다.
- 빌드나 실행이 실패하면, 이번 변경이 만든 문제를 고친 뒤에 커밋합니다.
- 자동으로 실행할 수 없으면, 시도한 정확한 명령과 막힌 이유를 최종 응답에 적습니다.

## 4. 경계 규칙 (위반하면 리뷰에서 막힘)

```text
- foundation/ script/ core/ network/ 는 그래픽 API·OS 창·ImGui·오디오 헤더를 include 하지 않는다.
- script/ (GenesyraScript) 는 core/ 이상을 모른다 — Foundation 만. (ADR-0056)
  그 제작 도구 script/tools/ (GenesyraScriptTools — 언어 서비스 · 서식) 는 편집기 · IDE · CLI 만 — script/ 나머지 · core/ · network/ · ui/ ·
  appservices/ · 서버 · 게임 런타임은 include · 링크하지 않는다. (ADR-0268)
- ui/ (GenesyraGameUI — 게임 UI) 도 Foundation 만 — core · render · ImGui 를 모른다. (ADR-0079 · 0101)
- editor/services/ (GenesyraEditorServices — Studio 서비스) 는 Foundation · Script · ui (게임 UI 모델 — ADR-0145) · Core 만 — render · platform · ImGui ·
  나머지 editor/ 를 모른다. (ADR-0089 · 0108)
- GraphicsUI (<graphics-ui/…> · GenesyraUiHost · GraphicsUI::Core) 는 uihost/ · editor/gui/ · apps/ · tests/ · bench/ · tools/ 만. uihost/ 는
  Foundation · Platform (common) · GraphicsUI Core 만 — Render · ImGui · Core (ECS) 를 모른다. editor/gui/ (Studio 의 GraphicsUI 화면) 는
  Editor Services · uihost 만 — ImGui · Render · 나머지 editor/ 를 모른다. Server 는 링크하지 않는다. (ADR-0174 · 0175)
- ide/services/ (GenesyraIdeServices) 는 Foundation · Script · Core · Editor Services 만 — GraphicsUI · platform · render · ImGui 를 모른다.
  ide/gui/ (GenesyraIdeGui) 는 그 위 + 공용 컨트롤 (editor/gui — GenesyraGuiKit) · uihost 만 — Studio 화면 · ImGui · Render 를 모른다.
  GenesyraIDE 는 GenesyraNetwork · GenesyraEditor · GenesyraStudioGui 를 링크하지 않는다. (ADR-0217)
- appservices/ (GenesyraAppServices — 프로그램들이 같이 쓰는 UI 없는 서비스) 는 Foundation · Script · Core · platform/process 만.
  hub/services/ (GenesyraHubServices) 는 그 위 + Editor Services · IDE 서비스 (다른 프로그램의 설정 — 읽기만) 만 — GraphicsUI · 창 · render ·
  ImGui 를 모른다. hub/gui/ (GenesyraHubGui) 는 그 위 + 공용 컨트롤 (editor/gui) · uihost 만. GenesyraHub 는 GenesyraNetwork · GenesyraEditor ·
  GenesyraStudioGui · GenesyraIdeGui · GenesyraStudioApp · GenesyraClientGame 을 링크하지 않는다 — 다른 프로그램은 따로 띄운다. (ADR-0246)
- theme/ (디자인 토큰 GenesyraDesignTokens — Foundation 만) 는 엔진 · 제작 코드를 모른다. 프로그램들이 같이 쓴다 —
  editor/services/StudioTokens.hpp 는 옛 이름 별칭. (ADR-0249)
- ImGui 는 없다 — 라이브러리 · 렌더러 · 테마 · 앱 셸 층을 지웠다. 어디서도 ImGui 헤더를 include 하지 않는다. UI = GraphicsUI. (ADR-0289)
- 게임 런타임 GenesyraClientRuntime (apps/client 의 세션 · presentation/ · 입력 · 설정 — check_includes 의 CLIENT_RUNTIME) 은 엔진 모듈만 —
  editor/ · Studio · IDE 화면 · 앱 패널 · ImGui 를 모르고 Editor · EditorServices · StudioGui · IdeGui · AppShell · ClientApp 을 링크하지 않는다. (ADR-0248)
  그 위 게임 앱 층 GenesyraClientGame (Player 화면 · 게임 UI 그리기 · 키 창 · 렌더러 — CLIENT_GAME) 은 앱 셸 · theme · uihost 는 되고 제작 코드 ·
  Studio 쪽 앱 파일은 모른다. (ADR-0250 · 0288)
  (d3d12.h dxgi.h vulkan.h Metal.h Cocoa.h windows.h X11/* — imgui* 는 어디서도)  → tools/check_includes.py 가 검사
- GenesyraServer 는 GenesyraPlatform / GenesyraRender / GenesyraEditor 를 링크하지 않는다.  → CMake 가 검사
- GenesyraRender 는 GenesyraCore(ECS)를 모른다. ECS → RenderWorld 변환은 GenesyraClient/presentation 에.
- Component 에 GPU/OS native 핸들이나 포인터를 넣지 않는다. Handle 을 쓴다.
- Simulation 은 입력 장치·벽시계·스레드 완료 순서를 보지 않는다.
```

## 5. 커밋 · Push 규칙

**파일을 수정한 작업은 Git 커밋과 push 까지 마쳐야 완료입니다.** 수정만 하고 끝내지 않습니다.

```text
1. 빌드 · 테스트 통과 (2장 6~8). 실패하면 이번 변경이 만든 문제를 고친 뒤에 커밋한다
2. git status · git diff 로 범위 확인
3. 이번 작업의 파일만 git add <경로> 로 올린다 (git add -A · git add . 금지)
4. git commit — 작업 단위(로드맵 항목 · 버그 수정 · 문서 갱신)마다 하나. 다른 항목을 한 커밋에 섞지 않는다.
   커밋마다 빌드 · 테스트가 통과해야 한다
5. git push origin <현재 브랜치>
6. 최종 응답에 커밋 해시 · 제목과 push 결과를 적는다
```

- 사용자가 만든 변경이나 이번 작업과 무관한 변경은 커밋에 넣지 않고, 남겨 둔 파일을 최종 응답에 적습니다.
- push 가 거절되면(원격이 앞섬) `git pull --rebase` 후 다시 빌드 · 테스트하고 push 합니다. `--force` · `--force-with-lease` 로
  밀어붙이지 않습니다. 충돌 · 인증 실패로 끝내지 못하면 멈추고 상황과 남은 명령을 보고합니다.
- 히스토리를 고치는 명령(`git reset --hard`, `git rebase -i`, 이미 push 한 커밋의 amend)은 사용자가 요청할 때만 씁니다.
- 저장소에서 git 을 직접 실행할 수 없는 환경(원격 세션이 `.git` 에 쓰지 못하는 경우 등)이면, 같은 규칙으로 만든 커밋을
  `git bundle` 로 저장소 루트에 두고(`*.bundle` 은 .gitignore) 가져오기 · push 명령을 최종 응답에 적습니다:
  `git fetch .\<이름>.bundle <브랜치>` → `git reset FETCH_HEAD` (작업 파일은 그대로, 브랜치 · 인덱스만 이동) → `git push`.
- **리팩터링 커밋은 골든 WorldHash가 같아야 합니다.** 시뮬레이션 동작을 의도적으로 바꾼 커밋은
  `kSimVersion`을 올리고 골든 해시를 갱신하며, 커밋 메시지에 이유를 적습니다. ([13-TESTING](docs/13-TESTING.md))
- 커밋 메시지: `<영역>: <요약>` (예: `ecs: add sparse set component pool`). 영역 = 최상위 디렉터리 또는 문서명.

## 6. 문서 규칙

- 구조를 바꾸면 **같은 커밋에서** 문서를 고칩니다.
- 결정을 내리거나 뒤집으면 `docs/adr/`에 **새 ADR을 추가**합니다. 기존 ADR은 수정하지 않고 `Superseded` 처리만 합니다.
- 모듈·폴더·진입점·타깃을 추가/이동/삭제하면 [17-SOURCE-MAP](docs/17-SOURCE-MAP.md)을 갱신합니다.
- `content/` 데이터의 모양을 바꾸면 [11-CONTENT-SCHEMA](docs/11-CONTENT-SCHEMA.md)를 갱신합니다.
- 와이어 포맷·세이브 포맷을 바꾸면 [08-NETWORK](docs/08-NETWORK.md) / [09-SERIALIZATION](docs/09-SERIALIZATION.md)과 버전 번호를 갱신합니다.
- 태스크의 상태 · 목표 버전은 [roadmap/task-registry](docs/roadmap/task-registry.md) 에서만 고칩니다. 고친 뒤 `python tools/gen_roadmap.py --root .`
  로 보는 문서 (MASTER_ROADMAP · versions/ · CURRENT_STATUS 의 생성 구간) 를 다시 만듭니다 — 생성 구간을 손으로 고치지 않습니다.
  끝낸 세부 칸은 그 버전 문서의 세부 체크리스트에 `[x]`. 절차 전체는 [문서 가이드](docs/development/DOCUMENTATION_GUIDE.md).
- 작업 단위마다 `DEVELOPMENT_LOG.md`에 "무엇을, 왜, 어떻게 검증했나, 남은 일"을 남깁니다.
- 문서에 수치를 쓸 때는 출처(측정값/추정/데이터 파일)를 함께 적습니다.
- 구현되지 않은 것은 `[계획]`으로 표시합니다.

## 7. 주석 규칙

- 자명하지 않은 로직, 복잡한 조건, 좌표 변환, 동기화, 결정론 관련 가정, 백엔드별 차이에는 짧은 주석을 답니다.
- 자명한 getter/setter, 이름으로 의도가 드러나는 코드에는 주석을 달지 않습니다.
- 사용자나 다른 도구가 만든 기존 변경을 요청 없이 되돌리지 않습니다.
