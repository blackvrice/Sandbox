# Genesyra 문서

이 폴더는 프로젝트의 **단일 진실원(single source of truth)** 입니다.
코드와 문서가 어긋나면 둘 중 하나가 버그입니다 — 어느 쪽인지 판단해서 같은 커밋에서 고칩니다.

마지막 전면 정리: 2026-11-12 (현황 대시보드 · 기능 매트릭스 · 전체 로드맵 · 버전별 체크리스트를 더하고 낡은 현황 줄을 고침 —
[감사 기록](audit/DOCS-AUDIT-2026-11-12.md))

---

## 0. 지금 어디인가

숫자와 상태는 여기 적지 않습니다 — 한곳에서만 관리합니다.

| 알고 싶은 것 | 문서 |
|---|---|
| 지금 버전 · 진행률 · 막힌 것 | **[overview/CURRENT_STATUS](overview/CURRENT_STATUS.md)** (현황 대시보드) |
| 무엇이 실제로 되나 | [overview/FEATURE_MATRIX](overview/FEATURE_MATRIX.md) (기능 매트릭스) |
| 전체 버전 계획 · 버전별 작업 | [roadmap/MASTER_ROADMAP](roadmap/MASTER_ROADMAP.md) → [roadmap/versions/](roadmap/versions/) (버전별 체크리스트) |
| 지금 태스크 · 다음 태스크 | [roadmap/README](roadmap/README.md) 1장 · [18-PLATFORM](18-PLATFORM.md) 0장 |
| 작업 이력 · 결정 이유 | [DEVELOPMENT_LOG](../DEVELOPMENT_LOG.md) (위가 최신) · [adr/README](adr/README.md) |

읽는 순서: `README → 현황 대시보드 → 전체 로드맵 → 버전별 체크리스트 → 기능별 설계 (아래 문서 맵)`.

## 1. 문서 맵

