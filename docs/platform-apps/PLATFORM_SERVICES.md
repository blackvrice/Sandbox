# 플랫폼 서비스 (APP-F-04 — 계획은 PS-*)

> **지금 구현된 플랫폼 백엔드는 없다** (2026-12-02). 이 문서는 지금 있는 것 · 필요한 인터페이스 · 계획을 나눈다. 가짜 데이터로 서비스가 있는 것처럼
> 보이지 않는다 (Hub 는 "서비스 없음 — 오프라인" 으로).

## 1. 게임 서버 ↔ 플랫폼 서비스

- **Genesyra Server** = 게임 하나의 실행 · 시뮬레이션 (있다 — apps/server).
- **Platform Services** = 계정 · 카탈로그 · 배포 · 방 · 할당 · 라이브러리 · 개발자 · 신고 · 원격 측정 (없다 — 트랙 C, v0.14 부터).

## 2. 서비스 영역 — 지금 · 계획

| 영역 | 지금 | 계획 태스크 (roadmap/task-registry) |
|------|------|-------------------------------------|
| 저장소 경계 (엔진 · 서비스) | 결정 전 (D-06) | PS-12-1 |
| Account · Authentication | ❌ (LAN 소유자 열쇠 · 역할만) | PS-12-2 |
| Game Catalog · 검색 | ❌ | PS-12-4 |
| Publishing · Package Distribution · Version | ❌ (로컬 빌드 · .sbpkg · 릴리스 피드 URL 만) | PS-12-3 · PS-13-1 · PS-13-2 · PS-20-1 |
| Matchmaking · Session Directory · Server Allocation | ❌ | PS-14-2 · PS-14-3 · PS-14-4 · PS-16-1 |
| User Library | ◐ 로컬 player.json (최근 게임) | PS-13-2 |
| Developer Service · 팀 | ❌ | PS-19-1 |
| Reporting · Moderation | ◐ 로컬 충돌 보고 묶음 (sbx report) | PS-12-5 · PS-14-7 |
| Telemetry | ❌ (동의 기반 분석 계획) | PS-18-2 |

## 3. 구조 방향

- 처음은 **모듈러 모놀리스** (서비스 하나 · 모듈마다 경계 · 한 DB) — 트래픽이 생긴 영역만 나중에 따로 (요청 11 장). 저장소 위치는 PS-12-1 (D-06) 이 정한다.
- 클라이언트 쪽 계약 (Hub · Client · Studio · CLI 가 부를 것) 은 **인터페이스부터**: `IPlatformSession` (로그인 상태 · 토큰 — 토큰은 OS 비밀 저장소),
  `ICatalog`, `IDistribution` (내려받기 · 검증 · 설치), `IPublisher` — 구현이 없으면 "사용할 수 없음" 오류 (APP-F-04 — 인터페이스와 "없음" 구현만).
- 보안 전송 (PS-14-1 — D-07) 전에는 인터넷 서비스를 켜지 않는다 (24 · R6).
