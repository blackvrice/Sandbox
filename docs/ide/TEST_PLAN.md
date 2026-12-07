# GenesyraIDE 시험 계획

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
| 단위 (헤드리스) | 최근 파일 설정 — 프로젝트마다 · 맨 앞 · 15 개 · 나쁜 경로 · 탭 · 폴더 옮기기 · 빼기 · 다시 기억 · 저장 왕복 · 손으로 고친 값 | 같은 파일 ("ide recent files service") | ✅ |
| 단위 (헤드리스 GUI) | 최근 파일 — 메뉴 · 탭 기록 · 다시 열면 그 탭 (없어진 파일 빼기) · Ctrl+P (차례 · 거르기 · Enter) · 이름 바꾸기 · 휴지통 · 없어진 최근 파일 · 설정으로 끄기 | 같은 파일 ("ide recent files") | ✅ |
| 단위 (헤드리스) | 문서마다 편집 상태의 바탕 — CodeBuffer::assign (바뀐 줄만 한 단계 · 캐럿 · CRLF · 한글) · CodeEditor takeView / restoreView (기록 · 스크롤 · 접기 · 편집 번호) | `tests/unit/client/test_gui_code_editor.cpp` ("code buffer assign" · "code editor view") | ✅ |
| 단위 (헤드리스 GUI) | 문서마다 편집 상태 — 탭을 오가도 캐럿 · 스크롤 · 되돌리기 · 프로젝트 바꾸기 한 단계 · 이름 바꾸기 따라감 · 닫으면 잊는다 | `tests/unit/ide/test_ide.cpp` ("ide editor state") | ✅ |
| 단위 (헤드리스) | 바깥 변경 살피기 — 수정 시각 · 크기가 같으면 읽지 않음 · full · 같은 글 = 저장한 글 · 지워짐 · 되살림 · 내 저장 | `tests/unit/editor/test_document_service.cpp` ("바깥 변경 살피기") | ✅ |
| 단위 (헤드리스 GUI) | 바깥 변경 — 곧 다시 읽기 (한 단계) · 고친 문서 고르기 (유지 · 덮어쓰기 · 다시 읽기) · 저장 거절 · 다른 탭 · 지워짐 · 창 포커스 · 설정으로 끄기 | `tests/unit/ide/test_ide.cpp` ("ide disk changes") | ✅ |
| 단위 (헤드리스) | 줄 옮기기 · 한 벌 더 · 줄 주석 · 짝 넣기 · 감싸기 · 짝 지우기 · 블록 Enter (CodeBuffer) · 키 · 덮어 치기 · 따옴표 규칙 · 끄기 · 보기만 · 접힘 (CodeEditor) | `tests/unit/client/test_gui_code_editor.cpp` ("lines · pairs") | ✅ |
| 단위 (헤드리스 GUI) | 편집 도움 — 언어마다 CodeEditing · Ctrl+/ · Alt+↓ · 짝 · 설정 autoClose · ide.json | `tests/unit/ide/test_ide.cpp` ("ide editing help") | ✅ |
| 단위 (헤드리스) | 서식 맞추기 — 규칙 · 거절 · 낱말열 견주기 · 샘플 (맞춘 글 그대로 · 망가뜨린 글 → 처음 글 · 팩 컴파일 결과 같음) · 큰 파일 시간 | `tests/unit/script/test_formatter.cpp` | ✅ |
| 단위 (헤드리스 GUI) | 서식 맞추기 명령 — Shift+Alt+F · 한 되돌리기 단계 · 이미 맞음 · 문법 오류 · 스크립트만 | `tests/unit/ide/test_ide.cpp` ("ide format") | ✅ |
| 단위 (헤드리스) | Studio 연결 — 요청 글 · 판 · 거절, 기록 · heartbeat · 치우기, 보내기 · 받기, openInIde (띄우기 · 보내기 · 이미 열림), ideRequestForScript, spawnDetached | `tests/unit/editor/test_ide_link.cpp` · `test_script_assist.cpp` ("script file") · `test_test_service.cpp` ("띄우고 놓기") | ✅ |
| 단위 (헤드리스 GUI) · CTest | IDE 받기 — 그 줄 · 칸, 다른 프로젝트 · 프로젝트 밖 · 없는 파일 · 틀린 파일 거절 · 끝나면 기록 지움, `--line` · `--column` | `tests/unit/ide/test_ide.cpp` ("ide link") · CTest `ide_headless_open_line` | ✅ |
| 단위 (헤드리스) · GUI | GraphicsUI 구문 강조 어댑터 — 색 · 일부 맞추기 · 편집 뒤 문서 = 버퍼 · 언어 바꾸기 · CRLF · 큰 GXML 시간, IDE 의 .gxml · .gcss | `tests/unit/client/test_gui_code_editor.cpp` ("gui syntax adapter") · `tests/unit/ide/test_ide.cpp` ("ide gxml · gcss") | ✅ |
| 단위 (헤드리스) · GUI · 통합 | Git 상태 — porcelain v2 읽기 · 변경 패널 · 탐색기 글자 · 상태 표시줄 · 다른 스레드 · 진짜 git 임시 저장소 · 하위 폴더 프로젝트 | `tests/unit/ide/test_ide.cpp` ("ide git") | ✅ |
| 단위 (헤드리스) · GUI | 여러 커서 — 더하기 · 합치기 · 커서마다 편집 (한 되돌리기 단계 · 커서도 되돌림) · 옮기기 · Ctrl+D · Ctrl+Shift+L · 붙여넣기 나누기 · 키 · Alt+누르기 · 복사 · Esc | `tests/unit/client/test_gui_code_editor.cpp` ("multi-cursor") | ✅ |
| 단위 (헤드리스 GUI) · 통합 | Git 쓰기 (인자 · 다른 스레드 · 다시 읽기 · 메뉴) · 터미널 (가짜 런처 · 진짜 PowerShell / sh — 작업 폴더 · 한글 출력 · 종료 코드) | `tests/unit/ide/test_ide.cpp` ("ide git write" · "ide terminal") | ✅ |
| CTest (통합) | 배포 묶음의 GenesyraIDE — 푼 폴더에서 헤드리스로 샘플 스크립트 · 진단 오류 0 · BUILD.txt 안내 | `tests/project/release_bundle.cmake` | ✅ |
| CTest | GenesyraStudio — 판 · 게임 열기 거절 · 헤드리스 · 배포 묶음 | `tests/CMakeLists.txt` (studio_version · studio_rejects_player · studio_headless_smoke) · release_bundle | ✅ |
| CTest | GenesyraClient 게임 전용 — 제작 옵션 거절 · 메시지, Studio 시험은 GenesyraStudio 로 (flow_e2e 의 플레이는 GenesyraClient) | `tests/CMakeLists.txt` (client_rejects_studio_options*) · studio_* | ✅ |
| 단위 (헤드리스 GUI) | 툴바 — 단추 차례 · 메뉴와 같은 켜짐 · hover 안내 · 저장 · 설정 · 팔레트 단추 · 보기 › 툴바 끄기 · 설정 왕복 | 같은 파일 ("ide toolbar") · `unit_client` "workspace toolbar" | ✅ |
| 단위 (헤드리스 GUI) | 설정 화면 — 거르기 · 고르기 띠 · 켜짐 · 글 칸 검사 (수 · 범위) · 확인 거절 · 확인 · 취소 · 실행 구성… · 저장 왕복 · 마지막 프로젝트 · 최근 비우기 · 작업 복구 끔 | 같은 파일 ("ide settings screen") | ✅ |
| 단위 (헤드리스 GUI) | 명령 팔레트 — 메뉴를 펼친 명령 · 거르기 · 실행 · 꺼진 명령 · Esc · 밖 누르기 · 줄 누르기 · 글자 가로채기 | 같은 파일 ("ide palette") | ✅ |
| 실행 파일 (헤드리스) | `--version`, 모르는 옵션, 프로젝트 없이, 샘플 프로젝트 + 파일, 없는 프로젝트, `--settings` · 헤드리스 기본 설정 없음 · 옵션 충돌 | CTest `ide_*` | ✅ |
| 경계 | 링크 · include | 구성 단계 · check_includes | ✅ |
| 실제 창 | D3D12 · Vulkan · Metal 창, IME, DPI, 크기 바꾸기, 최소화 유휴 | [QA_CHECKLIST](QA_CHECKLIST.md) | Todo |
| 물리 GPU 성능 | 프레임 시간 · 1 % Low · 입력 지연 | [PERFORMANCE_BASELINE](PERFORMANCE_BASELINE.md) | Todo |

자동 · 헤드리스 · 실제 창 · 물리 GPU 결과를 섞어 적지 않는다. 헤드리스 CPU 벤치를 GPU 렌더 성능으로 적지 않는다.
