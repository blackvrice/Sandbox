#pragma once

#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/render.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

namespace graphics_ui::core {

/// 리소스 값의 논리적 종류를 나타낸다.
enum class ResourceKind : std::uint8_t {
    text,
    color,
    font,
    length,
    alias,
};

/// 글꼴 리소스 사양(플랫폼 비의존 논리 표현).
struct FontResource {
    std::string family;
    double size{14.0};
    std::uint16_t weight{400};
    bool italic{false};

    bool operator==(const FontResource&) const = default;
};

/// 다른 리소스 키를 참조하는 별칭 값.
struct ResourceAlias {
    std::string target_key;

    bool operator==(const ResourceAlias&) const = default;
};

/// 리소스 딕셔너리에 저장할 수 있는 값 변형체.
using ResourceValue = std::variant<std::string, RenderColor, FontResource, double, ResourceAlias>;

/// 리소스 값의 종류를 반환한다.
[[nodiscard]] constexpr ResourceKind resourceKindOf(const ResourceValue& value) noexcept {
    switch (value.index()) {
        case 0: return ResourceKind::text;
        case 1: return ResourceKind::color;
        case 2: return ResourceKind::font;
        case 3: return ResourceKind::length;
        default: return ResourceKind::alias;
    }
}

/// 키-값 쌍으로 표현되는 리소스 항목.
struct ResourceEntry {
    std::string key;
    ResourceValue value;

    bool operator==(const ResourceEntry&) const = default;
};

/// 세대(generation) 검증을 포함하는 스코프 핸들.
struct ResourceScopeHandle {
    std::uint64_t id{};
    std::uint32_t generation{};

    [[nodiscard]] constexpr bool valid() const noexcept { return id != 0; }
    bool operator==(const ResourceScopeHandle&) const = default;
};

/// 명명된 테마 정의(루트/테마 계층에 원자적으로 적용할 오버라이드 집합).
struct ThemeSpec {
    std::string name;
    std::vector<ResourceEntry> overrides;

    bool operator==(const ThemeSpec&) const = default;
};

/// 계층적 스코프·타입 제약·별칭 순환 검출·원자적 테마 전환/롤백을 제공하는 리소스 딕셔너리.
class ResourceDictionary {
public:
    static constexpr std::size_t max_scopes = 4096;
    static constexpr std::size_t max_scope_depth = 64;
    static constexpr std::size_t max_alias_depth = 64;
    static constexpr std::size_t max_themes = 256;

    [[nodiscard]] static Result<std::unique_ptr<ResourceDictionary>> create();

    ResourceDictionary(const ResourceDictionary&) = delete;
    ResourceDictionary& operator=(const ResourceDictionary&) = delete;
    ~ResourceDictionary() = default;

    /// 루트 스코프 핸들을 반환한다.
    [[nodiscard]] ResourceScopeHandle rootScope() const noexcept { return root_scope_; }

    /// 현재 커밋 세대 번호를 반환한다. 실패한 변경/테마 전환에서는 증가하지 않는다.
    [[nodiscard]] std::uint64_t generation() const noexcept { return generation_; }

    /// 현재 활성화된 테마 이름을 반환한다. 적용된 테마가 없으면 비어 있다.
    [[nodiscard]] const std::optional<std::string>& activeTheme() const noexcept { return active_theme_; }

    /// 지정된 부모 아래에 새 자식 스코프를 생성한다.
    [[nodiscard]] Result<ResourceScopeHandle> createScope(ResourceScopeHandle parent);

    /// 스코프와 그 하위 스코프를 제거한다. 루트 스코프는 제거할 수 없다.
    [[nodiscard]] Result<void> removeScope(ResourceScopeHandle scope);

    /// 특정 키에 기대되는 리소스 타입 제약을 등록한다(alias 자체는 제약 대상 불가).
    [[nodiscard]] Result<void> setKeyTypeConstraint(std::string_view key, ResourceKind expected_kind);

    /// 스코프에 리소스 값을 설정한다. 순환 별칭이나 타입 제약 위반 시 이전 상태를 보존하고 실패한다.
    [[nodiscard]] Result<void> setResource(ResourceScopeHandle scope, std::string_view key, ResourceValue value);

    /// 스코프에서 리소스 오버라이드를 제거한다.
    [[nodiscard]] Result<void> removeResource(ResourceScopeHandle scope, std::string_view key);

    /// 스코프 계층과 별칭을 따라 최종 리소스 값을 해석한다.
    [[nodiscard]] Result<ResourceValue> resolve(ResourceScopeHandle scope, std::string_view key) const;
    [[nodiscard]] Result<std::string> resolveText(ResourceScopeHandle scope, std::string_view key) const;
    [[nodiscard]] Result<RenderColor> resolveColor(ResourceScopeHandle scope, std::string_view key) const;
    [[nodiscard]] Result<FontResource> resolveFont(ResourceScopeHandle scope, std::string_view key) const;
    [[nodiscard]] Result<double> resolveLength(ResourceScopeHandle scope, std::string_view key) const;

    /// 명명된 테마를 등록하거나 교체한다.
    [[nodiscard]] Result<void> registerTheme(ThemeSpec spec);

    /// 등록된 테마를 원자적으로 적용한다. 검증 실패 시 활성 테마·리소스·세대가 그대로 유지된다.
    [[nodiscard]] Result<void> applyTheme(std::string_view name);

