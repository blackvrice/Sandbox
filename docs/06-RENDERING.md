# 06. 렌더링

> **2026-11-23 — 렌더 백엔드는 Graphics SDK 하나 ([ADR-0168](adr/0168-graphics-sdk-rhi-backend.md)).** 아래의 자체 D3D12 · Vulkan ·
> Metal 백엔드 절 (render/dx12 · render/vulkan · render/metal, volk) 은 **지워진 구현의 이력** 이다. 지금: render/graphics_sdk 어댑터 ·
> external/graphics-sdk (ADR-0169), Linux 표면 XCB (ADR-0170), 셰이더 원본 하나 (ADR-0171), 어댑터 계약 (ADR-0172), 큐 동기 ·
> 실패 처리 (ADR-0173). RHI 계약 (3장) · 렌더러 (8장) · 셰이더 규칙 (6.2) 은 그대로다.

> **규범 문서.** RHI, 세 백엔드, 셰이더 파이프라인, 에셋, Renderer 프레임을 정합니다.
> 상태: **Phase 7A·7B 구현** — RHI 골격(3장 중 Buffer·Texture·RenderPass Clear·Barrier·Copy·SwapChain), 4장 FrameContext·업로드 링·
> 지연 해제, D3D12 백엔드(5.1 중 committed 리소스·RTV·Debug Layer·DRED), 이미지 비교·`sbx_render_tests`(14장 중 Clear·업로드·복사·수명).
> 7B: 셰이더 빌드(6장 — DXC 고정·자체 리플렉션·생성 헤더), Shader·Sampler·BindGroupLayout·BindGroup·GraphicsPipeline·draw(3.2·3.4),
> D3D12 shader-visible 힙·루트 시그니처·PSO(5.1), 기준 이미지 Triangle·좌표 규약·컬링·Texture(14장).
> **Phase 8A 구현** — AssetManager(7.2~7.4 중 PNG 디코드 Worker · 업로드 예산 · Texture2DArray 아틀라스 선반 패킹 · 자리 표시),
> MaterialLibrary(assets/<팩>/materials.json), Camera2D · RenderWorld · 정렬 키 · SpriteBatcher(8.1 · 8.2 · 8.5), Renderer(Clear +
> WorldSpritePass, 8.4), 기준 이미지 sprite · batch_1k(14장), GenesyraClient 월드 관찰(9장 — 8A 의 --direct-sim, 10B 부터 서버 복제본).
> **Phase 8B 구현** — TerrainPass(타일 머티리얼 번호 텍스처 + 팔레트, 바뀐 청크만), GridPass · SelectionPass · DebugPass(화면 픽셀
> 두께 선, DebugDrawList), GPU 타임스탬프(3.2 · 8.4 — 패스별 ms), R16Uint, 기준 이미지 terrain · overlay(14장), 선택(9장).
> **Phase 8C 구현** — ImGui 1.92.9b docking(벤더링), ImGuiRenderer(10장 — 동적 텍스처 · 업로드 링 · scissor), UIPass 타임스탬프,
> 기준 이미지 imgui_basic(14장).
> **Phase 10B** — GenesyraClient 가 서버의 복제본(ClientWorld)을 그린다: 보간(renderTick) · 선택 netId · 선택 상세 Inspect (9장).
> **Phase 13A 구현** — Vulkan 백엔드(5.2 — volk · 타임라인 세마포어 · dynamic rendering · Win32 표면 스왑체인), 백엔드 팩토리
> (3.2 — `--rhi auto|dx12|vulkan`), lavapipe 기준 이미지(14장 — D3D12 와 같은 기준 · 허용치), 음수 높이 뷰포트(12장).
> **Phase 13B** — Xlib 표면(5.2 — vkCreateXlibSurfaceKHR): Linux GenesyraClient 가 X11 창에 Vulkan 으로 그린다 ([ADR-0033](adr/0033-x11-xlib-evdev-keys-xim-xinput2-raw.md)).
> **Phase 13C** — Wayland 표면(5.2 — vkCreateWaylandSurfaceKHR): Wayland 데스크톱에서 Xwayland 없이 그린다 ([ADR-0034](adr/0034-wayland-libdecor-xkbcommon-text-input-v3-runtime-select.md)).
> **Phase 14A** — 셰이더 MSL 경로(6.1 — SPIRV-Cross 호스트 도구 sbx_msl, Metal 번호 규칙, MSL 소스 내장 —
> [ADR-0035](adr/0035-msl-spirv-cross-tool-metal-indices-runtime-compile.md)).
> **Phase 14C — 구현 완료 · macOS 검증 대기** — Metal 백엔드(5.3 — MTLSharedEvent 타임라인 · Private/Shared 메모리 · 내장 MSL
> 실행 중 컴파일 · 그릴 때 묶는 번호 표 · CAMetalLayer 스왑체인, 3.4 · 3.5 · 14장 `render_tests_metal` —
> [ADR-0037](adr/0037-metal-backend-shared-event-bind-tables-unverified.md)). macOS 에서 빌드 · 실행해 보지 않았다.
> `[계획]` Compute 파이프라인·dispatch, 지형 타일 그림 · 경계 섞기, Metal 타임스탬프 · metallib · Argument Buffer.
> 결정: 7A [ADR-0018](adr/0018-rhi-frame-protocol-committed-resources-wine-testing.md), 7B [ADR-0019](adr/0019-dxc-nuget-pin-own-spirv-reflector-root-signature-layout.md),
> 8A [ADR-0020](adr/0020-sprite-atlas-instancing-direct-sim-presentation.md) · [ADR-0021](adr/0021-direct-sim-simulation-thread-snapshot.md),
> 8B [ADR-0022](adr/0022-terrain-tile-texture-overlay-passes-gpu-timestamps.md), 8C [ADR-0023](adr/0023-imgui-docking-1-92-dynamic-textures-own-platform-layer.md),
> 10B [ADR-0026](adr/0026-network-session-local-server-inspect.md), 13A [ADR-0032](adr/0032-vulkan-volk-timeline-binary-present-d3d-parity.md).
> 결정 근거: [ADR-0006](adr/0006-thin-rhi.md), [ADR-0007](adr/0007-hlsl-shader-pipeline.md), [ADR-0008](adr/0008-imgui-on-rhi.md).

---

## 1. 경계

```text
ClientWorld ─(Extraction, GenesyraClient)─▶ RenderWorld ─▶ Renderer ─▶ RHI ─▶ D3D12 | Vulkan | Metal
```

```text
R1. GenesyraRender 는 ECS 를 모른다. 입력은 RenderWorld 뿐이다.
R2. Renderer 상위(render/renderer, render/asset)는 RHI 타입만 안다. 그래픽 API 헤더는 render/<backend>/ 안에만.
R3. Component 에 GPU 핸들·포인터 금지. TextureHandle / MaterialHandle / MeshHandle 등 Handle 을 쓴다.
R4. Renderer 는 시뮬레이션 데이터를 바꾸지 않는다 (읽기조차 하지 않는다 — RenderWorld 만 본다).
R5. SFML, OpenGL 은 어떤 형태로도 쓰지 않는다.
```

---

## 2. 결정 표

| 항목                   | 결정                                                                                                            | 이유                                                                       |
|------------------------|-----------------------------------------------------------------------------------------------------------------|----------------------------------------------------------------------------|
| SFML 제거 범위         | Graphics·Window·System·Audio·OpenGL·ImGui OpenGL3 백엔드 **전부 0**. CMake에 `find_package(SFML)`·`OpenGL` 없음 | 임시 의존은 영구 의존이 된다 (RTS core 헤더의 SFML include가 증거)         |
| Window Abstraction     | `IWindow` + 이벤트 큐. 렌더링 메서드 없음 ([07](07-PLATFORM.md))                                                | 창과 렌더러의 수명·스레드 분리                                             |
| Input Abstraction      | PlatformEvent → InputSystem → InputState → ActionMap                                                            | 시뮬레이션이 입력 장치를 모르게                                            |
| RHI Boundary           | 얇은 가상 인터페이스 + Desc 구조체 + Caps (3장)                                                                 | 백엔드 교체·추가가 상위 코드 무변경                                        |
| Render Resource Handle | 상위: `{index:32, generation:32}` 핸들 (리소스 매니저 소유). RHI: `RhiTexture` 등 백엔드 객체 핸들              | 무효 핸들 검출, native 포인터 차단                                         |
| Frame Resource 관리    | `FrameContext[N]`: 커맨드 할당자/풀, 업로드 링 구간, 임시 디스크립터, 타임스탬프, 파괴 대기열                   | 프레임 간 대기 제거                                                        |
| Frames In Flight       | **기본 2**, 설정으로 3                                                                                          | 에디터는 입력 지연이 체감된다. GPU 바운드면 3                              |
| GPU Synchronization    | 큐당 단조 증가 64비트 타임라인 펜스 하나. 프레임·업로드·파괴가 같은 값 공간                                     | 세 API 공통분모 (D3D12 Fence / Vulkan timeline semaphore / MTLSharedEvent) |
| Shader Language        | HLSL (SM 6.0 기본 부분집합) 단일 소스                                                                           | 6장                                                                        |
| Shader Compiler        | DXC(NuGet 고정) → DXIL / SPIR-V, SPIRV-Cross → MSL → `metal`. **빌드 타임 오프라인**                            | 런타임 컴파일러 의존 제거, 셰이더 오류 = 빌드 오류                         |
| Shader Reflection      | SPIR-V 를 자체 파서(`tools/shader/sbx_shader_gen.py`)로 → `.reflect.json` + 생성 헤더(구조체·static_assert)     | 바인딩 수동 복제 금지 (ADR-0019)                                           |
| Resource Binding       | 빈도별 BindGroup 4개(0 Frame · 1 Pass · 2 Material · 3 Draw) + Push Constants ≤ 128B                            | 세 API에 무리 없이 내려가는 최소 모델                                      |
| Texture Loading        | Worker 디코드 → Render 스레드 Upload Queue → 업로드 링 → GPU                                                    | Worker는 GPU 리소스를 만들지 않는다                                        |
| Sprite Batching        | 인스턴스 쿼드, 64비트 정렬 키, Texture2DArray 페이지                                                            | 엔티티당 Draw 금지                                                         |
| GPU Instancing         | 기본 경로. `draw(4, n)` + StructuredBuffer 인스턴스                                                             | 50k 스프라이트를 수십 Draw로                                               |
| ImGui Integration      | 공식 백엔드 미사용. RHI 위 자체 렌더러 1벌 + InputState→ImGuiIO 공급                                            | Editor가 native 타입 0개. 백엔드 3벌 유지비 제거                           |
| DX12 Backend           | FL 12_0+, D3D12MA, Debug Layer / GBV / DRED, PIX 마커                                                           | 1차 플랫폼                                                                 |
| Vulkan Backend         | 1.3 core (dynamic rendering, sync2, timeline), volk, VMA(`[계획]` — 13A 는 리소스마다 할당)                     | RenderPass 객체 없이 DX12·Metal과 모양 일치                                |
| Metal Backend          | Metal 3, Objective-C++ `.mm` + ARC (내부 헤더만 ObjC), macOS 13.4+ (14C, 미검증)                                | 공개 헤더에 ObjC 타입 0개                                                  |

