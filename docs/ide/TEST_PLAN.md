# SandboxIDE 시험 계획

| 층 | 무엇 | 어디 | 상태 |
|----|------|------|------|
| 단위 (헤드리스) | 파일 형식 · 지원 수준, 프로젝트 열기 · 경로 검사, 문서 열기 · 저장 · 바깥 변경 · JSON 검사 | `tests/unit/ide/test_ide.cpp` (`unit_ide`) | ✅ |
| 단위 (헤드리스 GUI) | 작업 공간 — 프로젝트 없이 시작 · 메뉴 · 도킹 자리 · 탐색기 누르기 · 치기 (한글) · 고친 표시 · Ctrl+S · Ctrl+Shift+S · Ctrl+W · Ctrl+Q · 문제 패널 | 같은 파일 | ✅ |
| 단위 (헤드리스 GUI) | 스크립트 — 진단 (300 ms · 밑줄 · 문제 줄), 언어 기능 (F12 · Shift+F12 찾기 결과 · hover · 완성 · 서명 · F2 · Ctrl+. · 설치 패키지 읽기 전용) | 같은 파일 ("ide diagnostics" · "ide language") | ✅ |
| 단위 (헤드리스 GUI) | 탐색기 — 오른쪽 누르기 맥락 메뉴 · 이름 칸 · 파일 조작 · 열린 문서 · 지킴 · 휴지통 | 같은 파일 ("ide explorer") | ✅ |
| 단위 (헤드리스) | 설정 — 왕복 · 최근 규칙 · 깨진 파일 · 더 새 판; 시작 화면 — 최근 열기 · 닫기 · Ctrl+O · 새 프로젝트 · 배치 · 테마 복구 | 같은 파일 ("ide settings" · "ide start") | ✅ |
| 단위 (헤드리스 GUI) | 검사 · 빌드 (샘플 사본 — 통과 · 실패 · 문제 줄 → 소스 · 패키지) · 실행 (가짜 런처 — 인자 · 로그 꼬리 · 끝 · 중지) | 같은 파일 ("ide run plan" · "ide build") | ✅ |
| 단위 (헤드리스 GUI) | 디버거 — F9 중단점 · 기록 열기 · 시작 (디버그 스레드) · 멈춘 줄 · 편집기에서 보기 · 프로젝트 닫기 | 같은 파일 ("ide debugger") | ✅ |
| 단위 (헤드리스 GUI) | 탐색기 끌어다 놓기 (폴더 · 빈 곳 · 같은 폴더 · 자기 안 · 지킴 · Esc · 떼기 = 열기) · 실행 구성 (글 · 범위 · 계획 · 저장) | 같은 파일 ("ide explorer drag" · "ide run config") | ✅ |
| 단위 (헤드리스 GUI) | 끝내기 전 확인 (취소 · 모두 저장 · 버리기 · 창 닫기 길) · 작업 복구 (3 초 · 충돌 · 제안 · 복구 · 버리기 · 깨끗이) | 같은 파일 ("ide quit" · "ide recovery") | ✅ |
| 단위 (헤드리스 GUI) | 프로젝트 안 검색 · 바꾸기 (서비스 — 맞춤 · 범위 · 저장 안 한 글 · 상한, 화면 — Ctrl+Shift+F · H · 확인 · 고친 채) | 같은 파일 ("ide search service" · "ide search") | ✅ |
| 단위 (헤드리스 GUI) | 툴바 — 단추 차례 · 메뉴와 같은 켜짐 · hover 안내 · 저장 · 설정 · 팔레트 단추 · 보기 › 툴바 끄기 · 설정 왕복 | 같은 파일 ("ide toolbar") · `unit_client` "workspace toolbar" | ✅ |
| 단위 (헤드리스 GUI) | 설정 화면 — 거르기 · 고르기 띠 · 켜짐 · 글 칸 검사 (수 · 범위) · 확인 거절 · 확인 · 취소 · 실행 구성… · 저장 왕복 · 마지막 프로젝트 · 최근 비우기 · 작업 복구 끔 | 같은 파일 ("ide settings screen") | ✅ |
| 단위 (헤드리스 GUI) | 명령 팔레트 — 메뉴를 펼친 명령 · 거르기 · 실행 · 꺼진 명령 · Esc · 밖 누르기 · 줄 누르기 · 글자 가로채기 | 같은 파일 ("ide palette") | ✅ |
| 실행 파일 (헤드리스) | `--version`, 모르는 옵션, 프로젝트 없이, 샘플 프로젝트 + 파일, 없는 프로젝트, `--settings` · 헤드리스 기본 설정 없음 · 옵션 충돌 | CTest `ide_*` | ✅ |
| 경계 | 링크 · include | 구성 단계 · check_includes | ✅ |
| 실제 창 | D3D12 · Vulkan · Metal 창, IME, DPI, 크기 바꾸기, 최소화 유휴 | [QA_CHECKLIST](QA_CHECKLIST.md) | Todo |
| 물리 GPU 성능 | 프레임 시간 · 1 % Low · 입력 지연 | [PERFORMANCE_BASELINE](PERFORMANCE_BASELINE.md) | Todo |

자동 · 헤드리스 · 실제 창 · 물리 GPU 결과를 섞어 적지 않는다. 헤드리스 CPU 벤치를 GPU 렌더 성능으로 적지 않는다.
