#pragma once

#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/render.hpp>
#include <graphics-ui/core/state_store.hpp>
#include <graphics-ui/core/theme_engine.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace graphics_ui::core {

// GXML 데이터 바인딩 방향 모드다.
enum class BindingMode : std::uint8_t {
    one_way = 0,
    two_way = 1,
    one_time = 2,
    one_way_to_source = 3,
};

// GCSS 확장 의사 클래스 상태(10종)다.
enum class GcssPseudoState : std::uint8_t {
    none = 0,
    hover = 1,
    active = 2,
    focus = 3,
    disabled = 4,
    checked = 5,
    selected = 6,
    first_child = 7,
    last_child = 8,
    focus_visible = 9,
    error = 10,
    root = 11,
};

// GCSS @media 조건이다.
struct GcssMediaCondition {
    std::optional<double> min_width;
    std::optional<double> max_width;
    std::optional<bool> prefers_dark;
    std::optional<ThemeDensity> density;
    bool operator==(const GcssMediaCondition&) const = default;
};

// 런타임 미디어 쿼리 평가 환경이다.
struct GcssMediaEnvironment {
    double viewport_width{1280.0};
    double viewport_height{720.0};
    bool is_dark_theme{true};
    ThemeDensity density{ThemeDensity::comfortable};
    double dpi_scale{1.0};
    bool operator==(const GcssMediaEnvironment&) const = default;
};

// GCSS 속성 선택자 연산자다.
enum class GcssAttrOp : std::uint8_t {
    exists = 0,
    equals = 1,
    prefix = 2,
    suffix = 3,
    contains = 4,
};

// GCSS 속성 선택자([attr], [attr="v"], ^=, $=, *=)다.
struct GcssAttributeSelector {
    std::string name;
    GcssAttrOp op{GcssAttrOp::exists};
    std::string value;
    bool operator==(const GcssAttributeSelector&) const = default;
};

// GCSS 선택자 결합자다.
enum class GcssCombinator : std::uint8_t {
    none = 0,
    descendant = 1,
    child = 2,
    adjacent_sibling = 3,
    general_sibling = 4,
};

// GCSS 복합 선택자 단위(Type/ID/Multi-Class/Attribute/Multi-Pseudo/Template Part)다.
struct GcssCompoundSelector {
    std::string tag;
    std::string id;
    std::vector<std::string> classes;
    std::vector<GcssAttributeSelector> attributes;
    std::vector<GcssPseudoState> pseudos;
    std::string template_part;
    bool operator==(const GcssCompoundSelector&) const = default;
};

// GCSS 선택자 체인 단계다.
struct GcssSelectorStep {
    GcssCompoundSelector compound;
    GcssCombinator combinator_from_prev{GcssCombinator::none};
    bool operator==(const GcssSelectorStep&) const = default;
};

// 계층·형제 결합자 매칭용 노드 스냅샷이다.
struct GcssMatchNode {
    std::string tag;
    std::string id;
    std::vector<std::string> classes;
    std::unordered_map<std::string, std::string> attributes;
    std::vector<GcssPseudoState> pseudos;
    std::string template_part;
};

// 계층·형제 결합자 매칭 컨텍스트다.
struct GcssMatchContext {
    GcssMatchNode target;
    // 직계 부모부터 루트 순서의 조상 목록이다.
    std::vector<GcssMatchNode> ancestors;
    // 바로 이전 형제부터 첫 번째 형제 순서의 이전 형제 목록이다.
    std::vector<GcssMatchNode> previous_siblings;
};

// GCSS 선택자 명시도 (inline, id, class/pseudo, type) 튜플이다.
struct GcssSpecificity {
    std::uint16_t inline_weight{0};
    std::uint16_t id_weight{0};
    std::uint16_t class_weight{0};
    std::uint16_t type_weight{0};

    auto operator<=>(const GcssSpecificity&) const = default;
};

