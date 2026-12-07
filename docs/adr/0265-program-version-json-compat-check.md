# ADR-0265. 기계가 읽는 프로그램 판 `--version-json` · 판이 섞인 설치의 형식 판 검사 · 묶음의 구성 목록 components/<종류>.json

- 상태: **Accepted** · 날짜: 2026-12-07
- 관련: [ADR-0264](0264-per-program-release-bundles.md) (프로그램별 묶음 — 같은 곳에 풀면 합쳐진다), [ADR-0246](0246-sandbox-hub-launcher.md)
  (Hub — 옆의 프로그램 찾기), [ADR-0245](0245-sandbox-platform-cli.md) (`sandbox version`), [VERSION_COMPATIBILITY](../platform-apps/VERSION_COMPATIBILITY.md)

## 맥락

프로그램별 묶음 (ADR-0264) 을 같은 곳에 풀면 판이 다른 묶음이 섞일 수 있다 (Client 0.7 + Server 0.6). 지금 판을 알리는 길은 프로그램마다 모양이
다른 사람이 읽는 `--version` 뿐이고 (서버만 프로토콜을 적는다), Hub · `sandbox version` 은 그 첫 줄을 보여 줄 뿐 섞였는지 모른다. 묶음에도
기계가 읽는 목록이 없다.

## 결정

1. **`--version-json`** — 모든 실행 파일 (SandboxHub · SandboxClient · SandboxStudio · SandboxIDE · SandboxServer · sbx · sandbox) 이 JSON 한 줄을
   내고 종료 0. 만드는 곳은 하나 — `core/version/ProgramVersion` (`programVersionJson`):
   `{"schema":1,"program","version","commit","system","compiler","toolchain","formats":{…}}`. formats 는 이 빌드가 읽고 쓰는 형식의 판 —
   Core (+ Script) 가 아는 sim · bytecode · hostApi · package (범위) · manifest (범위) · world · worldSchema · replay · lock, 그리고 서버와 이야기하는
   프로그램 (Client · Studio · Server) 은 `protocol` (Core 는 네트워크를 모른다 — 프로그램이 extra 로 더한다). 사람이 읽는 `--version` 은 그대로.
2. **호환 검사** — `apps::checkCompatibility` (appservices/ProgramCatalog — Hub · `sandbox` 가 같이): 같은 형식 키를 알린 프로그램끼리 값이 다르면
   **오류** ("형식 판이 다르다 — protocol: 21 (SandboxServer) · 22 (SandboxClient)"). 한 프로그램만 아는 키는 비교하지 않는다 (Hub 에는 protocol 이
   없다). 판 · 커밋만 다르고 형식이 같으면 **참고** (같이 돈다). `--version-json` 이 없는 옛 빌드는 사람이 읽는 첫 줄을 보이고 참고 ("형식 판을 알 수
   없다"). 값의 비교는 JSON 그대로 (범위도 같아야 한다 — 같은 빌드면 같다).
3. **`sandbox version`** — 프로그램마다 `--version-json` (안 되면 `--version`) → 판 줄 + "호환: 형식 판이 같다" 또는 "호환 안 됨: …" · "참고: …".
   호환이 아니면 **종료 코드 1** (check 실패와 같은 값). `sandbox version --json` 은 `{"schema","programs":[각 --version-json],"missing","unknown",
   "compatible","errors","notes"}` 한 줄. **Hub** 는 프로그램을 다시 읽을 때 같은 검사를 경고 ("프로그램 호환 안 됨: …") 로 보인다.
4. **묶음의 구성 목록** — `make_release` 가 묶음마다 `components/<종류>.json` 을 쓴다: bundle · version · platform · commit · config · built · data ·
   programs[] (file · sha256 · size · 그 파일의 `--version-json`). 실행 파일의 판은 묶음에 넣은 그 파일을 돌려서 받는다 (짐작하지 않는다 — 실패하면
   묶음을 만들지 않는다). 종류마다 다른 파일이라 합쳐도 남는다.
5. **시험** — 단위 (unit_tools — JSON · 읽기 · 검사 규칙 · 명령줄), CTest `version_json_<프로그램>` (일곱), `version_compat` (진짜 프로그램끼리 호환 ·
   가짜 서버 `sbx_version_stub` 의 프로토콜을 하나 올리면 sandbox version 종료 1 · Hub 경고 · JSON 없는 옛 빌드는 참고), `release_components`
   (구성 목록의 sha256 · 판 · 합친 설치에 목록이 모두).

## 결과

- 얻는 것: APP-F-02 — 판이 섞인 설치를 실행 전에 알린다 (접속 · 패키지 열기에서의 거절은 그대로 — 그 전에 미리). 설치 · 업데이트 (F-03) 가 읽을 목록.
- 동작 변경: `sandbox version` 은 호환이 아니면 종료 1 (전에는 늘 0). 판 줄은 `--version-json` 에서 만든 같은 모양 — sbx 줄이
  "sbx 0.7.0 (07b7287b654f)" 에서 "sbx 0.7.0 (commit …, Windows, MSVC …)" 로. Hub 의 프로그램 판 묻기도 `--version-json` 이 먼저.
- 넣지 않은 것: IDE ↔ Studio IPC 판 (editor/services — Core 가 모른다, IPC 가 따로 거절), Host API 지문 (판만), 사용자 설정 파일 판.
  묶음 목록 (`components/*.json`) 을 읽는 쪽은 아직 없다 — 설치 · 업데이트 (F-03) 에서.
