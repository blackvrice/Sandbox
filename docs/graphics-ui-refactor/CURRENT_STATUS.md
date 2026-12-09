# GraphicsUI 통합 — 현황

> 마지막 갱신: 2026-12-08 · 브랜치 `refactor/graphics-ui-integration` (master `0f97fbc` 에서). 정본 상태는 [TASK_REGISTRY](TASK_REGISTRY.md).
> 검증한 것만 통과로 적는다 — 못 한 것은 5장.

## 1. 요약

| 항목 | 상태 |
|---|---|
| 단계 | UI-R0 ✅ (창 FPS 기준선만 실기 대기) · UI-R1 🟡 9 / 12 (남음: 창 실행 실기 · 렌더러 공유 · 장치 손실) · UI-R2 🟡 9 / 10 (R2-04 · R2-08 완료 — 툴바 눌린 모양 · Studio 팔레트, ADR-0269 · 2026-12-07; R2-01 화면 자리 · R2-02 GXML AOT · R2-03 테마 토큰 · R2-05 Dock 작업 공간 · R2-07 배치 저장 · R2-09 홈 · R2-10 상태 · 알림 · 진행 ✅, R2-04 상태 표시줄 · R2-08 단축키 · 키 패널 일부 — ADR-0189 · 0190 · 0194) · UI-R3 🟡 10 / 12 (R3-04 에셋 패널 · 썸네일 — ADR-0283 · 2026-12-08 · R3-01 프로젝트 탐색기 — ADR-0271 · R3-03 인스펙터 끌기 · 고르기 — ADR-0273 · R3-05 콘텐츠 트리거 키 · 연결 — ADR-0274 · 0277 · R3-10 끌어다 놓기 — 패널 사이 ADR-0272 · 바깥 파일 ADR-0275 · 2026-12-07, R3-02 목록 · R3-06 콘솔 · R3-09 진단 · R3-11 맥락 메뉴 · 툴팁 · R3-12 Undo · 부분 갱신 ✅ — ADR-0191 · 0270, R3-07 빌드 · R3-08 테스트 QA) · UI-R4 🟡 R4-03 장면 칸 편집 도구 · 모드 띠 (ADR-0193) · R4-04 입력 나누기 ✅ (ADR-0187) · R4-01 과도기 (통과 장면 — ADR-0179) · R4-06 월드 패널 (테스트 플레이 — ADR-0185) · UI-R9 🟡 R9-03 대량 목록 · 바인딩 ✅ (목록 패널 10 만 개체 29.6 → 4.7 ms — ADR-0188, 콘텐츠 보기는 바뀔 때만 15.1 → 0.09 ms — ADR-0200) · UI-R8 🟡 R8-06 비정상 종료 복구 ✅ (알림 패널의 복구 카드 — ADR-0195) · UI-R6 🟡 R6-01 게임 UI 형식 = Genesyra 유지 ✅ (ADR-0196) · R6-02 디자이너 왕복 시험 ✅ · R6-03 UI 디자이너 패널 일부 (ADR-0197) · R6-04 이벤트 · 바인딩 · 화면 비율 · 스타일 ✅ (ADR-0198 · 0199) · UI-R5 🟡 R5-01 코드 편집 컨트롤 ✅ (Genesyra Custom Control — ADR-0202, 콘텐츠 패널 · 구문 색 — ADR-0203, 접기 — ADR-0210) · R5-02 실시간 진단 · 완성 · hover · 서명 · 색인 · F2 (ADR-0204 ~ 0208) · 포맷 ✅ (2026-12-07) · R5-04 찾기 · 바꾸기 · 여러 파일 ✅ (ADR-0209 · 0213) · R5-03 디버거 ✅ (ADR-0211 · 0212) · UI-R10 🟡 R10-01 ImGui Studio UI 제거 ✅ (ADR-0287) · R10-02 · 03 ImGui 라이브러리 삭제 ✅ (ADR-0289 · 2026-12-08 — 저장소에 ImGui 없음) · R10-04 예전 ImGui 설정 옮기기 ✅ (ADR-0290 — .ini → .ini.old · "windows" 지움) · UI-R7 🟡 R7-01 게임 UI 그리기 · 게임 창 frame = GraphicsUI ✅ (ADR-0288 · 2026-12-08 — GenesyraClient · Studio 의 프레임에 ImGui 없음) |
| 작업 진행 | 81 중 54 Done (67 %) — **작업 수 비율이지 기능 완료가 아니다** |
| 화면 이전 | Studio 화면 26 중 1 (홈 — ImGui 홈의 행동 전부) + 새 GXML 화면 1 (Studio 설정 — 테마 · 간격 · 개발자 창) + Dock 작업 공간 미리보기 1 (정보 · 단축키 · 콘솔 패널 — 분할 · 탭 · 끌기). 예전 ImGui 화면은 지웠다 (2026-12-08, ADR-0287 — 잃은 것: 트리거 캔버스 · 레이아웃 다른 이름 저장 · "windows" 설정, FEATURE_MATRIX 2장) |
| GraphicsUI 고정 | `6a74c49` (GraphicsUI 1.0.0 뒤 — 2026-12-08, ADR-0286 — Metal 외부 장치, 앞은 `4906ae6` · `4d54489` · `1e071e6` · `fa1e371`) — Core + SDK 렌더러 (ADR-0256). OverlayManager · DragDropManager · CodeEditorModel · 다중 선택 · 속성 표 · 노드 그래프 · DrawImage · GXML 스크롤 (GUI-UP-15) 을 쓸 수 있다 |
| GPU 렌더 | **GPU 층** (ADR-0282 — UI-R1-10 Partial) — 화면의 묶음 → DisplayList 하나 → GraphicsUI SdkRenderer (Genesyra 장치 · 큐) → 창 크기 텍스처 → 게임 창 (Client · Studio — Studio 화면 · 게임 UI · Player 화면) 은 렌더러가 월드 위에 덮는다 (ADR-0288 — ImGui 없음), IDE · Hub 는 ImGui 없는 창 (ADR-0285). D3D12 검증 (WARP GPU 시험), Vulkan · Metal 은 연결만 (사용자 결정 — 업스트림 검증 뒤), 층이 없는 곳 (Windows 밖 글자) 은 UI 없음 · 헤드리스는 합치기만 (과도기 브리지는 지웠다 — ADR-0289). 실제 창은 QA Q-08 · Q-09 |
| 실행 | `GenesyraStudio` — UI = GraphicsUI 만 (2026-12-08 — 예전 ImGui 화면 · `--ui imgui` 는 지웠다, ADR-0287 · 그 전 ADR-0284). 헤드리스 검증 ✅ · Windows 실제 창은 사람 QA (Q-08) |

