#include <graphics-ui/core/data_binding.hpp>

#include <algorithm>
#include <utility>

namespace graphics_ui::core {
namespace {

struct ScopedSetGuard {
    std::unordered_set<std::string>& set;
    std::string key;
    bool acquired{false};

    ScopedSetGuard(std::unordered_set<std::string>& s, std::string k)
        : set(s), key(std::move(k)) {
        if (!set.contains(key)) {
            set.insert(key);
            acquired = true;
        }
    }
    ~ScopedSetGuard() {
        if (acquired) {
            set.erase(key);
        }
    }
};

std::string makeEngineKey(std::uint64_t binding_id) {
    return "b#" + std::to_string(binding_id);
}

} // namespace

// ---------------------------------------------------------------------------
// 1. ObservableDataContext
// ---------------------------------------------------------------------------

void ObservableDataContext::setParent(std::shared_ptr<ObservableDataContext> parent) {
    if (parent.get() == this) return;
    parent_ = std::move(parent);
}

bool ObservableDataContext::setField(std::string_view name, StateValue value) {
    if (name.empty()) return false;
    const std::string key(name);
    ScopedSetGuard guard(in_flight_, key);
    if (!guard.acquired) {
        return false; // 순환/재진입 안전 차단.
    }
    if (const auto it = fields_.find(key); it != fields_.end() && it->second == value) {
        return false; // 동일 값 불필요한 부분 갱신 억제.
    }
    fields_[key] = value;
    notifyLocal(key, value);
    return true;
}

std::optional<StateValue> ObservableDataContext::getField(std::string_view name) const {
    const std::string key(name);
    if (const auto it = fields_.find(key); it != fields_.end()) {
        return it->second;
    }
    if (parent_) {
        return parent_->getField(name);
    }
    return std::nullopt;
}

bool ObservableDataContext::hasOwnField(std::string_view name) const {
    return fields_.contains(std::string(name));
}

std::uint64_t ObservableDataContext::subscribe(std::string field_name, FieldObserver observer) {
    if (field_name.empty() || !observer) return 0;
    const std::uint64_t token = next_token_++;
    subscribers_.push_back(SubEntry{token, std::move(field_name), std::move(observer)});
    return token;
}

bool ObservableDataContext::unsubscribe(std::uint64_t token) {
    const auto prev = subscribers_.size();
    subscribers_.erase(
        std::remove_if(subscribers_.begin(), subscribers_.end(),
                       [token](const SubEntry& e) { return e.token == token; }),
        subscribers_.end());
    return subscribers_.size() != prev;
}

void ObservableDataContext::notifyLocal(std::string_view name, const StateValue& value) {
    const auto snapshot = subscribers_;
    for (const auto& sub : snapshot) {
        if (sub.field_name == name && sub.observer) {
            ++notify_count_;
            sub.observer(name, value);
        }
    }
}

// ---------------------------------------------------------------------------
// 2. ObservableCollection
// ---------------------------------------------------------------------------

void ObservableCollection::pushBack(StateValue item) {
    const std::size_t idx = items_.size();
    items_.push_back(item);
    emit(CollectionChangeEvent{CollectionChangeKind::added, idx, std::move(item)});
}

Result<void> ObservableCollection::insertAt(std::size_t index, StateValue item) {
    if (index > items_.size()) return std::unexpected(ErrorCode::invalid_argument);
    items_.insert(items_.begin() + static_cast<std::ptrdiff_t>(index), item);
    emit(CollectionChangeEvent{CollectionChangeKind::added, index, std::move(item)});
    return {};
}

Result<void> ObservableCollection::eraseAt(std::size_t index) {
    if (index >= items_.size()) return std::unexpected(ErrorCode::invalid_argument);
    StateValue removed = std::move(items_[index]);
    items_.erase(items_.begin() + static_cast<std::ptrdiff_t>(index));
    emit(CollectionChangeEvent{CollectionChangeKind::removed, index, std::move(removed)});
    return {};
}

Result<void> ObservableCollection::replaceAt(std::size_t index, StateValue item) {
    if (index >= items_.size()) return std::unexpected(ErrorCode::invalid_argument);
    items_[index] = item;
    emit(CollectionChangeEvent{CollectionChangeKind::replaced, index, std::move(item)});
    return {};
}

void ObservableCollection::clear() {
    items_.clear();
    emit(CollectionChangeEvent{CollectionChangeKind::reset, 0, StateValue{std::string{}}});
}

std::uint64_t ObservableCollection::subscribe(CollectionObserver observer) {
    if (!observer) return 0;
    const std::uint64_t tok = next_token_++;
    observers_.emplace_back(tok, std::move(observer));
    return tok;
}

bool ObservableCollection::unsubscribe(std::uint64_t token) {
    const auto prev = observers_.size();
    observers_.erase(
        std::remove_if(observers_.begin(), observers_.end(),
                       [token](const auto& p) { return p.first == token; }),
        observers_.end());
    return observers_.size() != prev;
}

void ObservableCollection::emit(const CollectionChangeEvent& ev) {
    const auto snapshot = observers_;
    for (const auto& [tok, cb] : snapshot) {
        if (cb) cb(ev);
    }
}

// ---------------------------------------------------------------------------
// 3. UiCommandBindingRegistry
// ---------------------------------------------------------------------------

Result<void> UiCommandBindingRegistry::registerCommand(UiCommandSpec spec) {
    if (spec.name.empty() || !spec.execute) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    commands_[spec.name] = std::move(spec);
    return {};
}

bool UiCommandBindingRegistry::canExecute(std::string_view name) const {
    const auto it = commands_.find(std::string(name));
    if (it == commands_.end()) return false;
    return !it->second.can_execute || it->second.can_execute();
}

Result<void> UiCommandBindingRegistry::execute(std::string_view name) const {
    const auto it = commands_.find(std::string(name));
    if (it == commands_.end()) return std::unexpected(ErrorCode::invalid_argument);
    if (it->second.can_execute && !it->second.can_execute()) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    it->second.execute();
    return {};
}

// ---------------------------------------------------------------------------
// 4. DataBindingHost
// ---------------------------------------------------------------------------

DataBindingHost::DataBindingHost(UiControlHost& ui_host)
    : ui_host_(ui_host), root_ctx_(std::make_shared<ObservableDataContext>()) {}

DataBindingHost::~DataBindingHost() noexcept {
    for (auto& rec : records_) {
        if (rec.context && rec.context_sub_token != 0) {
            rec.context->unsubscribe(rec.context_sub_token);
        }
    }
    records_.clear();
}

void DataBindingHost::setRootDataContext(std::shared_ptr<ObservableDataContext> ctx) {
    root_ctx_ = ctx ? std::move(ctx) : std::make_shared<ObservableDataContext>();
}

void DataBindingHost::setElementDataContext(std::string_view element_id, std::shared_ptr<ObservableDataContext> ctx) {
    if (element_id.empty()) return;
    if (ctx) {
        if (!ctx->parent() && ctx != root_ctx_) {
            ctx->setParent(root_ctx_);
        }
        element_ctxs_[std::string(element_id)] = std::move(ctx);
    } else {
        element_ctxs_.erase(std::string(element_id));
    }
}

std::shared_ptr<ObservableDataContext> DataBindingHost::resolveDataContext(std::string_view element_id) const {
    if (const auto it = element_ctxs_.find(std::string(element_id)); it != element_ctxs_.end()) {
        return it->second;
    }
    return root_ctx_;
}

Result<void> DataBindingHost::registerConverter(GxmlValueConverter converter) {
    return engine_.registerConverter(std::move(converter));
}

Result<void> DataBindingHost::registerValidator(GxmlValidationRule rule) {
    return engine_.registerValidator(std::move(rule));
}

Result<std::uint64_t> DataBindingHost::bind(UiPropertyBindingSpec spec) {
    if (spec.element_id.empty() || spec.property_name.empty() || spec.field_name.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!ui_host_.componentHandleOf(spec.element_id)) {
        return std::unexpected(ErrorCode::stale_handle);
    }

    auto ctx = resolveDataContext(spec.element_id);
    if (!ctx) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    // 상속된 부모 컨텍스트에 필드가 존재하면 해당 소유 컨텍스트에 구독한다.
    std::shared_ptr<ObservableDataContext> owner_ctx = ctx;
    if (!owner_ctx->hasOwnField(spec.field_name) && owner_ctx->parent()) {
        auto cur = owner_ctx->parent();
        while (cur) {
            if (cur->hasOwnField(spec.field_name)) {
                owner_ctx = cur;
                break;
            }
            cur = cur->parent();
        }
    }

    const std::uint64_t bid = next_binding_id_++;
    GxmlBindingSpec engine_spec{};
    engine_spec.node_id = makeEngineKey(bid);
    engine_spec.field_name = spec.field_name;
    engine_spec.mode = (spec.mode == BindingMode::one_way_to_source) ? BindingMode::two_way : spec.mode;
    engine_spec.converter_id = spec.converter_id;
    engine_spec.validator_id = spec.validator_id;
    if (auto er = engine_.bind(std::move(engine_spec)); !er) {
        return std::unexpected(er.error());
    }

    BindingRecord rec{};
    rec.id = bid;
    rec.spec = std::move(spec);
    rec.context = owner_ctx;
    if (auto cur_prop = ui_host_.getProperty(rec.spec.element_id, rec.spec.property_name)) {
        rec.last_valid_ui_value = *cur_prop;
    }

    // 초기 모델 -> UI 반영(One-Time / One-Way / Two-Way).
    if (rec.spec.mode != BindingMode::one_way_to_source) {
        if (const auto init_val = ctx->getField(rec.spec.field_name)) {
            pushModelToUi(rec, *init_val);
        }
    }

    // One-Way / Two-Way는 ObservableDataContext 변경 구독.
    if (rec.spec.mode == BindingMode::one_way || rec.spec.mode == BindingMode::two_way) {
        rec.context_sub_token = owner_ctx->subscribe(
            rec.spec.field_name,
            [this, bid](std::string_view /*field*/, const StateValue& new_val) {
                for (auto& r : records_) {
                    if (r.id == bid) {
                        pushModelToUi(r, new_val);
                        break;
                    }
                }
            });
    }

    // Two-Way / One-Way-to-Source는 UI value_changed 이벤트 연결.
    if ((rec.spec.mode == BindingMode::two_way || rec.spec.mode == BindingMode::one_way_to_source) &&
        !wired_value_elements_.contains(rec.spec.element_id)) {
        wired_value_elements_.insert(rec.spec.element_id);
        ui_host_.onEvent(rec.spec.element_id, UiEventKind::value_changed,
                         [this](const UiEvent& ev) { handleUiValueChanged(ev); });
    }

    records_.push_back(std::move(rec));
    return bid;
}

bool DataBindingHost::unbind(std::uint64_t binding_id) {
    for (auto it = records_.begin(); it != records_.end(); ++it) {
        if (it->id == binding_id) {
            if (it->context && it->context_sub_token != 0) {
                it->context->unsubscribe(it->context_sub_token);
            }
            records_.erase(it);
            return true;
        }
    }
    return false;
}

std::size_t DataBindingHost::unbindElement(std::string_view element_id) {
    std::size_t removed = 0;
    for (auto it = records_.begin(); it != records_.end(); ) {
        if (it->spec.element_id == element_id) {
            if (it->context && it->context_sub_token != 0) {
                it->context->unsubscribe(it->context_sub_token);
            }
            it = records_.erase(it);
            ++removed;
        } else {
            ++it;
        }
    }
    element_commands_.erase(std::string(element_id));
    element_ctxs_.erase(std::string(element_id));
    return removed;
}

Result<void> DataBindingHost::bindCommand(std::string_view element_id, std::string command_name) {
    if (element_id.empty() || command_name.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!ui_host_.componentHandleOf(element_id)) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    const std::string eid(element_id);
    element_commands_[eid] = std::move(command_name);
    if (!wired_command_elements_.contains(eid)) {
        wired_command_elements_.insert(eid);
        ui_host_.onEvent(eid, UiEventKind::click, [this](const UiEvent& ev) {
            if (const auto it = element_commands_.find(ev.element_id); it != element_commands_.end()) {
                (void)commands_.execute(it->second);
            }
        });
    }
    return {};
}

std::string DataBindingHost::lastValidationError(std::string_view element_id) const {
    if (const auto it = validation_errors_.find(std::string(element_id)); it != validation_errors_.end()) {
        return it->second;
    }
    return {};
}

void DataBindingHost::pushModelToUi(BindingRecord& rec, const StateValue& model_value) {
    if (!ui_host_.componentHandleOf(rec.spec.element_id)) {
        return; // 이미 파괴된 요소에 대한 댕글링 갱신 방지.
    }
    const std::string guard_key = rec.spec.element_id + ":" + rec.spec.property_name;
    ScopedSetGuard guard(in_flight_push_, guard_key);
    if (!guard.acquired) return;

    auto ui_val = engine_.pullToUi(makeEngineKey(rec.id), model_value);
    if (!ui_val) return;
    if (ui_host_.setProperty(rec.spec.element_id, rec.spec.property_name, *ui_val)) {
        rec.last_valid_ui_value = *ui_val;
    }
}

void DataBindingHost::handleUiValueChanged(const UiEvent& ev) {
    if (!ev.value) return;
    for (auto& rec : records_) {
        if (rec.spec.element_id != ev.element_id) continue;
        if (rec.spec.mode != BindingMode::two_way && rec.spec.mode != BindingMode::one_way_to_source) continue;

        const std::string guard_key = rec.spec.element_id + ":" + rec.spec.property_name;
        ScopedSetGuard guard(in_flight_push_, guard_key);
        if (!guard.acquired) continue;

        const std::string eng_key = makeEngineKey(rec.id);
        auto pushed = engine_.pushFromUi(eng_key, *ev.value);
        if (!pushed) {
            validation_errors_[rec.spec.element_id] = engine_.lastValidationError(eng_key);
            if (rec.spec.rollback_ui_on_validation_error && rec.last_valid_ui_value) {
                (void)ui_host_.setProperty(rec.spec.element_id, rec.spec.property_name, *rec.last_valid_ui_value);
            }
            continue;
        }
        validation_errors_.erase(rec.spec.element_id);
        rec.last_valid_ui_value = *ev.value;
        if (rec.context) {
            (void)rec.context->setField(rec.spec.field_name, *pushed);
        }
    }
}

} // namespace graphics_ui::core
