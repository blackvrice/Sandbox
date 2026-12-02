# 버전 · 호환 (APP-F-02)

> 지금 번호는 소스의 상수 (2026-12-02). 규칙의 정본은 각 문서 (04 · 08 · 09 · 19 · roadmap/versioning).

| 번호 | 지금 | 어디 | 바뀔 때 |
|------|------|------|---------|
| 엔진 · 제품 판 | 0.7.0 (`VERSION` · BuildInfo) | 모든 실행 파일 `--version` | 릴리스 (roadmap/versioning) |
| 시뮬레이션 판 | kSimVersion 4 | core/simulation/SimVersion.hpp | 시뮬레이션 동작이 바뀌면 — 골든 해시 갱신 (04 · 13) |
| 네트워크 프로토콜 | kProtocolVersion 22 | network/protocol/Messages.hpp | 메시지 · 형식 — 다르면 접속 거절 (08) |
| 바이트코드 형식 | 16 | script/vm/Bytecode.hpp | VM 명령 · 표 — 옛 판 거절 (19 12 장) |
| Host API | kHostApiVersion 1 (+ 지문) | script/api/HostApi.hpp | Host 함수 표 (지문이 다르면 거절) |
| 패키지 형식 | .sbpkg 3 (에셋 없으면 2) | core/package/GamePackage.hpp | 형식 — 옛 판도 읽는다 |
| 프로젝트 매니페스트 · 세이브 | 각 format · 마이그레이션 | core/project · core/persist | 09 마이그레이션 |
| IDE ↔ Studio IPC | sandbox.ipc 1 | editor/services/IdeLink.hpp | 다른 판 요청은 거절 (VersionMismatch) |
| 사용자 설정 | ide.json 1 · client.json · studio.json | 각 서비스 | 더한 열쇠만 (옛 프로그램은 무시) |

## 규칙 (목표)

1. 실행 파일 셋 (Client · Studio · IDE · Server · CLI) 은 **한 배포 묶음 = 한 제품 판** 으로 함께 나간다 (지금). 프로그램별 독립 판은 설치 · 업데이트가
   생길 때 (APP-F-03) — 그때 묶음 매니페스트 (`components.json` — 프로그램마다 판 · 필요한 프로토콜 · 바이트코드 · 패키지 형식 범위) 로 조합을 검사한다.
2. 호환되지 않는 조합은 **실행 전에 거절**한다: 접속 (프로토콜), 패키지 열기 (형식 · engine 범위 · 바이트코드 · Host API 지문), IPC (판).
3. `--version` 출력에 위 번호를 기계가 읽는 형식으로 더한다 (APP-F-02 — Hub · CLI 가 읽는다).