| #  | 문서                                          | 언제 읽나                                                                  | 성격          |
|----|-----------------------------------------------|----------------------------------------------------------------------------|---------------|
| —  | [현황 대시보드](overview/CURRENT_STATUS.md)   | **가장 먼저.** 지금 버전 · 모듈별 상태 · 막힌 것 · 다음 할 일              | 보는 문서     |
| —  | [기능 매트릭스](overview/FEATURE_MATRIX.md)   | 기능마다 쓸 수 있나 · 어느 버전인가 · 근거                                 | 보는 문서     |
| —  | [모듈 안내](overview/MODULES.md)              | 모듈마다 역할 · 상태 · 제약 · 어느 규범 문서를 읽나 (그림 포함)            | 보는 문서     |
| —  | [전체 로드맵](roadmap/MASTER_ROADMAP.md) · [버전별 체크리스트](roadmap/versions/) | 버전 표 · 진행률 · 태스크 체크리스트 · 미완료 작업 (등록부에서 생성) | 보는 문서 (생성) |
| —  | [문서 가이드](development/DOCUMENTATION_GUIDE.md) | 문서를 쓰거나 고치기 전 — 정본 · 상태 표시 · 갱신 절차                  | 규범          |
| 00 | [개요](00-OVERVIEW.md)                        | 처음 합류했을 때. 무엇을 왜 만드나, 범위, 용어집                           | 규범          |
| 01 | [아키텍처](01-ARCHITECTURE.md)                | 타깃 · 레이어 · 스레드 · 데이터 흐름. 경계를 넘는 변경 전                  | 규범          |
| 02 | [ECS](02-ECS.md)                              | EntityId, Registry, View, ECB, 리플렉션, 변경 추적, 스크립트 동적 컴포넌트 | 규범          |
| 03 | [시뮬레이션](03-SIMULATION.md)                | 틱 파이프라인 (17b · 17c · 16b · 17d 포함), SimCommand, Behavior, Rule     | 규범          |
| 04 | [결정론](04-DETERMINISM.md)                   | **시뮬레이션 코드를 건드리는 모든 경우** (스크립트 VM 포함)                | 규범 · 최우선 |
| 05 | [월드](05-WORLD.md)                           | Chunk, Terrain, Spatial Index                                              | 규범          |
| 06 | [렌더링](06-RENDERING.md)                     | RHI, DX12 / Vulkan / Metal, 셰이더, 에셋, 프레임                           | 규범          |
| 07 | [플랫폼](07-PLATFORM.md)                      | 창, 입력, 오디오, 네이티브 핸들                                            | 규범          |
| 08 | [네트워크](08-NETWORK.md)                     | Transport, 프로토콜 (지금 15), 복제, Interest, 역할                        | 규범          |
| 09 | [직렬화](09-SERIALIZATION.md)                 | 세이브, 리플레이, 게임 패키지, 비트스트림, 버전 · 마이그레이션             | 규범          |
| 10 | [에디터](10-EDITOR.md)                        | 패널, 툴, 편집 명령, Undo, 권한, 콘텐츠 · 트리거 · 스크립트 편집           | 규범          |
| 11 | [콘텐츠 스키마](11-CONTENT-SCHEMA.md)         | Prefab · Rule · Behavior · GameMode · PlayerAction · Trigger · scripts/    | 규범          |
| 12 | [코딩 규칙](12-CODING-STANDARDS.md)           | 코드를 쓰기 전 한 번, 리뷰할 때마다                                        | 규범          |
| 13 | [테스트](13-TESTING.md)                       | 변경을 검증할 때. 등록된 시험 · 골든 해시 절차 · 자동 플레이               | 규범          |
| 14 | [성능](14-PERFORMANCE.md)                     | 예산, 벤치 시나리오, 측정 기록                                             | 규범          |
| 15 | [빌드](15-BUILD.md)                           | 툴체인, 프리셋, 의존성, CI, 실행 옵션 (서버 · 클라이언트 · sbx)            | 참조          |
| 16 | [로드맵 (v0.1 Phase)](16-ROADMAP.md)          | Phase 0~15 이력 · 완료 기준 · 남은 실기 검증, 위험 표                      | 이력 · 계획   |
| 17 | [소스 지도](17-SOURCE-MAP.md)                 | "이 코드가 어디 있지?"                                                     | 참조          |
| 18 | [플랫폼 계획](18-PLATFORM.md)                 | **지금 상태 · 다음 태스크**, v0.1~v1.0 버전 · 마일스톤, 게임 프로젝트 계약 | 계획 · 규범   |
| 19 | [GenesyraScript](19-SANDBOXSCRIPT.md)          | 스크립트 언어 · 컴파일러 · VM · Host API · 컴포넌트 · 시스템 (v0.3)        | 규범          |
| 20 | [Creator Alpha (v0.5)](20-CREATOR-ALPHA.md)   | v0.5 요구 · 게임 UI · 게임플레이 API · 리플레이 뷰어 · 다국어 · 계획 · 완료 기준 | 계획 · 규범   |
| 21 | [플랫폼 기능 분석](21-PLATFORM-FEATURES.md)   | 구현 상태 (Gap) · 신규 기능 12 종 · v0.5~v1.0 배치                          | 분석          |
| 22 | [Runtime v2](22-RUNTIME-V2.md)                | 실행 도메인 · 스레드 소유권 · 콜백 · Context · 물리 단계 · 예측 · NetworkModule · 외부 엔진 비교 | 설계 · 계획   |
| 23 | [통합 로드맵 v0.5~v1.0](23-ROADMAP.md)        | 태스크 카드 (14 칸) 상세 · 이력 — 목표 버전 · 상태는 roadmap/ 가 정본       | 계획          |
| 24 | [보안 · 안정성 출시 기준](24-SECURITY-GATES.md) | 위협 · 대응 · 검증 · 버전 · 릴리스 차단                                     | 계획 · 규범   |
| 25 | [Studio 아키텍처](25-STUDIO-ARCHITECTURE.md)  | Studio Shell · Creator Tools · Editor Services · 화면 10 · 데이터 경계     | 설계 · 계획   |
| 26 | [에셋 파이프라인](26-ASSET-PIPELINE.md)       | 안정 에셋 id (.meta) · 가져오기 · 캐시 · 패키지 · 데이터 수명주기           | 설계 · 계획   |
| 27 | [스크립트 IDE](27-SCRIPT-IDE.md)              | 언어 서비스 · 자동 완성 · 재생 디버거 · LSP                                 | 설계 · 계획   |
| 28 | [제작자 흐름 기준](28-CREATOR-UX-GATES.md)    | 알파 G1 ~ G9 (CLI 없이) · 사용성 시험 계획 · 양식                           | 계획 · 규범   |
| 29 | [Studio UI](29-STUDIO-UI.md)                  | 셸 · 워크스페이스 · 디자인 시스템 · 배치 프리셋 · 감사 · 벤치마킹 (v0.8 UI) | 설계 · 현행   |
| —  | [감사 (audit/)](audit/SANDBOX-GAP-MATRIX.md)  | 벤치마크 · Gap Matrix · 구조 위험 · 알파 준비 · 검증 결과 (2026-11-03), [문서 체계 감사](audit/DOCS-AUDIT-2026-11-12.md) (2026-11-12 — 설계와 구현의 차이), [레거시 시험 코드 조사](audit/LEGACY-TEST-CODE.md) (2026-11-30 — 제품 경로의 데모 · 시험 훅) | 감사          |
| —  | [로드맵 (roadmap/)](roadmap/README.md)        | **로드맵 정본** — 버전 체계 (v0.10 > v0.9) · 태스크 등록부 · 버전별 목표 · 출시 기준 · 안정화 · RC · GA (ADR-0096 · 0099 · 0100) | 계획 · 규범   |
| —  | [릴리스 노트](releases/v0.7.0.md)             | 버전마다 들어간 것 · 호환성 번호 · 미룬 것 (0.2.0 ~ 0.7.0)                 | 이력          |
| —  | [수동 QA 체크리스트](qa/MANUAL-QA.md) · [QA 증거 양식](qa/QA-EVIDENCE.md) · [Studio UX 감사](qa/STUDIO-UX-AUDIT.md)         | 마일스톤 QA (실기 · 창 · GPU)                                              | 절차          |
| —  | [GraphicsSDK 리팩터링](graphics-sdk-refactor/README.md) · [GraphicsUI 통합 리팩터링](graphics-ui-refactor/README.md) | 렌더 백엔드를 GraphicsSDK 로 (병합됨, ADR-0168 ~ 0173) · UI 를 GraphicsUI 로 (UI-R0 ~ R10 — 브랜치 `refactor/graphics-ui-integration`, ADR-0174). 리팩터링 줄은 제품 태스크 등록부와 따로. [GenesyraIDE](ide/README.md) — 독립 개발 환경 (IDE-P0 ~ P15, ADR-0217). [플랫폼 프로그램 분리](platform-apps/README.md) — Hub · Client · Studio · IDE · Server · CLI (APP-A ~ G, ADR-0243) | 계획 · 이력   |
| —  | [결정 기록 (ADR)](adr/README.md)              | "왜 이렇게 했지?"                                                          | 이력          |
| —  | [원본 설계서](design/SANDBOX_ARCHITECTURE.md) | RTS 분석 결과, v0.1 설계의 출처                                            | 이력 (동결)   |
| —  | [플랫폼 설계 초안](platform/START_HERE.md)    | 플랫폼 비전 · v0.1~v1.0 요구사항의 출처 (2026-10-13)                       | 이력 (동결)   |

