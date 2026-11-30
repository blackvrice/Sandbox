# SandboxIDE 가 GraphicsUI · GraphicsSDK 에 바라는 것

GraphicsUI 저장소는 여기서 고치지 않는다 (별도 개발 작업). 통합 리팩토링의 목록
([graphics-ui-refactor/UPSTREAM_REQUIREMENTS](../graphics-ui-refactor/UPSTREAM_REQUIREMENTS.md)) 과 같은 번호를 쓰고, IDE 에서 새로 나온 것만 IDE-UP 로 적는다.

| ID | 무엇 | 왜 (IDE) | 상태 |
|----|------|----------|------|
| GUI-UP-01 | GraphicsUI SDK 렌더러가 공급자의 GraphicsSDK 장치로 그리기 | IDE 의 ImGui 제거 (ADR-0217 결정 4) | 열림 |
| S-01 | 다중 OS 창 | 독립 창 분리 · 다중 모니터 (IDE-P3-12) | 열림 |
| IDE-UP-01 | CodeEditorModel 이 Sandbox CodeEditor 의 것을 다 하는지 비교표 · 모자란 것 (가상 그리기 · 접기 · 진단 · 중단점 장식 · 떠 있는 목록 · 설명 · 입력 칸 · 찾기 줄) | IDE-P6 에서 Sandbox 의 Custom Control 을 GraphicsUI 것으로 바꾸기 | 조사 전 |
| IDE-UP-02 | 파일 · 폴더 고르기 대화 상자 (OS 기본 또는 GraphicsUI) | 폴더 열기 · 새 프로젝트 폴더 (IDE-P3-07 — 그동안 탐색기 이름 칸에 경로를 적는다, ADR-0221) | 열림 |
| IDE-UP-03 | 범용 language_service 인터페이스에 SandboxScript LanguageService 를 꽂는 어댑터 예 | IDE-P6 (GraphicsUI 편집기로 바꿀 때). 진단 · 완성 · 탐색은 Sandbox 의 것으로 됨 (ADR-0218 · 0219 — ScriptCodeAssist) | 조사 전 |