---

## 3. RHI

### 3.1 핸들과 Desc

```cpp
namespace sbx::rhi {
template<class Tag> struct Handle { std::uint32_t index = ~0u, generation = 0; bool valid() const; };
using RhiBuffer = Handle<struct BufferTag>;   using RhiTexture = Handle<struct TextureTag>;
using RhiSampler = Handle<struct SamplerTag>; using RhiShader = Handle<struct ShaderTag>;
using RhiPipeline = Handle<struct PipelineTag>;
using RhiBindGroupLayout = Handle<struct BGLTag>; using RhiBindGroup = Handle<struct BGTag>;

struct BufferDesc  { std::uint64_t size; BufferUsage usage; MemoryType memory; std::string_view debugName; };
struct TextureDesc { Extent3D extent; Format format; std::uint32_t mips = 1, layers = 1;
                     TextureUsage usage; std::string_view debugName; };
}
```

`MemoryType`: `GpuOnly`(DEFAULT / DEVICE_LOCAL / private), `Upload`(UPLOAD / HOST_VISIBLE|COHERENT / shared), `Readback`.

### 3.2 인터페이스

```cpp
class IRenderDevice {
public:
    virtual ~IRenderDevice() = default;
    virtual const DeviceCaps& caps() const = 0;
    virtual RhiBuffer   createBuffer(const BufferDesc&) = 0;
    virtual RhiTexture  createTexture(const TextureDesc&) = 0;
    virtual RhiSampler  createSampler(const SamplerDesc&) = 0;
    virtual RhiShader   createShader(const ShaderBlob&) = 0;
    virtual RhiPipeline createGraphicsPipeline(const GraphicsPipelineDesc&) = 0;
    virtual RhiPipeline createComputePipeline(const ComputePipelineDesc&) = 0;
    virtual RhiBindGroupLayout createBindGroupLayout(const BindGroupLayoutDesc&) = 0;
    virtual RhiBindGroup createBindGroup(const BindGroupDesc&) = 0;
    virtual void* mapUploadBuffer(RhiBuffer) = 0;             // Upload 메모리만, 영구 매핑
    virtual void destroy(RhiHandleAny) = 0;                    // 지연 해제 (4.3)
    virtual ICommandQueue& queue(QueueType) = 0;
    virtual std::unique_ptr<ISwapChain> createSwapChain(const NativeWindowHandle&, const SwapChainDesc&) = 0;
    virtual std::unique_ptr<ICommandList> createCommandList(QueueType) = 0;
};

class ICommandList {
public:
    virtual ~ICommandList() = default;
    virtual void begin() = 0;  virtual void end() = 0;
    virtual void barrier(std::span<const ResourceBarrier>) = 0;
    virtual void beginRenderPass(const RenderPassDesc&) = 0;  virtual void endRenderPass() = 0;
    virtual void setPipeline(RhiPipeline) = 0;
    virtual void setBindGroup(std::uint32_t slot, RhiBindGroup) = 0;
    virtual void pushConstants(std::span<const std::byte>) = 0;
    virtual void setVertexBuffer(std::uint32_t slot, RhiBuffer, std::uint64_t offset) = 0;
    virtual void setIndexBuffer(RhiBuffer, std::uint64_t offset, IndexFormat) = 0;
    virtual void setViewport(const Viewport&) = 0;  virtual void setScissor(const Rect2D&) = 0;
    virtual void draw(std::uint32_t vtx, std::uint32_t inst, std::uint32_t firstVtx, std::uint32_t firstInst) = 0;
    virtual void drawIndexed(std::uint32_t idx, std::uint32_t inst, std::uint32_t firstIdx,
                             std::int32_t vtxOff, std::uint32_t firstInst) = 0;
    virtual void dispatch(std::uint32_t x, std::uint32_t y, std::uint32_t z) = 0;
    virtual void copyBuffer(const BufferCopy&) = 0;
    virtual void copyBufferToTexture(const BufferTextureCopy&) = 0;
    virtual void beginDebugLabel(std::string_view) = 0;  virtual void endDebugLabel() = 0;
    virtual void writeTimestamp(QueryHandle) = 0;
};

class ICommandQueue {
public:
    virtual FenceValue submit(std::span<ICommandList* const>) = 0;   // 제출 후 signal 된 값
    virtual FenceValue completedValue() const = 0;
    virtual void waitIdle() = 0;
    virtual void wait(FenceValue) = 0;
};

class ISwapChain {
public:
    virtual AcquireResult acquire() = 0;     // { RhiTexture backbuffer, bool outOfDate }
    virtual void present() = 0;
    virtual void resize(Extent2D) = 0;
    virtual Format format() const = 0;
};
```

모든 백엔드 클래스는 `final`. 가상 호출 비용은 배치 단위 호출 수(프레임당 수천 이하)에서 무시 가능합니다.

**Phase 7A 구현 (`render/rhi/RenderDevice.hpp`)** — 위 초안과 다른 점 (ADR-0018):

```text
IRenderDevice  + beginFrame() / endFrame() / framesInFlight() / frameIndex() / frameNumber() / waitIdle()
               + map(RhiBuffer)            Upload · Readback 영구 매핑 (mapUploadBuffer 대신)
               + allocateUpload(size, align) → UploadAllocation{buffer, offset, cpu}   업로드 링 구간
               + destroy(RhiBuffer) · destroy(RhiTexture) 오버로드, alive(h), textureDesc(h), stats() → DeviceStats
               createSwapChain → Expected<unique_ptr<ISwapChain>>
               7B: createShader(ShaderDesc{bytecode, reflection*}) · createSampler · createBindGroupLayout · createBindGroup ·
                   createGraphicsPipeline + 타입별 destroy · alive(pipeline · bindGroup). [계획] createComputePipeline
ICommandList   7A: begin end barrier beginRenderPass endRenderPass setViewport setScissor copyBuffer
                   copyBufferToTexture + copyTextureToBuffer (기준 이미지 읽기) beginDebugLabel endDebugLabel
               7B: setPipeline setBindGroup pushConstants(span | 구조체 템플릿) setVertexBuffer(slot, buf, offset)
                   setIndexBuffer draw drawIndexed.  [계획] dispatch (Compute)   [8] writeTimestamp
ICommandQueue  + lastSubmittedValue()
ISwapChain     acquire() → {backbuffer, skip(최소화)}, present() → bool, resize(w, h), setVsync/vsync, format, extent
ResourceBarrier  7A 는 텍스처 전이만 ({texture, before, after}). 버퍼는 메모리 종류가 상태를 정한다
RenderPass     beginRenderPass 가 색 첨부를 묶고 LoadOp::Clear 면 지우며, 뷰포트·시저를 첫 첨부 크기로 맞춘다
DeviceDesc     backend · debugLayer · gpuValidation · warp · framesInFlight(2|3) · uploadRingBytes(32 MB) ·
               allowFeatureLevel11 (시험 전용 — Wine/vkd3d)
DeviceStats    + livePipelines (셰이더·샘플러·레이아웃·바인드 그룹·파이프라인 합계) · descriptorsUsed (7B)
DeviceCaps     + adapterName · softwareAdapter · featureLevel · dedicatedVideoMemory · tearing ·
               textureCopyRowAlignment(D3D12 256) · textureCopyOffsetAlignment(D3D12 512)
createRenderDevice(desc)  desc.backend (Auto = 플랫폼 기본: D3D12 → Vulkan). 빌드에 없는 백엔드 · 백엔드가 없는 빌드(지금
               macOS)는 Unsupported. defaultBackend · backendCompiled · parseBackend("auto|dx12|d3d12|vulkan|vk|metal")
               (13A, render/rhi/RenderDeviceFactory — SBX_HAS_D3D12 · SBX_HAS_VULKAN)
```
Windows에서 DX12와 Vulkan을 함께 빌드할 수 있게(`SBX_ENABLE_VULKAN`, 13A) 가상 인터페이스를 유지합니다.

### 3.3 Capability / Extension

```cpp
struct DeviceCaps {
    BackendType backend;                                  // D3D12 / Vulkan / Metal
    bool timestampQueries, compute, bindless, meshShaders, rayTracing;
    bool bcCompression, astcCompression;
    std::uint32_t maxTextureSize, maxTextureArrayLayers, maxPushConstantBytes, constantBufferAlignment;
};
template<class Ext> Ext* queryExtension(IRenderDevice&);  // IBindlessExtension, ID3D12NativeAccess …
```

**최소 공통분모 방지:** 한 백엔드에만 있는 기능도 Caps로 노출하고 렌더 패스가 분기할 수 있습니다.
같은 결과를 내는 대체 경로는 **콘텐츠가 그 기능에 의존할 때만** 의무입니다.

### 3.4 Binding 모델

HLSL 규칙: `register(<b|t|s|u>N, spaceG)` 에서 **G = BindGroup 번호(0~3)**, push constant는 `[[vk::push_constant]]` + DX12 root constant(`b0, space7` 예약).
**N = 그룹 안 binding 이며, 한 그룹 안에서 레지스터 종류를 가리지 않고 고유**합니다 (`t0`·`s1` 은 되고 `t0`·`s0` 은 생성기 오류 —
Vulkan 의 descriptor set 은 binding 번호 하나 공간이기 때문). push constant ≤ 128 바이트.

