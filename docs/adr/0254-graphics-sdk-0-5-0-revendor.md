# ADR-0254. GraphicsSDK 를 0.5.0 (681f0b33) 으로 다시 가져온다 — GraphicsUI 1.0.0 과 같은 SDK

- 상태: **Accepted** · 날짜: 2026-12-03
- 관련: [ADR-0169](0169-graphics-sdk-vendored-pinned-commit.md) (고정 커밋의 코어를 함께 빌드 — 이 ADR 이 고정 커밋을 95967d2e → 681f0b33 으로 옮긴다),
  [ADR-0253](0253-graphics-ui-core-1-0-0-revendor.md) (GraphicsUI 1.0.0), [ADR-0174](0174-graphics-ui-integration.md) (SdkRenderer 보류 — GUI-UP-01)

## 맥락

GraphicsUI 1.0.0 (ADR-0253) 은 GraphicsSDK 0.5.0 (`681f0b33a5c4ae866ccc5bf7a89e77639ddccb5d`, 2026-12-03 — dependencies.lock.json) 에 맞춰져 있다.
Sandbox 는 `95967d2e` 였다 — 0.5.0 의 조상이고 그 사이 6 커밋 (0.2.0 ~ 0.5.0: 3D 파이프라인 상태 · 스텐실 · StoreOp · push constant · 확장 샘플러 ·
형식 · copyTextureToTexture · readInto · indirectCount · 동적 버퍼 오프셋 · 버전 매크로 · Vulkan 업로드 링 · 프레임 슬롯 · 풀 · 선택형 스레드 안전 장치).
사용자가 SDK 도 Windows 에 맞춰 0.5.0 으로 올렸다며 올리기를 요청했다 (2026-12-03). 두 고정이 다르면 GraphicsUI 의 SdkRenderer 를 한 프로세스에
둘 수 없다 (GUI-UP-01).

## 결정

1. **고정 커밋 681f0b33** (GraphicsSDK 0.5.0 — `GFX_VERSION_*` 0.5.0, CMake 패키지 버전은 0.0.1 그대로) — `tools/vendor_graphics_sdk.py` 로 코어만
   (`git archive` — SDK 체크아웃의 커밋하지 않은 시험 파일은 들어오지 않는다). 수정 없음.
2. **흡수.** 공개 헤더 변경은 더하기: 열거형 값 (`LoadOp::DontCare` · `StoreOp` · 형식 10 개 · 정점 형식 · 샘플러 주소), 구조체 필드는 끝에 기본값과
   함께 (`ColorAttachment::store` · `DepthAttachment` 의 스텐실 · `StencilState`). Sandbox 의 render/graphics_sdk 는 구조체를 `{}` 로 만들고 칸을
   채우며, SDK 열거형 switch 에 default 가 있다 — Sandbox 코드 변경 없음.
3. 이제 Sandbox 와 GraphicsUI 1.0.0 의 SDK 고정이 같다 — SdkRenderer 의 EXTERNAL 모드 (소비자의 정적 `GraphicsSDK::Core`, 패키지 버전 0.0.1) 조건을
   만족한다. SdkRenderer 를 가져와 과도기 ImGui 브리지를 걷어내는 일 (UI-R1-10 · R10) 은 따로.

## 결과

- 검증: Debug · /WX (ci-werror) 빌드, 서버 · 도구 전용 구성 (GraphicsSDK 를 붙이지 않는다), 전체 CTest (render 시험 · 골든 WorldHash 포함 —
  렌더는 시뮬레이션 밖), check_includes · check_docs.
- 남음: 물리 GPU (D3D12 · Vulkan) 의 창 실행 · 성능 비교는 이 커밋에서 하지 않았다 (헤드리스 · WARP 시험만) — sbx_bench render 는 다음에 남긴다.
