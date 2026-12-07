# ADR-0264. 프로그램별 배포 묶음 — make_release 의 COMPONENT, zip 안의 폴더는 하나 (같은 곳에 풀면 합쳐진다)

- 상태: **Accepted** · 날짜: 2026-12-04
- 관련: [ADR-0263](0263-client-studio-separate-mains.md) (실행 파일마다 main — Client 는 제작 코드를 링크하지 않는다),
  [ADR-0246](0246-sandbox-hub-launcher.md) (Hub — 옆의 프로그램을 찾아 띄운다), [ADR-0245](0245-sandbox-platform-cli.md) (`sandbox` 명령줄),
  [ADR-0241](0241-sandbox-studio-separate-executable.md) (Studio 테스트 세션은 옆의 SandboxClient · SandboxServer),
  [ADR-0240](0240-release-bundle-includes-sandbox-ide.md) (전체 묶음에 IDE), [ADR-0216](0216-legacy-test-code-cleanup-test-hooks-option.md) (시험 훅)

## 맥락

배포 묶음은 `sbx_release` 하나 — 모든 실행 파일 · 데이터 (sandbox-<버전>-<플랫폼>.zip). APP-F-01 은 Hub · Client · Studio · IDE · Server · SDK + CLI 를
따로 받을 수 있게 하는 것. C-02 (ADR-0263) 로 Client 실행 파일이 제작 코드 없이 서게 되어, 게임만 받는 사람에게 Client 만 줄 수 있다.

실행 파일마다 읽는 데이터 (저장소 조사 — `io::dataDir` 쓰는 곳):

| 실행 파일 | 읽는 데이터 폴더 |
|-----------|------------------|
| SandboxHub | 없음 (옆의 프로그램 · 사용자 설정만) |
| SandboxClient | content · assets |
| SandboxServer | content |
| SandboxStudio | content · assets · samples (예제), 테스트 세션은 옆의 SandboxClient · SandboxServer |
| SandboxIDE | assets (빌드), 프로젝트 — 옆의 SandboxClient · SandboxServer 는 있으면 (실행) |
| sbx · sandbox | content · assets · samples (템플릿) |

## 결정

1. **`make_release.cmake` 의 `COMPONENT`** (기본 `full` — 옛 동작 그대로):

   | 종류 | zip | 실행 파일 | 데이터 |
   |------|-----|-----------|--------|
   | full | sandbox-<버전>-<플랫폼>.zip | 있는 것 전부 (Server · sbx 는 꼭) | content assets samples sdk docs |
   | hub | sandbox-hub-… | SandboxHub | — |
   | client | sandbox-client-… | SandboxClient | content assets |
   | server | sandbox-server-… | SandboxServer | content |
   | studio | sandbox-studio-… | SandboxStudio · SandboxClient · SandboxServer | content assets samples sdk docs |
   | ide | sandbox-ide-… | SandboxIDE | content assets samples sdk docs |
   | sdk | sandbox-sdk-… | sbx · sandbox | content assets samples sdk docs |

   빠진 실행 파일 · 모르는 종류는 거절한다. 제작 쪽 (studio · ide · sdk) 은 예제 · SDK · 문서를 넣고, 받는 사람 쪽 (client · server) 은 넣지 않는다.
   Studio 는 테스트 세션 때문에 Client · Server 를 같이 넣는다 (같은 바이트 — 합쳐도 겹침 문제 없음).
2. **zip 안의 폴더는 종류와 상관없이 `sandbox-<버전>-<플랫폼>/`** — 여러 묶음을 같은 곳에 풀면 한 설치로 합쳐지고, Hub · `sandbox` 가 옆의
   프로그램을 찾는다 (따로 받은 프로그램을 잇는 방법 — 설치 프로그램은 F-03). 안내 파일은 full 이 `BUILD.txt`, 나머지는 `BUILD-<종류>.txt`
   (합칠 때 덮어쓰지 않는다 — 묶음 종류 · 실행 파일 목록 · 그 묶음에 맞는 실행 안내).
3. **`SHA256SUMS.txt` 는 합친다** — 같은 OUT 에 묶음을 차례로 만들면 이 묶음의 줄만 새로 쓰고, 다른 묶음 줄 (파일이 있는 것) 은 남긴다 (파일 이름 차례).
4. **기호 zip 은 묶음마다** (`sandbox-<종류>-…-symbols.zip` — 그 묶음 실행 파일의 PDB). `SYMBOLS=OFF` 면 만들지 않는다 (시험 — Debug PDB 는 GB 단위).
5. **타깃** — `sbx_release` (full, 그대로) · `sbx_release_<종류>` (그 구성에 실행 파일 타깃이 있을 때만) · `sbx_release_components` (있는 종류 전부를
   한 타깃의 명령으로 차례대로 — 같은 SHA256SUMS.txt). CI windows 잡이 둘 다 만들어 올린다.
6. **시험** — CTest `release_components`: 종류마다 zip · SHA256SUMS 줄 · 따로 푼 묶음의 실행 파일 · 데이터 폴더가 **정확히** 표와 같고 (더 있어도 실패),
   그 프로그램이 묶음 안에서 돈다 (Server · Client 는 묶음의 content/, Studio · IDE 는 샘플, sdk 는 `sbx doctor` · `sandbox version` 이 없는 서버를
   "없음"). 모두 한 곳에 풀면 맨 위 폴더 하나 · 전체 묶음과 같은 실행 파일 · 데이터, Hub · `sandbox version` 이 옆의 프로그램을 찾는다. 틀린 종류 ·
   빠진 실행 파일은 거절.

## 결과

- 얻는 것: APP-F-01 — 프로그램별로 받을 수 있다 (게임만 하는 사람은 Client + content · assets, 서버 운영은 Server + content — 예제 · 문서 · 제작 도구 없이). 합치면 전체 묶음과 같다.
- 동작 변경: 전체 묶음 (`sbx_release`) 의 모으는 폴더가 OUT 의 `.stage-full/` 로 바뀌고 만든 뒤 지운다 (옛 동작은 OUT 에 풀린 폴더를 남겼다 — zip 은 같다).
  BUILD.txt 에 `묶음 full` · `programs` 줄이 더해지고 실행 안내가 있는 프로그램만 적힌다.
- 남은 것: 설치 프로그램 · 업데이트 · 롤백 (APP-F-03 — 서명 · 서비스), 기계가 읽는 구성 목록 (components.json — APP-F-02), 서버 컨테이너
  (Dockerfile [계획]), 묶음 조합의 판 검사 (다른 판의 묶음을 합쳤을 때 — F-02 의 매니페스트로).