## 2. 완료한 세부 작업

UI-R0-01 ~ 08 · 10 ~ 12 (분석 · 대응표 · upstream 요구 · 기준선 · 위험 · 계획 · 브랜치), UI-R1-01 (Core 벤더링 · CMake) · 02 (응용
호스트) · 03 (입력 라우팅) · 04 (과도기 렌더) · 05 (`--ui` 선택 실행 · GraphicsUI 홈) · 06 (경계 검사) · 07 (작업자 → UI 스레드) ·
08 (글자 입력 · IME 자리 · 휠 · 클립보드) · 09 (UI 배율 · DPI — ImGui 와 같은 크기), UI-R2-09 (홈 — 검색 · 가상 목록 · 빼기 · 복구 표시 · 새 프로젝트 · 폴더 열기 · 예제 복사 ·
간격), UI-R2-01 · 02 · 03 (editor/gui · GXML AOT · 토큰 표 — ADR-0175 · 0176; GXML 화면 호스트는 DocumentSession 1.0.0 API — 포커스 · Tab · IME 캐럿 · 클립보드 · 휠, ADR-0255), UI-R2-05 (Dock 작업 공간 — ADR-0177: DockLayout + 패널마다
UiHost, 탭 · 분할선 · 끌기 · Esc 취소 · Ctrl+PageUp/Down · 저장 바이트, 첫 패널 정보 · 단축키 (R2-08 일부) · 콘솔 (R3-06 일부)),
UI-R2-07 (배치 저장 — ADR-0178: 레이아웃 이름별 .guidock, ini 는 변환 없이 프리셋, 놓은 뒤 저장 · 다음 실행 복원),
UI-R3-06 (콘솔 — 수준 거르기 · 지우기 · 복사까지 ImGui 콘솔과 같은 기능),
UI-R4-01 과도기 (ADR-0179 — 프로젝트 안에서 작업 공간이 ImGui 셸 대신: 통과 장면 패널 · 장면 칸 입력은 게임으로 · "기존 UI 로").

## 3. 막힌 것

| 무엇 | 왜 | 푸는 것 |
|---|---|---|
| 장치 손실 · Viewport | GraphicsUI 화면은 GPU 층으로 그린다 (ADR-0282) — 창 렌더러가 TextureOverlayPass 로 덮는다 (ImGui 는 지웠다 — ADR-0289). Windows 밖 글리프 공급자는 업스트림에 없다 (그곳은 UI 없음), 장치 손실 복구는 [계획] | GUI-UP-02 · 07 · UI-R1-11 |
| 끌어다 놓기 (OS 파일 — Linux · macOS) | 패널 안 · 패널 사이 · Windows 의 바깥 파일 놓기는 들어왔다 (ADR-0271 · 0272 · 0275). X11 XDND · Wayland · Cocoa 의 파일 놓기 이벤트는 아직 | Linux · macOS 플랫폼 단계 |
| Script IDE | 여러 줄 코드 편집 컨트롤은 Genesyra Custom Control 로 (ADR-0202), 콘텐츠 패널의 스크립트 · JSON 편집 · 구문 색 (ADR-0203), 실시간 진단 (ADR-0204), 완성 (ADR-0205 — 편집기 안의 떠 있는 목록), hover · 서명 (ADR-0206), 정의 · 참조 · 빠른 수정 (ADR-0207), drafts · F2 (ADR-0208), 찾기 · 바꾸기 (ADR-0209), 접기 (ADR-0210 — R5-01 완료), 디버거 (ADR-0211 · 0212 — R5-03 완료), 여러 파일 찾기 (ADR-0213 — R5-04 완료) — 실기 IME (R5-05) 는 QA | GUI-UP-04 (대신) |
| 게임 런타임 UI | GraphicsUI P9-07 미진행 | GUI-UP-11 |
| 분리 창 · 반복 resize | Genesyra 다중 OS 창 없음 (S-01), GraphicsUI P9-06 물리 GPU resize 메모리 증가 (진행 중) | S-01 · GUI-UP-10 |