// GXML 양방향 바인딩용 값 변환기(ValueConverter)다.
struct GxmlValueConverter {
    std::string id;
    std::function<Result<StateValue>(const StateValue&)> to_ui;
    std::function<Result<StateValue>(const StateValue&)> from_ui;
};

// GXML 입력 검증 규칙(ValidationRule)이다.
struct GxmlValidationRule {
    std::string id;
    std::function<Result<void>(const StateValue&)> validate;
    std::string message;
};

// GXML 바인딩 정의다.
struct GxmlBindingSpec {
    std::string node_id;
    std::string field_name;
    BindingMode mode{BindingMode::one_way};
    std::string converter_id;
    std::string validator_id;
};

// GXML 조건부(g:if)·반복(g:for)·동적 테마 리소스(theme:*) 계층 템플릿 요소다.
struct GxmlTemplateNode {
    std::string id;
    std::string tag;
    std::string class_name;
    std::string condition_expr;
    std::string repeat_source;
    std::string theme_resource_ref;
    std::string text_template;
    std::optional<std::uint32_t> parent_index;
    std::string namespace_prefix;
    std::unordered_map<std::string, std::string> attributes;
    bool is_content_property{false};
    bool operator==(const GxmlTemplateNode&) const = default;
};

// 런타임 평가 완료된 GXML 계층 요소 인스턴스다.
struct GxmlEvaluatedNode {
    std::string id;
    std::string tag;
    std::string class_name;
    std::string resolved_text;
    std::optional<RenderColor> resolved_theme_color;
    std::string parent_id;
    std::unordered_map<std::string, std::string> attributes;
    bool operator==(const GxmlEvaluatedNode&) const = default;
};

// GCSS Keyframe 단계 값이다.
struct GcssKeyframeStep {
    double offset{0.0};
    double opacity{1.0};
    double translate_x{0.0};
    double translate_y{0.0};
    double scale{1.0};
    bool operator==(const GcssKeyframeStep&) const = default;
};

// GCSS @keyframes 애니메이션 정의다.
struct GcssKeyframes {
    std::string name;
    std::vector<GcssKeyframeStep> steps;
    bool operator==(const GcssKeyframes&) const = default;
};

// GCSS 확장 속성(레이아웃·타이포·시각·GPU Material·Transition) 묶음이다.
struct GcssExtendedProperties {
    // 레이아웃.
    std::optional<double> width;
    std::optional<double> height;
    std::optional<double> min_width;
    std::optional<double> max_width;
    std::optional<double> min_height;
    std::optional<double> max_height;
    std::optional<double> margin;
    std::optional<double> padding;
    std::optional<double> gap;
    std::optional<double> flex_grow;
    // 타이포그래피.
    std::optional<std::string> font_family;
    std::optional<double> font_size;
    std::optional<std::uint16_t> font_weight;
    // 시각(Border/Radius/Gradient/Shadow/Elevation/Transform).
    std::optional<RenderColor> border_color;
    std::optional<double> border_width;
    std::optional<double> border_radius;
    std::optional<RenderColor> gradient_start;
    std::optional<RenderColor> gradient_end;
    std::optional<RenderColor> shadow_color;
    std::optional<double> shadow_radius;
    std::optional<double> elevation;
    std::optional<double> translate_x;
    std::optional<double> translate_y;
    std::optional<double> scale;
    // GPU Material 파라미터.
    std::optional<double> blur_radius;
    std::optional<double> tint_opacity;
    // Transition.
    std::optional<std::string> transition_property;
    std::optional<double> transition_duration_ms;
    bool operator==(const GcssExtendedProperties&) const = default;
};

