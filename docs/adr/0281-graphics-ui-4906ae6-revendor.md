# ADR-0281. GraphicsUI 를 4906ae6 으로 다시 가져온다 — GXML 스크롤 그리기 (GUI-UP-15) · 부동소수 from_chars (GUI-UP-16)

- 상태: **Accepted** · 날짜: 2026-12-08
- 관련: [ADR-0174](0174-graphics-ui-integration.md) (고정 커밋으로 가져오기 — 이 ADR 이 고정 커밋을 4d54489 → 4906ae6 으로 옮긴다),
  [ADR-0253](0253-graphics-ui-core-1-0-0-revendor.md) (앞선 다시 가져오기), [ADR-0255](0255-document-view-session-host-api.md) (DocumentView),
  [ADR-0256](0256-graphics-ui-sdk-renderer-external.md) (SDK 렌더러), 문서 [UPSTREAM_REQUIREMENTS](../graphics-ui-refactor/UPSTREAM_REQUIREMENTS.md)

## 맥락

GraphicsUI 1.0.0 (`4d54489`, 2026-12-03) 뒤로 업스트림에 66 커밋 (P19-16 · P20 ~ P35 · GUI-UP-15/16) 이 쌓였다. 그 가운데 Genesyra 가 요청한 두 가지가
`4906ae6d` (2026-12-08) 에서 고쳐졌다 — 사용자 요청으로 GraphicsUI 저장소 (main) 에서 직접 고쳐 push 했다 (Genesyra 의 벤더링 사본은 고치지 않는다 —
ADR-0174 그대로).

- **GUI-UP-15** — DocumentSession 의 스크롤 오프셋을 배치 · 그리기 · hit-test 에 반영. 1.0.0 은 오프셋을 보관만 해서 GXML 화면 (DocumentView) 의 휠이
  화면을 움직이지 않았다.
- **GUI-UP-16** — `src/core/language_service.cpp` 의 부동소수 `std::from_chars` (Apple libc++ 에 없음). Genesyra 는 그 표준 라이브러리에서 그 파일을 빼고
  빌드했다 (`SBX_HAS_FLOAT_FROM_CHARS` 검사).

ImGui 를 GraphicsUI 로 대체하는 다음 작업 (SDK 렌더러로 창 그리기 — UI-R1-10) 도 이 커밋의 SDK 렌더러 (Vulkan 외부 장치 경로 포함) 를 쓴다.

## 결정

1. **고정 커밋 4906ae6** (`4906ae6d32a9a8230cccff4cea32edaf2f87d1b3`, GraphicsUI 1.0.0 — 버전 번호는 그대로) — `tools/vendor_graphics_ui.py` 로
   (`git archive` — 업스트림 작업 트리의 커밋하지 않은 파일은 들어오지 않는다). Core 소스 42 → 69, SDK 렌더러 소스 2 그대로,
   새로 C ABI 헤더 `include/graphics-ui/c_api` (Core 소스 `c_api.cpp` 가 쓴다 — 가져오기 도구의 경로에 더했다, Genesyra 는 C ABI 를 쓰지 않는다), SDK 요구 버전
   (`SDK_REQUIRED_VERSION`) 0.0.1 그대로 — external/graphics-sdk (`681f0b33`) 와 같다. 수정 없음.
2. **from_chars 우회를 걷는다** — `cmake/SbxGraphicsUi.cmake` 의 `SBX_HAS_FLOAT_FROM_CHARS` 검사와 `language_service.cpp` 빼기를 지운다. 업스트림이
   부동소수 from_chars 가 없으면 C 로케일 `strtod_l` 로 바꾼다 (`__cpp_lib_to_chars`). macOS 빌드는 ADR-0279 로 하지 않는다 — 그 경로는 미검증.
3. **GXML 스크롤** — `uihost::DocumentView` 는 고치지 않는다 (이미 `scroll` 을 부르고 frame 마다 `render` 한다). 휠 뒤 다음 frame 에 자식 상자가
   오프셋만큼 움직인다는 것을 시험으로 고정한다 (`test_document_view` "wheel"). MIGRATION_GUIDE 의 "스크롤이 필요한 화면은 C++" 제한을 푼다
   (큰 목록 · 표 · 트리의 가상화는 여전히 C++).
4. **새 Core 모듈** (27 — 테마 엔진 · GCSS 패키지 · 컨트롤 템플릿 · 확장 컨트롤 · 배치 · 리치 텍스트 · 차트 · 대화상자 · 리소스 컴파일러 · 디자이너 ·
   렌더 정책 · C ABI 등) 은 아직 쓰지 않는다 — 쓰는 작업마다 ADR. 바뀐 공개 헤더는 더하기와 주석 (layout.hpp `LayoutScroll` · document.hpp 주석 ·
   sdk/renderer.hpp 재질 패스) — Genesyra 코드는 고치지 않아도 빌드된다.

## 결과

- 얻는 것: GXML 화면의 스크롤, macOS 에서 GraphicsUI Core 를 통째로 빌드 (미검증), ImGui 대체 다음 단계가 쓸 업스트림 렌더러.
- 잃는 것: Core 정적 라이브러리가 커진다 (소스 69 — 쓰지 않는 모듈은 링크에서 빠진다).
- 검증: Debug · /WX (ci-werror) 빌드, 서버 · 도구 전용 구성, 전체 CTest (GXML 화면 · client_graphicsui_home_headless · 골든 WorldHash 포함 —
  GraphicsUI 는 시뮬레이션 밖), check_includes · check_docs.
