#pragma once

#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/layout.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_set>
#include <vector>

namespace graphics_ui::core {

/// 게임 런타임 데이터 전용(data-only) 권한 화이트리스트.
/// 네이티브 코드·파일시스템·네트워크는 data-only 계약상 항상 거부된다.
struct GameRuntimeCapabilities {
    bool request_native_code{false};
    bool request_filesystem{false};
    bool request_network{false};
    std::vector<std::string> allowed_tags{"Panel", "TextBlock", "ProgressBar", "Button", "Image"};
    std::vector<std::string> allowed_assets;
    std::vector<std::string> allowed_events;

    bool operator==(const GameRuntimeCapabilities&) const = default;
};

/// 사용자 UI 자원 예산 상한.
struct GameUiBudget {
    std::size_t max_nodes{256};
    std::uint64_t max_texture_bytes{16u * 1024u * 1024u};
    std::size_t max_event_queue{64};
    std::size_t max_events_per_frame{16};
    double max_cpu_budget_us{2000.0};

    bool operator==(const GameUiBudget&) const = default;
};

/// Screen-space HUD 9방향 앵커.
enum class HudAnchor : std::uint8_t {
    top_left,
    top_center,
    top_right,
    center_left,
    center,
    center_right,
    bottom_left,
    bottom_center,
    bottom_right,
};

/// 논리 게임패드 입력 키.
enum class GamepadKey : std::uint8_t {
    dpad_up,
    dpad_down,
    dpad_left,
    dpad_right,
    confirm,
    cancel,
};

/// 게임 월드 vs GUI 오버레이 입력 소유권.
enum class GameInputOwner : std::uint8_t {
    game_world,
    gui_overlay,
};

/// Screen-space HUD 개별 위젯 선언.
struct HudWidgetSpec {
    std::string id;
    std::string tag;
    std::string text;
    std::optional<std::string> asset_id;
    std::uint64_t texture_bytes{};
    HudAnchor anchor{HudAnchor::top_left};
    double offset_x{};
    double offset_y{};
    double width{120.0};
    double height{32.0};
    bool focusable{false};
    bool interactive{false};
    double progress_ratio{1.0};

    bool operator==(const HudWidgetSpec&) const = default;
};

/// 마운트할 데이터 전용 HUD 문서.
struct HudDocumentSpec {
    bool requests_native_code{false};
    bool requests_filesystem{false};
    bool requests_network{false};
    std::vector<HudWidgetSpec> widgets;

    bool operator==(const HudDocumentSpec&) const = default;
};

/// HUD 뷰포트 해상도·종횡비 기준·Safe Area 사양.
struct HudViewportSpec {
    double width{1280.0};
    double height{720.0};
    double reference_width{1280.0};
    double reference_height{720.0};
    double safe_left{24.0};
    double safe_top{20.0};
    double safe_right{24.0};
    double safe_bottom{20.0};

    bool operator==(const HudViewportSpec&) const = default;
};

/// 해상도·종횡비·Safe Area가 반영된 HUD 위젯 배치 결과.
struct ResolvedHudWidget {
    std::string id;
    std::string tag;
    std::string text;
    LayoutRect bounds;
    bool focusable{false};
    bool interactive{false};
    bool focused{false};
    double progress_ratio{1.0};

    bool operator==(const ResolvedHudWidget&) const = default;
};

/// 호스트-UI 간 화이트리스트 이벤트 항목.
struct GameHostEvent {
    std::string name;
    std::string payload;

    bool operator==(const GameHostEvent&) const = default;
};

/// 3D 월드 공간 UI 앵커 사양.
struct WorldUiAnchorSpec {
    std::string id;
    std::string label;
    double world_x{};
    double world_y{};
    double world_z{};
    double width{140.0};
    double height{28.0};
    bool depth_test{true};
    bool interactive{true};

    bool operator==(const WorldUiAnchorSpec&) const = default;
};

/// 3D 월드 -> 클립 공간 투영 행렬(row-major 4x4, 깊이 범위 [0, 1]).
struct WorldCameraMatrix {
    std::array<double, 16> view_proj{
        1.0, 0.0, 0.0, 0.0,
        0.0, 1.0, 0.0, 0.0,
        0.0, 0.0, 1.0, 0.0,
        0.0, 0.0, 0.0, 1.0,
    };
    double viewport_width{1280.0};
    double viewport_height{720.0};

    bool operator==(const WorldCameraMatrix&) const = default;
};

/// 화면 공간으로 투영·오클루전 판정된 World-space UI 항목.
struct ResolvedWorldUiItem {
    std::string id;
    std::string label;
    LayoutRect screen_bounds;
    double ndc_depth{};
    bool visible{false};
    bool occluded{false};
    bool interactive{false};

