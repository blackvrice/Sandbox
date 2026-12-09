# 패키지 형식 (APP-C-04 · F-01)

> 규범: [09-SERIALIZATION](../09-SERIALIZATION.md) 9 장 · ADR-0054 · `core/package/GamePackage.hpp`. 2026-12-02 기준.

## 1. 지금 있는 것

| 갈래 | 지금 | 내용 · 무결성 |
|------|------|---------------|
| 개발 프로젝트 | 폴더 ([PROJECT_FORMAT](PROJECT_FORMAT.md)) | — |
| 공통 게임 패키지 | **.sbpkg 형식 3** (`sbx build` · Studio 빌드) | 매니페스트 · 읽은 팩 · 에셋 · 시작 월드. 파일마다 SHA-256 · digest (내용 · 경로만 — 다시 빌드해도 같다), 팩 라이선스 요약, 프로필 (플랫폼 · 렌더 백엔드). 압축 · 서명 [계획] |
| Client 게임 패키지 · Server 게임 패키지 | ❌ — 공통 하나를 둘이 같이 연다 | APP-C-04 |
| 에셋 패키지 | ◐ 팩 패키지 (콘텐츠 팩을 `sbx add --path / --git` — 패키지 관리자 v0.4) | — |
| Debug Symbol 패키지 | ✅ 배포 묶음의 `-symbols.zip` (PDB) | M1-T4 |
| SDK 패키지 | ✅ SDK + CLI 묶음 genesyra-sdk-… (sbx · genesyra · sdk/sandbox.d.ts · samples · docs — APP-F-01, ADR-0264) | — |
| 엔진 배포 묶음 | ✅ `genesyra-<버전>-<플랫폼>.zip` (Client · Studio · IDE · Server · sbx · content · assets · samples · sdk · docs) | ADR-0240 · 0241 |

## 2. Client / Server 패키지 분리 — [계획] (APP-C-04)

- 목표: 서버 패키지 = 서버 스크립트 · 서버 데이터 · 시작 월드, 클라이언트 패키지 = 표현 (presentation · 에셋 · 게임 UI) · client 스크립트 · 공통 정의.
- 위험: 지금 한 스크립트 파일에 server · client 시스템이 같이 있을 수 있다 (선언의 side) — 파일 단위로 못 가른다. 먼저 **검사**: 빌드가 "클라이언트로
  가는 파일에 server 전용 시스템이 있다" 를 경고 (APP-C-04 1 단계) → 스크립트 단위 분리 규칙 (ADR) → 형식 4.
- 비밀 (서버 키 · 인증 정보) 은 지금 패키지에 넣을 자리가 없다 — 프로젝트 형식에 비밀 칸을 만들지 않는다 (서버 환경 변수 · 설정으로).

## 3. 공통 규칙 (모든 패키지)

판 (format) · 대상 플랫폼 (프로필) · 런타임 호환 (engine 범위 — 매니페스트 `engine`) · 의존 (packs · sandbox.lock) · 무결성 (SHA-256 · digest).
서명 · 신뢰 키는 PS-12-3 (레지스트리 · 서명) 과 같이.
