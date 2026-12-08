# 사람의 화면 QA (GraphicsUI 통합)

> 사람이 실제 창 · GPU · 입력기로 확인하는 것. 헤드리스 · CI 결과로 대신하지 않는다. 확인하면 날짜 · OS · GPU · 결과를 적는다.
> 제품 수동 QA ([qa/MANUAL-QA](../qa/MANUAL-QA.md)) 와 따로 — 리팩터링 줄의 기능이 기본 UI 가 되면 그쪽으로 옮긴다.

| ID | 무엇을 | 명령 · 절차 | 기대 | 결과 |
|---|---|---|---|---|
| Q-00 | ImGui Studio 기준선 (UI-R0-09) | `GenesyraClient` (옵션 없이) — 홈 · 프로젝트 열기 · 1080p 창 | FPS · 1 % Low · 입력 지연 기록 (PERFORMANCE_BASELINE 4장) | [ ] |
| Q-01 | GraphicsUI 홈 — Windows D3D12 실제 창 (UI-R1-12 · R2-09) | `GenesyraClient --ui graphicsui` | 제목 · 최근 목록 · 폼이 보인다. 검색 칸에 쓰면 목록이 걸러진다 · ↑↓ Enter 로 연다 · 휠로 긴 목록이 밀린다 · 행 클릭 → 그 프로젝트가 열리고 ImGui 셸. 이름을 쓰면 gameId · 폴더가 제안된다 · 만들기 → 프로젝트가 생기고 열린다. 폴더 열기. 예제 ‹ › · 복사해서 열기. 목록에서 빼기 (단추 · Delete). 복구 가능 표시 (비정상 종료 뒤). 간격 보통 ↔ 촘촘. Ctrl+A · C · V · Z 가 칸 안에서 · 칸을 눌러 캐럿 놓기. "기존 UI 로" → ImGui 홈 | [ ] |
| Q-01b | 같은 것 — Linux Vulkan (X11) · macOS Metal | 같은 명령 | 같은 결과 | [ ] |
| Q-01c | 한국어 글자 · IME | 최근 목록에 한글 이름 프로젝트, 이름 칸에 한글 입력 (조합 · 확정 · 취소) | 한글이 깨지지 않는다. 후보 · 조합 창이 캐럿 자리에 뜬다 (OS 창 — 칸 안 미리보기는 S-04). 확정 글자가 칸에 들어간다 | [ ] |
| Q-01d | DPI 125 % · 200 % · 창 크기 바꾸기 | 디스플레이 배율 바꾸고 실행 · 창 끌어 크기 | 글자 · 배치가 흐려지거나 잘리지 않는다. GraphicsUI 홈과 ImGui 홈 (기존 UI 로) 의 글자 크기가 같다 (같은 배율 — R1-09). 실행 중 모니터를 옮겨 DPI 가 바뀌면 두 UI 모두 시작 배율을 유지한다 (기록) | [ ] |
| Q-02 | Dock · 탭 · 분리 · 재도킹 · 레이아웃 복원 (UI-R2) | [계획] | | — |
| Q-03 | 반복 resize · 메모리 추세 (UI-R2 · R8-05) | [계획] | 고정 Viewport 시험으로 대신하지 않는다 | — |
| Q-04 | 프로젝트 생성 → 편집 → 저장 → 재실행, Sprite 배치 → Component 편집 → Prefab (UI-R3) | [계획] | | — |
| Q-05 | Scene · Game Viewport · 피킹 · 기즈모 (UI-R4) | [계획] | | — |
| Q-06 | Script 작성 → 빌드 → Test Play · 한국어 IME · 대용량 문서 (UI-R5) | [계획] | | — |
| Q-07 | 비정상 종료 복구 (자동 저장 · 레이아웃) | [계획] | | — |
| Q-08 | GraphicsUI GPU 층 — Windows 실제 창 (UI-R1-10, ADR-0282) | `GenesyraStudio --ui graphicsui` (홈 · 설정 · 프로젝트 → 작업 공간 · 장면 통과), `GenesyraIDE`, `GenesyraHub` — D3D12 (기본), Studio 는 `--rhi vulkan` 도. 비교: 같은 명령을 환경 변수 `GENESYRA_GUI_BRIDGE=1` 로 (과도기 브리지) | 로그에 "GraphicsUI 화면을 GPU 층으로 그린다 — GraphicsUI SdkRenderer · D3D12 (또는 Vulkan) · … · Malgun Gothic". 브리지 실행과 배치 · 색이 같다 · 글자 크기 · 기준선이 거의 같다 (글자 너비가 칸을 넘지 않는다). 알림 · 명령 팔레트 (ImGui 창) 가 화면 위에 뜬다. 장면 통과 영역에 월드가 비치고 모드 띠의 반투명이 맞다. 창 크기 바꾸기 · 최소화 → 복원 · DPI 125 % 에서 흐려지거나 어긋나지 않는다. Vulkan 은 미검증 경로 — 실패하면 로그 경고 뒤 브리지로 계속 그려진다 (기록) | [ ] |
| Q-09 | 게임 창 UI = GraphicsUI (UI-R7-01, ADR-0288) — Windows 실제 창 | `GenesyraClient` (Player 홈 → 게임 열기 · 오류 화면 · 알림 카드), `GenesyraClient --world ecosystem_small` (게임 UI HUD · 메뉴 · `ctx.label` 스크립트 글자), `GenesyraStudio` (작업 공간 · 테스트 플레이 — 게임 UI 가 작업 공간 아래) — D3D12 (기본). DPI 125 % · client.json uiScale 1.5 도 | 로그 "GraphicsUI 창 · 글꼴 … · 배율 × N". 월드 위에 게임 UI · 스크립트 카드 · Player 화면이 그려지고 통과 영역에 월드가 비친다. 단추 · 경로 칸 (한국어 IME · Ctrl+V) 이 눌린다. 게임 UI 위 클릭은 월드에 가지 않는다. 끝 보고 "UI 화면:" 에 그린 화면. 창 크기 바꾸기 · 최소화 → 복원에서 어긋나지 않는다. Vulkan (`--rhi vulkan`) · Metal 은 미검증 경로 (사용자 결정 — 업스트림 검증 뒤) | [ ] |
