# GenesyraIDE 가 GraphicsUI · GraphicsSDK 에 바라는 것

GraphicsUI 저장소는 여기서 고치지 않는다 (별도 개발 작업). 통합 리팩토링의 목록
([graphics-ui-refactor/UPSTREAM_REQUIREMENTS](../graphics-ui-refactor/UPSTREAM_REQUIREMENTS.md)) 과 같은 번호를 쓰고, IDE 에서 새로 나온 것만 IDE-UP 로 적는다.

| ID | 무엇 | 왜 (IDE) | 상태 |
|----|------|----------|------|
| GUI-UP-01 | GraphicsUI SDK 렌더러가 공급자의 GraphicsSDK 장치로 그리기 | IDE 의 ImGui 제거 (ADR-0217 결정 4) | 열림 |
| S-01 | 다중 OS 창 | 독립 창 분리 · 다중 모니터 (IDE-P3-12) | 열림 |
| IDE-UP-01 | CodeEditorModel 에 모자란 것 — 다중 커서 (선택 여럿 · 같은 편집), 줄 장식 그리기 (구문 색 구간 · 밑줄 · 줄 번호 칸 표시), 접기 (숨은 줄 · 행 사상), 떠 있는 것의 자리 (글자 자리 → 화면), 찾기 결과 칠하기 | Genesyra 의 Custom Control 을 GraphicsUI 것으로 바꾸기 (그때까지 Genesyra 컨트롤 — ADR-0236, [비교](CODE_EDITOR_COMPARISON.md)) | 조사함 (2026-12-02) — 열림 |
| IDE-UP-02 | 파일 · 폴더 고르기 대화 상자 (OS 기본 또는 GraphicsUI) | 폴더 열기 · 새 프로젝트 폴더 (IDE-P3-07 — 그동안 탐색기 이름 칸에 경로를 적는다, ADR-0221) | 열림 |
| IDE-UP-03 | 범용 language_service 인터페이스에 GenesyraScript LanguageService 를 꽂는 어댑터 예 | IDE-P6 (GraphicsUI 편집기로 바꿀 때). 진단 · 완성 · 탐색은 Genesyra 의 것으로 됨 (ADR-0218 · 0219 — ScriptCodeAssist) | 조사 전 |
