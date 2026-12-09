# GenesyraIDE QA 체크리스트 (실제 창 — 사람이)

```text
1. 실행
[ ] .\build\windows-msvc\bin\Debug\GenesyraIDE.exe — 창 제목 "GenesyraIDE", 시작 화면 (폴더 열기 · 새 프로젝트 · 최근), 메뉴 6 개, 상태 표시줄
[ ] Ctrl+O 로 폴더 열기 → 끝내기 → 다시 실행: 최근 목록 · 옮긴 탭 · 테마가 남는다 (%APPDATA%\sandbox\ide.json)
[ ] 새 프로젝트 (빈 폴더 경로 · 게임 id) → 탐색기에 sandbox.project.json · content · worlds
[ ] .\build\windows-msvc\bin\Debug\GenesyraIDE.exe --project samples/mana_regen — 탐색기 트리, 파일 누르기 = 편집기 탭
2. 편집
[ ] 한글 IME 조합 (조합 창이 캐럿 자리), 확정 글자, Backspace
[ ] Ctrl+C · V · X · Z · Y, Ctrl+F · H, Ctrl+Shift+[ ]
[ ] 고치면 탭 · 제목에 ●, Ctrl+S 뒤 사라진다. 메모장으로 바꾼 뒤 저장 → 거절 (문제 패널)
[ ] 최근 파일 — 파일 › 최근 파일 차례 · Ctrl+P (경로 거르기 · "열림" · "최근" 표시 · Enter) · 끝내기 → 다시 실행 → 같은 프로젝트를 열면 그 탭 · 지금 문서
[ ] 문서마다 편집 상태 — 두 파일을 고치며 탭을 오간 뒤 Ctrl+Z (그 문서의 것만) · 긴 파일의 캐럿 · 스크롤 · 접기가 그대로 · 프로젝트 바꾸기 뒤 Ctrl+Z
[ ] 바깥 변경 — 메모장으로 열린 파일을 고쳐 저장 → IDE 로 돌아오면 곧 새 글 (Ctrl+Z 로 앞 글). IDE 에서 고친 채 메모장으로 고치면 고르기 (다시 읽기 · 덮어쓰기 · 유지). 탐색기에서 지우면 탭에 (지워짐) · git checkout 뒤 탭들
[ ] 편집 도움 — 실제 키보드로 Alt+↑↓ · Shift+Alt+↑↓ · Ctrl+/ (macOS Cmd+/ · Option+↑↓), 빠르게 친 `f(x)` 가 `f(x)` 로 (덮어 치기), 한글 IME 중 괄호, 설정에서 자동 닫기 끄기
[ ] 서식 맞추기 — 실제 창에서 Shift+Alt+F (macOS Shift+Option+F) · 명령 팔레트 "서식 맞추기", 맞춘 뒤 Ctrl+Z 한 번, 맞춘 스크립트로 F5 게임 실행
[ ] Studio 연결 — Studio 에서 스크립트를 고르고 캐럿을 둔 채 명령 팔레트 "IDE 에서 열기": IDE 가 없으면 GenesyraIDE 가 떠 그 줄 (Studio 를 끝내도 IDE 는 남는다), 있으면 열린 IDE 가 그 파일 · 줄 (창은 앞으로 오지 않는다 — [계획]). 다른 프로젝트의 IDE 만 있으면 새로 띄운다
[ ] GXML · GCSS 색 — editor/gui/gxml/studio_settings.gxml · .gcss 를 열어 태그 · 특성 · 글 · 주석 색, 고치는 동안 색이 따라온다
[ ] Git — 저장소 프로젝트를 열면 아래 "변경" 탭 · 탐색기 글자 · 상태 표시줄의 가지, 파일을 고쳐 저장하면 곧 M, 다른 터미널에서 commit 뒤 IDE 로 돌아오면 사라진다, 저장소가 아닌 폴더 · git 이 없는 PC
[ ] 여러 커서 — 실제 키보드로 Alt+누르기 (macOS Option) · Ctrl+Alt+↓ · Ctrl+D · Ctrl+Shift+L · Esc, 한글 IME 로 여러 커서에 치기, Ctrl+Z 한 번
[ ] Git 쓰기 · 터미널 — 변경 패널 맥락 메뉴 스테이지 · 커밋 (메시지 칸), Ctrl+` 로 `git log --oneline -3` · `sbx --help` · 한글 출력, 오래 도는 명령 (ping -t) 을 터미널: 중지
[ ] 배포 묶음 — sbx_release 의 zip 을 다른 폴더에 풀어 GenesyraIDE 를 두 번 눌러 열고, 샘플 프로젝트 · 스크립트 · F5 (같은 묶음의 클라이언트)
[ ] GenesyraStudio — 두 번 눌러 열면 Studio 홈 · 창 제목 GenesyraStudio, 테스트 세션 (서버 + 클라이언트) 이 옆의 GenesyraClient 를 띄운다, .sbpkg 는 GenesyraClient 로 열린다
[ ] GenesyraClient 게임 전용 — 두 번 눌러 열면 Player 홈 (최근 게임), --world 샘플은 편집 창 없이 게임, IDE F5 는 게임 창, 바로 가기 · 문서의 "GenesyraClient --new-project" 같은 옛 사용은 안내 메시지
[ ] 툴바 — 글자 자리 · hover 색 · 오른쪽 끝 안내 · 저장 · 실행 단추 · 보기 › 툴바 끄기 (도킹이 올라간다) · 고대비 테마
[ ] Ctrl+, 설정 — 자리 · 한글 찾기 · Tab 순서 · 고르기 띠 누르기 · 켜짐 · 글 칸 오류 줄 · 확인 → 다시 실행해도 남는다 (ide.json)
[ ] 설정 "시작할 때 마지막 프로젝트 열기" → 끝내기 → 인자 없이 실행 = 그 프로젝트
[ ] Ctrl+Shift+P 팔레트 — 가운데 위 자리 · 한글 IME 조합이 팔레트 칸에 · Enter · Esc · 밖 누르기
[ ] Ctrl+Shift+F (한글 낱말도) · 결과 누르기 · Ctrl+Shift+H 확인 메뉴 → 고친 탭 ● · Ctrl+Shift+S
[ ] 탐색기 끌어다 놓기 — 미리 보기 글이 포인터를 따라가고 놓을 줄 테두리, 폴더에 놓으면 옮겨짐, Esc 그만
[ ] 빌드 › 실행 구성… (설정 화면 — 테스트 세션) 클라이언트 3 · 지연 80 → 확인 → Ctrl+F5 = 클라이언트 창 3 · 서버 로그에 흉내
[ ] 탐색기 오른쪽 누르기 — 맥락 메뉴 자리 (창 끝에서 뒤집힘), 새 파일 · 이름 바꾸기 칸 (한글 IME 는 P4 규칙으로 거절되는 것까지), Delete
[ ] samples/mana_regen: F7 검사 (문제 패널) · Ctrl+Shift+B 빌드 (build/*.sbpkg) · F5 게임 창이 뜨고 출력에 [게임] 로그 · Shift+F5 로 닫힘
[ ] Ctrl+F5 테스트 세션 — 서버 + 클라이언트 창 2, Shift+F5 · IDE 끝내기에 남는 프로세스 없음 (작업 관리자)
[ ] 디버거: 게임 실행 (F5) 으로 worlds/ 에 기록을 남긴 뒤 디버거 탭 › 열기 · 시작 — 줄 번호 칸 중단점 (빨간 점) · 멈춘 줄 칠하기 · 편집기에서 보기
[ ] 팩 스크립트 (samples/mana_regen 의 scripts/*.ts): '.' · Ctrl+Space 완성 목록 자리 · ↑↓ · Enter, 마우스 hover 설명, '(' 서명 (줄 위)
[ ] F12 (다른 파일로) · Shift+F12 (찾기 결과 패널 → 누르기) · F2 (입력 칸 · 다른 파일 탭 ●) · Ctrl+. (빠른 수정 목록)
3. 창
[ ] 크기 바꾸기 · 최대화 · 최소화 (최소화 중 CPU · GPU 거의 0)
[ ] 다른 DPI 모니터로 옮기기
[ ] 탭 끌어 옮기기 · 분할선
[ ] 테마 (보기 메뉴 · 설정 화면) 3 종
4. 끝내기
[ ] Ctrl+Q · 창 닫기 — 남는 프로세스 없음 (작업 관리자)
[ ] 고친 채 창 닫기 (X) → 고르기 메뉴 · 취소하면 창이 그대로 · 다시 X → 모두 저장하고 끝내기
[ ] 고친 채 작업 관리자로 강제 종료 → 다시 실행 · 같은 프로젝트 → 복구 제안 → 고친 글 (%APPDATA%\sandbox\ide-recovery)
```
