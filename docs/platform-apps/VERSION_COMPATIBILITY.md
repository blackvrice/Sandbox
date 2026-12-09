# 버전 · 호환 (APP-F-02)

> 지금 번호는 소스의 상수 (2026-12-02). 규칙의 정본은 각 문서 (04 · 08 · 09 · 19 · roadmap/versioning). 기계가 읽는 판 · 섞인 설치 검사는
> 2026-12-07 (APP-F-02 ✅, ADR-0265 — 아래 "기계가 읽는 판" 절).

| 번호 | 지금 | 어디 | 바뀔 때 |
|------|------|------|---------|
| 엔진 · 제품 판 | 0.7.0 (`VERSION` · BuildInfo) | 모든 실행 파일 `--version` (사람) · `--version-json` (기계 — `version`) | 릴리스 (roadmap/versioning) |
| 시뮬레이션 판 | kSimVersion 4 | core/simulation/SimVersion.hpp | 시뮬레이션 동작이 바뀌면 — 골든 해시 갱신 (04 · 13) |
| 네트워크 프로토콜 | kProtocolVersion 22 | network/protocol/Messages.hpp | 메시지 · 형식 — 다르면 접속 거절 (08) |
| 바이트코드 형식 | 16 | script/vm/Bytecode.hpp | VM 명령 · 표 — 옛 판 거절 (19 12 장) |
| Host API | kHostApiVersion 1 (+ 지문) | script/api/HostApi.hpp | Host 함수 표 (지문이 다르면 거절) |
| 패키지 형식 | .sbpkg 3 (에셋 없으면 2) | core/package/GamePackage.hpp | 형식 — 옛 판도 읽는다 |
| 프로젝트 매니페스트 · 세이브 | 각 format · 마이그레이션 | core/project · core/persist | 09 마이그레이션 |
| IDE ↔ Studio IPC | sandbox.ipc 1 | editor/services/IdeLink.hpp | 다른 판 요청은 거절 (VersionMismatch) |
| 사용자 설정 | ide.json 1 · client.json · studio.json | 각 서비스 | 더한 열쇠만 (옛 프로그램은 무시) |

## 규칙 (목표)

1. 실행 파일은 한 제품 판으로 함께 빌드되고, 프로그램별 묶음 (ADR-0264) 으로 따로 받을 수 있다 — 같은 곳에 풀면 합쳐진다. 판이 다른 묶음이 섞일
   수 있어 아래 "기계가 읽는 판" 절의 검사로 알린다. 프로그램별 독립 판의 설치 · 업데이트는 APP-F-03 (묶음의 `components/<종류>.json` 을 읽는다).
2. 호환되지 않는 조합은 **실행 전에 거절**한다: 접속 (프로토콜), 패키지 열기 (형식 · engine 범위 · 바이트코드 · Host API 지문), IPC (판).
3. ✅ 기계가 읽는 판 — `--version-json` (APP-F-02, ADR-0265). Hub · `genesyra version` 이 읽는다.

## 기계가 읽는 판 · 섞인 설치 검사 (APP-F-02 ✅, ADR-0265)

```text
<프로그램> --version-json   (GenesyraHub · GenesyraClient · GenesyraStudio · GenesyraIDE · GenesyraServer · sbx · genesyra — 한 줄, 종료 0)
  {"schema":1,"program":"GenesyraServer","version":"0.7.0","commit":"…","system":"Windows","compiler":"MSVC …","toolchain":"…",
   "formats":{"sim":4,"bytecode":16,"hostApi":1,"package":{"min":1,"max":3},"manifest":{"min":1,"max":3},"world":1,"worldSchema":1,
              "replay":1,"lock":1,"protocol":22}}            protocol 은 Client · Studio · Server 만 (서버와 이야기하는 프로그램)
genesyra version [--json]   옆의 프로그램마다 --version-json (없으면 --version 첫 줄) → "호환: 형식 판이 같다" | "호환 안 됨: 형식 판이 다르다 — <키>: …"
                           · "참고: 판이 섞였다 …" · "참고: <프로그램> 의 형식 판을 알 수 없다". 호환이 아니면 종료 1
GenesyraHub                 프로그램을 다시 읽을 때 같은 검사 → 경고 "프로그램 호환 안 됨: …"
묶음 components/<종류>.json  bundle · version · platform · commit · config · data · programs[] (file · sha256 · size · info = 그 파일의 --version-json)
```

- 검사 규칙 (`apps::checkCompatibility`): 같은 키를 알린 프로그램끼리 값이 다르면 오류 (범위도 같아야 한다). 한 프로그램만 아는 키는 비교하지 않는다.
  판 · 커밋만 다르면 참고. 위 표의 IPC 판 · Host API 지문 · 사용자 설정 판은 넣지 않았다 (각자 거절한다 — ADR-0265).
