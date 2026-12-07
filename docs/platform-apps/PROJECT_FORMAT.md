# 프로젝트 형식 (APP-A-01 · B-04)

> 규범은 [09-SERIALIZATION](../09-SERIALIZATION.md) · [11-CONTENT-SCHEMA](../11-CONTENT-SCHEMA.md) · ADR-0040 ~ 0044. 이 문서는 요청 13 장의 예시와 대응만 적는다.

## 1. 지금 (모든 도구가 같은 형식 — Studio · IDE · sbx · Server · Client)

```text
<프로젝트>/
├── sandbox.project.json      매니페스트 {format, gameId, name, version, engine, entryWorld, packs, …}  (core/project — ADR-0040)
├── content/<팩>/             콘텐츠 팩 (pack.json · prefabs/ · rules/ · behaviors/ · triggers/ · scripts/*.ts · ui/ · presentation/)
├── assets/                   프로젝트 에셋 + .meta 안정 id (M6-T9 · NG-12)
├── worlds/<이름>/            월드 · 세이브 (world.json · entities.jsonl · chunks — 09)
├── tests/*.json · playthrough.json   sbx test (13 5.1)
├── export/<프로필>.json      빌드 프로필 (NG-08)
├── .sandbox/                 설치한 패키지 · 잠금 (sandbox.lock — 커밋, .sandbox 는 다시 만든다), 실행 로그 (run/)
├── sdk/sandbox.d.ts · tsconfig.json   (sbx new 가 넣는다 — 외부 편집기용)
└── build/                    sbx build · Studio 빌드 산출물 (.sbpkg)
```

## 2. 요청 예시와의 대응 — 결정: **지금 형식을 유지**한다

| 요청 예시 | 지금 | 판단 |
|-----------|------|------|
| project.manifest | sandbox.project.json | 이름만 다르다 — 바꾸면 모든 프로젝트 · 패키지 · 시험이 깨진다. 유지 |
| Assets/ | assets/ | 유지 |
| Scenes/ | worlds/ (월드 = 장면 + 세이브) | 유지 |
| Prefabs/ · Components/ · Scripts/ · UI/ | content/<팩>/prefabs · scripts · ui (팩 단위 — 패키지 관리 · 오버레이의 단위) | 유지 — 팩이 재사용 단위다 |
| Scripts/Shared · Client · Server | 스크립트 한 갈래 + 시스템 선언의 `side` (server · client — v0.3 · RT-06-7) | **Client / Server 나누기는 패키지에서** (APP-C-04 — 서버만 쓰는 스크립트를 클라이언트 패키지에서 뺀다) |
| Config/ | sandbox.project.json · export/ | 유지 |
| Packages/ | .sandbox/packages (설치) · sandbox.lock | 유지 |
| Tests/ | tests/ | 유지 |
| Build/ · Cache/ | build/ · 사용자 캐시 (sbx-packages) | 유지 |

형식을 바꿀 때는 마이그레이션 (`sbx resave` 같은 도구 · 판 번호) 과 함께 한다 — 이 단계에서는 바꾸지 않는다.