| RHI             | D3D12                             | Vulkan                  | Metal                                |
|-----------------|-----------------------------------|-------------------------|--------------------------------------|
| BindGroupLayout | Root Signature의 descriptor table | `VkDescriptorSetLayout` | 모양(서명)만 + 파이프라인 번호 표    |
| BindGroup       | shader-visible heap 연속 구간     | `VkDescriptorSet`       | 리소스 목록 → draw 때 `set*:atIndex` |
| Push Constants  | Root Constants                    | Push Constants          | `set{Vertex,Fragment}Bytes`          |
| 동적 상수       | Root CBV (GPU VA)                 | Dynamic UBO offset      | `setBuffer:offset:`                  |

**Phase 7B 구현** (`render/rhi/RhiTypes.hpp` · `ShaderTypes.hpp` · `PipelineValidation`, ADR-0019):

```text
BindGroupLayoutDesc  entries{binding, type, stages, dim}. layoutFromReflection(reflections, group) 가 셰이더에서 만든다
                     (여러 단계의 stages 를 합치고 binding 순으로 정렬)
BindingType          ConstantBuffer(b) · Texture(t) · StorageBuffer(t) · StorageBufferRW(u) · StorageTexture(u) · Sampler(s)
BindGroupDesc        layout + entries{binding, buffer/offset/size/stride | texture | sampler}. CBV offset 은 256 의 배수
GraphicsPipelineDesc vs · ps · vertexBuffers{stride, step} · attributes{semantic, index, location, format, offset, slot} ·
                     topology · cull · frontFace · colorFormats · blend(Opaque·Alpha·Premultiplied·Additive) ·
                     bindGroupLayouts[4] · pushConstantBytes   (깊이 [계획] Phase 8)
검사 (백엔드 독립, 그래픽 API 를 부르기 전)
                     레이아웃: binding 중복 · stages 빔 / 파이프라인: 셰이더 바인딩이 같은 슬롯 · binding · 종류 · 단계로
                     레이아웃에 있는가, push 크기, VS 정점 입력(semantic)이 속성으로 공급되는가 / 바인드 그룹: 레이아웃의 각
                     binding 을 정확히 한 번, 살아 있는 리소스, StorageBuffer stride
                     → 어기면 무효 핸들 + 원인 문장 로그 + DeviceStats.debugErrors (ADR-0018 과 같은 보고)
setBindGroup         그룹의 레이아웃 "모양"(layoutSignature)이 파이프라인 슬롯과 같으면 된다 (같은 핸들일 필요 없음)
```

### 3.5 Resource Barrier

RHI 상태: `Undefined, RenderTarget, DepthWrite, DepthRead, ShaderRead, UnorderedAccess, CopySrc, CopyDst, Present`.

```text
D3D12   Legacy ResourceBarrier (Enhanced Barriers 는 Caps 로 후속)
Vulkan  vkCmdPipelineBarrier2 (상태 → stage/access/layout 테이블)
Metal   검사만, 명령 없음 (Tracked 리소스 — Metal 이 위험을 막는다. 14C: 앞 복사를 읽는 복사는 새 블리트 인코더)
초기에는 Pass 가 배리어를 손으로 선언한다. 자동 추적은 RenderGraph 도입 시 (11장).
```

---

## 4. 프레임 리소스 · 동기화 · 수명

### 4.1 FrameContext

```cpp
struct FrameContext {                        // 백엔드별 구현, 개념은 공통
    CommandAllocatorOrPool  commands;
    FenceValue              submittedValue = 0;
    UploadRingSlice         upload;            // 동적 버텍스·인스턴스·상수
    TransientDescriptorSlice descriptors;
    QueryRange              timestamps;
};
```

```text
BeginFrame(i): queue.wait(frames[i].submittedValue) → reset(commands, upload, descriptors)
EndFrame(i):   frames[i].submittedValue = queue.submit(...) ; i = (i + 1) % N
```

### 4.2 업로드 링

```text
Upload 메모리 하나(기본 32 MB), 영구 매핑. 프레임마다 [head, tail) 구간을 쓴다.
할당 = 정렬 후 bump. 부족하면 그 프레임 업로드를 다음 프레임으로 미루고 메트릭 경고.
텍스처 업로드도 같은 링을 쓰되 프레임 예산(기본 8 MB)을 둔다.
```

**Phase 7A 구현:** `render/rhi/UploadRing`(구간 관리 — 정렬, 끝에 안 맞으면 앞으로 감기, 감을 때 버린 꼬리도 사용량, 프레임
펜스로 반납)과 D3D12 의 Upload 버퍼 하나(영구 매핑). 가득 차면 무효 할당 + `stats.uploadRingDeferred` 증가 — 이월은 호출자.
프레임 예산(텍스처 8 MB)은 Phase 8.

### 4.3 GPU Resource Lifetime

```text
destroy(handle)
  → 핸들 슬롯 즉시 무효화 (generation++). 이후 사용은 Debug 단언
  → 실제 객체는 (lastSubmittedFenceValue) 와 함께 DeferredDestructionQueue 로
  → BeginFrame: completedValue() ≥ 기록값 인 항목만 실제 해제
  → 종료: waitIdle 후 전부 해제, 타입별 잔존 수 로그 (Debug 에서 0 이 아니면 실패)
```

| 규칙                                                                                       | 이유                           |
|--------------------------------------------------------------------------------------------|--------------------------------|
| 상위 계층은 `destroy`만 부르고 시점을 모른다                                               | 펜스 지식을 RHI 안에 가둔다    |
| 생성·파괴는 Render 스레드만                                                                | 수명 장부를 한 스레드가 가진다 |
| 소유 관용구: D3D12 `Com<T>`(render/dx12, ComPtr 대신), Vulkan VMA + 핸들, Metal ARC `id<>` |                                |

---

## 5. 백엔드

### 5.1 DirectX 12 (Windows)

```text
HWND → IDXGIFactory6::EnumAdapterByGpuPreference(HIGH_PERFORMANCE) (CI: WARP)
     → D3D12CreateDevice(FL 12_0) → DIRECT 큐 (후속 COPY 큐)
     → IDXGISwapChain4 (FLIP_DISCARD, 버퍼 = framesInFlight + 1, ALLOW_TEARING 지원 시)
```

| 구성            | 결정                                                                                                                              |
|-----------------|-----------------------------------------------------------------------------------------------------------------------------------|
| Command List    | `ID3D12GraphicsCommandList7` 가능 시, 아니면 4                                                                                    |
| Descriptor Heap | CPU 힙(RTV/DSV/스테이징) + shader-visible CBV/SRV/UAV 1개(1,000,000) + Sampler(2048). shader-visible은 장기 영역 + 프레임 링 영역 |
| Root Signature  | 리플렉션에서 생성, 해시 공유                                                                                                      |
| PSO             | Desc 해시 캐시. `ID3D12PipelineLibrary` 디스크 캐시는 후속                                                                        |
| Memory          | D3D12MA                                                                                                                           |
| 디버그          | `--rhi-debug` Debug Layer, `--rhi-gbv` GPU-Based Validation, DRED(Debug 기본), WinPixEventRuntime 마커, `--rhi-warp`              |
| Agility SDK     | 초기 미사용. Enhanced Barriers 등 필요 시 ADR                                                                                     |

**Phase 7A 구현 (`render/dx12/`)** — 위 표와 다른 점:

```text
메모리        CreateCommittedResource (D3D12MA 는 Phase 8 — ADR-0018). 텍스처는 COMMON 으로 만든다 (Undefined = COMMON)
디스크립터    RTV CPU 힙 1024 + 자리 목록.
              7B: shader-visible CBV/SRV/UAV 65,536 + Sampler 2,048 (각 하나). BindGroup = 연속 구간 (RangeAllocator,
              first-fit + 병합), 디스크립터는 createBindGroup 때 한 번 쓴다. 구간 반납은 지연 해제 (GPU 가 다 쓴 뒤)
루트 시그니처 7B: 레이아웃 모양 + push 크기로 만들어 캐시 (버전 1.0, ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT).
              [push 가 있으면 루트 상수 b0 space7] → 슬롯 s 마다 CBV/SRV/UAV 표 + 샘플러 표 (register = binding, space = s)
PSO           7B: 캐시 없음 (파이프라인 생성은 로딩 때뿐). Desc 해시 캐시 · PipelineLibrary 는 Phase 8 이후
              래스터: FrontCounterClockwise = (frontFace == CCW), 깊이 끔 (Phase 8), 블렌드는 모든 색 첨부에 같은 모드
커맨드 리스트 ID3D12GraphicsCommandList (기본 인터페이스 — 7A 기능에 충분, MinGW 헤더와도 맞는다). 슬롯마다 할당자 하나
어댑터        --rhi-warp 면 WARP. 아니면 고성능 순서의 하드웨어 → 소프트웨어 → WARP. 최소 FL 12_0 (allowFeatureLevel11 시험용 11_0)
Debug Layer   ID3D12InfoQueue 를 프레임마다 비워 경고·오류를 센다(정보성 메시지는 저장 안 함). 없으면 "그래픽 도구" 안내 후 계속
              성능 안내만인 CLEAR(RENDERTARGET|DEPTHSTENCIL)VIEW_MISMATCHINGCLEARVALUE 는 저장하지 않는다 (백버퍼는 최적 값이 없다)
DRED          Debug 빌드와 --rhi-debug 에서 자동 브레드크럼 · 페이지 폴트. 디바이스 제거는 원인을 한 번 로그
PIX 마커      BeginEvent(metadata 0, UTF-16) — WinPixEventRuntime 없이
스왑체인      FLIP_DISCARD, BGRA8Unorm, 버퍼 framesInFlight + 1, ALLOW_TEARING(지원 시, VSync 끔), DXGI_MWA_NO_ALT_ENTER
펜스 대기     5초마다 디바이스 제거 확인, 30초면 포기 (멈춘 GPU 에서 테스트가 영원히 걸리지 않게)
```

### 5.2 Vulkan (Linux, Windows 옵션)

```text
X11(Display*, Window) | Wayland(wl_display*, wl_surface*)
 → VkInstance 1.3 (+ surface 확장, Debug: VK_EXT_debug_utils) → VkSurfaceKHR
 → PhysicalDevice (discrete 우선, 1.3 + 필수 기능 + graphics/present 큐)
 → VkDevice (dynamicRendering, synchronization2, timelineSemaphore, (caps) descriptorIndexing)
 → VkSwapchainKHR (FIFO 기본, MAILBOX 선택) → 프레임별 Command Pool
```

