# 18. 플랫폼 계획 (v0.1 ~ v1.0)

> **계획 문서** (5.2 의 매니페스트 계약은 규범). Simulation Maker 를 게임 제작 · 배포 플랫폼으로 넓히는 버전 계획과 지금 상태.
> 결정: [ADR-0039](adr/0039-platform-scope-version-line-after-phase-15.md). 요구사항의 출처: [플랫폼 설계 초안](platform/START_HERE.md)
> (2026-10-13, 동결 — 거기의 "현행 구현" 서술은 이 문서 2장이 고친다). 기준: 2026-10-28 (v0.4 완료 — 0.4.0, v0.5 계획). 1.1 · 2 · 8장 갱신 2026-11-02 (master c651339 — v0.5 M8 뒤).

---

## 0. 지금

```text
버전     v0.1 Engine Foundation ◐ (구현 끝, 실기 검증 대기)   v0.2 Game Creator ✅ 0.2.0 (2026-10-21 — 릴리스 노트 releases/v0.2.0)
         v0.3 GenesyraScript ✅ 0.3.0 (2026-10-27 — 릴리스 노트 releases/v0.3.0, 6.2 · 6.3, ADR-0056~0070)
         v0.4 Package Manager ✅ 0.4.0 (2026-10-28 — 릴리스 노트 releases/v0.4.0, 6.4 · 6.5, ADR-0071~0077)
         v0.5 Technical Alpha ✅ 0.5.0 (2026-11-03 — 릴리스 노트 releases/v0.5.0, M1 · M2 · M8 · M7-T6, ADR-0078~0100)
         v0.6 에셋 · 패키지 · SaveGame ✅ 0.6.0 (2026-11-04 — 릴리스 노트 releases/v0.6.0, NG-01 · 02 · 04 · 08 · 12 · 13 · 14 · M6-T9 · RT-06-12)
         v0.7 게임 UI Runtime · 다국어 ✅ 0.7.0 (2026-11-09 — 릴리스 노트 releases/v0.7.0, M3-T1 ~ T6 · M4-T1 ~ T4 · NG-06, ADR-0101 ~ 0107)
다음     roadmap/README 1장 — v0.8 Studio 기본 환경 (트랙 B ST-06-1 · M6-T1 홈 · M6-T3 빌드 · M6-T7 자동 저장 · M6-T6 레이아웃 · ST-06-9 테스트 세션 · M5-T1 --replay · M5-T2 탐색 · Studio UI UI-0 ~ UI-3 ✅ · M5-T3 기록 · NG-07 시험 층 · NG-03 Player · ST-06-2 팔레트 ✅ → UI-4 창 QA → 0.8.0, ST-06-11 은 v0.12 — ADR-0123), 트랙 A M6-T4 ✅ (v0.9 — 줄 표 · 함수 프로파일 · 오류 메시지 · IScriptExecutor), v0.9 의 남은 일은 트랙 B (NG-05 ✅ → M6-T8 ✅ · ST-06-7 ✅ · ST-06-8 ✅ — v0.9 태스크 끝, 창 확인 (MANUAL-QA) 뒤 0.9.0) · v0.10 Creator Foundation — 태스크 6 Done (RT-06-1 · 7 · 8 · 10 · M6-T2 · ST-06-3) · ST-06-4 · NG-18 은 Review (자동 시험 ✅ — 창 QA 남음, ADR-0137 ~ 0147) → 출시 판정 (v0.8 · v0.9 와 함께 수동 QA 뒤), 그 다음 v0.11 (물리 단계 · 충돌 · onRender · 오디오) · v0.11 Gameplay Runtime — RT-06-2 ~ 5 · 9 · NG-19 Done, NG-17 오디오는 Review (세 OS 소리 수동 QA — ADR-0148 ~ 0154) → 출시 판정 (수동 QA 뒤)
로드맵   2026-11-03 재구성 (ADR-0096 · 2차 배치 ADR-0099 · 출시 강화 ADR-0100): 작은 MINOR v0.5 ~ v0.24 RC · v1.0 GA · 성숙 단계 분리 ·
         태스크 등록부 — 정본 roadmap/ (versioning · task-registry · releases · release-gates · stabilization), 근거 audit/SECOND-PASS-GAP-ANALYSIS.
         아래 1장 표는 옛 줄 (이력)
계획     v0.5 ~ v1.0 통합 로드맵 23 (태스크 카드 · P0 ~ P3 · DAG · 세 트랙), 실행 구조 22 (Runtime v2), 보안 · 안정성 출시 기준 24 (ADR-0086 ~ 0088),
         Studio 25 · 에셋 26 · 스크립트 IDE 27 · 제작자 흐름 기준 28 (ADR-0089 ~ 0092), 감사 audit/ (2026-11-03 — 알파 준비 안 됨: ALPHA-READINESS)
작업 단위 "v0.N Mk-Tn" (ADR-0039 2). 태스크마다 빌드 · 전체 CTest 통과 커밋, 미래 버전 기능은 미리 만들지 않는다
```

## 1. 버전 줄

| 버전 | 목표                   | 제품 검증 (초안 04_RELEASE_MATRIX)         | 상태                                            |
|------|------------------------|--------------------------------------------|-------------------------------------------------|
| v0.1 | Engine Foundation      | ECS · 서버 · 에디터 회귀 없는 기준선       | ◐ = Phase 0~15. 남은 것은 실기 검증 (1.1)       |
| v0.2 | Game Creator           | 비개발자가 미니게임을 만들어 끝까지 플레이 | ✅ 0.2.0 (5장 · [노트](releases/v0.2.0.md))       |
| v0.3 | GenesyraScript VM / SDK | 사용자 Component / System · 격리           | ✅ 0.3.0 (6.2 · [노트](releases/v0.3.0.md))      |
| v0.4 | Package Manager        | 남의 Feature 설치 · 잠금 파일 재현         | ✅ 0.4.0 (6.4 · [노트](releases/v0.4.0.md))      |
| v0.5 | Creator Alpha          | A 가 만든 게임을 B 가 다른 환경에서 실행   | ✅ 0.5.0 Technical Alpha ([노트](releases/v0.5.0.md)) — 처음 목표는 v0.13 (ADR-0096 · 0099) |
| v0.6 | Genesyra Hub            | 공개 → 기여 PR → 릴리스 → 설치             | ✅ 0.6.0 에셋 · 패키지 · SaveGame ([노트](releases/v0.6.0.md)) — Hub 는 v0.14 PS-12-* (ADR-0096 · 0099, 저장소 경계 D-06 먼저) |
| v0.7 | Multiplayer Platform   | 인증된 방 · 자체 서버 · 무료 세션          | [계획] — 보안 전송 ADR 먼저 (R6)                |
| v0.8 | Marketplace & Hosting  | 결제 · 정산 · 상시 서버                    | [계획] — 실제 사용자 노출은 보안 · 운영 조건 뒤 |
| v0.9 | Business & Stability   | 팀 리뷰 → 자동 빌드 → 승인 → 배포          | [계획]                                          |
| v1.0 | Genesyra Platform GA    | 사용자 · 운영 · 보안 · 호환성 기준         | [계획]                                          |

> 2026-11-03 부터 v0.6 이후의 줄은 [roadmap/README](roadmap/README.md) 3장 (v0.6 ~ v0.24 RC · GA — 버전 비교는 정수, v0.10 > v0.9). 위 표의
> v0.6 ~ v1.0 은 옛 이름이다 — 읽는 법은 [roadmap/versioning](roadmap/versioning.md) 4장.

### 1.1 v0.1 의 열린 항목 (v0.2 를 막지 않는다)

```text
- 사용자 PC: Phase 6~8 Windows 실기 QA (Win32 · D3D12 · 렌더러 · ImGui — 지금까지 Wine · WARP 로만), Phase 13 Linux 실기 QA,
  Phase 15 50k 판정 (sbx_bench --only sim.ecosystem --threads <코어 수 − 1> → 평균 < 10 ms · p99 < 25 ms)
- CI: ✅ v0.5 M1-T4 (1) 부터 다섯 잡 (Linux GCC 13 · Clang 19 · Clang 19 ASan · Windows MSVC · macOS) 녹색 — gh 로 결과를 읽는다 (13 8장).
  CI 는 헤드리스 빌드 · 시험이다 — 실기 (창 · GPU · 입력) 를 대신하지 않는다
- macOS: Phase 14 의 CI macOS 잡 ✅ (빌드 · 시험). 남음: MANUAL-QA 14B · 14C (실기 · Metal 창)
- 순서 (ADR-0278): Windows 를 먼저 끝낸다. Linux · macOS 개발 · 실기 QA (Phase 13 Linux 실기 · MANUAL-QA 14B · 14C · 플랫폼 전용
  [계획] 구현) 는 Windows 개발 완료 뒤 장비를 갖추고 플랫폼 하나씩 한다. CI 의 Linux · macOS 잡도 그때까지 꺼 둔다 (ADR-0279 — CI 는
  windows-msvc · server-only 만)
- 초안 v0.1 요구 4 "LAN · 신뢰 환경 제약을 UI 에 노출": 서버 도움말 · 08 · 16 R6 에 있다. 클라이언트 접속 화면 문구는 v0.7 전에
```

## 2. 현황 (초안 대비, 2026-11-02 소스 · 테스트 기준 — v0.5 M8 뒤. 영역별 상세 · 빠진 것은 21 1장)

> 이 표는 2026-11-02 의 것이다 (세 줄만 2026-11-12 에 고쳤다). **지금의 모듈 · 기능 상태는 [overview/CURRENT_STATUS](overview/CURRENT_STATUS.md) ·
> [overview/FEATURE_MATRIX](overview/FEATURE_MATRIX.md)** 가 정리한다.

**Implemented** = 소스와 자동 시험이 있다, **Partial** = 바탕은 있고 플랫폼 요구에 확장이 필요하다, **Planned** = 새로 만든다.
초안(2026-10-13)이 "초기 Vulkan"으로 적은 것은 그 뒤 13A~13C · 14 · 15 로 바뀌었다.

