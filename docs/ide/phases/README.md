# IDE 단계

단계마다 목적 · 완료 기준. 세부 작업의 상태 · 검증은 [TASK_REGISTRY](../TASK_REGISTRY.md) 한 곳에만 적는다.

| 단계 | 목적 | 완료 기준 |
|------|------|-----------|
| IDE-P0 | 기존 구조 · 의존성을 조사하고 문서로 | ARCHITECTURE 1장 · ADR-0217 |
| IDE-P1 | IDE 가 클라이언트 소스 없이 쓸 공용 라이브러리 | GuiKit · AppShell · IdeServices · 경계 검사 |
| IDE-P2 | 클라이언트와 따로 도는 실행 파일 | 프로젝트 없이 시작 · 헤드리스 CTest · 클라이언트 무의존 · 실제 창 확인 |
| IDE-P3 | VS 같은 셸 | 메뉴 · 툴바 · 상태 표시줄 · 도킹 · 테마 · 단축키 · 시작 화면 · 레이아웃 · 팔레트 · 설정 |
| IDE-P4 | 프로젝트 · 파일 관리 | 트리 · 열기 · 저장 · 파일 조작 · 감시 · 복구 |
| IDE-P5 ~ P7 | 편집기 · GraphicsUI 편집 모델 · 언어 서비스 · Formatter | TASK_REGISTRY |
| IDE-P8 ~ P11 | 빌드 · 실행 · 디버거 · IPC · Git · 터미널 | TASK_REGISTRY |
| IDE-P12 ~ P15 | 크로스 플랫폼 · Studio 분리 · 클라이언트 정리 · QA | TASK_REGISTRY |