| 구성        | 결정                                                                      |
|-------------|---------------------------------------------------------------------------|
| 로더        | volk                                                                      |
| 메모리      | VMA (`[계획]` — 13A 는 리소스마다 vkAllocateMemory)                       |
| 동기화      | 큐 타임라인 세마포어 + 스왑체인 이미지별 binary 세마포어(acquire/present) |
| Render Pass | `vkCmdBeginRendering`                                                     |
| Descriptor  | 장기 풀 + 프레임별 리셋 풀 (13A 는 장기 풀 하나 — 프레임 풀은 `[계획]`)   |
| 캐시        | `VkPipelineCache` 디스크 저장 (`[계획]`)                                  |
| 재생성      | `OUT_OF_DATE`/`SUBOPTIMAL` → idle 후 재생성                               |
| 디버그      | `--rhi-debug` Validation Layer, `--rhi-gbv` + 동기화 검증 (13A)           |

**Phase 13A 구현 (`render/vulkan/`, ADR-0032)** — 위와 다른 점 · 정한 것:

```text
로더 · 헤더   external/volk + external/vulkan-headers (C 헤더만). VK_NO_PROTOTYPES, 로더는 실행 중에 (vulkan-1.dll ·
              libvulkan.so.1) — 없으면 Vulkan 만 Unsupported. 옵션 SBX_ENABLE_VULKAN (Linux 기본 ON, Windows 는 켜서 D3D12 와 함께)
장치          --rhi-warp 면 CPU 장치(lavapipe) 우선, 아니면 discrete → integrated → virtual → CPU. 필수: 1.3 + dynamicRendering ·
              synchronization2 · timelineSemaphore · hostQueryReset (fillModeNonSolid 는 있으면). 그래픽 큐 하나
큐 펜스       타임라인 세마포어 하나 (submit 마다 +1). wait = 5초마다 확인 · 30초 포기 (D3D12 와 같다)
스왑체인      Win32 표면 (13A) · Xlib 표면 (13B — VulkanSwapChain.cpp 만 Xlib.h 를 보고 함수는 vkGetInstanceProcAddr 로,
              VK_USE_PLATFORM_XLIB_KHR 를 전역에 켜지 않는다) · Wayland 표면 (13C — 같은 방식, vulkan_wayland.h). Linux 인스턴스
              확장 = VK_KHR_surface + 있는 것 (xlib · wayland). Wayland 는 표면이 크기를 정하지 않는다 (currentExtent 0xFFFFFFFF →
              framebufferSize). 이미지 = max(min, framesInFlight + 1), FIFO(VSync) · MAILBOX → IMMEDIATE.
              acquire 세마포어(슬롯마다)는 큐의 다음 제출이 색 출력 단계에서 기다리고, present = "마지막 타임라인 값을 기다려
              이미지마다의 present 세마포어를 켜는" 빈 제출 + vkQueuePresentKHR. 첫 전이는 UNDEFINED 에서. OUT_OF_DATE ·
              SUBOPTIMAL · VSync 바꿈 → 다음 acquire 전에 idle 후 다시 만든다. 표면 형식 BGRA8 · RGBA8 (sRGB 비선형)
메모리        리소스마다 vkAllocateMemory (Upload = HOST_VISIBLE|COHERENT, Readback = + HOST_CACHED 우선, 늘 매핑).
              버퍼는 늘 TRANSFER_SRC|DST|STORAGE + 쓰임새, 이미지는 늘 TRANSFER_SRC|DST + 쓰임새 (뷰는 셰이더 · 첨부 쓰임새만)
디스크립터    BindGroup = VkDescriptorSet 하나 (FREE 플래그 풀 하나 — 세트 8192). 세트 · 파이프라인 레이아웃은 layoutSignature
              (+ push 크기)로 캐시해 디바이스 수명 동안 공유, 빈 슬롯 = 빈 세트 레이아웃. Texture2DArray 뷰는 처음 쓸 때
파이프라인    dynamic rendering, 뷰포트 · 시저 동적, push constant = ALL_GRAPHICS 한 구간, 블렌드 표는 D3D12 와 같다
커맨드 리스트 프레임 슬롯마다 VkCommandPool (그 프레임 첫 begin 에 리셋 — 그 풀의 마지막 제출을 기다린 뒤, 같은 프레임의
              begin 은 다음 버퍼). 배리어: 텍스처 = RHI 전이(레이아웃), 버퍼 · 복사 = 보수적인 전역 메모리 배리어 — 기록 시작
              (이전 쓰기 → 모든 접근), 복사 뒤 다음 복사 · 렌더 패스 · 끝 전, 기록 끝(모든 쓰기 → HOST 읽기)
정렬 (caps)   D3D12 이상으로: 상수 버퍼 256, 복사 행 256, 복사 오프셋 512 — 상위 코드는 백엔드마다 배치를 만들지 않는다
타임스탬프    슬롯마다 kMaxTimestampsPerFrame 칸, beginFrame 이 옮긴 뒤 호스트 리셋, resolve = vkCmdCopyQueryPoolResults
              (64비트 · WAIT) → Readback, 주파수 = 1e9 / timestampPeriod
검증          --rhi-debug = VK_LAYER_KHRONOS_validation (없으면 경고 후 계속), --rhi-gbv = + 동기화 검증. ERROR = 오류 수,
              VALIDATION 종류 WARNING = 경고 수, 성능 · 일반 메시지는 debug 로그만. 디버그 이름 · 라벨 = VK_EXT_debug_utils
수명          커맨드 리스트 · 스왑체인이 디바이스보다 오래 살면 디바이스 소멸자가 그 네이티브 객체를 먼저 놓는다 (경고)
SPIR-V        sbx_shader_gen 이 내장 바이트코드에서 -fspv-reflect 의 SPV_GOOGLE_* 확장 · 장식을 뺀다 (리플렉션은 원본으로)
`[계획]`      VMA · 서브 할당, 프레임 디스크립터 링 · bindless, VkPipelineCache, 세밀한 버퍼 배리어, 전송 큐, 깊이 첨부
```

### 5.3 Metal (macOS)

```text
CocoaWindow(.mm): NSWindow + layer-backed NSView + CAMetalLayer
 → NativeWindowHandle{Cocoa, window = CAMetalLayer*}
 → MTLCreateSystemDefaultDevice → MTLCommandQueue
 → 프레임: MTLCommandBuffer → MTLRenderCommandEncoder → presentDrawable → commit
 → MTLSharedEvent (타임라인)
```

```text
규칙: 공개 헤더(render/rhi)에 Objective-C 타입·#import 금지. ObjC 는 render/metal 의 .mm 과 그것만 include 하는 내부 헤더에서만.
```

**Phase 14C 구현 — macOS 검증 대기** (`render/metal/`, ADR-0037). 개발 환경에 macOS 가 없어 GNUstep 헤더 + 검사용 Metal
선언으로 문법 · 형 · ARC 만 확인했다 — 실제 빌드 · 실행은 CI 의 macOS 잡과 MANUAL-QA 14C.

```text
MetalDevice.hpp      내부 헤더 (ObjC++ · ARC 전용 — #error 로 막는다). MetalBuffer · MetalTexture(+ 2D/배열 뷰) · MetalShader ·
                     MetalBindGroup(리소스 목록) · MetalPipeline(번호 표) · MetalQueue · GpuErrorSink
MetalDevice.mm       MTLCreateSystemDefaultDevice, MTLGPUFamilyMetal3 아니면 Unsupported. 큐 = MTLCommandQueue, 펜스 =
                     MTLSharedEvent (submit 의 마지막 명령 버퍼가 encodeSignalEvent, wait = 5초씩 · 30초 포기).
                     GpuOnly = Private, Upload · Readback = Shared (contents = 영구 매핑). 텍스처 Private 2D/2DArray.
                     caps: 정렬 256/256/512 (D3D12 와 같은 값), push 128, maxTextureSize 16384, timestampQueries false
MetalPipeline.mm     MSL 소스 → newLibraryWithSource(MSL 3.0) → mslEntry (단계 확인). 샘플러 · 레이아웃(모양만) · 바인드 그룹
                     (오프셋 검사 후 버퍼 · 텍스처 뷰 · 샘플러를 풀어 둔다). 파이프라인: 정점 서술자(attribute = location,
                     buffer = 30 - slot, stride 4 의 배수), 블렌드 · 형식 = 다른 백엔드와 같은 식, 리플렉션 → (group,
                     binding) → (종류, metalIndex, 단계) 표 — 리플렉션 필수, 번호가 정점 버퍼 칸과 겹치면 오류
MetalCommandList.mm  begin = 명령 버퍼 하나 (일회용, 큐가 가져간다). 렌더 패스 = 렌더 인코더, 복사 = 블리트 인코더. 파이프라인 ·
                     그룹 · push(128 바이트 사본 → buffer 0 setVertexBytes · setFragmentBytes) · 정점 버퍼 · 뷰포트 · 시저를
                     기억했다가 draw* 에서 바뀐 것만. 뷰포트는 뒤집지 않는다, 시저는 첨부 안으로 자르고 비면 그리지 않는다.
                     copyBuffer 오프셋 · 크기 4 의 배수(macOS), 인덱스 오프셋 = 인덱스 크기의 배수, 정점 버퍼 오프셋 4 의 배수.
                     draw 전에: 파이프라인 색 형식 = 패스 첨부(번호 그대로), 정점 버퍼 · 바인드 그룹이 다 묶였나 — 아니면 검증
                     오류 (Metal 검증 계층이 멈추기 전에 원인을 말한다). 블리트 인코더는 앞 복사와 읽기/쓰기가 겹치면 나눈다.
                     2D 복사의 bytesPerImage = 0, 깊이 텍스처 복사는 [계획]. 타임스탬프는 아무것도 안 함
MetalSwapChain.mm    창의 CAMetalLayer 에 device · 형식(BGRA8 · BGRA8 sRGB · RGBA16F, RGBA8 → BGRA8 대체) · framebufferOnly NO ·
                     drawable clamp(frames + 1, 2, 3) · displaySyncEnabled. acquire = nextDrawable (1초 → 건너뜀) → 외부 핸들,
                     present = 새 명령 버퍼 presentDrawable + commit. drawable · 명령 버퍼마다 @autoreleasepool
검증          --rhi-debug = MTL_DEBUG_LAYER=1 + METAL_DEVICE_WRAPPER_TYPE=1 (첫 디바이스 전, 오류면 Metal 이 멈춘다),
              --rhi-gbv = + MTL_SHADER_VALIDATION=1.
              명령 버퍼 오류(완료 처리기) = debugErrors. --rhi-warp 는 경고 후 기본 GPU (소프트웨어 디바이스 없음)
`[계획]`      타임스탬프(MTLCounterSampleBuffer), 깊이 첨부, metallib · MTLBinaryArchive, Argument Buffer, MTLCaptureManager
              (--rhi-capture), Managed 메모리 (Intel Mac 의 외장 GPU 는 Shared 로 동작은 하지만 느리다), PointList 의
              [[point_size]] (셰이더가 쓰지 않으면 Metal 은 점 크기가 정해지지 않는다 — 지금 점을 그리는 셰이더는 없다)
```