## 4. 다음 작업 (순서)

1. **편집 창을 작업 공간으로** — 목록 (R3-02) · 인스펙터 (R3-03 — ADR-0180) · 편집 (툴 — ADR-0181) · 콘텐츠 (R3-05 — ADR-0182, Prefab
   폼 · 나머지는 읽기만) 는 들어왔다. 여러 줄 JSON · 트리거 폼 · 스크립트 편집기는 여러 줄 글 칸 (업스트림) 뒤 — 그 동안 "기존 UI 로". 진단 창 다섯 (통계 · 네트워크 · 실행 · 접속자 · 스크립트 프로파일 — R3-09 ✅, ADR-0183 · 0184) 도 모두 들어왔다.
   떠 있는 명령 팔레트 (R2-08) · 메뉴 · 툴바 (R2-04) 는 들어왔다 (ADR-0215 · 0229 · 0269).
2. Linux · macOS CI 확인 — 사용자 요청으로 리팩터링을 마친 뒤 (PR 을 열어 CI).
3. 사람 QA — Q-00 (ImGui 기준선) · Q-01 (GraphicsUI 홈 — Windows 창) · Q-02 (Dock 작업 공간 — 끌기 · 분할선 · 탭).
4. upstream — GUI-UP-01 · 03 · 04 를 GraphicsUI 작업으로 넘긴다 (이 저장소에서 GraphicsUI 를 고치지 않는다).

## 5. 검증 기록