// GCSS 확장 규칙(Combinator, Attribute, 10종 Pseudo, Template Part, Specificity, Material Reference 포함)이다.
struct GcssAdvancedRule {
    std::string tag;
    std::string id;
    std::string class_name;
    GcssPseudoState pseudo{GcssPseudoState::none};
    GcssSpecificity specificity{};
    std::uint32_t source_order{0};
    std::optional<RenderColor> color;
    std::optional<RenderColor> background;
    std::optional<double> opacity;
    std::optional<MaterialKind> material_ref;
    std::string animation_name;
    std::vector<GcssSelectorStep> selector_chain;
    GcssExtendedProperties extended;
    std::unordered_map<std::string, std::string> custom_properties;
    std::string color_expr;
    std::string background_expr;
    std::optional<GcssMediaCondition> media;
    bool operator==(const GcssAdvancedRule&) const = default;
};

// GCSS 규칙 적용 결과 스타일이다.
struct GcssResolvedStyle {
    RenderColor color{255, 255, 255, 255};
    RenderColor background{0, 0, 0, 0};
    double opacity{1.0};
    MaterialKind material{MaterialKind::solid};
    std::string animation_name;
    bool has_explicit_visual{false};
    GcssExtendedProperties extended;
    std::unordered_map<std::string, std::string> scoped_variables;
    bool operator==(const GcssResolvedStyle&) const = default;
};

// 사전 컴파일(AOT) 및 런타임 공용 GXML/GCSS 패키지다.
struct CompiledGxmlPackage {
    std::uint32_t version{1};
    std::vector<GxmlTemplateNode> nodes;
    std::vector<GcssAdvancedRule> rules;
    std::vector<GcssKeyframes> keyframes;
    std::unordered_map<std::string, std::string> namespaces;
    std::vector<std::string> imports;
    std::unordered_map<std::string, std::vector<GxmlTemplateNode>> user_controls;
    bool operator==(const CompiledGxmlPackage&) const = default;
};

// GXML Two-Way Binding, ValueConverter, Validation 엔진이다.
class GxmlBindingEngine {
public:
    [[nodiscard]] Result<void> registerConverter(GxmlValueConverter converter);
    [[nodiscard]] Result<void> registerValidator(GxmlValidationRule rule);
    [[nodiscard]] Result<void> bind(GxmlBindingSpec spec);

    [[nodiscard]] Result<StateValue> pullToUi(std::string_view node_id, const StateValue& model_value) const;
    [[nodiscard]] Result<StateValue> pushFromUi(std::string_view node_id, const StateValue& ui_value);
    [[nodiscard]] std::string lastValidationError(std::string_view node_id) const;

private:
    std::unordered_map<std::string, GxmlValueConverter> converters_;
    std::unordered_map<std::string, GxmlValidationRule> validators_;
    std::unordered_map<std::string, GxmlBindingSpec> bindings_;
    std::unordered_map<std::string, StateValue> last_valid_;
    std::unordered_map<std::string, std::string> last_errors_;
};

// GXML/GCSS 확장 텍스트를 파싱해 CompiledGxmlPackage를 생성한다.
[[nodiscard]] Result<CompiledGxmlPackage> parseGxmlGcssRuntime(std::string_view gxml_text, std::string_view gcss_text);

// GXML/GCSS 텍스트를 바이너리 AOT 포맷(GUIA v1 + FNV-1a 체크섬)으로 사전 컴파일한다.
[[nodiscard]] Result<std::vector<std::byte>> compileGxmlGcssToAot(std::string_view gxml_text, std::string_view gcss_text);

// 바이너리 AOT 데이터에서 텍스트 파싱 없이 CompiledGxmlPackage를 즉시 복원한다.
[[nodiscard]] Result<CompiledGxmlPackage> loadGxmlGcssFromAot(std::span<const std::byte> aot_bytes);

// 조건부(g:if)·반복(g:for)·동적 테마 리소스(theme:*)를 런타임 상태와 테마로 평가한다.
[[nodiscard]] Result<std::vector<GxmlEvaluatedNode>> evaluateGxmlTemplates(
    const CompiledGxmlPackage& pkg,
    const std::unordered_map<std::string, bool>& bool_flags,
    const std::unordered_map<std::string, std::vector<std::string>>& repeat_lists,
    const ThemeProfile& theme);

