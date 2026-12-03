# ADR-0247. 편집 통로는 게임 세션 밖 — NetworkSession 은 IEditorHost 를 구현하지 않고, Studio 의 EditChannel 이 잇는다

- 상태: **Accepted** · 날짜: 2026-12-03
- 관련: [ADR-0028](0028-editor-library-host-tools-preview.md) (IEditorHost · EditPreview — 그 모양은 그대로), [ADR-0243](0243-platform-program-separation-plan.md)
  (APP-B-01), [ADR-0242](0242-sandbox-client-game-only.md) (Client 는 게임), [MIGRATION_PLAN](../platform-apps/MIGRATION_PLAN.md) B-01 조각 1,
  [MODULE_DEPENDENCIES](../platform-apps/MODULE_DEPENDENCIES.md) D2

## 맥락

게임 런타임 라이브러리 (SandboxClientRuntime — APP-B-01) 는 Editor · StudioGui · EditorServices 를 링크하지 않아야 한다. 그런데 게임 세션
`NetworkSession` 이 `IWorldSession` 과 `editor::IEditorHost` 를 같이 구현했고 (`IWorldSession::editorHost()` 가 자기 자신), 편집 통로의 값
(`CommandOutcome` · `PreviewOffset` · `ComponentState` · `EditPermissions` · `EntityRow`) 이 editor/EditorHost.hpp 에 있었다 — 게임 세션이
에디터 헤더를 알아야 했다. 에디터는 Network 를 모르고 (E1), 세션은 복제 월드 · 서버 연결을 가진다.

## 결정

1. **편집 통로의 값은 Core 에** — `core/command/EditChannel.hpp` (namespace `sbx::edit`): 다섯 값의 모양 · 뜻은 그대로. 에디터는 같은 이름을
   별칭으로 (`editor::CommandOutcome = edit::CommandOutcome` …) — 에디터 코드는 바뀌지 않는다. 세션 · 에디터 둘 다 Core 만 안다.
2. **NetworkSession 은 IWorldSession 만** — 편집에 쓰이는 기능 (명령 보내기 · 결과 · EditPreview · 콘텐츠 · 지형 · 고르기 · 선택 · 컴포넌트 값 ·
   개체 목록 · 세이브 폴더 · 그린 위치 · 권한 · 월드 판) 은 Core 값으로 된 공개 함수로 남는다 (복제 월드 · 스냅숏에 붙은 상태라 세션 쪽).
   `IWorldSession::editorHost()` 는 지운다 — 게임 세션 경계에 에디터가 없다.
3. **Studio 의 편집 통로** — `apps/client/studio/EditChannel` 의 `attachEditChannel(IWorldSession&)` 가 NetworkSession 을 감싼
   `editor::IEditorHost` 를 만든다 (상태 없는 전달 — 편집 상태는 세션에). 편집 통로가 없는 세션 (시험의 가짜) 이면 null — Application 은 8B 의
   선택만 한다 (전과 같다). Application 은 세션이 바뀔 때 다시 붙인다 (`m_config.world` 를 보고, 세션을 바꾸는 자리에서 먼저 뗀다).
4. 이 조각은 소스 경계만 바꾼다 — 라이브러리 (SandboxClientRuntime) · 링크 금지 규칙은 다음 조각 (MIGRATION_PLAN B-01 2). 동작 · 형식 ·
   시뮬레이션은 같다 (WorldHash 무관 — 클라이언트 표시 · 요청).

## 결과

- 얻는 것: 게임 세션이 에디터 헤더 없이 컴파일된다 — 런타임 라이브러리로 옮길 수 있다. 편집 통로가 Studio 의 것으로 보인다.
- 잃는 것: 전달 함수 한 벌 (EditChannel — 20 개 남짓, 한 줄씩). 시험은 세션 대신 통로를 에디터에 넘긴다.
- 남은 것: 편집 상태 (보낸 편집 명령의 sequence · 결과 · EditPreview) 는 세션에 남는다 — 스냅숏 적용 · 그리기와 같은 자리에서 움직이기 때문.
  세션 밖으로 빼려면 적용 · 추출 고리가 필요하다 (필요해질 때 — 지금은 값이 Core 의 것이라 경계 문제가 아니다).