**보는 문서**는 정본 (태스크 등록부 · 규범 문서) 을 사람이 읽기 좋게 묶은 것입니다 — 숫자 · 상태 표는 `tools/gen_roadmap.py` 가 만듭니다.
**규범**은 코드가 따라야 하는 계약입니다. 어기면 리뷰에서 막습니다. **참조**는 현재 상태의 설명, **계획**은 순서와 우선순위,
**이력**은 바꾸지 않는 기록입니다. 규범 문서도 아직 없는 부분은 `[계획]` 으로 표시합니다 — 머리의 "상태" 줄이 그 문서의
구현 범위를 요약합니다.

동결 문서 (design/ · platform/) 의 "현행 구현" 서술은 그때의 것입니다. 지금 상태는 18-PLATFORM 2장과 각 규범 문서가 고칩니다.

---

## 2. 급할 때 읽을 순서

```text
처음 온 사람          overview/CURRENT_STATUS → overview/MODULES → 00 → 01 → 17
무엇이 남았나         roadmap/MASTER_ROADMAP → roadmap/versions/<지금 버전> → overview/FEATURE_MATRIX
v0.5 작업             18 (6.6) → 20 → 해당 규범 문서 (ADR-0078~0083)
v0.6 이후 · 실행 구조  23 → 22 → 24 → ADR-0086 ~ 0088
Studio · 제작 도구     audit/ALPHA-READINESS → 28 → 25 → 26 · 27 → ADR-0089 ~ 0092
로드맵 · 버전          roadmap/README → versioning → task-registry → releases · release-gates · stabilization → audit/SECOND-PASS-GAP-ANALYSIS → ADR-0096 ~ 0100
ECS / 시뮬레이션 수정  04 → 02 → 03 → 12 → 13
스크립트 (VM · 언어)   19 → 04 → 02 (9.6) → 03 (16b · 17d) → 13
렌더러 작업           01 → 06 → 07 → 12
네트워크 작업         01 → 08 → 09 → 04
에디터 작업           10 → 08 → 02 → 11
콘텐츠 작성           11 → 03 → 19 (스크립트)
게임 제작 · 프로젝트   18 (5장) → 11 → 09 (9장 패키지) → 15 (7장 sbx)
성능 작업             14 → 04 → 13
```