    /// 직전 테마 상태로 롤백한다. 이전 테마 스냅샷이 없으면 invalid_argument를 반환한다.
    [[nodiscard]] Result<void> rollbackTheme();

private:
    struct ScopeSlot {
        std::uint64_t id{};
        std::uint32_t generation{};
        std::uint64_t parent_id{};
        std::size_t depth{};
        bool alive{false};
        std::unordered_map<std::string, ResourceValue> entries;
    };

    struct ThemeSnapshot {
        std::optional<std::string> theme_name;
        std::unordered_map<std::string, ResourceValue> theme_entries;
    };

    explicit ResourceDictionary(std::thread::id owner) noexcept;

    [[nodiscard]] Result<void> checkOwner() const noexcept;
    [[nodiscard]] Result<const ScopeSlot*> findScope(ResourceScopeHandle handle) const noexcept;
    [[nodiscard]] Result<ScopeSlot*> findScopeMutable(ResourceScopeHandle handle) noexcept;
    [[nodiscard]] Result<ResourceValue> resolveWithOverrides(
        const ScopeSlot& start_scope,
        std::string_view key,
        const std::unordered_map<std::string, ResourceValue>& theme_layer,
        std::optional<std::pair<std::uint64_t, std::pair<std::string_view, const ResourceValue*>>> staged_entry) const;
    [[nodiscard]] Result<void> validateValueBasic(const ResourceValue& value) const noexcept;
    [[nodiscard]] Result<void> validateTypeConstraint(std::string_view key, const ResourceValue& resolved_value) const noexcept;

    std::thread::id owner_thread_;
    ResourceScopeHandle root_scope_{1, 1};
    std::uint64_t next_scope_id_{2};
    std::uint64_t generation_{0};
    std::unordered_map<std::uint64_t, ScopeSlot> scopes_;
    std::unordered_map<std::string, ResourceKind> type_constraints_;
    std::unordered_map<std::string, ThemeSpec> themes_;
    std::unordered_map<std::string, ResourceValue> active_theme_entries_;
    std::optional<std::string> active_theme_;
    std::optional<ThemeSnapshot> previous_theme_snapshot_;
};

/// 커스텀 컴포넌트·컨트롤 템플릿 정의.
struct ControlTemplate {
    std::string id;
    std::string target_kind;
    std::string root_element;
    std::vector<std::string> dependencies;
    std::vector<std::pair<std::string, std::string>> defaults;

    bool operator==(const ControlTemplate&) const = default;
};

/// 계층적 스코프 오버라이드와 의존성 순환 검출을 지원하는 템플릿 레지스트리.
class TemplateRegistry {
public:
    static constexpr std::size_t max_scopes = 4096;
    static constexpr std::size_t max_scope_depth = 64;
    static constexpr std::size_t max_dependency_depth = 64;

    [[nodiscard]] static Result<std::unique_ptr<TemplateRegistry>> create();

    TemplateRegistry(const TemplateRegistry&) = delete;
    TemplateRegistry& operator=(const TemplateRegistry&) = delete;
    ~TemplateRegistry() = default;

    [[nodiscard]] ResourceScopeHandle rootScope() const noexcept { return root_scope_; }
    [[nodiscard]] std::uint64_t generation() const noexcept { return generation_; }

    [[nodiscard]] Result<ResourceScopeHandle> createScope(ResourceScopeHandle parent);
    [[nodiscard]] Result<void> removeScope(ResourceScopeHandle scope);

    /// 스코프에 템플릿을 등록한다. 순환 의존성이 발생하면 이전 상태와 세대를 보존하고 dependency_cycle을 반환한다.
    [[nodiscard]] Result<void> registerTemplate(ResourceScopeHandle scope, ControlTemplate spec);

    /// 스코프에서 템플릿 오버라이드를 제거한다.
    [[nodiscard]] Result<void> removeTemplate(ResourceScopeHandle scope, std::string_view id);

    /// 스코프 계층을 따라 템플릿을 조회한다(자식 오버라이드 우선).
    [[nodiscard]] Result<ControlTemplate> resolveTemplate(ResourceScopeHandle scope, std::string_view id) const;

    /// 지정된 스코프에서 모든 의존성 대상이 해석 가능한지 검증한다.
    [[nodiscard]] Result<void> validateDependencies(ResourceScopeHandle scope, std::string_view id) const;

private:
    struct ScopeSlot {
        std::uint64_t id{};
        std::uint32_t generation{};
        std::uint64_t parent_id{};
        std::size_t depth{};
        bool alive{false};
        std::unordered_map<std::string, ControlTemplate> templates;
    };

    explicit TemplateRegistry(std::thread::id owner) noexcept;

    [[nodiscard]] Result<void> checkOwner() const noexcept;
    [[nodiscard]] Result<const ScopeSlot*> findScope(ResourceScopeHandle handle) const noexcept;
    [[nodiscard]] Result<ScopeSlot*> findScopeMutable(ResourceScopeHandle handle) noexcept;
    [[nodiscard]] const ControlTemplate* lookupTemplate(
        const ScopeSlot& start_scope,
        std::string_view id,
        std::uint64_t staged_scope_id,
        const ControlTemplate* staged_template) const noexcept;
    [[nodiscard]] Result<void> detectCycle(
        const ScopeSlot& start_scope,
        std::string_view root_id,
        std::uint64_t staged_scope_id,
        const ControlTemplate* staged_template) const;

    std::thread::id owner_thread_;
    ResourceScopeHandle root_scope_{1, 1};
    std::uint64_t next_scope_id_{2};
    std::uint64_t generation_{0};
    std::unordered_map<std::uint64_t, ScopeSlot> scopes_;
};

} // namespace graphics_ui::core
