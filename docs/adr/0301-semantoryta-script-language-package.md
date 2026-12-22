# ADR-0301. 스크립트 언어 (컴파일러 · 검증기 · VM) 를 Semantoryta 바이너리 패키지로 — 이 저장소에는 게임 API 표만

- 상태: **Accepted** · 날짜: 2026-12-15 (번호 0300 → 0301 — 같은 번호의 Navoryta ADR 이 먼저 master 에 들어갔다 · 2026-12-22)
- 관련: [ADR-0056](0056-sandboxscript-language-subset-own-compiler-no-gc.md) (스크립트 언어 · VM), [ADR-0057](0057-host-api-single-definition-cpp-table-sdk-generated.md) (Host API 단일 표),
  [ADR-0292](0292-axiontela-foundation-package.md) (Axiontela), [ADR-0298](0298-kinetoryta-sprite-animation-package.md) (같은 방식: 고정 판 · SHA-256 · Axiontela 판 맞춤),
  문서 [15-BUILD](../15-BUILD.md) 5.11

## 맥락

`script/{lang,vm,api,sdk}` (낱말 · 문법 · 검사기 · 코드 생성 · 바이트코드 · 검증기 · 인터프리터 · 디버그 · d.ts 생성기) 는 게임을 모르는 언어
런타임이라 다중 언어 스크립팅 SDK [Semantoryta](https://github.com/blackvrice/Semantoryta) 로 옮겼다. Semantoryta 는 이 언어를 소유하고
(`Semantoryta::SandboxScriptLanguage`, 헤더 `<semantoryta/sbs/…>`, 네임스페이스 `semantoryta::sbs`), **어떤 호스트 함수 · 콜백 · 엔진
컴포넌트가 있는지 (표 데이터)** 는 호스트가 `semantoryta::sbs::api::ApiProfile` 로 준다. 옮긴 코드는 이 저장소 90ca8a15 의 것과 같고, Semantoryta
쪽에서 더한 것은 표 분리 · 멈춤 (`Trap::Interrupted`, 1024 명령마다 원자 변수 확인) · 디버그 패치 되돌리기다 (그 저장소의
`backends/sandbox_ts/PROVENANCE.md`).

## 결정

1. **Semantoryta 가 언어의 유일한 구현이다.** `script/lang` · `script/vm` · `script/api` · `script/sdk` 를 지운다.
2. **게임 API 표는 이 저장소에 남는다** — `script/profile/GenesyraApiProfile.cpp` (옛 `kHostFunctions` · `kOpaqueTypes` · `kCallbacks` ·
   `kEngineComponents` 의 데이터 그대로). 정적 초기화로 `setApiProfile` 에 한 번 등록한다 (첫 컴파일 전). `GenesyraScriptProfile` 을
   `$<LINK_LIBRARY:WHOLE_ARCHIVE,…>` 로 링크해 링커가 버리지 않게 한다. 다른 프로필이 이미 쓰였으면 시작을 멈춘다 (`abort`).
3. **옛 이름 그대로**: `script/GenesyraScript.hpp` 의 `namespace sbx::script { using namespace ::semantoryta::sbs; }` 로 `sbx::script::{lang,vm,api,sdk,bc}`
   를 쓰는 코드 (core/script · script/tools · 시험 · bench · 도구) 는 include 경로만 바뀐다 (`"script/vm/…"` → `<semantoryta/sbs/vm/…>`).
   그래서 이 저장소에서 `sbx::script::{lang,vm,api,sdk,bc,utf8}` 네임스페이스를 새로 열지 않는다 (열면 Semantoryta 쪽 이름을 가린다).
4. `GenesyraScript` 는 INTERFACE 타깃 (Foundation + `Semantoryta::SandboxScriptLanguage` + 프로필 + `sbx_simulation_flags`) — 링크하는 쪽 ·
   경계 규칙 (sbx_forbid_link) 은 그대로. `script/tools` (언어 서비스 · 색인 · 서식 · ProgramCache) 는 이 저장소에 남는다 (GenesyraScriptTools).
5. **기본 PACKAGE** — `semantoryta.lock.json` (Semantoryta 판 EXACT · 플랫폼 URL · SHA-256, 그리고 `sdks.Axiontela` = `axiontela.lock.json`),
   `cmake/SemantorytaDependency.cmake` (패키지 `lib/cmake/Semantoryta/consumer/` 의 사본), SYSTEM · SOURCE 는 `SBX_SEMANTORYTA_MODE`.
   Semantoryta 패키지의 언어 라이브러리는 같은 부동소수 규칙 (`/fp:precise` · `-ffp-contract=off`) 으로 빌드된다.
6. 컴파일러 소스의 `"Sxxx"` 리터럴과 고치는 법 표를 견주는 시험은 소스가 있는 Semantoryta 로 옮겼다 (`test_diagnostic_help` 의 그 부분).

## 결과

- 스크립트 결과 (진단 · 바이트코드 · 실행 · 지문 · d.ts) 는 바뀌지 않는다 — `unit_script` 통과, 전체 ctest 의 실패 목록이 master 와 같다,
  ScriptBench 의 연료 · 트랩 수가 모든 시나리오에서 같다 (DEVELOPMENT_LOG 2026-12-15).
- **배포**: [Semantoryta v0.1.0](https://github.com/blackvrice/Semantoryta/releases/tag/v0.1.0) (공개 · 2026-12-22 — 커밋 10511ae 에서 만든,
  이 브랜치를 시험한 바로 그 패키지 · SHA-256 da7db2a2…). 잠금 파일은 그 릴리스 URL 이다.
- 라이선스: Semantoryta 는 이 저장소의 언어 코드를 싣는다 — 저장소 주인의 요청으로 Semantoryta (MIT) 와 함께 공개했다 (2026-12-22).
- 언어의 버그 · 기능은 Semantoryta 에서 고치고 새 판을 낸 뒤 잠금 파일을 올린다. 표 (호스트 함수 · 콜백 · 컴포넌트) 는 이 저장소에서 고친다.
- **Linux · macOS**: Semantoryta 의 그 플랫폼 패키지가 없다 — SOURCE 모드 (그 플랫폼 빌드는 검증하지 않았다).
- 대안: (가) `sbx::script::` → `semantoryta::sbs::` 일괄 치환 — 27 곳 밖의 정규화되지 않은 `script::` 이름이 많아 바꾼 줄이 늘고, 얻는 것이 없다.
  (나) 프로필을 시작 코드에서 명시적으로 등록 — 실행 파일 · 시험 · 도구 진입점이 여럿이라 빠뜨리기 쉽다.
- 재검토: Semantoryta 0.1.0 릴리스 때 (잠금 파일), 또는 Semantoryta 가 Linux · macOS 패키지를 낼 때.