---

## 6. 셰이더 파이프라인

### 6.1 경로

```text
shaders/<name>.hlsl
  Windows : dxc -T vs_6_0|ps_6_0|cs_6_0 -E <entry> -Zpc -Qstrip_reflect → .dxil
  Vulkan  : dxc -spirv -fspv-target-env=vulkan1.3 -fvk-use-dx-layout     → .spv
  Metal   : .spv → sbx_msl (SPIRV-Cross 1.4.304.1, MSL 3.0, 번호 고정)   → .metal → 소스로 내장 (14A, ADR-0035)
            → 실행 중 newLibraryWithSource (14C, ADR-0037 — 빌드 때 metallib 는 [계획])
  공통    : .spv → 리플렉션 (sbx_shader_gen.py 자체 파서 — ADR-0019)     → .reflect.json
```

```cmake
sbx_add_shader(TARGET GenesyraRender NAME basic_color SOURCE shaders/basic_color.hlsl
               STAGES vs:VSMain ps:PSMain)
# → #include "render/generated/BasicColorShader.hpp"   (namespace sbx::render::shaders::basic_color)
```

**Phase 7B 구현** (`cmake/SbxShaders.cmake`, ADR-0019):

```text
dxc       NuGet Microsoft.Direct3D.DXC 1.9.2609.5 (SHA256 고정). Windows 는 처음 구성 때 <저장소>/.cache/dxc/ 로 내려받는다
          (약 53 MB, 한 번). SBX_DXC=<dxc> 로 바꿀 수 있다 — dxc 옆에 dxil.dll 이 있어야 DXIL 이 서명된다
옵션      SBX_BUILD_SHADERS (기본 Windows ON · 그 밖 OFF). 켜면 Python 3 필요. 정의 SBX_HAS_SHADERS (GenesyraRender PUBLIC)
플래그    -T <vs|ps>_6_0 -HV 2021 -Zpc -O3 -Qstrip_debug, DXIL: -Qstrip_reflect, SPIR-V: -spirv -fspv-target-env=vulkan1.3
          -fvk-use-dx-layout -fspv-reflect
생성      tools/shader/sbx_shader_gen.py: .dxil + .spv → <빌드>/generated/render/generated/<Pascal>Shader.{hpp,cpp} +
          <name>.reflect.json. 바이트코드는 실행 파일에 내장. DXIL 서명을 검사한다 (서명 없으면 빌드 오류)
셰이더    shaders/basic_color.hlsl (정점 색 + Frame tint + push 변환) · shaders/basic_texture.hlsl (Texture2D + Sampler, 그룹 2)
          · shaders/common/Common.hlsli
```

**Phase 14A 구현** (MSL — `external/spirv-cross`, `tools/shader/sbx_msl.cpp`, ADR-0035):

```text
옵션      SBX_SHADER_MSL (macOS + SBX_BUILD_SHADERS 면 기본 ON, 다른 OS 는 켜서 시험). 교차 빌드에서는 쓸 수 없다. 정의 SBX_HAS_MSL
도구      sbx_msl = SPIRV-Cross 1.4.304.1 (코어 · GLSL · MSL 만 벤더링) 호스트 도구. 생성기가 단계마다
          sbx_msl --in <.spv> --out <.metal> --stage vs|ps --entry <E> --push-buffer 0 --bind <g>:<b>:buffer|texture|sampler:<n>
          으로 부른다. 번호를 받지 못한 리소스가 있으면 실패. MSL 3.0, macOS, 인자 버퍼 없음
번호      프로그램(모든 단계)의 바인딩을 (group, binding) 순서로 종류마다: 버퍼 1.. · 텍스처 0.. · 샘플러 0.., push constant =
          buffer 0, 정점 버퍼 slot s = buffer 30 - s (4 개까지) → 리소스 버퍼 26 · 텍스처 31 · 샘플러 16 개까지.
          ReflectedBinding::metalIndex, 상수 rhi::kMetal* (ShaderTypes.hpp) = 생성기 METAL_*
내장      ShaderBytecode::msl (소스) · mslEntry (MSL 진입점 이름). .metal 은 <빌드>/shaders/<name>/ 에도 남는다
```

생성 헤더 예 (`BasicColorShader.hpp`):

```cpp
namespace sbx::render::shaders::basic_color {
struct Push  { std::array<f32, 2> offset{}; std::array<f32, 2> scale{}; f32 rotation{}; std::array<f32, 3> pad{}; };
static_assert(offsetof(Push, rotation) == 16);  static_assert(sizeof(Push) == 32);
struct Frame { std::array<f32, 4> tint{}; };      static_assert(sizeof(Frame) == 16);
inline constexpr u32 kFrameGroup = 0, kFrameBinding = 0, kPushConstantBytes = 32;
const rhi::ShaderReflection& reflection();  rhi::ShaderBytecode vs();  rhi::ShaderBytecode ps();
}
```

| 결정           | 내용                                                                                                                                          |
|----------------|-----------------------------------------------------------------------------------------------------------------------------------------------|
| 도구 버전 고정 | DXC 1.9.2609.5 는 `cmake/SbxShaders.cmake`, SPIRV-Cross 1.4.304.1 은 external/ 에 고정한다 (14A). 업그레이드는 단독 커밋 + 기준 이미지 재확인 |
| 산출물 위치    | `<빌드>/shaders/<name>/` (.dxil·.spv) · `<빌드>/generated/render/generated/` — 저장소에 커밋하지 않음                                         |
| 런타임         | 내장 바이트코드만 쓴다 (7B). 에디터 옵션 `--shader-hot-reload`만 런타임 DXC 호출 `[계획]`                                                     |
| 기능 제한      | SM 6.0 + 위 바인딩 규칙. 웨이브 intrinsic·16비트 타입은 Caps 분기 + 셰이더 변형                                                               |
| 대안           | Slang: Phase 13 이전 스파이크 후 ADR. Microsoft의 DirectX SPIR-V 채택(SM7 계획)이 실현되면 산출물 단일화 검토                                 |

### 6.2 HLSL 작성 규칙

```text
- 파일 하나 = 관련 엔트리 포인트 묶음. 공통은 shaders/common/*.hlsli
- 행렬은 column_major, mul(M, v). 상수 버퍼는 16바이트 정렬을 직접 맞춘다 (생성 헤더의 static_assert 가 검사)
- 좌표 규약은 엔진 규약(12장)으로만 작성. #ifdef VULKAN 같은 백엔드 분기 금지
- 텍스처 샘플링 좌표는 좌상단 원점
- push constant 는 SBX_PUSH_CONSTANT ConstantBuffer<Push> push : register(b0, space7) — 같은 원본이 DXC (DXIL · SPIR-V) 와
  FXC (Graphics SDK 의 D3D12 런타임 컴파일 SM 5.1) 를 지난다 (ADR-0171)
- 정수 정점 · 텍스처 형식은 Graphics SDK 에 없다: R32Uint 정점 속성은 float 로 받아 asuint, R16Uint 텍스처는 R16UNorm 으로
  만들어 Load × 65535 (sprite · terrain 이 그렇게 쓴다 — 어댑터의 형식 대응과 같은 뜻)
- 원본을 고치면 Vulkan 생성 SPIR-V (tools/shader/gen_gfxsdk_spirv.py 의 변형) 도 옮기고 다시 생성한다 — 단위 시험이 원본
  SHA-256 으로 견준다 (ADR-0171)
```

### 6.3 리플렉션

```jsonc
// <빌드>/generated/render/generated/basic_texture.reflect.json (7B 실제 출력, 줄임)
{ "name": "basic_texture", "source": "shaders/basic_texture.hlsl", "stages": ["vs", "ps"],
  "bindGroups": [ { "group": 2, "bindings": [
      { "binding": 0, "name": "colorTexture", "type": "Texture", "dim": "Tex2D", "size": 0, "stages": 2 },
      { "binding": 1, "name": "colorSampler", "type": "Sampler", "dim": "None", "size": 0, "stages": 2 } ] } ],
  "pushConstants": null,
  "vertexInputs": [ { "location": 0, "semantic": "POSITION", "semanticIndex": 0, "components": 2 },
                    { "location": 1, "semantic": "TEXCOORD", "semanticIndex": 0, "components": 2 } ] }
```

14A 부터 바인딩마다 `metalIndex` (종류 안의 Metal 번호 — ADR-0035), SBX_SHADER_MSL 빌드면 `"msl": {"vs": "VSMain", …}`
(MSL 진입점 이름)이 더해진다. `stages` 비트: 1 = VS, 2 = PS. ConstantBuffer 의 `size` 는 바이트, StorageBuffer 는 요소 stride. 정점 입력은 SPIR-V 의
UserSemantic 장식에서 semantic 이름·번호를 읽는다 (D3D12 입력 레이아웃이 semantic 으로 묶기 때문).

용도: 파이프라인 레이아웃 자동 생성(`layoutFromReflection`) · 파이프라인 검사 · C++ 상수 버퍼 헤더 생성 · 머티리얼 에디터
파라미터 목록 `[계획]`. 리플렉션은 SPIR-V 하나에서 — DXIL 은 `-Qstrip_reflect` 로 리플렉션을 뺀다.

---

## 7. 에셋 파이프라인

### 7.1 Content vs Asset

| 구분    | 로더                     | 서버 필요 | 예                                           | contentHash 포함 |
|---------|--------------------------|-----------|----------------------------------------------|------------------|
| Content | `ContentDatabase` (Core) | ✓         | Prefab, Rule, Behavior, TerrainMaterial      | ✓                |
| Asset   | `AssetManager` (Render)  | ✗         | Texture, Mesh, Shader, Material, Font, Sound | ✗                |

