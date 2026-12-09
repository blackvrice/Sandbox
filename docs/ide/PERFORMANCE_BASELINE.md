# GenesyraIDE 성능 기준

| 항목 | 초기 목표 (사용자 요청) | 측정 | 출처 |
|------|------------------------|------|------|
| 기본 편집 화면 | 평균 60 FPS · 1 % Low 50 FPS | 미측정 (실제 창 · GPU) | — |
| 10 만 줄 편집 | 가상 그리기 | 같은 CodeEditor — frame 0.034 ms · 치기 0.037 ms (헤드리스 CPU, `sbx_bench --only gui.code_editor`) | [graphics-ui-refactor/PERFORMANCE_BASELINE](../graphics-ui-refactor/PERFORMANCE_BASELINE.md) 3.5 |
| 일반 입력 응답 50 ms 이하 | | 미측정 | — |
| 자동완성 P95 100 ms | | IDE 에 아직 없다 (IDE-P7) | — |
| 유휴 | 최소화 중 그리지 않는다 (구현) — 창이 보일 때는 VSync 로 매 frame 그린다 ([계획] 바뀐 것이 없으면 쉬기) | 미측정 | — |
| 메모리 | 열기 · 닫기 반복에 늘지 않는다 | 미측정 | — |

위 10 만 줄 수치는 헤드리스 CPU (GPU 아님) 이다. 실제 창 · 물리 GPU 측정은 IDE-P12.
