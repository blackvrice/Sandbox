# ADR-0268. 스크립트 언어 도구를 SandboxScriptTools 로 — 게임 런타임은 컴파일러 · VM 만

- 상태: **Accepted** · 날짜: 2026-12-07
- 관련: [ADR-0056](0056-sandboxscript-language-subset-own-compiler-no-gc.md) (SandboxScript 모듈), [ADR-0248](0248-client-runtime-library.md) (게임 런타임 라이브러리),
  [MODULE_DEPENDENCIES](../platform-apps/MODULE_DEPENDENCIES.md) D4 (APP-B-03)

## 맥락

SandboxScript 한 라이브러리에 컴파일러 (lang) · 검증기 · VM · Host API 표와 **편집기 쪽 언어 도구** — 언어 서비스 (완성 · hover · 이름 바꾸기 · 빠른
고침) · 작업 공간 색인 · 내장 멤버 표 · 프로그램 캐시 · 서식 — 가 같이 있었다. 게임 런타임 (Server · Client) 은 패키지의 .ts 원본을 열 때 컴파일하므로
컴파일러 · VM 은 필요하지만, 언어 도구는 Studio · IDE · CLI 만 쓴다. 이 경계를 강제하는 것이 없어 런타임 쪽 코드가 언어 도구를 include 해도 막히지 않았다.

측정 (Windows · MSVC Release, game-only 구성 `build/game-only` — 나누기 전과 뒤):

| 실행 파일 | 바이트 (전 = 뒤) |
|-----------|------------------|
| SandboxServer.exe | 3,656,192 |
| SandboxClient.exe | 5,772,288 |
| sandbox.exe | 3,881,472 |
| sbx.exe | 3,800,576 |

- 언어 도구의 오브젝트는 SandboxScript 오브젝트 23.3 MB 중 약 3.8 MB (Debug — 측정값). 나눈 뒤 SandboxScript.lib 22,271,808 · SandboxScriptTools.lib
  4,596,074 바이트 (Debug).
- 정적 라이브러리는 참조되지 않는 오브젝트를 링크하지 않으므로 실행 파일 크기는 변하지 않는다 — 런타임 실행 파일은 이미 언어 도구 코드를 싣지 않았다.
  Server · Client 의 링크 줄에는 ScriptTools 가 없다. sbx · sandbox 는 EditorServices 를 통해 링크하지만 그 코드를 부르지 않아 바이너리에 없다.

그래서 나누는 값은 크기가 아니라 **경계를 검사로 강제하는 것** 이다.

## 결정

1. `script/lang/` 의 LanguageService · LanguageIndex · MemberCatalog · ProgramCache · Formatter (.hpp · .cpp) 를 `script/tools/` 로 옮기고 새 정적 라이브러리
   **SandboxScriptTools** (PUBLIC SandboxScript) 로 만든다. SandboxScript 는 컴파일러 · 검증기 · VM · Host API · d.ts 생성만.
2. 쓰는 곳: SandboxEditorServices 가 PUBLIC 으로 링크한다 (ScriptAssist) — Studio · IDE · Hub 서비스 · CLI 는 그 위로 받는다.
3. 링크 금지 (configure 가 막는다 — `sbx_forbid_link`): SandboxCore · SandboxNetwork · SandboxServer · SandboxClientRuntime · SandboxClientGame ·
   SandboxClient · sbx_sim_check · sbx_net_probe.
4. include 금지 (tools/check_includes.py `script-tools`): `script/` (도구 자신 빼고) · `core/` · `network/` · `ui/` · `appservices/` · `apps/server/` ·
   게임 런타임 (CLIENT_RUNTIME) · 게임 앱 층 (CLIENT_GAME). 픽스처 둘 (script/vm/BadTools · core/BadScriptTools) — selftest 기대 30 건.

## 결과

- 얻는 것: 런타임이 언어 도구에 닿으면 구성 · 린트가 실패한다. 스크립트 모듈의 "실행" 과 "편집 도움" 이 따로 보인다.
- 비용: include 경로가 `script/lang/…` → `script/tools/…` 로 바뀌었다 (저장소 안 13 파일). 실행 파일 크기 · 동작은 같다.
- 남은 것: Client / Server 패키지 분리 (APP-C-04) 는 이 경계 위에서 따로.