### 7.2 AssetManager

```text
AssetId          경로 정규화(소문자, '/', assets/ 상대) 후 FNV-1a64. 후속: .meta GUID
루트 밖 파일      requestSpriteFile(key, 파일) (v0.6 M6-T9) — 프로젝트 · 패키지 에셋. "project:" + key 로 id (requestSprite 와 겹치지
                 않음), 파일은 대소문자 그대로 연다, 빈 파일 = 실패 (마젠타). stats 의 files · filesReady · filesFailed. 풀이는 앱이
                 (apps/client/presentation/PackMaterials — "asset:<id>" 는 core/asset 의 색인) — render 는 core 를 모른다
AssetHandle<T>   { index, generation }
상태             Unloaded → Queued → Decoding(Worker) → Uploading(Render) → Ready | Failed
참조             refcount. 0 → 지연 해제 (4.3)
핫 리로드         에디터 모드 파일 감시 → 같은 핸들로 교체
Placeholder      Ready 전: 1×1 마젠타/흰색 텍스처, 기본 머티리얼
```

### 7.3 Texture Loading

```text
Worker   파일 읽기 + stb_image 디코드 → ImageAsset{RGBA8, w, h}  (밉은 후속: 빌드 타임 생성)
         디코드 전 (v0.6 — 24 P7): 파일 64 MiB · 헤더의 가로 · 세로 4096 을 넘으면 OutOfRange (압축 폭탄 — 메모리를 잡기 전에),
         깨진 바이트 = ParseError. 둘 다 그 스프라이트만 마젠타 (render/asset/Image loadPng)
Render   UploadQueue.pop (프레임 예산 8 MB) → createTexture → 업로드 링 복사
         → copyBufferToTexture → barrier(CopyDst→ShaderRead) → 펜스 도달 시 Ready, CPU 픽셀 해제
```

### 7.4 아틀라스 / 배열

스프라이트는 2048² 페이지로 패킹(빌드 단계 도구 `sbx_atlas`, 초기에는 로드 시 패킹) → `Texture2DArray`.
인스턴스에 (page, uvRect). 같은 배열·같은 파이프라인이면 한 번의 Draw.

**Phase 8A 구현** (`render/asset/`, ADR-0020):

```text
AssetManager   requestSprite(경로) → SpriteId (바로 — 준비 전 흰색 자리). 경로 정규화 + FNV-1a64 로 한 번만 읽는다
               Worker(JobSystem): 파일 읽기 + PNG 디코드 → 결과 칸. 없으면 그 자리에서 (테스트 — 순서 고정)
               Render: update(cl) — 요청 순으로 선반 패킹(ShelfPacker) → 1 텍셀 테두리 → 업로드 링 → copyBufferToTexture
               (그 영역만), 프레임 예산 8 MB (최소 하나), 그리기보다 먼저 기록되어 그 프레임부터 보인다
               아틀라스 = Texture2DArray 하나, 고정 크기 (기본 1024² × 4 층, RGBA8Unorm). 다시 만들지 않는다
               실패(파일 없음 · 디코드 · 가득) = 마젠타 + 경고. [계획] 해제 · refcount · 핫 리로드 · 밉 · sbx_atlas
               로드 순서 무관 (v0.6 RT-06-12): 요청 차례가 달라 아틀라스 자리가 달라도 그림은 같다 — 인스턴스가 SpriteId 로
               (page, uvRect) 를 그때 찾는다. 같은 경로 = 같은 id (캐시 — 다시 읽지 않는다)
MaterialLibrary assets/<팩>/materials.json: {"materials": {"eco/rabbit": {"sprite": "ecosystem/rabbit.png",
               "color": [r, g, b, a]}}} — 둘 다 선택. 없는 이름 = 흰 사각형 + 이름 해시 색 (경고 한 번)
               loadAll(assets/) 은 */materials.json 을 이름 순으로. 렌더러가 없으면(헤드리스) 색만
```

---

## 8. Renderer

### 8.1 RenderWorld

```cpp
struct SpriteInstance {            // 48 bytes, GPU StructuredBuffer 레이아웃과 동일
    Vec2  position;   Vec2 size;   // 월드 단위
    float rotation;   std::uint32_t page;
    Vec4  uvRect;                  // (u0, v0, u1, v1)
    std::uint32_t colorRGBA8;  std::uint32_t flags;   // flipX, 선택 강조 등
};
struct RenderWorld {
    Camera2D camera;
    std::vector<SpriteDraw> sprites;      // { SpriteInstance, MaterialHandle, layer, depth }
    std::vector<TerrainChunkDraw> terrain;// { ChunkCoord, revision, MeshHandle }
    DebugDrawList debug;                  // 선·원·사각형·텍스트
    OverlayInputs overlay;                // 그리드, 선택 박스, Gizmo
};
```

`RenderWorld`는 프레임마다 다시 채웁니다. 지속 상태(청크 메시, 텍스처)는 리소스 매니저에 있습니다.

**Phase 8A 구현** (`render/renderer/`): `RenderWorld{camera, clear, sprites}`, `SpriteDraw{position, size, rotation, sprite(SpriteId),
color(RGBA8), flags(뒤집기), layer, depth}`. GPU 인스턴스 `SpriteInstanceGpu`는 위 초안과 같은 48 바이트 배치(page · uvRect ·
color · flags)이며 StructuredBuffer 가 아니라 **인스턴스 정점 버퍼**(업로드 링 구간)로 준다. `Camera2D{center, pixelsPerUnit,
viewport}` — 월드 y 위, 화면 y 아래, `zoomAt`(커서 아래 점 고정) · `panByScreen` · `fit`.

**Phase 8B 구현**: `RenderWorld{camera, clear, terrain, sprites, overlay{grid}, selection, debug}`. `TerrainView{worldId, chunkSize,
청크 범위, chunks[{x, y, revision, tiles(shared u16 — chunkSize², 행 = 청크 안 y)}], palette(RGBA8) + paletteVersion}` — 초안의
`TerrainChunkDraw{ChunkCoord, revision, MeshHandle}` 자리. `DebugDrawList`(line · rect · box · circle · arrow · polyline, 선 =
두 끝점 · 색 · 두께 px)가 `selection` · `debug` 두 목록으로 초안의 `DebugDrawList` · `OverlayInputs` 를 맡는다.
**v0.12 NG-15** (ADR-0156): `SpriteDraw::sub` (그림 안의 칸 — u0 · v0 · u1 · v1 비율, 기본 전체) — SpriteBatcher 가 아틀라스 자리 안에서
비율로 (뒤집기 그대로). 머티리얼의 cell · grid 가 정한다 (타일셋 · 시트). 타일 그림은 클라이언트 추출이 보이는 칸마다 스프라이트 하나
(레이어 0 · 깊이 가장 아래, TerrainPass 색 위, 32,768 칸 넘으면 없음).
**v0.12 RT-06-14** (ADR-0157): 2D 애니메이션 — 추출 (apps/client/presentation/Animation · SpriteExtraction) 이 render.animator 개체마다
상태 기계를 렌더 틱으로 돌려 클립의 시트 머티리얼 · 지금 칸 (sub) · 좌우 뒤집기 (kSpriteFlipX) 를 채운다. 렌더러는 애니메이션을 모른다.
**v0.11 RT-06-9**: `script` 목록 — client 스크립트 onRender 의 선 · 원 · 사각형 (apps/client/presentation/ScriptDraws 가 채운다), DebugPass
안에서 debug 앞에 그린다 (ADR-0152). 렌더러는 스크립트를 모른다 — 선 목록만 받는다.

### 8.2 정렬 키 (64비트)

```text
[ pass:4 | layer:8 | pipeline:12 | material(texture page 포함):20 | depth:20 ]
```

8A 구현: material = 아틀라스(텍스처 배열) 번호 — 층(page)은 인스턴스에 있어 키를 나누지 않는다. depth 는 float 를 순서가
지켜지는 u32 로 바꾼 상위 20 비트, 같은 키는 제출 순서 — 안정 LSD 기수 정렬 (`spriteSortKey`, `SpriteBatcher`).
Extraction 은 depth = -y.

### 8.3 Pass

| Pass            | 내용                                           |
|-----------------|------------------------------------------------|
| TerrainPass     | 보이는 청크 메시 (revision 바뀐 청크만 재빌드) |
| WorldSpritePass | 인스턴스 배치                                  |
| GridPass        | 에디터 타일·청크 격자                          |
| SelectionPass   | 선택 외곽선, 박스 선택                         |
| DebugPass       | DebugDraw (경로, 센서 반경, 청크 경계)         |
| UIPass          | ImGui                                          |

8B 구현 ([ADR-0022](adr/0022-terrain-tile-texture-overlay-passes-gpu-timestamps.md)):

```text
TerrainPass     tiles(R16 UINT, 월드 타일 수 크기) + palette(RGBA8 1 행). 월드 격자를 덮는 사각형 하나 → 픽셀마다 Load 두 번.
                revision 이 바뀐 청크만 영역 업로드 (프레임 예산 4 MB). worldId · 범위가 바뀌면 텍스처를 다시. Draw 1
GridPass        같은 사각형 하나, 셰이더가 화면 거리로 타일 선(6 px/칸 이상에서 서서히) · 청크 선 · 월드 경계. Draw 1 (G 로 켬)
SelectionPass   LinePass — 선마다 인스턴스(24 바이트), 화면 픽셀 두께 + 1 px 부드러운 가장자리. 선택 외곽선 · 끄는 중의 박스
DebugPass       같은 LinePass — 선택한 개체의 감지 반경 · 남은 경로 · 목표 × · 대상 선 · 속도 화살표 (V 로 끔)
```

"청크 메시 캐시"(P5)의 목적(바뀐 청크만 다시)은 텍스처 영역 갱신이 맡는다 — 정점이 없어 청크 수와 무관하게 Draw 1개.

### 8.4 프레임

8A 구현 (`Renderer::record`): `AssetManager::update`(업로드 · 배리어, 패스 밖) → `SpriteBatcher::build`(컬링 → 정렬 → 묶음)
→ 인스턴스를 업로드 링에 → 패스(Clear → WorldSpritePass: 파이프라인 · 아틀라스 바인드 그룹 · push constant(카메라) ·
`draw(4, n, 0, first)` 묶음마다). 스왑체인 acquire · 배리어 · 제출 · Present 는 호출자(GenesyraClient 의 ClientRenderer).

