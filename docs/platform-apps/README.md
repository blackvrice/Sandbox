# 플랫폼 프로그램 분리 (APP-*)

> 시작 2026-12-02 · 브랜치 `refactor/graphics-ui-integration`. 요청: "Genesyra 통합 게임 플랫폼 아키텍처 재설계 및 프로그램 독립화".
> 기존 로드맵 ([roadmap/](../roadmap/README.md) — RT · ST · PS · RH · NG · UI) · IDE 작업 ([ide/](../ide/README.md) — IDE-P*) · GraphicsUI 리팩토링
> ([graphics-ui-refactor/](../graphics-ui-refactor/)) 을 초기화하지 않는다. 이 폴더의 태스크 ID 는 **APP-{단계}-{번호}** (A ~ G).

| 문서 | 무엇 |
|------|------|
| [PLATFORM_ARCHITECTURE](PLATFORM_ARCHITECTURE.md) | 목표 구조 · 프로그램 여섯 · 공통 라이브러리 · 지금 구현과의 차이 |
| [APPLICATION_BOUNDARIES](APPLICATION_BOUNDARIES.md) | 프로그램마다 책임 · 넣지 않는 것 · 지금 상태 (요구 항목별) |
| [MODULE_DEPENDENCIES](MODULE_DEPENDENCIES.md) | 지금 CMake 링크 그래프 · 목표 그래프 · 검사 규칙 · 위반 · 기술 부채 |
| [PROCESS_COMMUNICATION](PROCESS_COMMUNICATION.md) | 명령줄 · 우편함 IPC · 게임 프로토콜 · 디버그 프로토콜 · 공통 ID · 보안 |
| [PROJECT_FORMAT](PROJECT_FORMAT.md) | 지금 프로젝트 형식 (sandbox.project.json) · 요청 예시와의 대응 · 마이그레이션 |
| [PACKAGE_FORMAT](PACKAGE_FORMAT.md) | .sbpkg (형식 3) · 패키지 갈래 · Client / Server 분리 계획 |
| [VERSION_COMPATIBILITY](VERSION_COMPATIBILITY.md) | 번호들 (엔진 · 시뮬레이션 · 프로토콜 · 바이트코드 · Host API · 패키지 · IPC) · 규칙 |
| [PLATFORM_SERVICES](PLATFORM_SERVICES.md) | 플랫폼 백엔드 — 지금 없음 · 계약 · 모듈러 모놀리스 계획 (PS-*) |
| [MIGRATION_PLAN](MIGRATION_PLAN.md) | 단계 A ~ G · 순서 · 각 단계가 빌드 · 시험되는 조각 |
| [BUILD_AND_PACKAGING](BUILD_AND_PACKAGING.md) | 타깃 · 옵션 · 프로그램별 빌드 · 묶음 · 설치 유형 |
| [PLATFORM_SECURITY](PLATFORM_SECURITY.md) | 보안 항목별 지금 상태 (공개 배포 판단 아님) |
| [PLATFORM_TEST_MATRIX](PLATFORM_TEST_MATRIX.md) | 18 장 시나리오 · 지금 시험 · 미검증 · 기준선 |
| [PLATFORM_ROADMAP](PLATFORM_ROADMAP.md) | 단계별 태스크 표 (등록부) · 상태 · 선행 · 완료 조건 · OS |

규칙 (요청 20 장): 기존 기능을 보존하며 점진적으로 · 실행 프로그램 사이 직접 소스 · 링크 의존 금지 · 공통 기능 중복 금지 · 과도한 세분화 금지 ·
GraphicsSDK · GraphicsUI 독립 · 미구현을 완료로 적지 않음 · 단계마다 빌드 · 시험 · 커밋.
