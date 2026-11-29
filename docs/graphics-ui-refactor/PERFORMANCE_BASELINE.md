# 성능 · 품질 기준선

> **측정한 것만 숫자로 적는다** (출처 = 명령 · 커밋 · 환경). 기능 정확성을 먼저 보고 성능을 본다. 평균 FPS 하나로 판단하지 않는다.
> 환경: Windows 11 Pro 26300 · MSVC 14.44 (VS 2022) · GTX 1660 SUPER (이 PC). 헤드리스 = OS 창 · GPU 없이 (`--headless`).

## 1. 빌드 · 시험 기준선 (리팩터링 전 — master `0f97fbc`)

| 항목 | 결과 | 명령 · 출처 |
|---|---|---|
| CI 다섯 잡 (Linux GCC 13 · Clang 19 · Clang 19 ASan · Windows MSVC · macOS) | 녹색 | run 45144888678 (2026-11-23) |
| 로컬 `ci-werror` (/WX) 빌드 | 통과 | `cmake --build build/ci-werror --config Debug` |
| 로컬 전체 CTest (Debug, project_doctor 제외 — 이 PC 의 AppData 경로 문제로 리팩터링 전부터 실패) | 96 중 95 · `unit_project` 은 `-j 8` 병렬에서만 실패, 단독 재실행 통과 | `ctest --preset windows-msvc-debug -E project_doctor -j 8` (DEVELOPMENT_LOG 2026-11-23) |
| 골든 WorldHash (det_* 16 개 — golden · replay · save/load) | 통과 | 같은 CTest |

## 2. 실행 기준선 — 헤드리스 클라이언트 (Release, master `0f97fbc`)

UI 가 그려지지 않는 경로다 (헤드리스는 렌더러가 없다) — UI 변경이 월드 · 프레임 루프를 늦추지 않았는지 보는 대조용.

| 시나리오 | 결과 (3 회) | 명령 |
|---|---|---|
| 홈 300 프레임 | 3/3 `SandboxClient 끝: frames 300 state Shutdown` | `SandboxClient --headless --frames 300 --fps 0` |
| 월드 random_walk_1k 300 프레임 | 평균 1,164.9 · 1,210.3 · 953.1 fps, 1 % Low 135.8 · 166.9 · 114.7 fps, 월드 0.43 ~ 0.51 ms · 추출 0.09 ~ 0.12 ms | `SandboxClient --headless --world random_walk_1k --frames 300 --fps 0` |

## 3. GraphicsUI 홈 (이 브랜치 — UI-R1)

| 항목 | 결과 | 명령 · 출처 |
|---|---|---|
| 첫 프레임 | 컴포넌트 13 · 그리기 명령 32 (사각형 8 · 글자 14 · clip 5) · 최근 4 · 배치 0.76 ~ 0.84 ms · 그리기 명령 0.025 ~ 0.032 ms (Release, 3 회) | `SandboxClient --headless --ui graphicsui --frames 300 --fps 0 --console` 의 "GraphicsUI 홈:" 줄 |
| 정상 상태 (599 프레임 평균) | 배치 0.008 ms · 그리기 명령 0.008 ~ 0.010 ms · 가장 긴 배치 0.75 ~ 1.00 ms (= 첫 프레임 — 글꼴 측정 · 측정 캐시가 차갑다) · 버린 입력 0 · 작업자 오류 0 (Release, 3 회) | `--frames 600` 의 "GraphicsUI 평균" 줄 |
| Debug 첫 프레임 | 배치 2.70 ms · 그리기 명령 0.37 ms | 같은 명령 (Debug) |

- 배치 · 그리기 명령 시간은 CPU 만이다 (ImDrawList 로 옮기는 시간 · GPU 시간 제외). 최근 목록 4 개 = 이 PC 의 사용자 목록 (읽기만).
- ImGui 홈과의 같은 조건 비교 (창 · GPU · FPS · 1 % Low · 입력 지연) 는 **창을 띄워야 한다** — 이 세션은 사용자 화면에 창을 띄우지
  않았다 (UI-R0-09 · R9-01, QA_CHECKLIST Q-00 · Q-01).

### 3.1 홈 확장 뒤 (UI-R2-09 — 검색 · 가상 목록 · 새 프로젝트 · 폴더 열기 · 예제 · 빼기 · 간격)