8B 구현: 타임스탬프 0 → assets · terrain 업로드 → 배치 → 1 → 패스 하나 안에서 Clear → Terrain(2) → WorldSprite(3) →
Grid(4) → Selection(5) → Debug(6) → 패스 밖 `resolveTimestamps(7)`. 값은 `IRenderDevice::completedTimestamps()` 로
framesInFlight 프레임 뒤에 나온다 (beginFrame 이 슬롯을 다시 쓰기 전에 옮긴다 — GPU 를 기다리지 않음) → `RendererStats.gpu`
(패스별 ms). 프레임 슬롯마다 32 칸 (`kMaxTimestampsPerFrame`). 각 패스는 디버그 라벨(PIX)로 감싼다.

```text
BeginFrame → AcquireSwapchainImage → (RenderWorld 수신) → ProcessUploadQueue → UploadDynamicData
→ Cull(청크 → 스프라이트) → Sort → Batch → TerrainPass → WorldSpritePass → GridPass → SelectionPass
→ DebugPass → UIPass → Submit → Present → EndFrame(타임스탬프 수거, 메트릭)
```

### 8.5 성능 원칙

```text
P1 엔티티당 Draw 금지   P2 아틀라스/배열로 배치 분할 최소화   P3 동적 데이터는 업로드 링에 연속 기록
P4 컬링 2단(청크 → 스프라이트), 후속 GPU 컬링   P5 지형 청크 메시 캐시
목표(설계값): 50k 가시 스프라이트에서 Draw ≤ 64, CPU 렌더 ≤ 4 ms, 인스턴스 업로드 ≈ 2.4 MB/frame
```

8A 측정: `render.sprite_batch`(14-PERFORMANCE 7장), Wine + lavapipe(소프트웨어)에서 ecosystem_10k 12,877 스프라이트 · Draw 1.
8B: 월드 Draw = 지형 1 + 스프라이트 묶음(대개 1) + 격자 1 + 선택 · 디버그 각 1 이하 (14-PERFORMANCE 7.8).

### 8.6 첫 Renderer 순서 (Phase 7~8)

```text
Window → Clear → Triangle → Texture → Sprite → Camera → Batch → Terrain · Overlay → ImGui
각 단계 = 커밋 1개 + 기준 이미지 테스트 1개.
```

7A 까지 Clear, 7B 까지 Triangle · Texture (기준 이미지 triangle · texture_linear), 8A 까지 Sprite · Camera · Batch (sprite ·
batch_1k), 8B 까지 Terrain · Overlay (terrain · overlay), 8C 까지 ImGui (imgui_basic). GenesyraClient 는 메뉴(월드 없음)에서 고정 바탕색으로 지우기 (Phase 7B 의 도는 삼각형은 ADR-0216 에서 지웠다 — 같은 셰이더는 test_rhi_draw),
월드가 있으면(`--world` · `--connect`, 10B — 8A 의 `--direct-sim` 은 지웠다) Renderer 로 월드를 그린다.

---

## 9. 데이터 흐름

```text
[Server] SimulationWorld ─Replicated─▶ Snapshot ─(Network)─▶ [Client] ClientWorld
  ─▶ InterpolationSystem (SnapshotBuffer → InterpolatedTransform)
  ─▶ ExtractionSystem (view<InterpolatedTransform, render.sprite, core.tags>, 읽기 전용)
  ─▶ RenderWorld ─▶ Cull ─▶ Sort ─▶ Batch ─▶ Passes ─▶ RHI ─▶ Backend ─▶ Present
```

Render 스레드 분리 시 RenderWorld를 이중 버퍼로 두고 포인터만 교환합니다. Dedicated Server에는 이 흐름 전체가 없습니다.

**Phase 8A 구현 (임시 경로):** `GenesyraClient --direct-sim <시나리오>` — 클라이언트 프로세스가 SimulationWorld 를 직접
돌린다 (ScenarioRunner, 30 TPS × 속도, 일시정지 · 한 틱은 클라이언트 쪽 진행만). 창에서는 **Simulation 스레드**가 월드를
소유하고(01 5장 T1), 틱마다 `presentation/SpriteExtraction::capture` 가 transform + persistence 를 읽어 불변
`WorldSnapshot`(개체마다 직전 · 지금 위치, render.sprite Opaque 는 saveId 별 캐시, 배경 = 월드 경계)을 내놓는다.
Main 스레드는 프레임마다 `emit` 으로 최신 스냅숏을 보간해 RenderWorld 를 채운다 — 틱이 느려도(Debug 빌드) 화면은 제 속도로
그린다 ([ADR-0021](adr/0021-direct-sim-simulation-thread-snapshot.md)). `--headless` 는 프레임 안에서 진행한다 (틱 수 고정).
8B: capture 가 지형 청크의 머티리얼 번호를 revision 이 바뀔 때만 복사해 스냅숏끼리 공유하고(팔레트 = 콘텐츠 머티리얼 순서의
"terrain/<id>" 색), 선택한 개체(최대 32)의 자세한 상태를 담는다. 선택은 Main 스레드가 스냅숏에서 고른다 — 왼쪽 클릭 = 맨 위
개체, 끌기 = 박스, Shift = 더하기/빼기, Esc = 해제 (`presentation/SelectionOverlay`,
[ADR-0022](adr/0022-terrain-tile-texture-overlay-passes-gpu-timestamps.md)).
(위 문단은 8A ~ 8C 의 기록이다. `--direct-sim` 은 10B 에서 지웠다.)

**Phase 10B 구현 (지금):** `GenesyraClient --world <시나리오|세이브>` 는 같은 프로세스의 LocalServerHost(ServerHost +
Loopback — 창에서는 서버의 Simulation · Net IO 스레드), `--connect host:port` 는 원격 GenesyraServer 에 접속한다 — 둘 다
`NetworkSession` (apps/client). Main 스레드가 프레임마다 받은 스냅숏을 ClientWorld 에 적용하고(08 6.4), InterpolationClock 의
renderTick 으로 `SpriteExtraction::capture` 가 ClientWorld 를 읽어 그릴 거리를 만든다 (위 그림의 InterpolationSystem ·
ExtractionSystem 자리 — 엔티티별 transform 표본 둘을 보간, render.sprite Opaque 는 netId 별 캐시). 지형은 ClientWorld 가
받은 청크마다 올리는 revision 으로 바뀐 것만 복사. 선택은 netId, 선택한 개체의 행동 상태 · 감지 반경 · 경로 · 대상은
서버가 InspectResult 로 준다 (ai.* 는 ServerOnly). 일시정지 · 한 틱 · 속도는 서버 명령 (원격은 admin 역할부터 —
거절은 네트워크 패널에). [ADR-0026](adr/0026-network-session-local-server-inspect.md).

---

## 10. ImGui 통합 (지웠다 — 이력)

> **2026-12-08 지웠다** ([ADR-0289](adr/0289-remove-imgui-libraries.md)): ImGui · ImGuiRenderer · imgui 셰이더 · ImGuiLayer 는 저장소에 없다.
> UI 는 GraphicsUI — 화면의 그리기 묶음 → GraphicsUI SdkRenderer (GPU 층 — 창 크기 텍스처) → 창 렌더러가 `render::TextureOverlayPass` 로
> 월드 · 바탕 위에 덮는다 ([ADR-0282](adr/0282-graphics-ui-gpu-layer-window-drawing.md) · [0285](adr/0285-imgui-free-graphics-ui-window.md) ·
> [0288](adr/0288-game-runtime-ui-graphicsui-window-frame.md)). 아래는 Phase 8C 의 기록이다.

```text
GenesyraEditor  : ImGui:: 호출만 (패널 코드). 백엔드·native 타입 모름
GenesyraRender  : ImGuiRenderer — ImDrawData → 업로드 링(정점/인덱스) → 파이프라인 1개 → scissor 별 drawIndexed
                 폰트 아틀라스 = 일반 Texture 에셋, ImTextureID = TextureHandle 값
GenesyraClient  : InputState → ImGuiIO (마우스, 키, 텍스트, 휠, 포커스), DisplaySize/FramebufferScale
```

```text
I1. ImGui 가 WantCaptureMouse/Keyboard 이면 그 프레임 게임 입력 차단
I2. docking 브랜치 사용. 멀티 뷰포트(창 밖으로 떼기)는 초기 미지원
I3. 폴백: 문제가 생기면 공식 imgui_impl_dx12 를 render/dx12 내부에서 래핑 (ADR-0008 대안)
```

**Phase 8C 구현** ([ADR-0023](adr/0023-imgui-docking-1-92-dynamic-textures-own-platform-layer.md)):

```text
external/imgui     Dear ImGui v1.92.9b docking (수정 없음) → 정적 라이브러리 sbx_imgui
render/imgui       ImGuiRenderer — 1.92 동적 텍스처(RendererHasTextures): WantCreate → RGBA8 텍스처 + 바인드 그룹 + 업로드,
                   WantUpdates → 바뀐 사각형만, WantDestroy → 지연 해제. ImTextureID = 표의 칸 + 1. 정점 · uint16 인덱스는
                   업로드 링, 파이프라인 하나(shaders/imgui.hlsl), 명령마다 scissor + drawIndexed(vertexOffset). LoadOp::Load
apps/client/ui     ImGuiLayer (PlatformEvent → ImGuiIO, I1, IME 켜기, 커서 · 클립보드, 폰트 --font → 맑은 고딕 → 내장),
                   DebugPanels ("시뮬레이션" · "통계", PanelActions 로 돌려준다), F1
```

GenesyraEditor 는 Phase 12A 부터 있다 ("편집" 패널 · 툴 덧그림은 SelectionPass 선) — 기본 패널(시뮬레이션 · 통계 · 네트워크)은 아직
GenesyraClient 에 있고 옮기는 것은 `[계획]` (12B 는 옮기지 않았다). 폰트 아틀라스는 "일반 텍스처
에셋" 이 아니라 ImGui 가 요청하는 텍스처다 (1.92 — 쓰는 글자만 굽는다). UI GPU 시간은 Renderer 의 ui 콜백 뒤 타임스탬프.

---

## 11. Render Graph 도입 기준

