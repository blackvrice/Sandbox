#pragma once

#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/gxml_advanced.hpp>
#include <graphics-ui/core/state_store.hpp>
#include <graphics-ui/core/ui_control_runtime.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace graphics_ui::core {

// Observable Property 변경 통지 콜백이다.
using FieldObserver = std::function<void(std::string_view field_name, const StateValue& new_value)>;

// 계층 DataContext 상속·변경 감지·재진입/순환 방지·토큰 기반 구독 해제를 지원하는 Observable 컨텍스트다.
class ObservableDataContext {
public:
    ObservableDataContext() = default;

    void setParent(std::shared_ptr<ObservableDataContext> parent);
    [[nodiscard]] std::shared_ptr<ObservableDataContext> parent() const noexcept { return parent_; }

    // 필드를 갱신하고 값이 바뀐 경우에만 구독자에게 통지한다(재진입·순환 시 안전 차단).
    [[nodiscard]] bool setField(std::string_view name, StateValue value);
    [[nodiscard]] std::optional<StateValue> getField(std::string_view name) const;
    [[nodiscard]] bool hasOwnField(std::string_view name) const;

    [[nodiscard]] std::uint64_t subscribe(std::string field_name, FieldObserver observer);
    bool unsubscribe(std::uint64_t token);
    [[nodiscard]] std::size_t subscriberCount() const noexcept { return subscribers_.size(); }
    [[nodiscard]] std::uint64_t notificationCount() const noexcept { return notify_count_; }

private:
    struct SubEntry {
        std::uint64_t token{0};
        std::string field_name;
        FieldObserver observer;
    };

    void notifyLocal(std::string_view name, const StateValue& value);

    std::shared_ptr<ObservableDataContext> parent_;
    std::unordered_map<std::string, StateValue> fields_;
    std::vector<SubEntry> subscribers_;
    std::unordered_set<std::string> in_flight_;
    std::uint64_t next_token_{1};
    std::uint64_t notify_count_{0};
};

// ObservableCollection 변경 종류다.
enum class CollectionChangeKind : std::uint8_t {
    added = 0,
    removed = 1,
    replaced = 2,
    reset = 3,
};

struct CollectionChangeEvent {
    CollectionChangeKind kind{CollectionChangeKind::reset};
    std::size_t index{0};
    StateValue item{};
};

using CollectionObserver = std::function<void(const CollectionChangeEvent&)>;

// 동적 리스트 UI 바인딩용 Observable 컬렉션이다.
class ObservableCollection {
public:
    void pushBack(StateValue item);
    [[nodiscard]] Result<void> insertAt(std::size_t index, StateValue item);
    [[nodiscard]] Result<void> eraseAt(std::size_t index);
    [[nodiscard]] Result<void> replaceAt(std::size_t index, StateValue item);
    void clear();

    [[nodiscard]] std::size_t size() const noexcept { return items_.size(); }
    [[nodiscard]] const std::vector<StateValue>& items() const noexcept { return items_; }

    [[nodiscard]] std::uint64_t subscribe(CollectionObserver observer);
    bool unsubscribe(std::uint64_t token);

private:
    void emit(const CollectionChangeEvent& ev);

    std::vector<StateValue> items_;
    std::vector<std::pair<std::uint64_t, CollectionObserver>> observers_;
    std::uint64_t next_token_{1};
};

// Command Binding 정의다.
struct UiCommandSpec {
    std::string name;
    std::function<void()> execute;
    std::function<bool()> can_execute;
};

// Command Binding 레지스트리다.
class UiCommandBindingRegistry {
public:
    [[nodiscard]] Result<void> registerCommand(UiCommandSpec spec);
    [[nodiscard]] bool canExecute(std::string_view name) const;
    [[nodiscard]] Result<void> execute(std::string_view name) const;
    [[nodiscard]] std::size_t commandCount() const noexcept { return commands_.size(); }

private:
    std::unordered_map<std::string, UiCommandSpec> commands_;
};

// 바인딩 구성 명세다.
struct UiPropertyBindingSpec {
    std::string element_id;
    std::string property_name;
    std::string field_name;
    BindingMode mode{BindingMode::one_way};
    std::string converter_id;
    std::string validator_id;
    bool rollback_ui_on_validation_error{true};
};

// UiControlHost, ObservableDataContext, ValueConverter, ValidationRule, CommandRegistry 통합 바인딩 호스트다.
class DataBindingHost {
public:
    explicit DataBindingHost(UiControlHost& ui_host);
    ~DataBindingHost() noexcept;

    DataBindingHost(const DataBindingHost&) = delete;
    DataBindingHost& operator=(const DataBindingHost&) = delete;

    // 요소별 DataContext 설정(미설정 시 부모 계층 또는 기본 컨텍스트 상속).
    void setRootDataContext(std::shared_ptr<ObservableDataContext> ctx);
    void setElementDataContext(std::string_view element_id, std::shared_ptr<ObservableDataContext> ctx);
    [[nodiscard]] std::shared_ptr<ObservableDataContext> resolveDataContext(std::string_view element_id) const;

    // Converter / Validator / Command 등록.
    [[nodiscard]] Result<void> registerConverter(GxmlValueConverter converter);
    [[nodiscard]] Result<void> registerValidator(GxmlValidationRule rule);
    [[nodiscard]] UiCommandBindingRegistry& commands() noexcept { return commands_; }

    // 4종 바인딩(One-Time / One-Way / Two-Way / One-Way-to-Source) 및 Command 바인딩.
    [[nodiscard]] Result<std::uint64_t> bind(UiPropertyBindingSpec spec);
    bool unbind(std::uint64_t binding_id);
    std::size_t unbindElement(std::string_view element_id);
    [[nodiscard]] Result<void> bindCommand(std::string_view element_id, std::string command_name);

    [[nodiscard]] std::size_t activeBindingCount() const noexcept { return records_.size(); }
    [[nodiscard]] std::string lastValidationError(std::string_view element_id) const;

private:
    struct BindingRecord {
        std::uint64_t id{0};
        UiPropertyBindingSpec spec;
        std::shared_ptr<ObservableDataContext> context;
        std::uint64_t context_sub_token{0};
        std::optional<StateValue> last_valid_ui_value;
    };

    void pushModelToUi(BindingRecord& rec, const StateValue& model_value);
    void handleUiValueChanged(const UiEvent& ev);

    UiControlHost& ui_host_;
    std::shared_ptr<ObservableDataContext> root_ctx_;
    std::unordered_map<std::string, std::shared_ptr<ObservableDataContext>> element_ctxs_;
    GxmlBindingEngine engine_;
    UiCommandBindingRegistry commands_;
    std::vector<BindingRecord> records_;
    std::unordered_set<std::string> wired_value_elements_;
    std::unordered_set<std::string> wired_command_elements_;
    std::unordered_map<std::string, std::string> element_commands_;
    std::unordered_map<std::string, std::string> validation_errors_;
    std::unordered_set<std::string> in_flight_push_;
    std::uint64_t next_binding_id_{1};
};

} // namespace graphics_ui::core