| 무엇 | 결과 | 날짜 · 명령 |
|---|---|---|
| 구성 · 빌드 (Debug) | 통과 — 구성 로그 "GraphicsUI Core 0.0.1 — external/graphics-ui (fa1e371…)" | 2026-11-26 `cmake --preset windows-msvc` · `cmake --build build/windows-msvc --config Debug` |
| 경고 = 오류 빌드 (/WX) | 통과 (벤더링 Core 의 C4834 경고 1 — 우리 경고 정책 밖, GUI-UP-13) | `cmake --build build/ci-werror --config Debug` |
| 전체 CTest (Debug, project_doctor 제외) | **99 / 99 통과** (문서를 마친 최종 상태) | `ctest --preset windows-msvc-debug -E project_doctor -j 6` |
| 새 시험 | `unit_uihost` 7 케이스 · `unit_client` gui 3 케이스 · `client_graphicsui_home_headless` · `client_ui_rejects_unknown` · `arch_include_lint_selftest` (18) 통과 | 같은 CTest |
| 골든 WorldHash | det_* 16 개 통과 (시뮬레이션 코드를 고치지 않았다) | 같은 CTest |
| 서버 무의존 | 구성 단계 링크 검사 통과 (GenesyraServer ↛ GenesyraUiHost · GraphicsUICore) | 구성 |
| UI-R1-08 · R2-09 (2026-11-26 2 차) | /WX 빌드 · 전체 CTest 99 / 99, 새 시험 uihost 4 · client gui 5 + app 1 (실제 만들기 · 예제 복사 · 빼기 · IME 켜고 끄기) | 같은 명령 |
| UI-R2-05 (2026-11-27) | /WX 빌드 · 전체 CTest (project_doctor 제외) — 전체 CTest 100 / 100, 새 시험 `unit_client` dock 3 + app 1 (266 단언), check_includes 813 파일 0 위반 | 같은 명령 |
| UI-R2-07 (2026-11-27) | /WX 빌드 · 전체 CTest 100 / 100 (project_doctor 제외), 새 시험 `unit_editor` .guidock 1 · `unit_client` 프리셋 1 + app 1 | 같은 명령 |
| UI-R3-06 · 07 (2026-11-27) | /WX 빌드 · 전체 CTest 100 / 100 (project_doctor 제외), `unit_client` dock 7 케이스 (489 단언 — 콘솔 수준 · 지우기 · 복사, 빌드 패널 새 1) | 같은 명령 |
| UI-R3-08 · 09 (2026-11-27) | /WX 빌드 · 전체 CTest 100 / 100 (project_doctor 제외), `unit_client` dock 9 케이스 (618 단언 — 테스트 · 통계 패널 새 2) | 같은 명령 |
| UI-R4-01 과도기 (2026-11-27) | /WX 빌드 · 전체 CTest 101 / 101 (project_doctor 제외), `unit_client` dock 11 케이스 (752 단언 — 장면 통과 · 앱 local server), `client_graphicsui_world_headless` | 같은 명령 |
| UI-R3-02 (2026-11-27) | /WX 빌드 · 전체 CTest 101 / 101 (project_doctor 제외), `unit_client` dock 12 케이스 (887 단언 — 목록 패널 · 앱에서 누르면 실제 선택) | 같은 명령 |
| UI-R3-03 (2026-11-27) | /WX 빌드 · 전체 CTest 101 / 101 (project_doctor 제외), `unit_client` dock 14 케이스 (1246 단언 — 인스펙터 줄 · 편집 · 단추 · 앱에서 토끼의 maxSpeed 를 바꾸고 Ctrl+Z 로 되돌림) | 같은 명령 |
| 편집 (툴) 패널 (2026-11-27, ADR-0181) | /WX 빌드 · 전체 CTest 101 / 101 (project_doctor 제외), `unit_client` dock 15 케이스 (1730 단언 — 툴 단추 · 묶음 · 거르기 · − + 자르기 · 켜고 끄기 · 되돌리기, 앱에서 배치 툴 · Prefab · 간격 · 격자가 Editor 에) | 같은 명령 |
| 콘텐츠 패널 (2026-11-27, ADR-0182) | /WX 빌드 · 전체 CTest 101 / 101 (project_doctor 제외), `unit_client` dock 16 케이스 (2097 단언 — 목록 · 폼 편집 · 검사 · 적용 · 다시 불러오기 · 새 항목 · 읽기만, 앱에서 eco.rabbit 을 고쳐 적용 → 서버 오버레이 → 팩 값으로) | 같은 명령 |
| 실행 · 접속자 패널 (2026-11-28, ADR-0183) | /WX 빌드 · 전체 CTest 101 / 101 (project_doctor 제외), `unit_client` dock 17 케이스 (2320 단언 — 실행 단추 · 역할로 끄기 · 접속자 역할 단추 (서버 규칙) · 나간 사람, 앱에서 패널로 일시정지 · 되돌리기 · 격자 · 접속자에 나) | 같은 명령 |
| 스크립트 프로파일 (2026-11-28, ADR-0184) | /WX 빌드 · 전체 CTest 101 / 101 (project_doctor 제외), `unit_client` dock 18 케이스 (2388 단언 — 진단 창과 같은 표 · 자릿수 · 열 자르기 · 줄 복사 · 같은 모양 갱신, 앱에서 서버의 엔진 시스템 표) | 같은 명령 |
| 월드 패널 (2026-11-28, ADR-0185) | /WX 빌드 · 전체 CTest 101 / 101 (project_doctor 제외), `unit_client` dock 19 케이스 (2717 단언 — 저장 · 기록 · 이름 · 목록 · 불러오기 · 재생 · 탐색 자르기 · 역할, 앱에서 패널로 테스트 플레이 → 멈추기) | 같은 명령 |
| 게임 패널 (2026-11-28, ADR-0186) | /WX 빌드 · 전체 CTest 101 / 101 (project_doctor 제외), `unit_client` dock 20 케이스 (2858 단언 — 상태 줄 · 점수 · 상태 · 역할별 단추 · 행동 쥐기 · 놓기 · 키보드, 앱에서 ecosystem 의 행동을 패널로 쥐고 놓음) | 같은 명령 |
| 입력 나누기 (2026-11-28, ADR-0187) | /WX 빌드 · 전체 CTest 101 / 101 (project_doctor 제외), `unit_client` dock 21 케이스 (2950 단언 — 누른 자리 주인 두 방향 · Esc 로 장면 · 글자 칸 · 수정자 · 가려진 장면, 앱에서 장면 끌기가 패널 위로 · Esc → 게임 키) | 같은 명령 |
| 부분 갱신 (2026-11-28, ADR-0191) | /WX 빌드 · 전체 CTest, `unit_client` dock 24 케이스 (3124 단언 — 보이는 · 숨은 패널, 탭을 누른 feed 뒤 세기, 알림 · 프리셋, 앱에서 숨은 편집 탭은 모델 없음 → 누른 frame 에 생김), 벤치 shown=false | 같은 명령 · `sbx_bench --only gui.` |
| 진행 표시 (2026-11-28, ADR-0190) | /WX 빌드 · 전체 CTest, `unit_client` dock 23 케이스 (3081 단언 — 빌드 · 테스트 글 · 누르면 그 패널 · 다 끝나면 칸 0) | 같은 명령 |
| 상태 표시줄 · 알림 (2026-11-28, ADR-0189) | /WX 빌드 · 전체 CTest, `unit_client` dock 23 케이스 (띠 자리 · ImGui 와 같은 글 · 일시정지 · 배속 · 알림 처음 한 번 · 단추 → 알림 탭 · 포커스 그대로 · 감싸기 · 앱 월드의 모델), 헤드리스 "그룹 4 · 패널 17" | 같은 명령 |
| 작업 공간 메뉴 바 (2026-11-30, ADR-0215) | /WX 빌드 · 전체 CTest, `unit_client` workspace menu bar (펼치기 · 옮겨 바꾸기 · 명령 · 하위 메뉴 패널 · 프리셋 · 키 · 바깥 · when) · app (로컬 서버 — 앱의 명령 표로 6 메뉴 · 도킹이 띠 아래) | 같은 명령 |
| 스크립트 포맷 (2026-12-07, UI-R5-02) | 전체 CTest · /WX 빌드, `unit_client_dock` content panel (UI-R5-02 — 맞춤 · 한 되돌리기 · 이미 맞음 · 문법 오류 · 보기만) | 같은 명령 |
| Studio 팔레트 · 켜진 상태 (2026-12-07, ADR-0269) | 전체 CTest · /WX 빌드, `unit_editor` command service 켜진 상태 · `unit_client_dock` workspace command palette · toolbar (눌린 모양 · 메뉴 체크) · app (홈 → 작업 공간 → 팔레트로 테마) | 같은 명령 |
| 맥락 메뉴 · 툴팁 (2026-12-07, ADR-0270) | 전체 CTest · /WX 빌드, `unit_client_dock` hierarchy panel (UI-R3-11 — 개체 · 그룹 · 고르지 않은 줄 · 꺼진 지우기 · 빈 곳 · Esc) · workspace toolbar (툴팁 30 frame · 누르면 숨김 · setTooltip · 창 끝) | 같은 명령 |
| UI-R1-10 GPU 층 (2026-12-08, ADR-0282) | Debug · /WX 빌드, 전체 CTest (project_doctor 제외), `unit_uihost` 합성기 4 케이스 · `unit_client` 글꼴 표 1 (맑은 고딕 em / 크기 0.752 — 측정), `render_tests_warp` 의 `graphics-ui layer` (D3D12 WARP · Debug Layer 경고 0 · 자원 0 — 불투명 · 투명 · 반투명 · 글자 · 크기 바꾸기), 서버 전용 구성. Vulkan · macOS 는 검증하지 않음 (사용자 결정), 실제 창은 Q-08 | `ctest --preset windows-msvc-debug -E project_doctor` · `sbx_render_tests --rhi dx12 --warp --debug` |
| UI-R3-04 그림 · 에셋 패널 (2026-12-08, ADR-0283) | Debug · /WX 빌드, 전체 CTest (project_doctor 제외), `unit_uihost` 그림 저장소 · 합성기 그림 지도, `unit_client` 브리지 DrawImage, `render_tests_warp` 층 그림 (D3D12 WARP · Debug Layer — 2 × 1 그림을 올려 그리고 읽기 · 내리기), `unit_client_dock` 에셋 패널 + app (실제 PNG 썸네일), 서버 전용 구성. 실제 창은 Q-08 | `ctest --preset windows-msvc-debug -E project_doctor` · `sbx_render_tests --rhi dx12 --warp --debug` |
| 기본 UI = GraphicsUI (2026-12-08, ADR-0284) | 전체 CTest (project_doctor 제외), `unit_client` 옵션 (기본 · imgui · graphicsui · 틀린 값 · 도움말), `studio_headless_smoke` (옵션 없이 GraphicsUI 홈), `studio_imgui_home_headless` · `studio_imgui_world_headless` (GraphicsUI 화면이 생기면 FAIL), `studio_no_ui_headless`, `studio_layout` (ImGui `.ini` — `--ui imgui`) | `ctest --preset windows-msvc-debug -E project_doctor` |
| ImGui 없는 창 — IDE · Hub (2026-12-08, ADR-0285) | Debug · /WX 빌드, 전체 CTest (project_doctor 제외), `unit_uihost` 글꼴 재기 (만든 글꼴 — cmap 4 · 12 · .ttc · 깨짐 · ImGui 규칙), `unit_client` (이 기계의 사슬 malgun + segoeui + seguisym 로 잰 값 = ImGui, 상대 오차 1e-4 · GuiWindowHost 헤드리스), `render_tests_warp` "without ImGui" (층 → TextureOverlayPass → 읽기, Debug Layer 경고 0 · 남은 자원 0), IDE · Hub 헤드리스 CTest, `arch_include_lint_selftest` (31). 실제 창은 Q-08 | `ctest --preset windows-msvc-debug -E project_doctor` · `sbx_render_tests --rhi dx12 --warp --debug` |
| 게임 창 UI = GraphicsUI (2026-12-08, ADR-0288 — UI-R7-01) | Debug · /WX 빌드, 전체 CTest (project_doctor 제외), 서버 전용 빌드, `unit_client` game app ui (작업 공간 위 클릭 · F1 · 프레임 고리 · 화면 이름 · 게임 UI 명령 — clip · 테두리 · 배율 · 대체 글자 · 머티리얼 색) · font fallback (글꼴 파일 사슬 · 배율 3 = DPI 1.5 × uiScale 2 · 층 없음) · player mode (GraphicsUI 단추 — 끝내기 · 다른 게임 열기 · 알림 닫기) · client script session (스크립트 글자 명령), 프로젝트 `player_mode` ("UI 화면: Genesyra Player" · 개발 화면 없음) · `client_safe_mode`, 헤드리스 실행 (Player 홈 · `--world` · Studio 홈 로그), check_includes (게임 앱 층 ImGui 금지) · check_docs | 실제 창 GPU 덮기 — QA Q-09 |
| 예전 ImGui 설정 옮기기 (2026-12-08, ADR-0290 — UI-R10-04) | Debug · /WX 빌드, 전체 CTest (project_doctor 제외 — `unit_editor` test_layout_service .ini → .ini.old · removeStudioSetting, `studio_layout` 5 단계 헤드리스 Studio), 서버 전용 빌드, check_includes · check_docs | 사람의 실제 설정 폴더 — 없음 (헤드리스가 같은 길) |
| ImGui 라이브러리 삭제 (2026-12-08, ADR-0289 — UI-R10-02 · 03) | Debug · /WX 빌드, 전체 CTest (project_doctor 제외 — `render_tests_warp` GPU 층 TextureOverlayPass 덮기 · 글자 · 그림, `arch_include_lint_selftest` 35 · `arch_headless_configure`), 서버 전용 빌드, check_includes (ImGui 헤더 0) · check_docs | 실제 창 — QA Q-08 · Q-09 |
| GraphicsUI 4906ae6 (2026-12-08, ADR-0281) | /WX 빌드 · 서버 · 도구 전용 구성 · 전체 CTest (`unit_uihost` document view 휠 — 다음 frame 에 자식이 한 칸 위로), check_includes · check_docs | `python tools/vendor_graphics_ui.py --ui D:/source/GraphicsUI --commit 4906ae6d32a9a8230cccff4cea32edaf2f87d1b3` |
| GraphicsUI 6a74c49 (2026-12-08, ADR-0286) | /WX 빌드 · 서버 전용 구성 · 전체 CTest (`render_tests_warp` GPU 층 그대로), check_includes · check_docs. Metal (macOS) 은 빌드 · 실행하지 않았다 (ADR-0279 · 사용자 결정) | `python tools/vendor_graphics_ui.py --ui D:/source/GraphicsUI --commit 6a74c49170d3a85244ee0d03801a95fecbeceeed` |
| GraphicsUI Core 1.0.0 4d54489 (2026-12-03, ADR-0253) | /WX 빌드 · 서버 · 도구 전용 구성 · 전체 CTest (GXML 화면 · client_graphicsui_home_headless · 골든 해시 포함), check_includes · check_docs, 공개 헤더 diff (더하기 · 주석) | `python tools/vendor_graphics_ui.py --ui D:/source/GraphicsUI --commit 4d54489f28248f5452f0ab1b13b5cbd25fe3cc78` — Core 만, SdkRenderer 는 아직 |
| GraphicsUI Core 1e071e6 (2026-11-30, ADR-0214) | /WX 빌드 · 전체 CTest 101 / 101 (client_graphicsui_home_headless · 골든 해시 포함), check_includes · check_docs, 공개 헤더 diff (더하기뿐 · DrawImage) | `python tools/vendor_graphics_ui.py --ui D:/source/GraphicsUI --commit 1e071e6c00266c058bf26c893469533d34439feb` 뒤 같은 명령 |
| 여러 파일 찾기 (2026-11-30, ADR-0213) | /WX 빌드 · 전체 CTest, `unit_client` content panel (ADR-0213 — 팩 두 파일 · 처음 글 · 4 곳 파일 2 · 대소문자 · 누르면 그 파일 · drafts 에서 · 없음) | 같은 명령 |
| 손 중단점 · logpoint (2026-11-30, ADR-0212) | /WX 빌드 · 전체 CTest, `unit_client` debugger panel (ADR-0212 — 실제 기록: 칸 · Enter · 코드 없는 줄 · 고르면 칸 · 글 고치기 · logpoint 는 끝까지 · 남은 글) | 같은 명령 |
| 디버거 패널 (2026-11-30, ADR-0211) | /WX 빌드 · 전체 CTest, `unit_client` debugger panel (실제 기록 — 열기 · 시작 · 멈춤 · 프레임 · 지역 · 감시 · 계속 · 중단점 빼기 · 끝 해시 일치 · 처음부터) · content panel (ADR-0211 — 줄 번호 칸 중단점 · showScriptLine · 탭 자리) | 같은 명령 |
| 접기 (2026-11-30, ADR-0210) | /WX 빌드 · 전체 CTest, `unit_client` code editor fold (범위 · 행 · ▾▸ · 단축키 · 위아래 · 편집 뒤 · 캐럿 · 5 만 줄), 앞선 편집기 · 패널 시험, `sbx_bench --only gui.code_editor` | 같은 명령 |
| 찾기 · 바꾸기 (2026-11-30, ADR-0209) | /WX 빌드 · 전체 CTest, `unit_client` code buffer find (대소문자 · 겹치지 않음 · 한 단계 · 10 만 줄) · code editor find (증분 · 다음 / 이전 · F3 · 하나 / 모두 바꾸기 · 되돌리기 · 보기만) | 같은 명령 |
| 스크립트 drafts · F2 (2026-11-30, ADR-0208) | /WX 빌드 · 전체 CTest, `unit_client` code editor input · content panel (ADR-0208 — 팩 두 파일 이름 바꾸기 · 한 단계 · drafts ✎ · 보관한 글로 진단 · F12 로 보관한 글 열기 · 버리기) · content panel (ADR-0207 — 고친 채 F12) | 같은 명령 |
| 스크립트 색인 (2026-11-29, ADR-0207) | /WX 빌드 · 전체 CTest, `unit_client` content panel (ADR-0207 — 팩 두 파일 · F12 같은 파일 / 다른 스크립트 · 고친 것이 있으면 알림 · Shift+F12 참조 · 누르기 · Ctrl+. 빠른 수정), ImGui 쪽 script assist · navigation | 같은 명령 |
| 스크립트 hover · 서명 (2026-11-29, ADR-0206) | /WX 빌드 · 전체 CTest, `unit_client` code editor tip (hoverPos · 감기 · 자리) · content panel (ADR-0206 — 팩을 읽은 언어 서비스로 hover · 서명 열기 · 닫기) | 같은 명령 |
| 스크립트 완성 (2026-11-29, ADR-0205) | /WX 빌드 · 전체 CTest, `unit_client` code editor popup (자리 · 키 · 누르기 · 바깥 편집) · content panel (ADR-0205 — 팩을 읽은 언어 서비스로 ctx. · 이름 완성 · 거르기 · 넣기 · Esc) | 같은 명령 |
| 스크립트 실시간 진단 (2026-11-29, ADR-0204) | /WX 빌드 · 전체 CTest, `unit_client` content panel (ADR-0204) 둘 — 패널 (때 · 밑줄 · 진단 줄 · 누르면 그 자리 · 늦은 답) · runGuiScriptAnalysis (팩을 읽은 검사기) | 같은 명령 |
| 콘텐츠 패널 코드 편집 · 구문 색 (2026-11-29, ADR-0203) | /WX 빌드 · 전체 CTest, `unit_client` syntax tokens · syntax highlighter · content panel (편집기로 고쳐 적용 · 버리기 · 보기만), `sbx_bench --only gui.code_editor` (typing_highlight) | 같은 명령 |
| 코드 편집 컨트롤 (2026-11-29, ADR-0202) | /WX 빌드 · 전체 CTest, `unit_client` code buffer · code editor (8 케이스 — 그래핌 · 되돌리기 · 10 만 줄 · 키 · 끌기 · 가상 그리기), `sbx_bench --only gui.code_editor` (RelWithDebInfo) | 같은 명령 |
| 인스펙터 Prefab 으로 만들기 (2026-11-29, ADR-0201) | /WX 빌드 · 전체 CTest, `unit_client` "inspector panel (ADR-0201)" (제안 · 따라가기 · 검사 글 · 역할 · 의도), app (로컬 서버) 토끼 → `eco.rabbit_variant` (서버 오버레이 · 잇기 · 제안 따라감 · Ctrl+Z 한 번에), `unit_editor` prefab from entity | 같은 명령 |
| 콘텐츠 보기 열쇠 · GXML 바인딩 (2026-11-29, ADR-0200) | /WX 빌드 · 전체 CTest, app (로컬 서버) 콘텐츠 보기 만든 수 (숨김 0 · 보임 1 · 그대로 · 종류 1 · 오버레이 1), `sbx_bench --only gui.workspace_list` · `gui.gxml_binding` (RelWithDebInfo) | 같은 명령 |
| UI 디자이너 스타일 (2026-11-29, ADR-0199) | /WX 빌드 · 전체 CTest, `unit_editor` ui designer (UI-R6-04) 스타일 둘 (같은 되돌리기 · 거절 · 표 만들기 · 저장 둘 다 · 오류면 저장 거절), `unit_client` dock — ui designer panel (UI-R6-04): style tab | 같은 명령 |
| UI 디자이너 이벤트 · 바인딩 (2026-11-29, ADR-0198) | /WX 빌드 · 전체 CTest, `unit_editor` ui designer (UI-R6-04) 둘 (이벤트 · 바인딩 모양 · 거절 · 후보), `unit_client` dock — ui designer panel (UI-R6-04) (탭 · 후보 › · 정수 아닌 값 · 틀린 식 거절 · 빼기 · "모두" 6 칸 → 해상도) | 같은 명령 |
| UI 디자이너 패널 (2026-11-29, ADR-0197) | /WX 빌드 · 전체 CTest, `unit_client` dock 30 케이스 (ui paint renderer · ui designer panel — 열기 · 그리기 · 고르기 · 끌기 · 속성 · 더하기 · 저장 · 되돌리기, 앱에서 프로젝트 문서 열기), `unit_editor` ui designer, 헤드리스 "그룹 4 · 패널 19" | 같은 명령 |
| 비정상 종료 복구 (2026-11-29, ADR-0195) | /WX 빌드 · 전체 CTest (`studio_recovery` 포함), `unit_client` dock 27 케이스 (recovery card — 글 · 탭 앞으로 · 의도 · 월드 없으면 복구 꺼짐, 앱에서 깨끗하지 않은 복구본 → 카드 → 복구 = worlds/recovered-1 · 버리기 = 복구본 지움, 끝내기 전에 뜬 .guidock 으로 되살림) | 같은 명령 |
| 키 패널 (2026-11-28, ADR-0194) | /WX 빌드 · 전체 CTest, `unit_client` dock 25 케이스 (keys panel — 줄 · 겹침 · 의도 · 꺼짐 규칙, 앱에서 패널로 F8 다시 묶기 · 패널 위 클릭 무시 · 기본 · Esc 취소), 헤드리스 "그룹 4 · 패널 18" | 같은 명령 |
| 장면 칸 편집 도구 · 모드 띠 (2026-11-28, ADR-0193) | /WX 빌드 · 전체 CTest, `unit_client` dock 24 케이스 (scene pane 의 띠 · 앱에서 배치 툴로 장면 칸 → 새 개체 · Ctrl+Z → 사라짐 · 테스트 플레이 띠) | 같은 명령 |
| 나머지 대량 목록 (2026-11-28, ADR-0192) | 벤치 `gui.workspace_list` · `gui.workspace_hierarchy` query (RelWithDebInfo, A/B 3 회 — 콘텐츠 패널 쪽 10 만 18.7 → 3.6 ms), /WX 빌드 · 전체 CTest, `unit_client` dock 24 케이스 | `sbx_bench --only gui.` |
| 대량 목록 (2026-11-28, ADR-0188) | 벤치 `gui.workspace_hierarchy` (RelWithDebInfo) 10 만 개체 29.6 → 4.7 ms, /WX 빌드 · 전체 CTest, `unit_client` 2 만 줄 굴린 뒤 누르기 | `sbx_bench --only gui.` · [PERFORMANCE_BASELINE](PERFORMANCE_BASELINE.md) 3.2 |
| 실제 실행 (헤드리스) | `GenesyraClient --headless --ui graphicsui` — 컴포넌트 13 · 그리기 명령 32 · 정상 상태 배치 0.008 ms (Release) | [PERFORMANCE_BASELINE](PERFORMANCE_BASELINE.md) 3장 |
| 잘못된 값 | `--ui qt` → 종료 코드 2 · 오류 줄 | 직접 실행 |