| 영역                    | 상태        | 근거 (소스 · 시험)                                                                                                          |
|-------------------------|-------------|-----------------------------------------------------------------------------------------------------------------------------|
| ECS · 리플렉션          | Implemented | core/ecs (Sparse-Set, stableId, ComponentCatalog 명시 등록 ADR-0011), unit_ecs · property_ecs                               |
| 시뮬레이션 · 결정론     | Implemented | 30 TPS SimulationWorld · SystemScheduler · SimCommand · ECB, WorldHash · Replay, det_* 16 개 (골든 · D1~D5)                 |
| 월드 · 세이브           | Implemented | core/world, core/persist (world.json · entities.jsonl · chunks, 마이그레이션, ADR-0013), unit_persist · det_world_save_load |
| 콘텐츠 팩               | Implemented | core/content (pack.json id · version · requires, V1~V7, contentHash, 오버레이 ADR-0030), content_eco_validate               |
| 네트워크 · 복제         | Implemented | network/ (ENet · ServerHost · 차분 스냅숏 · Interest · 역할 · 속도 제한), net_convergence · unit_network — LAN 한정 (R6)    |
| 멀티플레이 에디터       | Implemented | editor/ (ICommandSink · 툴 · 인스펙터 · Undo · 역할 · 콘텐츠 창 · 월드 저장/불러오기 · 리플레이), unit_editor · unit_client |
| 렌더 · 플랫폼           | Implemented | DX12 · Vulkan (lavapipe 기준 이미지) · Metal (macOS 검증 대기), Win32 · X11 · Wayland · Cocoa(미검증)                       |
| 성능                    | Partial     | 50k 2코어 29.6 ms — 판정 대기 (14 7.12)                                                                                     |
| GameProject · Manifest  | Implemented | M1 ✅ — 검사 · 열기 · 게임 정체성 · sbx new/check · 에디터 저장 = 프로젝트 worlds/ (ADR-0040~0044)                          |
| World / Map             | Implemented | 세이브 폴더 형식이 곧 월드 (ADR-0040) — 지형 · Prefab 인스턴스 · 오버레이                                                   |
| SaveGame                | Implemented | 세이브 = 월드 상태 전체 + world.json "game" 결속 (M5-T2 — 다른 게임 거절 · 다른 버전 알림). 버전 간 마이그레이션은 v0.4      |
| GamePackage (.sbpkg)    | Implemented | M5-T2 ✅ — sbx build · check, --world <패키지>, 파일마다 SHA-256 · digest, 세이브 결속 (ADR-0054), 형식 2 라이선스 요약 (v0.4). 압축 · 서명 v0.6 |
| 게임 라이프사이클       | Implemented | M2 ✅ — GameMode · game.session (17b) · 시작 · 중단 · 재시작 (자동), "게임" 패널 (ADR-0045 · 0046)                          |
| 플레이어 행동           | Partial     | 콘텐츠 PlayerAction ✅ (M3-T1 — 점에 쓰는 행동, "행동" 패널, ADR-0047). 쿨다운 · 비용 · 유닛 지시는 v0.3 · v0.5           |
| Feature Bundle          | Implemented | life.health · energy · Spawn(Prefab 생성 · Reproduce · 스폰 지점) · Score(팀 · 공용) · Win/Lose(끝 조건) · Camera(처음 자리) · Input(팩 게임 키) · 데모 모드 eco.protect (M3 ✅) · Timer (event.timer · cond.time, M4) |
| Visual Trigger          | Implemented | M4 ✅ — triggers/*.json 노드 21 종 · V10 · 단계 17c · "콘텐츠" 창 폼 (ADR-0050~0052). 노드 그래프 캔버스는 v0.6 (21 1장)    |
| Edit ↔ Test Play        | Implemented | M5-T1 ✅ — 편집 월드를 서버 메모리에 맡기고 복사본으로 플레이, 멈추면 원본 그대로 (ADR-0053). 여러 사람의 테스트 플레이는 v0.7 |
| GenesyraScript · VM      | Implemented | v0.3 M1 · M2 ✅ — script/ (렉서 · 파서 · 검사기 · 코드 생성 · .sbc 검증기 · 인터프리터 · Host 표 · sandbox.d.ts), unit_script (ADR-0056~0058) |
| 사용자 Component 스키마 | Implemented | v0.3 M3 ✅ — defineComponent → 동적 풀 · 콘텐츠의 카탈로그 (Prefab · Inspector · 세이브 · 복제 · 해시), 읽기 · 질의 · 쓰기, 세이브 마이그레이션 (ADR-0059~0061) |
| 사용자 System           | Implemented | v0.3 M4 ✅ — defineSystem: 단계 16b onTick · 17d onStart · onEvent · onStop, 예산 · 트랩 정책 · 통계 (ADR-0062~0064)         |
| 스크립트 도구           | Implemented | v0.3 M5 ✅ — sbx new SDK 파일 · sbx check 요약 (ADR-0065), 에디터 스크립트 편집 · 오버레이 (ADR-0066), client 도메인 최소 (ADR-0067), 프로파일 패널 (ADR-0068) |
| 패키지 · SemVer         | Implemented | v0.4 ✅ — SemVer (~ · *), 의존 해석 · sandbox.lock · 트랜잭션 설치 · 팩 사이 import · 라이선스 요약 (ADR-0071~0077)         |
| Hub · Cloud · 결제      | Planned     | v0.6~v0.9. 이 저장소 밖의 서비스가 필요하다 (D-06)                                                                          |
| 진단 · 충돌 보고        | Implemented | v0.5 M1 ✅ — GenesyraCrash · 보고 묶음 · sbx doctor · report · 안전 모드 · 새 버전 알림 · 배포 묶음 (20 7장, ADR-0084)      |
| 게임플레이 API          | Implemented | v0.5 M2-T1 ~ T7 ✅ — 엔진 컴포넌트 읽기 · 쓰기 · 구조 변경 · random · near · time · 플레이어 · 세션 · owner · action · signal · client 입력 · send (19 16장, 등록부 Done — 2026-11-12 갱신) |
| 스크립트 표준 라이브러리 | Implemented | v0.5 M8 ✅ — 내장 · 컬렉션 · 알고리즘 · Graph · 엔진 질의 · 경로 요청 · raycast · overlap (19 25장, ADR-0085)            |
| 실행 구조 v2            | Partial     | 계약 동결 ✅ v0.5 M2-T7 · 호출 토큰 (Capability 실행 검사) ✅ v0.10 RT-06-1 · 타이머 · client 수명주기 · onAction ✅ v0.10 · onPrePhysics (8b) · 물리 명령 · 충돌 · 트리거 이벤트 · onRender ✅ v0.11 RT-06-2 ~ 5 · 9. 남음: 예측 (v0.17) · NetworkModule (v0.18) — [22](22-RUNTIME-V2.md) (2026-11-12 갱신) |
| 게임 UI · 다국어         | Implemented | v0.7 ✅ 0.7.0 — ui/ (GenesyraGameUI): 문서 · 배치 · 그리기 · 바인딩 · 버튼 → 신호 · 입력 컨트롤 · 문자열 표 · 폰트 대체 · 키 다시 묶기 · 배율 (등록부 M3 · M4 · NG-06 Done — 2026-11-12 갱신). 시각 디자이너는 v0.10 ST-06-4 |

## 3. 모듈 계획 (C++ 의존 방향은 01 2장 그대로)

```text
재사용 (고치지 않고 쓴다)
  core/content ContentLoader · ContentIssue    프로젝트 팩 검사 · 문제 보고 형식 (V1~V7 + P1~P5)
  core/persist saveWorld · loadWorld           월드 = 세이브 폴더 (ADR-0040)
  core/scenarios WorldSource                   서버 · 클라이언트가 월드를 여는 한 곳 (M1-T2 로 프로젝트도 — ADR-0041)
  network ServerHost · LocalServerHost         같은 GamePackage 를 헤드리스 서버와 로컬 플레이에서 (v0.2 요구 6)
  editor ICommandSink · Undo · 역할            Game Creator 편집도 SimCommand (00 2장)
새로 (v0.2)
  foundation/version   SemVer · 버전 범위                         의존 없음 (v0.4 패키지 관리자가 넓힌다)
  core/project         GameProject 매니페스트 · 검사 · 열기 (M1-T1 · T2)   Core 안 — 서버가 링크한다, 그래픽 없음
  core/game             GameSession 상태 · 규칙 (17b) · 점수 · 스폰 지점 (v0.2 M2 · M3 ✅)  Simulation — 04 를 따른다
  core/trigger · core/package   Trigger 스키마 · 컴파일 (M4 ✅) · GamePackage .sbpkg (M5-T2 ✅)
v0.3 (ADR-0056 9 — 초안의 세 타깃을 둘로)
  script/               GenesyraScript — lang (렉서 · 파서 · 검사기 · 코드 생성 ✅ M1) · api (Host 표 · Math 표 · 컴포넌트 스키마 ·
                        시스템 이벤트 ✅) · vm (바이트코드 · 검증기 ✅ M1-T3, 인터프리터 ✅ M2-T1) · sdk (d.ts · tsconfig 생성 ✅)
                        의존 Foundation 만, ECS 를 모른다. 서버도 링크한다 (로드 때 컴파일)
  core/script           Host 바인딩 ✅ M2-T2 · 스크립트 컴포넌트 → 카탈로그 ✅ M3-T1 (core/ecs 동적 풀) · ScriptSystemAdapter 단계 16b ✅ M4-T1 ·
                        17d ✅ M4-T2 · 예산 · 트랩 정책 ✅ M4-T3
                        — GenesyraCore 가 GenesyraScript 를 링크
  → 경계 검사(sbx_check_link_boundaries · check_includes.py)에 규칙을 더하는 커밋과 함께 (M1-T1)
```

## 4. 버전 · 호환성 규칙

```text
제품 버전      CMake project VERSION (지금 0.7.0 — v0.7 완료, 2026-11-09) — 버전이 끝날 때 올린다 (v0.8 완료 = 0.8.0).
               버전마다 릴리스 노트 docs/releases/v<제품 버전>.md (이력 — 바꾸지 않는다)
엔진 범위      매니페스트 "engine" — 이 엔진이 범위 밖이면 프로젝트 검사 오류 P3
SemVer         2.0.0 엄격 (세 숫자, 앞자리 0 금지, 프리릴리스 · 빌드). 범위 문법 (v0.2): >= > <= < = ^ 와 부분 버전 (npm 과 같은 뜻),
               공백 = AND. v0.4 M1-T1: "~" (~1.2.3 = >=1.2.3 <1.3.0, ~1 = >=1.0.0 <2.0.0) · "*" (모든 버전) (D-05, ADR-0071).
               "||" · 자리 와일드카드 (1.x) · 하이픈 범위는 Unsupported. 프리릴리스는 우선순위 그대로 비교 ("*" 도 포함)
그 밖의 축       kSimVersion · 세이브 worldVersion/schemaVersion · 프로토콜 버전 · 매니페스트 schemaVersion — 서로 독립 (ADR-0039 6)
                 한곳의 표 · 지금 값: roadmap/versioning 5장, 읽기 범위 · 시험: audit/VERSION-MIGRATION-MATRIX
버전 비교      MINOR · PATCH 는 정수 — 0.10.0 > 0.9.x (test_semver). 0.x minor 를 잘게 나눠도 새 프로젝트의 engine 범위 (">=x.y.z <1.0.0") 는
               안 깨진다. 1.0 전환은 [계획 v0.23] NG-16
출시 채널      [계획 v0.15] NG-09 — 불변 릴리스 · 채널 포인터 · 단계 배포 · 롤백 (ADR-0098, 2차 감사 4.9)
```

## 5. v0.2 Game Creator

초안 roadmap/v0_2: 프로젝트 · 월드 · 세이브 · 패키지 개념, 라이프사이클과 서버 전환, 기본 Feature, Visual Trigger 최소 노드,
Edit ↔ TestPlay 분리, 한 패키지를 헤드리스 서버와 로컬 플레이에서. 동적 사용자 컴포넌트는 v0.3.

### 5.1 마일스톤 · 태스크

```text
M1 GameProject
  T1 ✅ 매니페스트 sandbox.project.json (schemaVersion 1) · SemVer · 검사 P1~P5 · sbx_sim_check --validate-project (ADR-0040)
  T2 ✅ 프로젝트 열기: openProject (검사와 같은 함수, 오류면 시작 안 함) · WorldSource 가 프로젝트 폴더를 안다 →
        GenesyraServer --world <프로젝트> · GenesyraClient --world <프로젝트> (팩 = <프로젝트>/content, 월드 = entryWorld) (ADR-0041)
  T3 ✅ 핸드셰이크에 게임 정체성: Welcome · Reject 에 GameIdentity (프로토콜 8), 클라이언트 표시 · 팩을 못 읽으면
        --content <프로젝트>/content 안내, 매니페스트 팩 ≤ 16 (ADR-0042)
  T4 ✅ 프로젝트 만들기: createProject (빈 월드 · 시나리오 템플릿 — 팩 복사 + 첫 틱의 월드, 임시 폴더에서 검사 후 rename) ·
        도구 sbx new · check · templates (검사를 sbx_sim_check 에서 옮김) (ADR-0043)
  T5 ✅ 에디터 저장 위치: 프로젝트 서버 · 싱글플레이의 세이브 폴더 = <프로젝트>/worlds, Ctrl+S 처음 이름 = 시작 월드 (ADR-0044)
  → M1 완료 (2026-10-20): 만들기 (sbx new) → 검사 (sbx check) → 열기 (--world) → 편집 · 저장 (Ctrl+S) → 서버로 실행
M2 GameMode · 라이프사이클 (서버 권위 — ADR-0045: 모드는 콘텐츠, 진행 상태는 시뮬레이션 안)
  T1 ✅ GameMode 데이터: 팩의 modes/*.json (players · teams · start · end{time · count} · restart, V8), 매니페스트
        schemaVersion 2 의 gameMode (1 도 읽는다, P5 = 콘텐츠에 없음) (11 9장)
  T2 ✅ game.session 컴포넌트 (월드에 하나 — Persistent · Replicated, 엔진 관리) · 단계 17b GameRules: Starting 카운트다운
        → Running → 끝 조건 → Finished, Lobby · Finished = 편집 단계. 세션 없는 월드는 그대로 (골든 동일, 03 2장)
  T3 ✅ 프로젝트를 열면 세션 Lobby, 명령 GameControl (start · abort — admin, players.min), WorldOp Restart = 시작 월드를
        다시 열기 (+ restart auto), 프로토콜 9, 서버 --start-game, 클라이언트 "게임" 패널 (ADR-0046)
  → M2 완료 (2026-10-20): 모드 고르기 (매니페스트) → 열기 (Lobby) → 시작 → 끝 조건 → 결과 → (자동) 재시작
M3 Feature Bundle (Native)
  T1 ✅ PlayerAction: 팩의 actions.json (V9) · 명령 PlayerAction{action, position} (태그 30, 프로토콜 10, 역할 player,
        세션이 있으면 Running 에서만) — 대상은 시뮬레이션이 위치에서 고른다, 클라이언트 "행동" 패널 (ADR-0047)
  T2 ✅ 점수 · 팀: game.score (세션 엔티티, 공용 + 팀 8) · 효과 score.add (Running 만) · 끝 조건 score · 팀 소속 = 팀 태그
        (teams[].tag), 스폰 지점 game.spawn_point (시작 때 saveId 순으로 Prefab), "게임" 패널 점수 줄 (ADR-0048)
  T3 ✅ 게임 키 = 팩 presentation/input.json 의 play.action.<id> (누르면 커서 자리에 행동, play.* 만, --input 이 마지막),
        카메라 처음 자리 game.camera_start {height} (월드마다 · Home), 데모 모드 eco.protect "토끼 지키기" (eco 팩 행동
        feed · trap · 키 Q · E) · sbx new --mode (ADR-0049)
  → M3 완료 (2026-10-20): sbx new --from ecosystem_small --mode eco.protect → 클라이언트 → 시작 → Q · E 로 플레이 → 승패
M4 Visual Trigger
  T1 ✅ 트리거 스키마: 팩의 triggers/*.json — 이벤트 하나에서 시작하는 나무 (노드 · links · then/else), 노드 종류 표
        core/trigger/TriggerSchema (21 종 · 타입 · 범위 · 대상 규칙), compileGraph → 실행 표현 (펼친 명령열), V10 (모양 · 깊이 16 ·
        노드 64 · 개수 256 · limits.perTick) · 재진입 고리 경고 (ADR-0050)
  T2 ✅ 실행: 단계 17c Triggers (세션 Running 만) — 틱 처음 스냅숏으로 이벤트, 같은 틱 이어짐 (destroy → death · spawn →
        area_enter · score.add → score), 예산 perTick · 틱 1024 실행 · 65536 줄, 효과는 PlayerAction 과 공용 applyEffectNow,
        eco 트리거 eco.rabbit_lost (ADR-0051)
  T3 ✅ 에디터 폼: "콘텐츠" 창의 트리거 — 표 기반 노드 · 연결 양식 (editor/ui/TriggerForm) · JSON 탭 · 실행 표현 줄,
        편집 = EditContent{trigger} (오버레이 종류 Trigger, 프로토콜 11, 세이브 overlay/triggers/) (ADR-0052)
  → M4 완료 (2026-10-20): 트리거 만들기 (폼) → 검사 (V10) → 적용 (게임 중에도) → 단계 17c 실행 → 세이브
M5 Edit ↔ Test Play · GamePackage
  T1 ✅ Test Play: 서버가 편집 월드 runner 를 메모리에 그대로 맡기고 복사본 (임시 세이브 → 열기) 으로 바꾼다 — 게임이면
        시작 · 일시정지면 재개, 멈추면 원본 그대로 돌아온다. 그 동안 저장만 (불러오기 · 재생 · 재시작 · 기록 · 자동 재시작 거절),
        WorldOp TestPlay · TestStop · 프로토콜 12, "월드" 패널 단추 (ADR-0053)
  T2 ✅ GamePackage: .sbpkg = 머리 + 색인(JSON) + 파일 (자체 컨테이너 — 압축 · 서명 없음), 파일마다 SHA-256 · digest (같은
        프로젝트 = 같은 바이트), 매니페스트 · 읽은 팩 · 시작 월드만, sbx build · check, --world <패키지> (검증 → 캐시에 풀기),
        세이브 결속 world.json "game" {gameId, version, package} — 다른 게임 거절 · 다른 버전 알림 (ADR-0054, D-02 결정)
  → M5 완료 (2026-10-20): 편집 → 테스트 플레이 → 되돌리기 → sbx build → 패키지로 서버 · 싱글플레이 → 세이브가 게임에 묶인다
M6 E2E · 회귀
  T1 ✅ 데모 미니게임 samples/rabbit_guard (sbx new --mode eco.protect 그대로 + README) · 자동 플레이 스크립트 playthrough.json
        (core/scenarios/PlayScript — 서버 러너의 시나리오, 단계마다 명령) · GenesyraServer · GenesyraClient --script → 같은 "게임 결과:"
        줄 (CTest sample_playthrough), expect (해시는 툴체인별), --exit 는 게임이 끝나도 끝낸다 (ADR-0055)
  T2 ✅ 버전 종료: 요구사항 done / deferred / removed (5.3 · 릴리스 노트), 제품 버전 0.2.0, sample_playthrough 가 패키지로도
        두 호스트를 비교한다 (요구 6)
  → M6 완료 · v0.2 완료 (2026-10-21): 0.2.0
```

v0.2 완료 기준 (초안 5장 → 자동 검증): 템플릿만으로 미니게임을 만들어 저장 · 실행 · 종료 (M6-T1 시나리오), 종료 조건 ·
Lobby · Restart 의 서버 권위 상태 시험 (M2 · M3), Edit / Play 분리 · Undo / Redo · 패키지 검증 시험 (M5). 기존 det_* · 골든 회귀 없음.

### 5.3 요구사항 검토 (v0.2 M6-T2 — 판정과 근거는 [릴리스 노트](releases/v0.2.0.md) 4 · 5장)

```text
done      요구 1~6 (프로젝트 · 월드 · 세이브 · 패키지, 라이프사이클, Feature Bundle, Visual Trigger 최소 노드 + 폼, Edit ↔ TestPlay,
          한 패키지 = 헤드리스 서버 · 로컬 플레이), 완료 기준 1~3 (미니게임), DoD 1 · 2 · 4
deferred  팀 대전 템플릿 (v0.5), 노드 그래프 캔버스 (v0.3 · v0.5), 패키지 압축 · 의존 (v0.4) · 서명 (v0.6) · 원격 받기 (v0.7),
          게임 버전 간 세이브 마이그레이션 (v0.4), 준비 · 팀 고르기 · 여러 사람의 테스트 플레이 (v0.7), 봇 자동 플레이 (v0.9) …
removed   맵 파일 worlds/main.world (→ 세이브 폴더, ADR-0040), Loading · Stopped 게임 상태 (→ 서버, ADR-0045), 초안 매니페스트 예시의
          scriptApi · dependencies · permissions · network 키 (→ 필요한 버전이 schemaVersion 을 올려), zip 패키지 (→ 자체 컨테이너, ADR-0054)
골든      kSimVersion 4 그대로 — v0.2 의 기능은 세션 · 트리거가 있는 월드에서만 돈다 (det_* · 리플레이 해시 그대로)
```

### 5.2 GameProject 매니페스트 (규범 — v0.2 M1-T1, ADR-0040)

```text
MyGame/
  sandbox.project.json   매니페스트
  content/<팩 폴더>/      콘텐츠 팩 (11-CONTENT-SCHEMA 그대로, pack.json 의 id 로 찾는다)
  worlds/<이름>/          월드 = 세이브 폴더 형식 (09 6장 — world.json · entities.jsonl · chunks/)
  template.json          (선택 — 예제만) 게임 템플릿 표시 (v0.10 M6-T2, ADR-0144 — sbx new --template 의 id · 제목 · 설명 · 차례).
                         검사는 보지 않고, 템플릿 · 예제에서 만든 프로젝트에는 복사하지 않는다. 지금 셋: minigame (samples/rabbit_guard) ·
                         board (samples/tictactoe) · survival (samples/campfire)
```

| 키              | 필수 | 형식                                                                                                                 |
|-----------------|------|----------------------------------------------------------------------------------------------------------------------|
| `schemaVersion` | 예   | 3 (1 · 2 도 읽는다 — 높은 판의 키는 쓸 수 없다, P1). 그 밖이면 P3 하나만 내고 멈춘다 (나머지 키의 뜻이 다를 수 있다) |
| `gameId`        | 예   | 소문자 · 숫자 · `_` 마디 둘 이상을 `.` 로 (`studio.arena`), ≤ 64 바이트 (P2)                                         |
| `name`          | 예   | 1~64 글자, 제어 문자 없음 (P1)                                                                                       |
| `version`       | 예   | SemVer 2.0.0 (P3)                                                                                                    |
| `engine`        | 예   | 버전 범위 (4장) — 이 엔진이 범위 밖이면 P3                                                                           |
| `description`   | 아니 | ≤ 1024 글자 (P1)                                                                                                     |
| `content`       | 아니 | `{"packs": [팩 id …]}` — `<프로젝트>/content` 에서 찾는다. 없거나 비면 내장 콘텐츠 (중복 · `core` · 16 개 초과는 P2) |
| `entryWorld`    | 예   | 프로젝트 기준 상대 경로, `/` 구분, 마디 `[A-Za-z0-9_.-]`, `.` · `..` · Windows 예약 이름 금지 (P4)                   |
| `gameMode`      | 아니 | schemaVersion 2. 콘텐츠의 GameMode id (11 9장) — 형식 P2, 프로젝트 콘텐츠에 없으면 P5. 없으면 끝 없는 샌드박스       |
| `dependencies`  | 아니 | schemaVersion 3 (v0.4 M1-T2, ADR-0071). `{팩 id: 범위 \| {version?, path} \| {version?, git, rev}}` — 팩 의존 (11 1.3 과 같은 모양, 16 개까지). 그 팩들은 content.packs 와 함께 불러온다 (loadedPacks — 월드가 쓰는 팩 검사 P5 도). 범위를 적었으면 불러온 팩의 version 이 SemVer · 범위 안 (P7). 모양 · 팩 id 도 P7. 팩은 `<프로젝트>/content` 와 설치 폴더 `.sandbox/packages` (잠금 sandbox.lock 과 같을 때 — P8, v0.4 M3-T2 · ADR-0073) 에서 찾는다. path · git 의존은 설치해야 연다 (sbx add · install — v0.4 M3-T3, ADR-0074) |
| `network`       | 아니 | schemaVersion 3 에 더한 키 (v0.5 M2-T7 ✅ — Runtime v2 계약, ADR-0087). `{"model": "snapshot"}` — 없으면 snapshot (지금 그대로: 스냅숏 · 보간). "predicted" (클라이언트 예측) 는 [계획 v0.7] → P2, 다른 값 P2, 모르는 키 · 객체 아님 P1 |
| `migrations`    | 아니 | schemaVersion 3 의 선택 키 (v0.6 NG-04 — network 처럼 번호를 올리지 않음). [{from, to, system}] — SemVer from < to, 같은 from 없음 (체인이 하나), system = onMigrate 가 있는 스크립트 시스템 id (P9). 모양 P1 · 버전 P3. from 순으로 정렬해 기록 |

모르는 키는 P1 오류 (pack.json 과 같은 엄격함 — 새 키는 schemaVersion 을 올려 더한다). 문제는 `ContentIssue` 로 모두 모은다
(`sandbox.project.json:/gameId: 오류 P2 — …`). 정규형 쓰기(키 순서 고정 · 들여쓰기 2 · 끝 줄바꿈)는 다시 읽으면 같은 값이다.

프로젝트 검사 (`project::validateProject`, `sbx check <폴더>` — 오류면 종료 코드 1, T1 의 sbx_sim_check --validate-project 를 옮김):

```text
1 매니페스트 (P1~P4 · P7 형식)   2 엔진 범위 (P3)   3 팩 — ContentLoader V1~V12 (file 은 "content/<팩 폴더>/…" 또는
  ".sandbox/packages/<팩>/…"), content/ · 설치 폴더 모두 없음 P5, dependencies 의 범위 (P7 — v0.4 M1-T2), 잠금 · 설치 (P8 — v0.4
  M3-T2: sandbox.lock 모양, 잠금의 path · git 팩이 설치 폴더에 없음 · id · digest 다름, 잠금에 없는 설치 폴더, 잠금 없는 설치.
  M3-T3: 잠금이 매니페스트와 어긋남 — 의존이 잠금에 없음 · 소스가 다름 · 아무도 안 쓰는 잠금의 팩, 잠금 없이 path · git 의존 —
  하나라도 있으면 설치 폴더를 읽지 않는다. 소스 없는 의존만 content/ 에서 찾는다, ADR-0074)
4 시작 월드 — 폴더 · world.json 요약 (P4), 월드가 쓰는 팩이 매니페스트에 없음 (P5 오류), contentHash 가 다름 (P5 경고),
  persist::loadWorld 로 실제로 연다 (실패 P4 오류, 로드 경고 P4 경고)
5 스크립트 SDK 파일 (v0.3 M5-T1, ADR-0065 — P6 경고): sdk/sandbox.d.ts 가 이 엔진의 생성 결과와 다름 (CR 은 빼고 비교) · 스크립트가
  있는데 없음, tsconfig.json 이 JSON 아님 — 게임 패키지 (.sbpkg) 를 검사 · 열 때는 보지 않는다 (패키지는 sdk/ 를 싣지 않는다 —
  ValidateOptions.toolFiles, v0.5 M7-T6). 스크립트 요약 (팩 · 컴포넌트 · 시스템 수 · SDK 상태 — ProjectReport) 과 시스템마다 한 줄
6 프로젝트 에셋 (v0.6 NG-12 — assets/ 가 있을 때, core/asset/AssetDatabase): A1 .meta 깨짐 · A2 .meta 없음 (경고 — id 없는 에셋),
  A3 같은 id · 다른 내용 (오류 — 고르지 않음), A4 짝 없는 .meta (경고), A5 경로 · 크기 · 링크 · 개수 · 대소문자 (오류). 요약 "에셋: id N · id 없음 M".
  A6 (v0.6 M6-T9): 팩 presentation/materials.json 이 부르는 "asset:<id>" · "assets/…" 가 없음 (오류) · 문서를 읽지 못함 (경고)
  A7 · A8 (v0.6 NG-02 — core/asset/AssetGroups, 검사 (validateProject) 에만 · openProject 는 보지 않는다): assets/groups.json 모양 ·
  이름 · 겹침 · include (오류 — sbx build 도 멈춘다), 고르는 것 없는 include (경고), 정적 참조도 그룹도 아닌 에셋 (A8 경고 하나 — 개수 ·
  첫째). 요약 그룹마다 "그룹 <이름> — N 개 · B 바이트"
7 세이브 마이그레이션 단계 (v0.6 NG-04 — P9): migrations 의 system 이 콘텐츠에 없거나 onMigrate 가 없음 (오류), to 가 게임 version
  보다 뒤 (경고 — 아직 쓰이지 않는 단계)
8 Export Profile (v0.6 NG-08 — P10, core/project/ExportProfile — 검사 (validateProject) 에만, openProject 는 보지 않는다 — 내보내기
  설정이 게임 실행을 막지 않게): export/<이름>.json {"platform": windows | linux | macos, "arch": x64 | arm64, "renderBackends":
  [d3d12 | vulkan | metal — 하나 이상 · 겹침 없음 · 앞 = 먼저 시도], "assetGroups"?: [..]}. 이름 [A-Za-z0-9_-] 1 ~ 64, 프로필 32 개 ·
  64 KiB 까지. 오류: 모양 · 모르는 키 · 값 · 플랫폼이 낼 수 없는 백엔드 (windows = d3d12 · vulkan, linux = vulkan, macos = metal) ·
  없는 Asset Group (assets/groups.json — NG-02). 경고: 실기 기록 (docs/qa/MANUAL-QA.md) 이 없는 (platform, arch, backend) "미검증" —
  v0.6 은 기록이 없어 모든 대상 (ExportTarget verifiedTargets 가 비었다), .json 이 아닌 파일 · 하위 폴더. 요약 "Export Profile: N".
  sbx build --profile <이름> 은 그 프로필만 (없음 NotFound · 오류 = 만들지 않음 · 미검증 = 경고 출력) [계획] textureMaxSize ·
  플랫폼별 텍스처 변환 · 압축 (측정 뒤)
9 게임 UI (v0.7 M3-T1 — U1 ~ U8, ui/model · ADR-0101, 검사에만): 팩 presentation/ui 의 styles.json · 문서. U1 형식 · U2 id (문서 =
  "<팩>.<파일 이름>", 노드 id · 겹침) · U3 모르는 요소 · 키 · U4 바인딩 식 · U5 없는 스타일 · 문자열 키 (경고) · U6 없는 신호 · 행동 ·
  ui 대상 · U7 상한 (노드 512 · 깊이 16 · 문자열 1 KiB, 게임마다 문서 32 · 노드 4,096) · U8 없는 material (경고 — 팩 materials.json ·
  엔진 에셋 루트, sbx 는 실행 파일 옆 assets/). 요약 "게임 UI: 문서 N · 노드 M". 문자열 표 (v0.7 M4-T1 (1) — ui/strings): presentation/strings/<로케일>.json —
  파일 이름 · 같은 로케일 U2 · 키 이름공간 U2 · 상한 U7 · 문서의 없는 "@<키>" U5 · 빠진 번역 U5 (경고), 요약 "문자열 표: 로케일 N · 키 M".
  [계획] 바인딩의 컴포넌트 칸 존재 (엔진 · 스크립트 컴포넌트 표 — 식 모양만 본다)
```

## 6. v0.3 ~ v1.0 (요약 — 들어갈 때 이 장을 마일스톤으로 쪼갠다)

```text
v0.3 GenesyraScript   D-01 언어 부분집합(숫자 i32/f32/f64 · 예외 · GC 없음 · import) → D-04 Host API 단일 정의(IDL) → D-03 동적 풀
                     → 바이트코드 · 검증기 · VM(fuel · 메모리 · 스택) → ScriptSystemAdapter(Stage 고정) → .d.ts SDK → Mana 예제
                     · 파서/타입 검사기를 직접 쓸지 TS 컴파일러(Node, 빌드 체인만)를 쓸지는 D-01 에서 (게임 실행 파일에 JS 런타임 없음)
v0.4 Package Manager  매니페스트 dependencies · 잠금 파일 · 로컬/Git 소스 · 충돌 · 순환 · 다이제스트, sbx CLI (init/add/remove/update/build/test)
v0.5 Creator Alpha    템플릿 3종 · 패키지 빌드 · 설치 UX · 오류 보고 · A 제작 → B 실행 E2E
                      + 게임 UI · 게임플레이 API · 리플레이 뷰어 · 다국어 · 키 설정 기반 · 충돌 로그 · 안전 모드 (6.6, ADR-0078)
v0.6 Hub              계정 · 레지스트리 · 불변 릴리스 · GitHub 연동 (D-06 저장소 경계)
                      + 게임 검색 · 목록 · 프로필 · 패키지 · 게임 신고 · 차단 · 패키지 분석 · UI 시각 편집 · 물리 · 경로 API
                      + Runtime v2: onPrePhysics (8b) · PhysicsCommand · layer · mask · 충돌 · 트리거 이벤트 · client 수명주기 · onAction ·
                        onRender (Draw) · 타이머 · defineState · Capability 실행 검사 (23 2장)
                      + 트랙 B Closed Creator Alpha: Editor Services · Asset Browser · UI Designer · Prefab 오버라이드 · 재생 디버거 ·
                        서버 + N 테스트 · 지연 모의 · 사용성 시험 (23 2.1장, ADR-0092)
v0.7 Multiplayer      보안 전송 (D-07) · Directory · Room · JoinTicket · 자체 서버 등록 · 무료 세션 (D-08)
                      + 플레이어 데이터 (서버 API) · 친구 · 초대 · 파티 · 원격 관전 · 방 안 신고 · 음소거 · 공식 세션 결과 기록
                      + Runtime v2: Client 고정 Tick · InputFrame · 예측 · 맞춤 (게임마다 선택 — ADR-0087, 23 3장)
v0.8 Marketplace       Entitlement · 결제 대행 · 정산 장부 · 상시 호스팅 (D-09) — 테스트 모드로만
                      + 업적 · 통계 API · 플레이 분석 (동의) · 추천 · 리플레이 공유 · 등급전 · 레이팅 · 순위표 (v0.7 에서 옮김 — ADR-0088)
                      + Runtime v2: NetworkModule (서버만 — 24 X1 ~ X5) · Substep · CCD · 재질 · 에셋 스트리밍 (23 4장)
v0.9 Business          팀 ACL · CI/CD · 승인 · 감사 (D-10)
                      + 서명 자동 업데이트 · 되돌리기 · 운영 콘솔 · 도구 다국어
                      + 성능 회귀 CI · 권장 사양 자동 분석 · (측정 조건부) ECS 단계 안 병렬 · 스크립트 Worker (23 5장)
v1.0 GA                호환성 표 · 마이그레이션 가이드 · 보안 감사 · 데모 3종 + 접근성 점검 · 게임플레이 API 동결
                      + 콜백 · Capability · Context 동결, 플랫폼 매트릭스 판정 (실제로 돈 환경만 "지원")
배치 근거   21 2 · 4장, ADR-0082 · ADR-0088 (계정 · 신뢰할 서버가 필요한 기능은 그 뒤에, 등급전 · 순위표 v0.8). JIT/AOT 는 v1.x 검토
            (ADR-0081). 작업 단위 · 의존 · 출시 기준은 23 · 24
```

### 6.1 열린 결정 (초안 04 3장 + 이 저장소)

| 번호 | 결정                                                              | 기한         | 상태                                       |
|------|-------------------------------------------------------------------|--------------|--------------------------------------------|
| D-01 | GenesyraScript 숫자 타입 · 예외 · GC · import 부분집합             | v0.3 진입 전 | 결정 — 자체 컴파일러 · number(f64) · i32 · 예외 · GC · 전역 상태 없음 (ADR-0056) |
| D-02 | GamePackage 직렬화 · 서명 · 압축                                  | v0.2 종료 전 | 결정 — 자체 컨테이너 · SHA-256 · 압축 · 서명 없음 (ADR-0054) |
| D-03 | 사용자 Component 스키마의 동적 풀                                 | v0.3 초기    | 결정 — 상수 스키마 · 바이트 배치 풀 · 이름 순 · 같은 방문자 · 콘텐츠마다 카탈로그 (ADR-0059) |
| D-04 | Script SDK / Host API 단일 정의 (IDL)                             | v0.3 초기    | 결정 — C++ 표 하나 → 검사 · 로드 · 바인딩 · d.ts (ADR-0057) |
| D-05 | SemVer 충돌 해결 · 범위 문법 확장 · 유료 패키지 EULA              | v0.4 초기    | 결정 — 팩 id 마다 한 버전 · 소스 = 버전 · 범위는 확인 · "~" "*" 추가 · EULA 는 v0.8 (ADR-0071) |
| D-06 | GitHub 연동 범위 · 서비스(Hub · Cloud)를 둘 저장소                | v0.6 초기    | 열림                                       |
| D-07 | 공개 네트워크 보안 전송 · NAT                                     | v0.7 진입 전 | 열림 (R6)                                  |
| D-08 | 무료 세션 자원 · 릴레이 비용 한도                                 | v0.7 초기    | 열림                                       |
| D-09 | 판매 국가 · 수수료 · 환불 · 정산 사업자                           | v0.8 진입 전 | 열림                                       |
| D-10 | Business 좌석 · CI 할당 · SLA                                     | v0.9 초기    | 열림                                       |
| D-11 | 플레이어 행동 모델 (유닛 명령 · 직접 조작, 지연 체감 — 예측 없음) | v0.2 M3 전   | 결정 — 콘텐츠 PlayerAction 부터 (ADR-0045) |
| D-12 | 게임 UI 런타임 · 렌더 백엔드 · GraphicsUI 의존                    | v0.5 진입    | 결정 — 팩의 선언형 문서 · 독립 타깃 · ImGui 그리기 목록 백엔드 · GraphicsUI 기다리지 않음 (ADR-0079) |
| D-13 | 스크립트의 엔진 컴포넌트 · 구조 변경 권한                         | v0.5 진입    | 결정 — 접근 표 · 호출 버퍼 → ECB · 상한 · 신호 선언 (ADR-0080) |
| D-14 | 오디오 출력 백엔드 (직접 · 서드파티)                              | v0.5 M2-T6   | 닫힘 — v0.5 소리 이벤트 · Null, 출력 · sounds.json 은 v0.6 (ADR-0095) |
| D-15 | 서비스 데이터 (영구 저장 · 순위 · 업적) 의 신뢰 경계               | v0.5 계획    | 결정 — 계정 · 신뢰할 서버 뒤 (v0.7), 자체 서버 결과는 공식에 안 넣음 (ADR-0082) |
| D-16 | 스크립트 실행 방식 (Interpreter · JIT · AOT)                      | v0.5 계획    | 결정 — Interpreter 유지 · IScriptExecutor 계약 · 프로파일 먼저, JIT/AOT v1.x (ADR-0081). 경계 · 프로파일 구현 ✅ v0.9 M6-T4 (ADR-0125 · 0127) |

### 6.2 v0.3 GenesyraScript — 마일스톤 · 태스크 (ADR-0056 언어 · ADR-0057 Host API)

초안 roadmap/v0_3: 언어 부분집합 규범 동결, defineComponent · defineSystem · .d.ts SDK, 동적 Component 스키마 · 풀 (Inspector ·
세이브 · 복제), IServerContext · IClientContext · Host 함수 표 · 권한, 라이프사이클 콜백, ScriptSystemAdapter → SystemScheduler
(명령은 ECB · 승인된 API), 연료 · 메모리 · 스택 · 질의 · 이벤트 제한 · 불법 바이트코드 거부, IDE · 시험 · 프로파일 기본.

```text
M1 언어 앞단 (실행 없음)
  T1 ✅ 규범 문서 19-SANDBOXSCRIPT (낱말 · 문법 · 부분집합 S3xx · 진단), 모듈 script/ = GenesyraScript (Foundation 만 — 링크 ·
        include 경계 검사), 렉서 · 파서 → AST (ASI = JS 규칙, 회복, 깊이 · 오류 상한), 진단 "파일:줄:열: 오류 Sxxx — …"
  T2 ✅ 타입 검사 · 이름 해석 (script/lang/Checker → Program — 마디마다 타입 · 가리키는 것 · 상수값): import 그래프 (같은 팩 ·
        "sandbox", 없는 파일 · 순환 S416), 최상위 = 기본 타입 상수식, number · i32 · enum 규칙과 상수 접기, null 좁히기 (대입 없는
        이름만), 흐름 (모든 길 return · switch 떨어짐), 반환 타입 추론, 금지 이름. Host 표 script/api 의 첫 항목 ctx.tick ·
        ctx.log + 지문 (컴포넌트 읽기 · 질의는 컴포넌트 타입과 함께 M3 로)
  T3 ✅ 코드 생성 (검사한 Program = 타입 있는 IR → bc::Module) · .sbc 형식 1 (Host 표 지문) · 검증기 (선형 — 타입 · 번호 ·
        끝 명령 · import 서명), 비트 뒤집기 · 잘림 · 일부러 틀린 모듈 시험 (ADR-0058)
  → M1 완료 (2026-10-21): 소스 → 파싱 → 검사 → 바이트코드 → 검증 (실행은 M2)
M2 VM · Host API
  T1 ✅ 인터프리터 (script/vm/Interpreter): 레지스터 프레임 · 호출마다 새 아레나 · 예산 (연료 · 깊이 · 칸 · 아레나 · 배열 ·
        문자열) · 트랩 10 종, JS 수 규칙 (script/vm/Numbers — ToInt32 · Number#toString · round · pow · min/max · UTF-16 길이,
        검사기 접기와 공용), IHost (가짜 Host 로 시험)
  T2 ✅ 바인딩 core/script (hostBindings 명시 목록 + checkHostBindings 계약 검사 · ScriptHost — 호출마다 ctx 핸들, 지난 ·
        위조한 ctx 는 HostError), sandbox.d.ts 생성기 (script/sdk · sbx sdk) · sdk/sandbox.d.ts 골든 시험. GenesyraCore 가
        GenesyraScript 를 링크한다. 호출 단위 쓰기 버퍼는 쓰기 항목이 처음 생기는 M3 로 옮겼다 (지금 항목은 읽기 · 로그뿐)
  → M2 완료 (2026-10-26): 소스 → 바이트코드 → 검증 → VM 실행 ↔ 엔진 Host (계약 검사), IDE 용 sandbox.d.ts
M3 사용자 Component (D-03 — 태스크 넷으로 나눴다: 정의 · 로드 · Host · 마이그레이션)
  T1 ✅ ADR-0059 (D-03): defineComponent → 상수 스키마 (검사기 — 필드 종류 i32 · f32 · f64 · bool · vec2 · entity · enumOf, 기본값 ·
        범위 · 플래그, 이름 순, S424 · S425) → script/api/ComponentSchema → core/ecs 동적 컴포넌트 (바이트 배치 풀, 내장 방문자로
        같은 JSON · 해시 · 복제 형식 — 같은 C++ 컴포넌트와 바이트 단위 시험) → catalog.addDynamic (ComponentInfo 함수 칸 =
        std::function, 세이브 벤치 그대로). sandbox.d.ts 에 defineComponent · field · Vec2 · ComponentRef
  T2 ✅ 콘텐츠 로드 0 단계: 팩마다 scripts/ 컴파일 (진단 = 콘텐츠 문제 "팩/scripts/a.ts:줄:열: 오류 Sxxx"), 콘텐츠마다 카탈로그
        (ContentDatabase::worldCatalog — 엔진 + 스크립트 컴포넌트, 겹치는 id 는 V1) 를 Prefab 검사 전에. SimulationWorld ·
        loadWorld · ClientWorld · 에디터 (NetworkSession::catalog) 가 그 카탈로그로 → Prefab 생성 · 명령 편집 · WorldHash ·
        세이브/로드 · 복제 (같은 바이트) 시험, 스크립트 없는 콘텐츠로 열면 Opaque. sbx check · 패키지 · 서버 · 헤드리스 클라이언트
        실행 확인
  T3 ✅ ADR-0060: Host 표 ctx.read · has · query (Entity[] — saveId 순) · write (값 통째) — 제네릭 ABI (T 는 ComponentRef 인자),
        ComponentRef<T> 타입 · LOADK · 컴포넌트 표 (.sbc 형식 2), VM 의 칸 펼치기 · 만들기 (잎 모양 검사), ScriptHost 의 호출마다
        개체 핸들 표 · 호출 단위 쓰기 버퍼 (read-your-writes · 범위 · 유한 검사 · 트랩이면 버림 — M2-T2 에서 옮김)
  T4 ✅ ADR-0061: 스키마 version 이 오른 세이브를 자동으로 옮긴다 (persist::migrateScriptComponent — 뺀 필드 버림 · 경고, 더한
        필드 기본값, 정수인 실수만 정수로, 그 밖은 엄격한 읽기가 "마이그레이션 뒤 읽지 못했다"), 되돌린 스크립트 = VersionMismatch,
        같은 version 에서 필드 빼기 = 실패 (version 을 올린다), 더하기만 = 기본값 + 경고. 옮기면 해시 비교를 건너뛴다
  → M3 완료 (2026-10-26): defineComponent → 콘텐츠의 카탈로그 → Prefab · 명령 · Inspector · 세이브/로드 · 복제 · WorldHash,
    스크립트의 읽기 · 질의 · 쓰기 (버퍼), 스키마 version 마이그레이션
M4 Script System
  T1 ✅ ADR-0062: export default defineSystem({ id, domain?, intervalTicks?, onTick(ctx) { } }) — 검사기 (Program::systems, 메서드 =
        함수 하나, S426 · S427), .sbc 형식 3 시스템 표 (id 순 · 서명 검증), 콘텐츠 ScriptPrograms (팩 사이 같은 id V1), 단계 16b
        (Native System 뒤 · 17 앞) ScriptSystemAdapter — (팩 순서, id) · 틱 % intervalTicks, 트랩이면 그 호출만 버림. 시스템 없는
        월드 = 골든 그대로, 세이브 → 로드 해시 일치 (상태 없음)
  T2 ✅ ADR-0063: 단계 17d (17c 뒤) — onStart (Running 이 된 틱 · 세션 없으면 틱 1) · onEvent · onStop (Finished 가 된 틱).
        구독 events { death · spawn · areaEnter (min · max) · score } + tags (콘텐츠 태그 — 로드가 풀고 없으면 V7), 이벤트는 그 틱
        안에서만 (트리거와 같은 단계 0 스냅숏 · Died · EntitySpawned), onEvent(ctx, e: GameEvent) — VM 구조체 인자, 예산 eventsPerTick
        (기본 256) · 틱 4096 (cut), 이어짐 없음 (콜백은 이벤트를 내지 않는다). .sbc 형식 4 (콜백 · 구독), onTick 은 선택
  T3 ✅ ADR-0064: 호출 예산 (VM + Host 호출 65,536 · 질의 · 쓰기), 틱 연료 4,000,000 (넘으면 "예산" · "건너뜀" — 트랩 정책 밖),
        ctx.log 틱 256 줄, 트랩 3 번 이어지면 시스템을 끈다 — 이어진 트랩 · 꺼짐은 세이브 world.json scriptSystems (팩 바이트코드
        digest 가 다르면 다시 켠다), 시스템별 통계 + 서버 · sbx_sim_check 끝 줄
  → M4 완료 (2026-10-26): defineSystem → 단계 16b onTick · 17d onStart · onEvent (죽음 · 생성 · 영역 · 점수) · onStop, 예산 ·
    트랩 정책 · 통계 — 스크립트 상태 없이 세이브 → 로드 · 복제 · 해시가 맞다
M5 도구 (2026-10-26 — T1 을 둘로 나눴다: CLI 와 에디터. T3 을 둘로 나눴다: 클라이언트 스크립트와 프로파일)
  T1 ✅ ADR-0065: sbx new 가 sdk/sandbox.d.ts · tsconfig.json (generateTsconfig) 을 만든다, sbx check 의 스크립트 요약 · 시스템 목록 ·
        P6 경고 (낡은 · 없는 SDK 선언, JSON 아닌 tsconfig) — 진단 S* · V1 · V7 은 M3-T2 부터 콘텐츠 문제로 나온다
  T2 ✅ ADR-0066: 오버레이 종류 Script (id = 팩.경로, 값 {id, source}, 프로토콜 13) — 로더가 팩을 다시 컴파일 (컴포넌트 정의는
        그대로 — V11), 월드가 그 틱부터 새 어댑터, 세이브 overlay/scripts/. 에디터 "콘텐츠" 창 "스크립트" — 소스 편집 · 검사 (오류
        줄) · 적용 · 새 파일 틀
  T3 ✅ ADR-0067: defineSystem({ domain: "client", onUpdate(ctx: ClientContext) }) — Host 표 client.tick · frame · dt · read · has ·
        query (복제 월드, netId 순) · label · print (효과 display), .sbc 형식 5 (도메인 · onUpdate), 바인딩 계약은 도메인마다, 서버는
        client 시스템을 건너뛴다. ClientScriptSystems (프레임 연료 2,000,000 · 트랩 3 번이면 끔 — 메모리에만) ← NetworkSession,
        개체 위 글자 · "스크립트" 칸 (apps/client/ui/ScriptPanel), 헤드리스 끝 줄
  T4 ✅ ADR-0068: 진단 시계는 주입 (core/script/ScriptClock — 서버 · 클라이언트가 넣고, 엔진은 시계를 모른다 · 결과 · 해시 그대로),
        시스템마다 시간 합 · 최대, ServerStats 의 스크립트 표 (창의 호출 · 연료 · 시간 + 누적 트랩 · 예산 · 최대, 64 줄 — 프로토콜 14),
        "스크립트 프로파일" 패널 (서버 · 클라이언트 표), 끝 줄 · sbx_net_probe 에 시간. sbx_bench 스크립트 단계는 M6-T1 로
  → M5 완료 (2026-10-27): sbx new · check 의 SDK, 에디터에서 스크립트를 고쳐 바로 적용, client 시스템 (읽기 · 화면 글자), 서버 ·
    클라이언트 스크립트 프로파일 — 게임을 돌리면서 쓰고 · 고치고 · 재는 루프
M6 E2E · 회귀 (2026-10-27 — T1 을 셋으로 나눴다: 데모 E2E · 보호 시험과 벤치 · 버전 종료, ADR-0069)
  T1 ✅ ADR-0069: 데모 samples/mana_regen — eco.mana 컴포넌트 · server 시스템 regen (15 틱마다) · newborn (spawn 이벤트) · client
        시스템 hud · 마나를 쓰는 행동 eco.energize (R). 스크립트가 든 콘텐츠 루트로 sbx new (시작 월드의 토끼가 마나를 가진다),
        playthrough.json (8 배속 · 기운 주기 · 1800 틱 · 툴체인별 해시). CTest sample_mana_regen (헤드리스 서버 = 로컬 플레이 —
        프로젝트 · 패키지, 끝 줄의 스크립트 시스템 · 트랩 0), unit_core test_mana_regen_sample (두 번 같다 · 기운 주기 받아들여짐 ·
        세이브 → 로드 해시 · 복제 월드의 마나 = 서버 · client 글자 · Inspector 값 · 편집)
  T2 ✅ ADR-0070: 보호 시험 — 무한 루프 · 무한 재귀 · 메모리 폭탄이 그 시스템만 끄고 끝 해시 = 그 시스템이 없는 콘텐츠 (server ·
        client), 권한 세 겹 (검사기 · 검증기의 엔진 이름공간 거절 (새 규칙) · Host), 핸들 · ctx 위조 퍼즈, 바이트코드 변형 퍼즈 3,000
        (찾은 검증기 범위 밖 읽기를 고침). sbx_bench script.regen (10k 매 틱 읽기 · 쓰기 ≈ 9.9 ms/틱 — 14 7.13)
  T3 ✅ 버전 종료: 요구사항 done / deferred / removed (6.3 · 릴리스 노트), 제품 버전 0.3.0, 미룬 것의 버전 재할당
  → M6 완료 · v0.3 완료 (2026-10-27): 0.3.0
```

v0.3 완료 기준 (초안 5장 → 자동 검증): 스크립트로 Mana Component · Regeneration System (M6-T1), 자동 완성 · Inspector ·
세이브/로드 · 복제 (M3 · M5), 실행량 초과 · 권한 위반 · 결정론 위반 · VM 크래시 보호 (M2 · M4 · M6), VM 과 Native 의 API 스키마
계약 자동 검사 (M2-T2 — 바인딩 등록 검사 + d.ts 골든). 기존 det_* · 골든 회귀 없음 (스크립트 없는 월드).

### 6.3 요구사항 검토 (v0.3 M6-T3 — 판정과 근거는 [릴리스 노트](releases/v0.3.0.md) 4 · 5장)

```text
done      요구 1 · 3 · 4 · 5 · 7 (언어 규범, 동적 컴포넌트 · Inspector · 세이브 · 복제, Server · Client 컨텍스트 · Host 표 · 권한,
          라이프사이클 다섯, 예산 · 불법 바이트코드 거부), 요구 2 · 8 의 대부분 (defineComponent · defineSystem · d.ts, tsc IDE ·
          프로파일), 완료 기준 1~4, 데모 (samples/mana_regen), DoD 1~4
deferred  스크립트의 생성 · 파괴 · 붙이기 (ECB) · 엔진 컴포넌트 · ctx.random (v0.5), client 명령 · 입력 · 그리기 (v0.5), 엔진
          컴포넌트 d.ts (v0.5), 디버거 · 스크립트 시험 실행기 · 언어 서버 (v0.5), 함수별 프로파일 (v0.5), Host 경로 최적화 (조건),
          바이트코드 배포 · 커버리지 퍼즈 · 스크립트 의존 (v0.4), 스크립트 GameMode (v0.5) …
removed   따로 된 Typed IR 층 (→ 검사한 Program, ADR-0058), SystemScheduler 의 System 으로 (→ 고정 단계 16b · 17d, ADR-0062),
          매니페스트 scriptApi 키 (→ .sbc 머리의 Host API 버전 · 지문), Native JIT (이 버전 밖)
골든      kSimVersion 4 그대로 — 스크립트는 콘텐츠에 스크립트가 있을 때만 돈다 (det_* · 리플레이 · v0.2 데모 해시 그대로)
```

### 6.4 v0.4 Package Manager — 마일스톤 · 태스크 (ADR-0071)

초안 roadmap/v0_4: 매니페스트 · SemVer · 이름공간 stableId · 라이선스, sbx init/add/remove/update/build/test, 로컬 · Git · 오프라인 캐시
소스, 의존 그래프 · 충돌 · 잠금 파일 · digest, Feature Bundle Export/Import, 설치 뒤 자동 완성 · 에디터 팔레트, 해시 · 바이트코드 검사 ·
설치 훅 금지. 완료 기준: 남의 Inventory Feature 설치 → 빌드 → 테스트 플레이, 깨끗한 머신에서 같은 잠금 파일 = 같은 game digest,
충돌 · 악성 매니페스트 · 깨진 파일 거부와 설치 되돌리기.

```text
M1 패키지 정체성 (패키지 = 콘텐츠 팩)
  T1 ✅ pack.json: license (SPDX 식 모양) · dependencies {팩: 범위 | {version?, path} | {version?, git, rev}} (requires 와 같은 뜻
        — 로드 순서 · 팩 경계, 소스는 기록만), 범위를 적은 의존은 찾은 팩의 version 이 SemVer · 범위 안 (V12), SemVer 범위 "~" · "*"
        (core/content/PackManifest, 11 1.3)
  T2 ✅ 프로젝트 매니페스트 schemaVersion 3 dependencies (1 · 2 도 읽는다 — 새 프로젝트는 3), 의존 팩을 content.packs 와 함께
        불러오기 (loadedPacks — 검사 · 열기 · .sbpkg · WorldSource), 범위 확인 · 모양 P7, sbx check 의 "의존:" 요약 줄 (18 5.2)
  → M1 완료 (2026-10-27): 팩 · 프로젝트가 버전 · 라이선스 · 의존 범위를 적고 로더 · 검사가 확인한다 (소스에서 받기는 M2)
M2 소스 · 캐시
  T1 ✅ core/package/PackSource — 패키지 digest (packageDigest 그대로, 팩 폴더 기준 경로 · .git 빼기), 훑기 거절 (링크 · 장치 ·
        경로 규칙 · 4,096 개 · 16 MiB · 256 MiB), 로컬 소스 (적은 쪽 기준 경로 · id 확인), 사용자 캐시 <cache>/packages/<digest 앞
        16>/ (임시 → 다시 훑기 → 이름 바꾸기, 고쳐지면 다시) · 오프라인 찾기, sbx digest (09 10장)
  T2 ✅ ADR-0072: Git 소스 — core/package/GitSource (실행기 주입) + tools/sbx/Process (셸 없이 CreateProcessW · posix_spawnp),
        url · rev 모양 거절 ('-' · 공백 · "::" · ".."), clone --no-checkout → checkout --detach → rev-parse (푼 커밋), 뿌리 = 팩 → 캐시,
        sbx fetch. 시험은 로컬 bare 저장소 (태그 · 커밋 · 없는 rev · 다른 id)
  → M2 완료 (2026-10-27): 로컬 폴더 · Git 태그 · 커밋 · 캐시 (오프라인) 에서 팩을 받아 digest 로 고정할 수 있다
M3 해결 · 잠금 · 설치
  T1 ✅ core/package/Resolve — 매니페스트 dependencies 에서 너비 우선 (content/ · path · git 소스, pack.json 의 dependencies ·
        requires), 팩마다 한 버전 (같은 digest 면 하나 · 다르면 충돌 · 프로젝트 고정이 이긴다), 모든 범위 확인, 순환 · 모양 · Git
        패키지의 path 의존 거절, 오류는 모두 모은다 (누가 무엇을), sbx resolve (09 11장)
  T2 ✅ ADR-0073: core/package/Lockfile — sandbox.lock (lockVersion 1, 팩 id 순 — version · license · 소스 · digest (path · git
        팩만 — content/ 팩은 잠그지 않는다) · dependencies, 모양 오류 모두), core/package/Install — 설치 트랜잭션 (staging 에 복사 →
        digest → 콘텐츠 검사 → 이름 바꿔 끼우기 + 잠금 원자적 쓰기, 실패면 그대로), ContentLoader 여러 루트 (content/ 다음
        .sandbox/packages), 열기 · 검사 P8 (잠금 모양 · 고친 · 남는 · 잠금 없는 설치 → 설치 폴더를 읽지 않는다), .sbpkg 가 잠금 ·
        설치 팩을 담는다 (09 12장)
  T3 ✅ ADR-0074: sbx install (잠금 그대로 — 캐시 digest → 소스가 잠금과 같을 때만, 없으면 해결해서 만든다) · update [팩] (팩을
        주면 다른 설치 팩은 그대로) · add <팩> (--path | --git --rev, --version — 매니페스트는 설치가 성공한 뒤에) · remove <팩>,
        열기 · 검사 P8 에 매니페스트와 어긋난 잠금 · 설치하지 않은 path · git 의존 (서버 · 클라이언트 · sbx check 가 같은 확인),
        CTest project_install (09 12장, 15 7장)
  → M3 완료 (2026-10-27): 남의 팩을 sbx add 로 설치하고, 잠금 하나로 다른 폴더 · 오프라인에서 같은 설치를 만들며, 고친 · 어긋난
    설치는 열기 전에 거절한다
M4 Feature Export / Import
  T1 ✅ ADR-0075: import { X } from "@<팩>/<경로>" — 직접 의존 팩만 (아니면 · 모양 · 없는 파일 S416), 정적 링크 (로더가 의존 팩의
        스크립트를 "@<팩>/…" 로 함께 넣고 검사기는 import 로 닿는 파일만 링크 — 함수는 가져오는 팩의 모듈로, 컴포넌트 등록 ·
        시스템 실행 · export 는 정의한 팩의 것, 의존 팩의 진단은 한 번), tsconfig.json paths "@<팩>/*" (sbx install · add 가 만든
        그대로의 파일만 갱신 — refreshTsconfig, sandbox.d.ts 는 그대로) (19 5 · 14장)
  T2 ✅ ADR-0076: sbx test <프로젝트> (검사 → playthrough.json · tests/*.json 을 같은 프로세스에서 끝까지 · expect, 실패면 종료 1),
        sbx new --pack <폴더> --id <팩> [--license] (컴포넌트 · 함수 · 시스템 · Prefab 틀 — 검사를 통과해야 제자리로, 기본 라이선스
        LicenseRef-proprietary), CTest project_pack (new --pack → add → check → test · 틀린 expect · 샘플 rabbit_guard)
        (2026-10-28 다시 나눔: 에디터 묶음은 T3 로 — 도구와 에디터를 한 커밋에 섞지 않는다)
  T3 ✅ editor/PackGroups — 배치 Prefab 목록 · 콘텐츠 창의 목록을 팩별로 (프로젝트 → 설치한 패키지 (version · license) → 팩 →
        기타, 묶음이 하나면 머리 없이) (10 2장)
  → M4 완료 (2026-10-28): 설치한 Feature 팩의 컴포넌트 · 함수를 게임 스크립트가 "@<팩>/…" 로 쓰고, 패키지 틀 · 시험 명령과
    에디터의 팩별 목록이 있다
M5 보안 · 재현
  T1 ✅ 거부 시험 test_package_rejects (충돌 · 설치 훅 (모르는 키) · id 바꿔치기 · 깨진 JSON · 스크립트 오류 · 큰 파일 · 경로 탈출 ·
        Git 원격 도우미 (git 을 띄우지 않는다) · 심볼릭 링크 — 거절되고 매니페스트 · 잠금 · 설치 폴더의 바이트 그대로 · 임시 폴더
        없음, 고친 캐시는 소스에서 회복), 깨끗한 머신 재현 CTest project_reproduce (다른 폴더 · 빈 캐시 · 같은 잠금 → 같은 game
        digest · 패키지 · 잠금 바이트, 바뀐 소스는 거절) (2026-10-28 다시 나눔: SBOM 은 패키지 형식을 바꾸므로 T2 로)
  T2 ✅ ADR-0077: 라이선스 요약 (SBOM) — .sbpkg 형식 2 index packs (팩마다 id · version · license · 팩 digest · 폴더, 팩 id 순).
        읽을 때 팩 digest 를 files 에서 다시 계산, 검증 · 풀기는 pack.json 과 견준다 (고친 요약은 열지 않는다), 형식 1 도 읽는다.
        sbx build "팩 n — <라이선스> <수>", sbx check <패키지> 팩마다 한 줄 (09 9장)
  → M5 완료 (2026-10-28): 나쁜 패키지는 설치 전에 거절되고 프로젝트는 그대로, 같은 잠금 = 같은 game digest (다른 폴더 · 빈 캐시),
    배포 패키지가 팩마다 라이선스 · 버전 · digest 를 확인할 수 있게 담는다
M6 E2E · 릴리스
  T1 ✅ 데모: samples/packages/inventory (Feature 패키지 1.0.0 MIT — 컴포넌트 inventory.bag · 함수 store · isFull · 시스템
        inventory.collect · Prefab inventory.crate) 를 samples/stash 가 sbx add --path 로 설치 (sandbox.lock 을 저장소에, .sandbox
        는 밖 — .gitignore), 게임 팩 stash 가 Prefab (stash.cart) · 스크립트 (stash.bonus — "@inventory/bag") 로 쓴다. 시작 월드는
        설치 뒤 클라이언트 Ctrl+S (검사 경고 0). playthrough.json (tick 900 · 해시). CTest sample_stash — 다른 폴더 · 빈 캐시
        install → sbx test → 헤드리스 서버 = 로컬 플레이 (프로젝트 · 게임 패키지)
  T2 ✅ 버전 종료: 요구사항 done / deferred / removed (6.5 · 릴리스 노트), 제품 버전 0.4.0, 패키지 명령 시간 (14 7.14)
  → M6 완료 · v0.4 완료 (2026-10-28): 0.4.0
```

v0.4 밖 (ADR-0071 9): Registry · 검색 · publish · 서명 (v0.6), 권한 선언 · 심사 (v0.7 이후), 원격 클라이언트의 패키지 받기 (v0.7),
여러 버전 공존 (하지 않는다), 유료 패키지 EULA (v0.8).

v0.4 완료 기준 (초안 5장 → 자동 검증): 남의 Inventory Feature 설치 → 빌드 → 테스트 플레이 (M6-T1 — sample_stash), 깨끗한 머신에서
같은 잠금 = 같은 game digest (M5-T1 — project_reproduce), 충돌 · 악성 매니페스트 · 깨진 파일 거부와 설치 되돌리기 (M3 · M5-T1 —
test_install · test_package_rejects). 기존 det_* · 골든 · v0.2 · v0.3 데모 해시 회귀 없음.

### 6.5 요구사항 검토 (v0.4 M6-T2 — 판정과 근거는 [릴리스 노트](releases/v0.4.0.md) 4 · 5장)

```text
done      요구 1 · 2 · 3 · 4 · 6 (매니페스트 · SemVer · 라이선스 · SBOM, sbx new · new --pack · add · remove · update · install ·
          build · test, 로컬 · Git · 캐시 소스, 그래프 · 충돌 · 잠금 · digest, tsconfig paths · 에디터 팩별 목록), 요구 5 · 7 의
          대부분 (컴포넌트 · 시스템 · 스크립트 · Prefab 의 Export / Import, 해시 · 바이트코드 검사 · 설치 훅 없음), 완료 기준 1~3,
          데모 (samples/stash + samples/packages/inventory), 위험 7-1 (팩마다 한 버전), DoD 1~4
deferred  패키지 에셋 (v0.5), 커버리지 퍼즈 (v0.5), 레지스트리 · publish · 서명 · 범위로 고르기 · .sbc 배포 (v0.6), Git monorepo ·
          얕은 받기 (v0.6), 외부 SBOM · 라이선스 호환 판정 (v0.6), 권한 선언 · 심사 · 원격 클라이언트의 패키지 받기 (v0.7), 설치
          확인 캐시 (조건)
removed   따로 된 sbx init (→ new · new --pack), 여러 버전 공존 (→ 한 버전), 범위로 고르기 (→ 소스 = 버전, v0.6 레지스트리와),
          VM 의 모듈 사이 호출 (→ 정적 링크, ADR-0075), path · git 의존을 content/ 에서 찾기 (→ 설치해야 연다, ADR-0074)
골든      kSimVersion 4 그대로 — 패키지는 콘텐츠 로드의 일 (det_* · 리플레이 · rabbit_guard · mana_regen 해시 그대로)
```

### 6.6 v0.5 Creator Alpha — 마일스톤 · 태스크 (ADR-0078 — 상세는 [20-CREATOR-ALPHA](20-CREATOR-ALPHA.md) 10장)

초안 roadmap/v0_5 의 요구 R1~R6 · 완료 기준 C1~C4 그대로 + 확장 X1 게임 UI (ADR-0079) · X2 게임플레이 API (ADR-0080) · X3 리플레이
뷰어 · X4 다국어 · 접근성 기반 (ADR-0083) · X5 실행 경계 · 함수별 프로파일 (ADR-0081). 현재 상태 · 근거는 21 1장.

```text
M1 진단 · 채널
  T1 ✅ 충돌 처리 (새 타깃 GenesyraCrash — SEH 미니덤프 · terminate · SIGABRT, POSIX 시그널) · 로그 고리 (256 줄) · 보고 묶음 ·
        민감정보 제거 (foundation/diag), --crash-test · SBX_REPORTS_DIR, CTest crash_report_server · client (20 7.1)
  T2 ✅ sbx doctor (진단 — 영역마다 문장 · 고치는 법: 엔진 범위 · 패키지 · 의존 · 설치 · 콘텐츠 · 환경) · sbx report (묶음 목록 ·
        보기 — 덤프 알림), 충돌 콜스택 · 문맥 (setContext), CTest project_doctor (20 7.2 · 7.3). GPU · 오류 화면은 [계획]
  T3 ✅ 사용자 설정 폴더 (client.json — uiScale · updateCheck · updateFeed, input.json) — 깨지면 옆으로 옮기고 알림, --safe-mode
        (설정 · 키 설정 · UI 배율 · 패키지 캐시 없이), 새 버전 알림 (GitHub Releases 형식 피드 파일 — URL 은 T4), "알림" 창,
        CTest client_safe_mode (20 7.5 · 7.6)
  T4 ✅ CI 녹색 (경고 = 오류 고침 · render_tests_warp · macOS from_chars — 다섯 잡 첫 통과, 13 8장), 배포 묶음 sbx_release
        (zip · 기호 · SHA-256, 실행 파일 옆 content/ · assets/ — io::dataDir), CI 아티팩트, 릴리스 피드 URL (시스템 curl —
        ADR-0084), CTest release_bundle
M2 게임플레이 API
  T1 ✅ 엔진 컴포넌트 접근 표 (script/api/EngineComponents — 7 항목) · 읽기 (server · client — 복제하는 것만) · d.ts · Host API
        지문, 검사기 S404 (쓰기 · 클라이언트의 서버 전용) · 검증기 (표에 없는 엔진 id 거절) (19 16.1)
  T2 ✅ 엔진 컴포넌트 쓰기 (Transform · Velocity · Movement · Health · Energy — 범위 = FieldMeta, 위치 · 목표는 경계 안으로
        자름, 쓰기 버퍼 → 호출 끝, 엔진 관리 거절) (19 16.1)
  T3 ✅ ctx.spawn · destroy · add · remove (호출 버퍼 → 월드 큐 → 16b · 17d 끝, 상한 64 · 256 · 1,024 — 버리고 셈, ABI
        EntityOrNull) (19 16.2)
  T4 ✅ ctx.random · randomInt (Purpose::Script — 시스템 id 마다 흐름, 한 틱 이어 씀) · ctx.near · nearWith (단계 4 색인 ·
        saveId 순) · ctx.time (19 16.3)
  T5 ✅ (1) ✅ game.owner (엔진 컴포넌트 · 접근 표 Owner — 골든 그대로 쟀다, kSimVersion 4). 남음 (조각마다 커밋):
        (2) ✅ onEvent "action" (GameEvent action · player · targets — 지문에 이벤트 표, 19 18장)
        (3) ✅ PlayerSignal · signals.json (perTick · V13) · 프로토콜 15 · onEvent "signal" (11 6.1장)
        (4a) ✅ 플레이어 표 (시뮬레이션 안 — 세이브 · 해시 밖) · 서버 명령 PlayerJoin · PlayerLeave · ctx.playerCount · playerId · playerRole (ADR-0093)
        (4b) ✅ 주인 적기 — actions.json spawn "owner": true · ctx.setOwner (ADR-0094 — kSimVersion 그대로) → M2-T5 끝
  T7 ✅ Runtime v2 계약 동결 — 콜백 표 script/api/Callbacks (예약 이름 → S426 [계획 vX]) · Host 표 capability 열 (지문) · 매니페스트
        network.model ("snapshot" 만) (23 1장 · ADR-0086 6, 19 26장)
  T6 ✅ client 입력 (keyDown · keyPressed · keyReleased · pointerX · pointerY) · send (PlayerSignal) · playSound (이벤트) — D-14 정함
        (ADR-0095: v0.5 이벤트 · Null, 출력 v0.6) → M2 끝
M3 게임 UI
  T1 [계획] ui/ 타깃 (GenesyraGameUI) · 문서 모델 · 검사 U1~U8 · sbx check
  T2 [계획] 배치 엔진 (앵커 · 크기 · 쌓기 · 목록 — 헤드리스 골든)
  T3 [계획] ImGui 그리기 목록 백엔드 · 클라이언트 층 · 입력 라우팅
  T4 [계획] 바인딩 (var · session · component@owned) · ctx.ui
  T5 [계획] 이벤트 (버튼 → 신호 · 행동 · 보이기)
  T6 [계획] 스타일 · 테마 · 배율
  T7 [계획] 에디터 UI 미리보기 · 편집
M4 다국어 · 접근성 기반
  T1 [계획] 문자열 표 · 로케일 대체 · 인자 · "@키"   T2 [계획] 폰트 대체 · 글자 늘어남
  T3 [계획] 키 다시 묶기 (설정 · 패널)              T4 [계획] UI 배율
M5 리플레이 뷰어
  T1 [계획] GenesyraClient --replay · 로컬 재생 · 결속   T2 [계획] 재생 · 멈춤 · 속도 · seek · 타임라인
  T3 [계획] --record (테스트 · 자동 플레이) · 보고 묶음에
M6 제작 UX · 템플릿 · 스크립트 개선
  T1 [계획] 첫 화면 새 프로젝트 · 열기 · 최근        T2 [계획] 템플릿 3종 (노코드 미니게임 + HUD · 스크립트 보드게임 · 생존)
  T3 [계획] 에디터 "패키지" 패널 · 설치 단추        T4 ✅ (v0.9) 오류 메시지 · 트랩 위치 · 함수별 프로파일 · IScriptExecutor
  T5 [계획] 튜토리얼 (docs/tutorials)
  (Studio 감사 2026-11-03 — ADR-0092: T1 P0, T3 에 누락 에셋 검사 · Build 화면)
  T6 [계획] 레이아웃 저장 · Studio 설정                T7 [계획] 자동 저장 · 크래시 복구 (P0)
  T8 [계획] 스크립트 편집기 자동 완성 · hover · 저장 위치 구분 (P0 — 프로토타입 script/lang/LanguageService ✅)
  T9 [계획] 프로젝트 에셋 · .meta · 가져오기 · .sbpkg 형식 3 (P0 — C1 차단 해소, ADR-0090)
M7 데모 · 릴리스
  T1 [계획] samples/omok (스크립트 규칙 · UI · 세이브)   T2 [계획] samples/hud_guard (노코드 + HUD)
  T3 [계획] A → B E2E (패키지 전달 · 빈 캐시 · 진단)     T4 [계획] 공개 Alpha 채널 · 외부 테스트 · 차단 목록
  T5 [계획] 버전 종료 0.5.0
M8 스크립트 표준 라이브러리 (ADR-0085 — 지원 매트릭스 19 25장, 상세 20 10장 Phase 8)
  T1 ✅ 분석 · 지원 매트릭스 · ADR-0085 · 계획 다시 쓰기
  T2 ✅ 내장 표 (script/vm/Intrinsics) · INTR (.sbc 형식 6) · T | undefined · Array 의 콜백 없는 메서드 (19 25.2)
  T3 ✅ 함수 참조 (Func · LOADFN — .sbc 형식 7) · 캡처 없는 화살표 · 콜백 메서드 9 (sort · find · findIndex · some · every ·
        filter · map · forEach · reduce) — 콜백은 같은 실행 루프 (연료 · 깊이 그대로) (19 25.2)
  T4 ✅ Map · Set (new · 타입 인자 · 넣은 차례 · for-of 커서 · Array.from · setUnion · setIntersection · setDifference —
        .sbc 형식 8) (19 25.3)
  T5 ✅ Stack · Queue · Deque (고리) · PriorityQueue (같은 우선순위 = 넣은 차례) · MinHeap · MaxHeap (전순서) · BitSet
        ("sandbox" 이름 내보내기 · d.ts class — .sbc 형식 9) (19 25.4)
  T6 ✅ 알고리즘 (sortNumbers · 이분 탐색 · 집계 · rotate · unique · partition · shuffle(씨앗)) · 수학 (clamp · lerp ·
        smoothstep …) · vec2 (19 25.5)
  T7 ✅ Graph (BFS · DFS · Dijkstra · pathTo · A* · 위상 정렬 · 연결 성분 — 고정 동점 · 일에 비례한 연료) (19 25.6)
  T8 ✅ 엔진 API — ctx.nearest · kNearest · inBox, ctx.requestPath · pathState · pathPoints · cancelPath (ai.path 위 —
        단계 8 제출 · 다음 틱 결과), ctx.raycast · overlap (core.collider 원) (19 25.7)
  T9 ✅ 예제 samples/stdlib_tour (인벤토리 · RTS AI · 보드 AI — sbx test · tsc) · 벤치 script.stdlib (14 7.15) ·
        안내 docs/tutorials/stdlib.md
순서      M1 ∥ M2 → M8 → M2-T5 (2) · (3) · (4) → T7 → T6 → M3 → M4 → M6 → M7, M5 는 M1 뒤 (20 10장 의존 그래프 · 진행 차례). 늦으면 미루는
          순서는 ADR-0078 6 (M8-T7 · T8 의 raycast 가 먼저 미뤄진다)
```

v0.5 완료 기준: 20 13.1 (C1~C4 · X1~X5 · R1~R6), 릴리스 차단: 20 13.2.

## 7. 문서 · ADR 계획

```text
지금      ADR-0039 범위 · 버전 줄, ADR-0040 GameProject 매니페스트, 00 (1 · 7장), 16 (2 · 6장 → 이 문서), 17, 13, 11 (프로젝트 폴더)
M1-T2 ✅  15 (실행 옵션), 08 (WorldSource), ADR-0041 (서버가 프로젝트를 여는 규칙)
M1-T3 ✅  08 (핸드셰이크에 게임 정체성 · 프로토콜 8), ADR-0042
M1-T4 ✅  15 (sbx), 17, 13, ADR-0043
M1-T5 ✅  10 9장, 15, 13, ADR-0044
M2-T1 ✅  11 (1 · 8 · 9장 GameMode), 18 5.2 (gameMode), ADR-0045 (D-11 포함)
M2-T2 ✅  03 2장 (17b GameRules), 04 6장 (simVersion 그대로), 02 (game.session), 17, 13, ADR-0045 구체화
M2-T3 ✅  08 (프로토콜 9 · 게임 진행), 10 7 · 9장 (권한 · "게임" 패널), 15 (--start-game), 03 4장, 17, 13, ADR-0046
M3-T1 ✅  11 (6 · 8장 PlayerAction · V9), 03 4장, 08 (프로토콜 10), 10 7 · 9장 ("행동" 패널), 13, 17, ADR-0047
M3-T2 ✅  11 (0 · 8 · 9장 점수 · 팀 · 스폰 지점), 03 (2 · 4 · 6.3장), 02, 04 (simVersion 이력), 10 9장 (점수 줄), 13, 17, ADR-0048
M3-T3 ✅  07 5장 (게임 키), 10 9장 (게임 키 · 카메라 처음 자리), 11 (0 · 1 · 9장 데모), 15 7장 (sbx new --mode · 데모), 02, 13, 17,
          ADR-0049
M4-T1 ✅  11 (1 · 8 · 10장 Trigger · V10), 03 6.4 (Trigger 와 Rule), 13, 17, ADR-0050
M4-T2 ✅  03 2장 (17c), 04 (simVersion 이력), 11 (0 · 10장 실행), 13, 17, ADR-0051
M4-T3 ✅  10 8장 (트리거 폼), 08 (프로토콜 11), 09 3장 (overlay/triggers), 11 10장, 13, 17, ADR-0052
M5-T1 ✅  08 (프로토콜 12), 10 9장 (테스트 플레이), 13, ADR-0053
M5-T2 ✅  09 2 · 9장 (GamePackage · 세이브 결속), 15 7장 (sbx build · --world 패키지), 13, 17, ADR-0054 (D-02)
M6-T1 ✅  13 5.1 (자동 플레이), 15 7장 (--script · --exit), 17 (samples/ · PlayScript), ADR-0055
M6-T2 ✅  releases/v0.2.0 (릴리스 노트 — 요구사항 판정), 18 (0 · 1 · 2 · 4 · 5.3장), 13 5.1, 16, 17, README (문서 지도)
v0.3 진입 ✅  ADR-0056 (D-01 언어) · ADR-0057 (D-04 Host API), 18 (0 · 1 · 3 · 6.1 · 6.2장), 03 6.4
v0.3 M1-T1 ✅  19-SANDBOXSCRIPT (규범), 01 2장 (GenesyraScript 타깃 · 경계), 04 4.6, 17, 13, README, AGENTS 4장
v0.3 M1-T2 ✅  19 (1 · 5 · 7 · 8 · 9 · 10 · 11장 — 타입 규칙 · Host 표 · 검사기 · S4xx), 17, 13
v0.3 M1-T3 ✅  19 (5 · 8 · 9 · 12장 — 바이트코드 · 검증기), 17, 13, ADR-0058
v0.3 M2-T1 ✅  19 (0 · 6 · 9 · 13장 — 인터프리터 · 수 규칙), 17, 13
v0.3 M2-T2 ✅  19 (0 · 9 · 14장 — Host 바인딩 · SDK), 01 2장 (Core → Script), 15 7장 (sbx sdk), 17, 13
v0.3 M3-T1 ✅  ADR-0059 (D-03), 19 (0 · 1 · 9 · 11 · 14 · 15장 — 컴포넌트 정의 · S424 · S425), 02 9.6 (동적 컴포넌트), 17, 13
v0.3 M3-T2 ✅  11 (1 · 1.2 · 8 · 11장 — 팩의 scripts/), 19 (0 · 15장), 02 9.6, 17, 13
v0.3 M3-T3 ✅  ADR-0060 (ADR-0057 4 · 초안 setField 를 대신), 19 (0 · 10 · 11 · 12 · 13 · 14 · 15 · 16장), 17, 13
v0.3 M3-T4 ✅  ADR-0061, 09 6장, 19 (0 · 15장), 13
v0.3 M4-T1 ✅  ADR-0062, 03 2장 (16b), 04 (simVersion 이력), 11 (8 · 11장), 19 (0 · 1 · 9 · 11 · 12 · 14 · 17장), 17, 13
v0.3 M4-T2 ✅  ADR-0063, 03 2장 (17d), 04 (simVersion 이력), 11 (8 · 11장), 19 (0 · 9 · 11 · 12 · 13 · 17 · 18장), 17, 13
v0.3 M4-T3 ✅  ADR-0064, 09 2장 (world.json scriptSystems), 15 (끝 줄), 19 (0 · 13 · 14 · 17 · 19장), 17, 13
v0.3 M5-T1 ✅  ADR-0065, 18 5.2 (P6), 15 7장 (sbx new · check), 19 14장, 17, 13
v0.3 M5-T2 ✅  ADR-0066, 08 (프로토콜 13), 09 3장 (overlay/scripts), 10 8장, 11 (오버레이 · V11), 19 (0 · 20장), 17, 13
v0.3 M5-T3 ✅  ADR-0067, 19 (0 · 9 · 10 · 12 · 14 · 17 · 19 · 21장), 10 9장 ("스크립트" 칸), 11 11장 (client 시스템), 15 (헤드리스 끝 줄),
               17, 13
v0.3 M5-T4 ✅  ADR-0068, 08 (프로토콜 14 — ServerStats 스크립트 표), 19 (0 · 9 · 19 · 21 · 22장), 10 9장 ("스크립트 프로파일" 패널),
               15 (끝 줄 · net_probe), 17, 13
v0.3 M6-T1 ✅  ADR-0069, samples/mana_regen/README, 19 (0 · 23장), 13 5.1 (sample_mana_regen), 15 7장 (데모), 17, README
v0.3 M6-T2 ✅  ADR-0070, 19 (0 · 12 · 24장), 14 (2장 script.regen · 6장 · 7.13), 13, 17
v0.3 M6-T3 ✅  releases/v0.3.0, 18 (0 · 1장 · 6.2 · 6.3 · 7 · 8장), 19 머리, README · docs/README (버전 표), 16
v0.4 계획 ✅   ADR-0071 (범위 · D-05), 18 (0 · 1 · 4장 · 6.1 · 6.4)
v0.4 M1-T1 ✅ 11 1.3 · V12 (pack.json), 18 4장 (범위 문법), 17, 13
v0.4 M1-T2 ✅ 18 5.2 (매니페스트 3 · P7), 15 7장 (sbx check 의존 줄), 13
v0.4 M2-T1 ✅ 09 10장 (digest · 캐시), 15 7장 (sbx digest), 17, 13
v0.4 M2-T2 ✅ ADR-0072, 09 10장 (Git), 15 7장 (sbx fetch), 17, 13
v0.4 M3-T1 ✅ 09 11장 (해결), 15 7장 (sbx resolve), 17, 13
v0.4 M3-T2 ✅ ADR-0073, 09 12장 (잠금 · 설치), 18 5.2 (P8), 15 7장 (sbx check 의존 줄), 17, 13
v0.4 M3-T3 ✅ ADR-0074, 15 7장 (sbx install · update · add · remove), 09 12장 (명령), 18 5.2 (P8), 17, 13
v0.4 M4-T1 ✅ ADR-0075, 19 (5 · 14장 — "@<팩>/…" import · tsconfig paths), 15 7장, 17, 13
v0.4 M4-T2 ✅ ADR-0076, 15 7장 (sbx test · new --pack), 13 5장 (자동 플레이 자리), 17, 13
v0.4 M4-T3 ✅ 10 2장 (팔레트 · 콘텐츠 창 — 팩별 묶음), 17, 13
v0.4 M5-T1 ✅ 13 (거부 시험 · 재현), 09 12장, 17
v0.4 M5-T2 ✅ ADR-0077, 09 9장 (.sbpkg 형식 2 — packs), 15 7장, 17, 13
v0.4 M6-T1 ✅ 13 5.1 (패키지 데모), 15 (실행), 17, README
v0.4 M6-T2 ✅ releases/v0.4.0, 14 7.14 (패키지 명령 시간), 18 (0 · 1 · 4장 · 6.4 · 6.5 · 7 · 8장), README · docs/README (버전 표)
v0.5 계획 ✅  20 (요구 · 설계 · 계획 · 시험 · 완료 기준), 21 (구현 상태 · 기능 12 종 · 배치), 18 (0 · 1장 · 6 · 6.1 · 6.6), ADR-0078~0083
v0.5 M1~M7    태스크마다 20 의 해당 장 + 규범 문서 (02 · 03 · 07 · 08 · 09 · 10 · 11 · 13 · 14 · 15 · 19) — 20 10장의 표
Studio 감사 ✅  25 · 26 · 27 · 28, audit/ (ENGINE-BENCHMARK · SANDBOX-GAP-MATRIX · ARCHITECTURE-REVIEW · ALPHA-READINESS · VERIFICATION-RESULTS),
              ADR-0089 ~ 0092, 18 (0 · 6 · 6.6 · 7), 20 10장 Phase 6, 21 1장, 23 (0.1 · 1.1 · 2.1 · 7 · 8), 24 (P5 ~ P8 · D3 · C3), 17, README
Runtime v2 계획 ✅  22 (설계) · 23 (로드맵) · 24 (보안 출시 기준), ADR-0086 ~ 0088, 01 5.4 · 03 2.x · 04 7.x · 07 5.x · 08 9.x · 19 26장 ([계획]),
              18 (0 · 6 · 6.6), 20 10장, 21 3 · 4장, platform 초안 머리 (현행 계획 링크)
```

## 8. 기준선 (2026-10-19, master f4a72c1)

```text
Linux clang 19 Debug (-Werror, Vulkan · MSL 셰이더) ctest -LE "balance|bench": 51/51 통과 (det 16 · unit 23 · client 7 · …)
GitHub master = f4a72c1 (git ls-remote 확인). Actions 결과는 이 환경에서 읽을 수 없다 (1.1)
v0.2 M1-T1 뒤: 같은 구성 55/55 (+ unit_project · project_minimal_validate · project_bad_manifest_rejected · _message)
v0.2 M1-T2 뒤: 58/58 (+ server_project_exit · server_project_invalid · client_local_project_headless)
v0.2 M1-T3 뒤: 59/59 (+ net_server_probe_project — 실제 UDP 로 Welcome.game)
v0.2 M1-T4 뒤: 61/61 (+ project_new_empty · project_new_from_scenario)
v0.2 M1-T5 뒤: 62/62 (+ server_project_saves_root)
v0.2 M2-T1 뒤: 62/62 (unit_content · unit_project 케이스 추가)
v0.2 M2-T2 뒤: 62/62 (unit_core 에 game 8 케이스, unit_ecs · unit_content 갱신 — 골든 해시 전부 그대로)
v0.2 M2-T3 뒤: 63/63 (+ project_game_start — sbx new → 모드 추가 → sbx check → 서버 --start-game)
v0.2 M3-T1 뒤: 63/63 (unit_core · unit_content · unit_client · unit_network 케이스 추가)
v0.2 M3-T2 뒤: Windows MSVC Debug 58/58 (render_tests_warp 제외 — 아래) · unit 케이스 +9 (test_game_score 5 · content 3 · client 1)
              render_tests_warp 는 이 기계에서 D3D12 Debug Layer 배리어 메시지로 실패 (doctest 28/28 통과, M3 는 render 를 건드리지 않음)
v0.2 M3-T3 뒤: Windows MSVC Debug 59/59 (render_tests_warp 제외, + project_demo_protect) · unit 케이스 +6
v0.2 M4-T1 뒤: Windows MSVC Debug 59/59 (render_tests_warp 제외) · unit_content +5 (test_trigger)
v0.2 M4-T2 뒤: Windows MSVC Debug 59/59 (render_tests_warp 제외) · unit_core +8 (test_trigger_run)
v0.2 M4-T3 뒤: Windows MSVC Debug 59/59 (render_tests_warp 제외) · unit_editor +4 (test_trigger_form) · unit_core +1 · unit_network 갱신 (프로토콜 11)
v0.2 M5-T1 뒤: Windows MSVC Debug 59/59 (render_tests_warp 제외) · unit_network +2 · unit_client +1 (프로토콜 12)
v0.2 M5-T2 뒤: Windows MSVC Debug 60/60 (render_tests_warp 제외, + project_package) · unit +7 (sha256 2 · package 4 · 결속 1)
v0.2 M6-T1 뒤: Windows MSVC Debug 61/61 (render_tests_warp 제외, + sample_playthrough) · unit +4 (play script 3 · server options 1)
v0.2 M6-T2 뒤 (0.2.0): Windows MSVC Debug 61/61 (render_tests_warp 제외) — sample_playthrough 가 패키지로도 (프로젝트 · 패키지 × 두 호스트)
v0.3 M1-T1 뒤: Windows MSVC Debug 62/62 (render_tests_warp 제외, + unit_script — 렉서 6 · 파서 10 케이스) · arch 픽스처 10 건
v0.3 M1-T2 뒤: Windows MSVC Debug 62/62 (render_tests_warp 제외) · unit_script +14 케이스 (test_checker — Host 표 · 경로 · 규칙별)
v0.3 M1-T3 뒤: Windows MSVC Debug 62/62 (render_tests_warp 제외) · unit_script +7 케이스 (test_bytecode — 역어셈블 기준 · 왕복 · 거절 · 비트 뒤집기)
v0.3 M2-T1 뒤: Windows MSVC Debug 62/62 (render_tests_warp 제외) · unit_script +8 케이스 (test_vm — 수 규칙 · 산술 · 배열 · 트랩 · Host · 결정성)
v0.3 M2-T2 뒤: Windows MSVC Debug 62/62 (render_tests_warp 제외) · unit_script +6 (test_script_host — 계약 · ctx · 로그 · d.ts 골든) · unit_tools +1
v0.3 M3-T1 뒤: Windows MSVC Debug 62/62 (render_tests_warp 제외) · unit_script +8 (test_components) · unit_ecs +5 (test_dynamic_component)
v0.3 M3-T2 뒤: Windows MSVC Debug 62/62 (render_tests_warp 제외) · unit_content +8 (test_script_content) · unit_network +1 (복제)
v0.3 M3-T3 뒤: Windows MSVC Debug 62/62 (render_tests_warp 제외) · unit_script +7 (test_component_host)
v0.3 M3-T4 뒤: Windows MSVC Debug 62/62 (render_tests_warp 제외) · unit_content +2 (test_script_content — 마이그레이션)
v0.3 M4-T1 뒤: Windows MSVC Debug 62/62 (render_tests_warp 제외) · unit_script +7 (test_script_systems)
v0.3 M4-T2 뒤: Windows MSVC Debug 62/62 (render_tests_warp 제외) · unit_script +9 (test_script_callbacks)
v0.3 M4-T3 뒤: Windows MSVC Debug 62/62 (render_tests_warp 제외) · unit_script +4 (test_script_budget)
v0.3 M5-T1 뒤: Windows MSVC Debug 62/62 (render_tests_warp 제외) · unit_project +2 (test_game_project — SDK 파일 · P6)
v0.3 M5-T2 뒤: Windows MSVC Debug 62/62 (render_tests_warp 제외) · unit_content +3 (test_script_overlay) · unit_editor +2 (test_script_editor) · unit_network +1 · 갱신 (프로토콜 13)
v0.3 M5-T3 뒤: Windows MSVC Debug 62/62 (render_tests_warp 제외) · unit_script +5 (test_client_scripts) · unit_client +1 (test_client_script_session) · 갱신 (.sbc 형식 5 · 지문)
v0.3 M5-T4 뒤: Windows MSVC Debug 62/62 (render_tests_warp 제외) · unit_script +1 (시계 — 해시 그대로) · unit_client +1 (프로파일 세션 · 패널) · unit_network +1 (ServerStats 표 · 프로토콜 14)
v0.3 M6-T1 뒤: Windows MSVC Debug 63/63 (render_tests_warp 제외, + sample_mana_regen) · unit_core +4 (test_mana_regen_sample) · unit_project 갱신 (요약의 client onUpdate)
v0.3 M6-T2 뒤: Windows MSVC Debug 63/63 (render_tests_warp 제외) · unit_script +5 (test_script_protection)
v0.3 M6-T3 뒤 (0.3.0): Windows MSVC Debug 63/63 (render_tests_warp 제외) · GenesyraTests 600 케이스 — 제품 버전만 바뀌었다
v0.4 M6-T2 뒤 (0.4.0): Windows MSVC Debug 67/67 (render_tests_warp 제외) · GenesyraTests 636 케이스 — 제품 버전만 바뀌었다
v0.5 M1-T1 뒤: Windows MSVC Debug 69/69 (+ crash_report_server · client) · unit_foundation +3 (test_diag)
v0.5 M1-T2 뒤: Windows MSVC Debug 70/70 (+ project_doctor) · GenesyraTests 645 케이스 (+6 test_diagnostics)
v0.5 M1-T3 뒤: Windows MSVC Debug 71/71 (+ client_safe_mode) · GenesyraTests 649 케이스 (+4 test_user_settings)
v0.5 M1-T4 (1) 뒤: Windows MSVC Debug 72/72 — render_tests_warp 를 다시 넣었다 (시험의 배리어 상태를 고침, v0.2 M3-T2 의
              "이 기계에서 실패" 는 시험 버그였다). CI 경고 = 오류 · Linux GCC · Clang (Docker) — 13 8장
v0.5 M1-T4 (3) 뒤: Windows MSVC Debug 73/73 (+ release_bundle). M1-T4 (4) 뒤 GenesyraTests 650 케이스
v0.5 M2-T1 ~ T3 뒤: Windows MSVC Debug 73/73 · GenesyraTests 655 → 658 → 664 케이스 (골든 해시 그대로)
v0.5 M2-T5 (1) 뒤: Windows MSVC Debug 72/73 — det_* 골든 그대로 (kSimVersion 4 유지), 실패 하나는 net_server_probe_smoke 포트 충돌 (혼자 다시 10/10)
v0.5 M8-T9 뒤: Windows MSVC Debug 74/74 (+ sample_stdlib_tour) — M8-T8 (2) (c651339) 뒤에도 74/74
CI (GitHub Actions — 로컬과 따로 적는다): 다섯 잡 녹색 11e11fe (run 41420046654) · de65518 (run 41425715934). 3322110 은 GCC · Clang
              -Wswitch 로 실패 → 0e1adab 에서 고침. c651339 (run 41430591689) 는 이 줄을 쓸 때 진행 중 (macOS 잡 통과)
```