```text
초기: 명시적 Pass 목록, Pass 가 배리어 선언.
둘 이상 충족 시 ADR 로 검토:
  - 오프스크린 패스 6개 이상
  - 같은 텍스처를 3개 이상 패스가 읽고 쓰며 배리어 버그 2회 이상
  - transient 타겟 메모리 앨리어싱이 예산에 필요
대비: Pass 인터페이스를 처음부터 setup(입출력 선언) / execute(기록) 두 단계로 만든다.
```

---

## 12. 좌표 규약

| 항목               | 엔진 규약                       | D3D12                   | Vulkan                                                 | Metal                        |
|--------------------|---------------------------------|-------------------------|--------------------------------------------------------|------------------------------|
| NDC Y              | 위가 +1                         | 동일                    | 아래가 +1 → **음수 높이 viewport**로 뒤집음 (1.1 core) | 동일                         |
| Depth              | [0, 1]                          | 동일                    | 동일                                                   | 동일                         |
| 텍스처 원점        | 좌상단                          | 동일                    | 동일                                                   | 동일                         |
| Front Face         | CCW = 앞면, PipelineDesc에 명시 | `FrontCounterClockwise` | 그대로 COUNTER_CLOCKWISE (13A — culling_ccw 통과)      | `MTLWindingCounterClockwise` |
| 상수 버퍼 레이아웃 | DXIL 패킹                       | 기준                    | `-fvk-use-dx-layout`로 일치                            | SPIRV-Cross가 오프셋 유지    |

```text
규칙: 게임 로직·Extraction·셰이더 소스에 백엔드 분기 금지. 차이는 백엔드의 viewport/파이프라인 생성 코드 한 곳에서만.
검증: "좌상단 빨강, 우상단 초록, 좌하단 파랑" 기준 이미지 + 컬링 방향 테스트를 백엔드마다.
```

---

## 13. 디버그 옵션 (GenesyraClient)

| 옵션                       | 효과                                                      |
|----------------------------|-----------------------------------------------------------|
| `--rhi auto\|dx12\|vulkan` | 백엔드 선택 (빌드에 든 것만, 13A. `metal` 은 14C)         |
| `--rhi-debug`              | Debug Layer / Validation Layer / Metal API Validation     |
| `--rhi-gbv`                | D3D12 GPU-Based Validation · Vulkan 동기화 검증 (13A)     |
| `--rhi-warp`               | D3D12 WARP · Vulkan CPU 장치 lavapipe (13A)               |
| `--rhi-fl11`               | D3D12 FL 11_0 어댑터도 허용 (오래된 GPU·Wine 시험, 7A)    |
| `--no-render`              | 렌더러 없이 창만 (7A)                                     |
| `--rhi-capture=N`          | N번째 프레임 프로그램 캡처 (PIX / Xcode)                  |
| `--frames-in-flight 2\|3`  | 7A 구현                                                   |
| `--vsync on\|off`          | 7A 구현. 렌더러가 있으면 페이싱도 VSync (--fps 가 이긴다) |

---

## 14. 필수 테스트 (`sbx_render_tests`)

```text
- 기준 이미지: Clear, Triangle, Texture, Sprite, Batch(1k), 좌표 규약, ImGui 기본 창 — 백엔드별, 허용 오차 비교
- 수명: destroy 직후 핸들 무효, N 프레임 후 실제 해제, 종료 시 잔존 0
- 업로드 링: 경계 넘김, 예산 초과 이월
- 리플렉션 헤더: static_assert 가 깨지면 빌드 실패 (테스트 대신 컴파일이 검사)
CI: Windows WARP, Linux lavapipe, macOS Apple Silicon 러너
```

Phase 13A 구현: `sbx_render_tests --rhi auto|dx12|vulkan` — 모든 케이스가 백엔드 공통이고 기준 이미지 · 허용치도 하나다
(Vulkan 이라고 따로 두지 않는다). CTest `render_tests_lavapipe` (Linux, `--rhi vulkan --warp --debug`, 드라이버 목록을 lavapipe
하나로 — `VK_DRIVER_FILES`): 28 케이스 · Validation 0 (`--gbv` 동기화 검증도 0). 셰이더(내장 SPIR-V)는 dxc 가 있는 빌드만 —
없으면 7A 케이스만. Windows 의 Vulkan 은 MinGW + Wine(winevulkan → lavapipe)으로 확인 (CTest 에는 넣지 않는다 — 드라이버가
기계마다 다르다, MANUAL-QA). 같이 고친 시험: 상수 버퍼를 16 바이트 변수에서 256 바이트 읽던 것(ASan), 대소문자를 가리는
파일 시스템의 에셋 이름. GenesyraTests `render`: 백엔드 이름 · 빌드에 든 백엔드 · 없는 백엔드는 Unsupported (GPU 없이).

Phase 14C (구현 완료 · macOS 검증 대기): CTest `render_tests_metal` (macOS, `--rhi metal --debug --skip-unsupported`) — 같은
케이스 · 기준 이미지 · 허용치. Metal 3 디바이스가 없으면 77 로 끝나 건너뛴다 (CI 실행기가 가상 GPU 일 때). 그리기 케이스는
셰이더(dxc → SPIR-V → MSL)가 있는 빌드만. 아직 한 번도 돌려 보지 않았다 — CI 의 macOS 잡 · MANUAL-QA 14C.

Phase 8C 구현 (`tests/render/test_imgui.cpp`): imgui_basic(내장 비트맵 폰트 창 · 체크 · 버튼 · 진행 막대 · 그래프 — 기준 이미지,
창 밖은 지운 색 그대로) · 폰트 텍스처를 처음에 만들고 같은 UI 면 다시 안 만든다 · 큰 글자에서 아틀라스 갱신 · 화면 밖 창은 Draw 0
· 끝나면 UI 텍스처가 모두 파괴된다. GenesyraTests `client`: 키 · 커서 표, 이벤트 → ImGuiIO · 수정자 · 글자 · 클립보드 · 표시 크기,
창 위 가로채기 · 글자 칸 IME 켜고 끄기, 앱(패널 위 클릭은 월드로 안 간다 · F1), 패널 액션.

Phase 8B 구현 (`tests/render/test_world_passes.cpp` · `test_rhi_basic.cpp`): terrain(타일 텍스처 + 팔레트 — 픽셀마다 기대 색과
비교, 없는 번호 마젠타, 바뀐 청크 하나만 다시 올림, 같은 revision 은 믿음, 다른 월드면 처음부터 — 기준 이미지) · overlay(격자
청크 선 · 월드 경계 · 선택 상자 · 원 · 화살표, 화면 밖 선 버림 — 기준 이미지) · gpu timings(framesInFlight 뒤 패스별 ms, 합 =
전체) · timestamps(RHI: 슬롯을 다시 쓸 때 나온다, 순서, 패스 안 쓰기, 잘못된 칸 · 패스 안 resolve 는 오류). 순수 로직은
GenesyraTests `render`(DebugDrawList 도형 · 선 컬링 · TerrainCache), `client`(지형 capture · 버퍼 공유 · 고르기 · 박스 · 앱 입력).

Phase 8A 구현 (`tests/render/test_sprites.cpp`): sprite(아틀라스 텍스처 방향 · 좌우 뒤집기 · 45° 회전 · 색 곱 — 기준 이미지) ·
camera(worldToScreen 이 예측한 픽셀 · 컬링) · order(레이어 > 제출 순서, 같은 레이어는 depth, 반투명 α 128) · batch_1k(1,000개 ·
층 3개 · Draw 1 — 기준 이미지. 픽셀 경계 정렬 · 무회전 · 완만한 텍스처라 구현과 무관) · assets(Worker 디코드 · 예산 1 바이트로
프레임마다 하나 · 없는 파일 마젠타 · 경로 정규화 · 로드 순서 무관 — v0.6 RT-06-12) · materials(JSON · 오류 · 대체 색). 순수 로직은 GenesyraTests `render`
(Camera2D · 정렬 키 · SpriteBatcher · ShelfPacker · AssetId), 클라이언트 흐름은 `client`(8A DirectSim → 10B NetworkSession · Extraction · 앱 InWorld).

Phase 7B 구현 (`tests/render/test_rhi_draw.cpp`, 셰이더가 내장된 빌드만): triangle(정점 색) · coord_convention(NDC 사분면에
그린 네 색 == 7A 의 upload_quadrants — 비트 단위) · culling_ccw(CCW 앞면 보임, CW 컬링, FrontFace::Clockwise 는 반대) ·
push constant + 상수 버퍼(tint 0.5) · drawIndexed(uint16 사각형) · texture(nearest == 사분면 비트 단위, linear 기준 이미지 —
필터 정밀도가 구현마다 달라 허용 오차 6 단계 · 2%) · 검증 오류 5종(예상 오류로 센다) · 수명(파이프라인 객체 · 디스크립터가
지연 해제 뒤 원래대로). 끝의 누수 검사에 `livePipelines` · `descriptorsUsed` 를 더했다. GenesyraTests `render` 스위트:
RangeAllocator(무작위 참조 모델) · layoutFromReflection · 파이프라인/바인드 그룹 검사 · 생성 셰이더의 리플렉션·바이트코드 머리.
CTest `shader_gen_selftest`(손으로 만든 SPIR-V, 모든 OS). 클라우드에서 그리기는 Wine 11(WineHQ devel)의 vkd3d 가 필요하다 —
Ubuntu 의 Wine 9(vkd3d 1.10)은 DXIL 을 컴파일하지 못한다 (ADR-0019).

Phase 7A 구현 (`tests/render/`): clear(64×48) · 두 색 첨부 · upload_quadrants(버퍼 → 텍스처, 좌상단 원점·행 순서 — 손실 없음) ·
region_copy(오프셋 부분 복사) · 버퍼 왕복 + 업로드 링 감기(12프레임) · 수명(기록 중 파괴 → 지연 해제) · 사용 오류 보고.
끝에 누수 0, Debug Layer 경고 0, 오류 = 예상한 사용 오류 수. CTest `render_tests_warp` (Windows). 클라우드에서는 MinGW +
Wine(vkd3d) + lavapipe 로 같은 실행 파일을 돌린다 (`tools/wine/`, ADR-0018). 순수 로직(핸들 풀·지연 해제·업로드 링·이미지 비교)은
GenesyraTests 의 `render` 스위트 (모든 OS).