검증하지 못한 것:

| 무엇 | 이유 |
|---|---|
| 실제 창에서 GraphicsUI 홈 (Windows D3D12 · macOS Metal) | 이 세션은 사용자 화면에 창을 띄우지 않는다 — QA Q-01 |
| Linux X11 창 (`client_x11_graphicsui_home`) | CI 에서만 돈다 — 이 브랜치는 PR 을 열어야 CI 가 돈다 (CI 는 master push · PR 에서) |
| 커밋마다 빌드 | 구현 커밋 하나에 묶었다 (vendoring · CMake · uihost · client 를 한 번에 빌드 · 시험) |
| ImGui 판과 같은 조건 성능 비교 | 창 · GPU 실행 필요 (UI-R9) |
| GPU 층 — 실제 창 · Vulkan · macOS (ADR-0282) | 실제 창은 사용자 화면에 띄우지 않았다 (Q-08). Vulkan · Metal 은 사용자 결정으로 검증하지 않는다 — GraphicsUI 가 Vulkan · macOS 를 검증한 뒤 |

## 6. 커밋

| 커밋 | 내용 |
|---|---|
| `da274e9` | external: GraphicsUI Core 를 고정 커밋 fa1e371 로 (UI-R1-01 의 벤더링) |
| `75a71fd` | uihost · client · docs: UI-R0 분석 · 설계 (ADR-0174 · 이 폴더), UI-R1-01 ~ 07 구현 · 시험 |