// Specificity 및 Pseudo-Class 규칙으로 노드의 최종 스타일을 계산한다.
[[nodiscard]] GcssResolvedStyle resolveGcssStyle(
    const CompiledGxmlPackage& pkg,
    std::string_view tag,
    std::string_view id,
    std::string_view class_name,
    GcssPseudoState pseudo,
    const ThemeProfile& theme);

// 조상·형제 결합자, 속성 선택자, 다중 클래스/의사클래스, Template Part를 포함한 전체 GCSS 선택자로 스타일을 계산한다.
[[nodiscard]] GcssResolvedStyle resolveGcssStyleInContext(
    const CompiledGxmlPackage& pkg,
    const GcssMatchContext& ctx,
    const ThemeProfile& theme);

// 해석된 GCSS 확장 레이아웃 속성을 LayoutStyle에 적용한다.
void applyGcssStyleToLayout(const GcssResolvedStyle& style, LayoutStyle& layout) noexcept;

// var(--name, fallback) 및 theme(...) 토큰 참조를 순환 검출과 함께 해석한다.
[[nodiscard]] Result<std::string> resolveGcssVariableExpr(
    std::string_view expr,
    const std::unordered_map<std::string, std::string>& variables,
    const ThemeProfile& theme);

// Cascade/Specificity/상속/var()/Media Query/부분 재계산 캐시를 제공하는 통합 스타일 엔진이다.
class GcssStyleEngine {
public:
    void setPackage(CompiledGxmlPackage pkg);
    void setTheme(ThemeProfile theme);
    void setMediaEnvironment(GcssMediaEnvironment env);
    void setVariableOverride(std::string name, std::string value);

    // 노드 스타일을 상속·변수·미디어 쿼리·캐시와 함께 해석한다.
    [[nodiscard]] Result<GcssResolvedStyle> resolveNode(
        std::string_view node_id,
        const GcssMatchContext& ctx,
        const GcssResolvedStyle* parent_style = nullptr);

    // 특정 변수 변경 시 영향 받는 노드 캐시만 부분 무효화한다.
    std::size_t invalidateVariable(std::string_view var_name);
    void invalidateNode(std::string_view node_id);
    void invalidateAll();

    [[nodiscard]] std::uint64_t recomputeCount() const noexcept { return recompute_count_; }
    [[nodiscard]] std::size_t cachedNodeCount() const noexcept { return cache_.size(); }

private:
    CompiledGxmlPackage pkg_;
    ThemeProfile theme_{};
    GcssMediaEnvironment media_env_{};
    std::unordered_map<std::string, std::string> root_vars_;
    std::unordered_map<std::string, std::string> var_overrides_;
    std::unordered_map<std::string, GcssResolvedStyle> cache_;
    std::unordered_map<std::string, std::vector<std::string>> node_var_deps_;
    std::uint64_t recompute_count_{0};
};

// @keyframes 애니메이션의 [0, 1] 진행 시점 보간 상태를 계산한다.
[[nodiscard]] Result<GcssKeyframeStep> sampleGcssKeyframes(
    const CompiledGxmlPackage& pkg,
    std::string_view animation_name,
    double progress);

// 버전형 트랜잭션 Hot Reload 컨트롤러(실패 시 직전 정상 패키지 보존)다.
class GxmlHotReloadController {
public:
    [[nodiscard]] Result<void> applySource(std::uint64_t version, std::string_view gxml_text, std::string_view gcss_text);
    [[nodiscard]] Result<void> applyAot(std::uint64_t version, std::span<const std::byte> aot_bytes);
    [[nodiscard]] std::uint64_t currentVersion() const noexcept { return version_; }
    [[nodiscard]] const CompiledGxmlPackage& activePackage() const noexcept { return active_; }

private:
    std::uint64_t version_{0};
    CompiledGxmlPackage active_{};
};

} // namespace graphics_ui::core