| 항목 | 결과 | 명령 |
|---|---|---|
| 첫 프레임 (Debug) | 컴포넌트 36 · 그리기 명령 87 (사각형 32 · 글자 35 · clip 10) · 최근 4 · 템플릿 15 (‹ › 넘기기) · 예제 칸 포함 · 배치 1.51 ms · 그리기 명령 0.41 ms | `SandboxClient --headless --ui graphicsui --frames 30 --console` |
| 평균 (Debug, 29 프레임) | 배치 0.19 ms · 그리기 명령 0.37 ms | 같은 명령 |

화면이 커져 (13 → 36 컴포넌트) 그리기 명령 비용이 늘었다 — 매 프레임 글자 칸의 캐럿 · 선택 폭을 잰다. Release 수치와 변화 없는 프레임 건너뛰기는
UI-R9 (같은 조건 비교) 에서.

### 3.2 대량 목록 — 작업 공간 목록 패널 (UI-R9-03, ADR-0188)

작업 공간 한 frame (setView → `DockWorkspace::frame`, 1080p 논리, 모든 보이는 패널의 배치 · 그리기 명령) 의 CPU. 목록 패널에 개체 N, 그룹 10 개에 개체의 10 % (펼침). 창 · GPU 없이 (ApproxTextMeasure — 글꼴 측정 · ImDrawList 로 옮기기 · GPU 제외). RelWithDebInfo, 20 frame 평균의 5 회 중앙값.

| 개체 (줄) | 고치기 전 | 고친 뒤 (2 회) |
|---:|---:|---:|
| 0 (0) | 0.039 ms | 0.041 ms |
| 1 000 (1 010) | 0.278 ms | 0.092 ~ 0.093 ms |
| 10 000 (10 010) | 2.690 ms | 0.407 ~ 0.451 ms |
| 100 000 (100 010) | 29.611 ms | 4.707 ~ 5.000 ms |

**숨은 목록 (UI-R3-12, ADR-0191).** 같은 벤치의 `shown=false` — scripting 프리셋에서 목록이 정보 뒤 탭, 앱과 같은 차례 (`refreshShown` →
보일 때만 setView). 2026-11-28 · 같은 기계 2 회 (이 날은 기계 부하로 보인 쪽 수치가 흔들렸다):

| 개체 10 만 | 보임 (`shown=true`) | 숨음 (`shown=false`) |
|---|---:|---:|
| frame | 5.829 · 8.370 ms | 0.032 · 0.018 ms |

명령: `build/bench/bin/RelWithDebInfo/sbx_bench --only gui.` (SBX_BUILD_BENCH=ON 빌드). 남은 비용의 대부분은 줄 만들기 (`buildHierarchy` — 그룹 표 · 검색, 개체 수에 비례 — ImGui 창과 같은 서비스).

**검색어 (ADR-0192).** `query=rabbit` (가장 큰 N — 검색 칸에 글자 입력으로, 10 만 중 1/4 이 맞음 → 줄 25 005): frame 6.482 · 6.197 ms —
검색어 없을 때 (같은 날 6.745 · 9.395 ms) 와 같거나 싸다 (줄 만들기가 비용의 대부분, 맞는 줄만 남는다).

### 3.3 다른 대량 목록 — 콘텐츠 · 월드 · 스크립트 프로파일 (UI-R9-03, ADR-0192)

`gui.workspace_list` — 그 패널을 앞 탭으로, frame 마다 앱처럼 새 모델 (값 복사 포함) → frame. `model_ms` = 그중 모델 만들기 (앱 쪽 비용).
패널 쪽 = frame − 모델. RelWithDebInfo, 2026-11-28, 같은 기계에서 고치기 전 · 뒤 코드를 번갈아 3 회 (이 날은 기계가 흔들려 100k 는 회마다
±30 % — 중앙값으로 본다):

