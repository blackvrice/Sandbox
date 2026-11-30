# SandboxIDE — 독립 개발 환경

SandboxIDE 는 스크립트 · 코드 개발 환경이다. SandboxClient 와 따로 실행한다 — 게임 월드 · 서버를 띄우지 않는다.

- 결정: [ADR-0217](../adr/0217-sandbox-ide-separate-executable-shared-gui-libraries.md) (독립 실행 파일 · 공용 라이브러리)
- 공용 라이브러리 (IDE-P1): SandboxAppShell (apps/shell — 창 입력 · 글꼴 · 과도기 렌더 경로), SandboxGuiKit (editor/gui 의 공용 컨트롤)
- [계획] 이 폴더의 현황 · 로드맵 · 태스크 · 구조 문서는 IDE-P2 커밋에서