    bool operator==(const ResolvedWorldUiItem&) const = default;
};

/// OS·GPU·IDE 비의존 게임 런타임 UI 호스트 모델.
/// Data-only 권한 검증, 예산 상한 및 원자적 롤백, 다중 해상도 HUD/Safe Area 배치, 게임패드 포커스 소유권을 제공한다.
class GameRuntimeHost {
public:
    [[nodiscard]] static Result<std::unique_ptr<GameRuntimeHost>> create(
        GameRuntimeCapabilities capabilities = {},
        GameUiBudget budget = {});

    GameRuntimeHost(const GameRuntimeHost&) = delete;
    GameRuntimeHost& operator=(const GameRuntimeHost&) = delete;
    ~GameRuntimeHost() = default;

    /// 데이터 전용 HUD 문서를 마운트한다(권한·예산 초과 시 기존 마운트 상태를 변경하지 않고 거부).
    [[nodiscard]] Result<std::uint64_t> mountDocument(HudDocumentSpec doc);

    /// 지정 해상도·Safe Area 기준으로 HUD 위젯들을 배치한다.
    [[nodiscard]] Result<std::vector<ResolvedHudWidget>> resolveLayout(const HudViewportSpec& viewport) const;

    /// 포인터 좌표의 인터랙티브 HUD 위젯을 히트 테스트한다(빈 공간은 nullopt -> 게임 월드 소유권 유지).
    [[nodiscard]] std::optional<std::string> hitTestInteractive(
        const std::vector<ResolvedHudWidget>& layout,
        double x,
        double y) const noexcept;

    /// 화이트리스트 호스트 이벤트를 큐에 적재한다(미허용 이벤트/큐 초과 시 기존 큐 보존).
    [[nodiscard]] Result<void> enqueueEvent(std::string_view event_name, std::string_view payload);

    /// 프레임당 예산(max_events_per_frame) 한도 내에서 이벤트를 소비한다.
    [[nodiscard]] Result<std::vector<GameHostEvent>> pumpFrameEvents();

    /// 입력 소유권을 전환한다(gui_overlay 진입 시 첫 focusable 위젯 자동 포커스).
    [[nodiscard]] Result<void> setInputOwner(GameInputOwner owner);

    /// 논리 게임패드 키를 처리한다(cancel은 gui_overlay -> game_world로 즉시 반환).
    [[nodiscard]] Result<std::optional<std::string>> handleGamepadKey(GamepadKey key);

    /// 3D 월드 앵커들을 화면 좌표로 투영하고 선택적 씬 깊이 샘플러로 오클루전을 판정한다.
    using SceneDepthSampler = std::function<std::optional<double>(double screen_x, double screen_y)>;
    [[nodiscard]] Result<std::vector<ResolvedWorldUiItem>> projectWorldUi(
        std::span<const WorldUiAnchorSpec> anchors,
        const WorldCameraMatrix& camera,
        const SceneDepthSampler& depth_sampler = {}) const;

    /// 가시·비오클루전 World-space UI 중 가장 가까운(깊이가 작은) 항목을 피킹한다.
    [[nodiscard]] std::optional<std::string> hitTestWorldUi(
        const std::vector<ResolvedWorldUiItem>& items,
        double screen_x,
        double screen_y) const noexcept;

    [[nodiscard]] std::uint64_t mountRevision() const noexcept { return mount_revision_; }
    [[nodiscard]] std::uint64_t usedTextureBytes() const noexcept { return used_texture_bytes_; }
    [[nodiscard]] std::size_t nodeCount() const noexcept { return mounted_widgets_.size(); }
    [[nodiscard]] GameInputOwner inputOwner() const noexcept { return input_owner_; }
    [[nodiscard]] const std::optional<std::string>& focusedWidgetId() const noexcept { return focused_id_; }
    [[nodiscard]] const GameUiBudget& budget() const noexcept { return budget_; }
    [[nodiscard]] std::size_t pendingEventCount() const noexcept { return event_queue_.size(); }

private:
    GameRuntimeHost(
        std::thread::id owner,
        GameRuntimeCapabilities capabilities,
        GameUiBudget budget) noexcept;

    [[nodiscard]] Result<void> checkOwner() const noexcept;

    std::thread::id owner_thread_;
    GameRuntimeCapabilities capabilities_;
    GameUiBudget budget_;
    std::unordered_set<std::string> allowed_tags_;
    std::unordered_set<std::string> allowed_assets_;
    std::unordered_set<std::string> allowed_events_;
    std::uint64_t mount_revision_{0};
    std::uint64_t used_texture_bytes_{0};
    std::vector<HudWidgetSpec> mounted_widgets_;
    std::vector<GameHostEvent> event_queue_;
    GameInputOwner input_owner_{GameInputOwner::game_world};
    std::optional<std::string> focused_id_;
};

} // namespace graphics_ui::core
