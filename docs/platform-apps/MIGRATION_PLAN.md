# 마이그레이션 계획 (APP-A-04)

> 원칙: 거대한 한 번의 리팩토링이 아니라, **단계마다 빌드 · 전체 시험이 통과하는 커밋**. 파일 이동은 경계를 만들 때만 (폴더 이름 바꾸기만의 커밋은 하지
> 않는다 — 요청 1 장). 태스크 표는 [PLATFORM_ROADMAP](PLATFORM_ROADMAP.md).

## 순서와 까닭

```text
A 분석 · 경계 · 검사 규칙 ─┬─> C-03 서버 전용 빌드 검증 (작고 바로 가치)            ← 먼저
                          ├─> E-03 `genesyra` CLI (sbx 호환 — 명령 이름 · run · server start/stop)
                          ├─> E-01 GenesyraHub (새 앱 — 프로그램 찾기 · 실행 · 프로젝트 · 라이브러리, 계정 · 스토어는 "서비스 없음")
                          └─> B-01 ClientRuntime 추출 ─> B-02 Application 나누기 ─> C-02 Client 가 제작 코드를 링크하지 않음
                                                                                (가장 크다 — 작은 조각 여럿: 아래)
F-01 프로그램별 묶음 ✅ (ADR-0264) ─> F-02 버전 매니페스트 ✅ (ADR-0265) ─> G-01 통합 시나리오 시험 ✅ (ADR-0266 · 0267)
D-04 Studio 바깥 변경 · D-06 Debug Protocol · C-04 패키지 분리 · B-03 Script 경계 ✅ (ADR-0268) 는 그 사이 · 뒤 (각자 독립)
```

## B-01 · B-02 · C-02 의 조각 (Client 분리)

1. ✅ `NetworkSession` 의 편집 통로 (IEditorHost) 를 따로 된 클래스로 — 게임 세션은 IWorldSession 만, Studio 가 꾸미개로 편집 통로를 붙인다.
   (ADR-0247: 값은 Core `edit::`, `attachEditChannel` — apps/client/studio/EditChannel, `IWorldSession::editorHost` 지움)
2. ✅ 게임 런타임 파일 (NetworkSession · WorldSession · presentation/ · DefaultInput · PlayKeys · UserSettings · ReleaseFeed · player/) 을 정적 라이브러리
   `GenesyraClientRuntime` 으로 — 링크 규칙: Editor · StudioGui · EditorServices · IdeGui 금지 (configure 가 막는다).
   (ADR-0248: player/ 는 Studio 테마 · 위젯을 써서 3 과 함께 — 런타임 include 규칙은 check_includes `CLIENT_RUNTIME`)
3. (먼저 ✅ 디자인 토큰 · ImGui 테마 · 위젯을 theme/ 로 — ADR-0249, ✅ 받을 층 `GenesyraClientGame` — ADR-0250, ✅ 부품 — 상태 기계 · 구간 시간 · 키 다시 묶기 진행 · 게임 UI 한 프레임, ADR-0251, ✅ 월드 입력 — 카메라 · 박스 선택 · 게임 키, ADR-0252, ✅ 월드 진행 · 세션 흐름 · 스크립트 오버레이, ADR-0257, ✅ 게임의 월드 프레임 GameWorldFrame, ADR-0258, ✅ 게임 앱 GameApp — 프레임 루프 · Studio 는 IGameAppHost, ADR-0259, ✅ StudioApplication — GenesyraStudioApp, ADR-0260) `Application` 의 게임 프레임 (월드 · 렌더 추출 · 카메라 · 입력 · 게임 UI · 오디오 · Player 화면) 을 런타임 쪽 클래스로 옮기고, Studio 셸 · 패널 ·
   명령 · 테스트 세션 · 빌드는 Studio 쪽 (StudioApplication) 이 그 위에.
4. GenesyraClient 실행 파일 = main(게임) + ClientRuntime, GenesyraStudio = main(Studio) + StudioApp + ClientRuntime. 실행 파일의 링크 목록이 경계를 증명한다.
   (✅ Player 앱 PlayerApplication — 게임 층, 리플레이 뷰어 ReplayViewer — 런타임, Studio 의 Player 모드 지움, ADR-0262. ✅ main 둘 · 공용 준비 GameLaunch ·
   GenesyraClient → GenesyraClientGame 만, ADR-0263)
5. 각 조각마다 client_* · studio_* · player_mode · sample_* · release_bundle 이 그대로 통과해야 한다.

## 되돌림

각 조각은 커밋 하나 — 문제가 나오면 그 커밋만 되돌린다. 형식 (프로젝트 · 패키지 · 프로토콜) 은 이 계획에서 바꾸지 않는다 (C-04 만 형식 4 — 그때 ADR).