---

## 3. 문서 유지 규칙

[AGENTS.md](../AGENTS.md) 6장과 한 쌍입니다. 절차 (기능을 개발할 때 · 버전을 끝낼 때) 와 작성 규칙의 자세한 것은
[문서 가이드](development/DOCUMENTATION_GUIDE.md).

1. **구조를 바꾸면 문서를 같은 커밋에서 고칩니다.** 태스크가 끝나면 태스크 등록부의 상태 · roadmap/README 1장 · 18-PLATFORM 0장 (다음) 을
   고치고 `python tools/gen_roadmap.py --root .` 로 보는 문서를 다시 만듭니다.
2. **결정을 바꾸면 ADR을 추가합니다.** 기존 ADR은 수정하지 않습니다 (상태 줄의 Superseded 표시만).
3. **`DEVELOPMENT_LOG.md`는 이력, `docs/`는 현재 계약.** 섞지 않습니다.
4. 수치에는 출처(측정 / 추정 / 데이터 파일)를 적습니다.
5. 구현되지 않은 것은 `[계획]`으로 표시하고, 구현하면 그 표시를 지웁니다 (마일스톤 이름만 적은 `[계획 Mx]` 는 그 마일스톤이
   끝날 때 고친다).
6. `design/` · `platform/` 는 수정하지 않습니다. 설계가 바뀌면 규범 문서와 ADR을 고칩니다.
7. 버전 번호(`kSimVersion`, `kProtocolVersion`, `WorldVersion`, `SchemaVersion`, `.sbc` 형식, Host API 버전, 컴포넌트 버전)를
   올리는 변경은 해당 문서의 이력 표에 한 줄을 추가합니다.

---

## 4. 원본 설계서 → 분할 문서 대응표

| 원본 장      | 내용                                                              | 옮겨진 곳                |
|--------------|-------------------------------------------------------------------|--------------------------|
| 0            | 요약, 핵심 결정 K1~K10                                            | 00 · adr/0001~0010       |
| 1~3          | RTS 분석, 재사용, 폐기                                            | design (동결) · 00 6장   |
| 4            | ECS                                                               | 02                       |
| 5            | Simulation (틱, 명령, Behavior, Rule, Random, Save, Replay, Hash) | 03 · 04 · 09             |
| 6            | World / Chunk                                                     | 05                       |
| 7            | Thread                                                            | 01 5장                   |
| 8 · 9        | Client · Dedicated Server                                         | 01 3~4장                 |
| 10 · 11      | Network · Replication                                             | 08                       |
| 12           | Editor                                                            | 10                       |
| 13           | Platform                                                          | 07                       |
| 14~20        | RHI, DX12, Vulkan, Metal, Shader, Asset, Rendering Flow           | 06                       |
| 21 · 22      | Network · Simulation Data Flow                                    | 08 · 03                  |
| 23 · 24 · 25 | Dependency · Directory · CMake                                    | 01 · 17 · 15             |
| 26           | Migration Plan                                                    | 16                       |
| 27 · 28      | Test · Benchmark                                                  | 13 · 14                  |
| 29 · 30      | 위험 · 대안                                                       | 16 5장 · 각 ADR의 "대안" |

플랫폼 설계 초안 (platform/) 의 버전 요구사항은 18-PLATFORM 5 · 6장 (마일스톤) 과 releases/ (판정) 로 옮겨진다.