| 콘텐츠 항목 | 고치기 전 frame (모델) | 고친 뒤 frame (모델) | 패널 쪽 전 → 뒤 (중앙값) |
|---:|---:|---:|---:|
| 1 000 | 0.113 · 0.113 · 0.119 (0.005) | 0.106 · 0.108 · 0.125 (0.006) | 0.11 → 0.10 ms |
| 10 000 | 0.516 · 0.510 · 0.542 (0.19 ~ 0.20) | 0.573 · 0.486 · 0.444 (0.18 ~ 0.32) | 0.33 → 0.27 ms |
| 100 000 | 41.2 · 37.7 · 39.6 (19.3 ~ 20.9) | 28.7 · 34.7 · 25.6 (25.0 ~ 26.5) | 18.7 → 3.6 ms |

월드 (세이브 · 리플레이) · 프로파일 (시스템 줄) 은 비용 대부분이 모델 만들기다 — 1 000 에서 frame 0.12 · 0.17 ms. 프로토콜 상한
(세이브 ≤ 256 · 스크립트 시스템 표 ≤ 64 줄) 안에서는 이보다 작다. 10 만은 스트레스 값 (월드 25 ~ 32 ms · 프로파일 48 ~ 73 ms — 모델 복사 ·
비교 · 해제).

### 3.4 콘텐츠 보기는 바뀔 때만 · GXML 바인딩 (UI-R9-03, ADR-0200)

앱은 콘텐츠 패널의 보기를 열쇠 (콘텐츠 판 번호 · 종류 · 고른 항목 · 역할 …) 가 바뀔 때만 만든다. `gui.workspace_list` 의 `cached` = 보기 한 번,
frame 마다 그리기만 (앱의 지금 차례). RelWithDebInfo, 2026-11-29, 1080p, 한 번 실행:

| 콘텐츠 항목 | frame 마다 새 보기 (모델) | cached |
|---:|---:|---:|
| 1 000 | 0.117 (0.005) | 0.085 ms |
| 10 000 | 0.440 (0.205) | 0.089 ms |
| 100 000 | 15.146 (8.383) | 0.094 ms |

앱 쪽 DB 읽기 (`contentItems` · `groupByPack` — 벤치 밖) 도 같이 빠진다. `gui.gxml_binding` (Studio 설정 — DocumentView 한 frame): 상태
필드 그대로 0.021 ms · frame 마다 바꿈 0.020 ms — 필드 하나의 바인딩은 측정 잡음 안. GXML Core 에 목록이 없어 필드 수 축은 없다.

### 3.5 코드 편집 컨트롤 (UI-R5-01, ADR-0202)

`gui.code_editor` — 편집기 하나가 1080p 화면 전부, 문서 N 줄 (줄마다 약 50 바이트). RelWithDebInfo, 2026-11-29, 창 · GPU 없이
(ApproxTextMeasure), 한 번 실행:

| 줄 | load (setText) | still (frame) | typing (글자 + frame) | newline (가운데 줄 넣기 + frame) |
|---:|---:|---:|---:|---:|
| 1 000 | 0.171 | 0.043 | 0.035 | 0.032 ms |
| 10 000 | 3.121 | 0.032 | 0.034 | 0.033 ms |
| 100 000 | 26.406 | 0.037 | 0.042 | 0.129 ms |

그리는 줄은 늘 화면 높이만큼 (61 줄). 줄 넣기는 줄 벡터 가운데 옮기기라 줄 수에 비례 (10 만 줄 0.13 ms).

## 4. 아직 재지 않은 것 (UI-R9)

| 항목 | 왜 아직 | 언제 |
|---|---|---|
| 창 실행 FPS · 1 % Low · P50/P95/P99 (1080p, ImGui vs GraphicsUI) | 창 · GPU 실행 — 사람 · 실기 | UI-R0-09 · R9-01 |
| 시작 시간 · 프로젝트 로딩 | 같은 시나리오의 반복 측정 도구가 없다 | UI-R9-01 |
| CPU · GPU · RAM · VRAM · draw call · upload | 과도기 경로는 ImGui 렌더러의 것 — 목표 렌더러 (R1-10) 뒤에 비교해야 의미가 있다 | UI-R9-02 |
| 유휴 CPU · GPU | 지금은 매 프레임 다시 배치 · 그리기 (LayoutCache 가 배치를 재사용) — 변화가 없으면 건너뛰기는 UI-R9-04 | UI-R9-04 |

목표 (요청): 1080p 평균 60 FPS 이상 · 1 % Low 50 FPS 이상 — 기준선 측정 뒤 세부 목표를 정한다.
