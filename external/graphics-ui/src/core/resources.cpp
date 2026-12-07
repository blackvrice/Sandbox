#include <graphics-ui/core/resources.hpp>

#include <algorithm>
#include <cmath>
#include <unordered_set>

namespace graphics_ui::core {

namespace {

[[nodiscard]] bool isValidIdentifier(std::string_view value) noexcept {
    if (value.empty() || value.size() > 128) return false;
    for (const char ch : value) {
        const unsigned char u = static_cast<unsigned char>(ch);
        if (u < 0x21 || u > 0x7e) return false;
    }
    return true;
}

template <class MapType>
void collectSubtreeIds(const MapType& scopes, std::uint64_t root_id, std::vector<std::uint64_t>& out) {
    out.push_back(root_id);
    for (std::size_t index = 0; index < out.size(); ++index) {
        const std::uint64_t current = out[index];
        for (const auto& [id, slot] : scopes) {
            if (slot.alive && slot.parent_id == current) {
                out.push_back(id);
            }
        }
    }
}

} // namespace

// ============================================================================
// ResourceDictionary
// ============================================================================

ResourceDictionary::ResourceDictionary(std::thread::id owner) noexcept : owner_thread_(owner) {
    ScopeSlot root;
    root.id = root_scope_.id;
    root.generation = root_scope_.generation;
    root.parent_id = 0;
    root.depth = 0;
    root.alive = true;
    scopes_.emplace(root.id, std::move(root));
}

Result<std::unique_ptr<ResourceDictionary>> ResourceDictionary::create() {
    try {
        return std::unique_ptr<ResourceDictionary>(new ResourceDictionary(std::this_thread::get_id()));
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<void> ResourceDictionary::checkOwner() const noexcept {
    if (std::this_thread::get_id() != owner_thread_) {
        return std::unexpected(ErrorCode::wrong_thread);
    }
    return {};
}

Result<const ResourceDictionary::ScopeSlot*> ResourceDictionary::findScope(ResourceScopeHandle handle) const noexcept {
    if (!handle.valid()) return std::unexpected(ErrorCode::invalid_argument);
    const auto it = scopes_.find(handle.id);
    if (it == scopes_.end() || !it->second.alive || it->second.generation != handle.generation) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    return &it->second;
}

Result<ResourceDictionary::ScopeSlot*> ResourceDictionary::findScopeMutable(ResourceScopeHandle handle) noexcept {
    if (!handle.valid()) return std::unexpected(ErrorCode::invalid_argument);
    const auto it = scopes_.find(handle.id);
    if (it == scopes_.end() || !it->second.alive || it->second.generation != handle.generation) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    return &it->second;
}

Result<void> ResourceDictionary::validateValueBasic(const ResourceValue& value) const noexcept {
    if (const auto* font = std::get_if<FontResource>(&value)) {
        if (font->family.empty() || !std::isfinite(font->size) || font->size <= 0.0 ||
            font->weight < 100 || font->weight > 1000) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
    } else if (const auto* length = std::get_if<double>(&value)) {
        if (!std::isfinite(*length)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
    } else if (const auto* alias = std::get_if<ResourceAlias>(&value)) {
        if (!isValidIdentifier(alias->target_key)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
    }
    return {};
}

Result<void> ResourceDictionary::validateTypeConstraint(std::string_view key, const ResourceValue& resolved_value) const noexcept {
    const auto it = type_constraints_.find(std::string(key));
    if (it == type_constraints_.end()) return {};
    if (resourceKindOf(resolved_value) != it->second) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    return {};
}

Result<ResourceScopeHandle> ResourceDictionary::createScope(ResourceScopeHandle parent) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    const auto parent_slot = findScope(parent);
    if (!parent_slot) return std::unexpected(parent_slot.error());

    std::size_t alive_count = 0;
    for (const auto& [_, slot] : scopes_) {
        if (slot.alive) ++alive_count;
    }
    if (alive_count >= max_scopes || (*parent_slot)->depth + 1 >= max_scope_depth) {
        return std::unexpected(ErrorCode::limit_exceeded);
    }

    try {
        ScopeSlot child;
        child.id = next_scope_id_++;
        child.generation = 1;
        child.parent_id = (*parent_slot)->id;
        child.depth = (*parent_slot)->depth + 1;
        child.alive = true;
        const ResourceScopeHandle handle{child.id, child.generation};
        scopes_.emplace(child.id, std::move(child));
        return handle;
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<void> ResourceDictionary::removeScope(ResourceScopeHandle scope) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    if (scope == root_scope_) return std::unexpected(ErrorCode::invalid_argument);
    const auto slot = findScopeMutable(scope);
    if (!slot) return std::unexpected(slot.error());

    std::vector<std::uint64_t> to_remove;
    collectSubtreeIds(scopes_, (*slot)->id, to_remove);
    for (const std::uint64_t id : to_remove) {
        auto it = scopes_.find(id);
        if (it != scopes_.end() && it->second.alive) {
            it->second.alive = false;
            ++it->second.generation;
            it->second.entries.clear();
        }
    }
    ++generation_;
    return {};
}

Result<void> ResourceDictionary::setKeyTypeConstraint(std::string_view key, ResourceKind expected_kind) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    if (!isValidIdentifier(key) || expected_kind == ResourceKind::alias) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    try {
        type_constraints_[std::string(key)] = expected_kind;
        return {};
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<ResourceValue> ResourceDictionary::resolveWithOverrides(
    const ScopeSlot& start_scope,
    std::string_view key,
    const std::unordered_map<std::string, ResourceValue>& theme_layer,
    std::optional<std::pair<std::uint64_t, std::pair<std::string_view, const ResourceValue*>>> staged_entry) const {
    if (!isValidIdentifier(key)) return std::unexpected(ErrorCode::invalid_argument);

    std::unordered_set<std::string> visited;
    std::string current_key(key);

    for (std::size_t hop = 0; hop <= max_alias_depth; ++hop) {
        if (!visited.insert(current_key).second) {
            return std::unexpected(ErrorCode::dependency_cycle);
        }

        const ResourceValue* found = nullptr;
        const ScopeSlot* cursor = &start_scope;
        while (cursor != nullptr) {
            const bool is_staged_here =
                staged_entry.has_value() &&
                staged_entry->first == cursor->id &&
                staged_entry->second.first == current_key;

            // 루트 스코프 도달 시: 활성 테마 레이어가 루트 기본값을 오버라이드한다.
            // 단, 루트 스코프에 새 값을 직접 스테이징 검증할 때는 스테이징 값을 우선 검사한다.
            if (cursor->id == root_scope_.id && !is_staged_here) {
                const auto theme_it = theme_layer.find(current_key);
                if (theme_it != theme_layer.end()) {
                    found = &theme_it->second;
                    break;
                }
            }
            if (is_staged_here) {
                found = staged_entry->second.second;
                break;
            }
            const auto entry_it = cursor->entries.find(current_key);
            if (entry_it != cursor->entries.end()) {
                found = &entry_it->second;
                break;
            }
            if (cursor->parent_id == 0) break;
            const auto parent_it = scopes_.find(cursor->parent_id);
            if (parent_it == scopes_.end() || !parent_it->second.alive) break;
            cursor = &parent_it->second;
        }

        if (found == nullptr) {
            return std::unexpected(ErrorCode::invalid_argument);
        }

        if (const auto* alias = std::get_if<ResourceAlias>(found)) {
            if (hop == max_alias_depth) {
                return std::unexpected(ErrorCode::limit_exceeded);
            }
            current_key = alias->target_key;
            continue;
        }

        return *found;
    }

    return std::unexpected(ErrorCode::limit_exceeded);
}

Result<void> ResourceDictionary::setResource(ResourceScopeHandle scope, std::string_view key, ResourceValue value) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    if (!isValidIdentifier(key)) return std::unexpected(ErrorCode::invalid_argument);
    if (const auto valid = validateValueBasic(value); !valid) return std::unexpected(valid.error());

    const auto slot = findScopeMutable(scope);
    if (!slot) return std::unexpected(slot.error());

    // 사전 검증: 별칭이면 순환 여부와 최종 타입 제약을 확인하고, 직접 값이면 타입 제약을 확인한다.
    if (std::holds_alternative<ResourceAlias>(value)) {
        const auto staged = std::make_pair((*slot)->id, std::make_pair(key, static_cast<const ResourceValue*>(&value)));
        const auto resolved = resolveWithOverrides(**slot, key, active_theme_entries_, staged);
        if (!resolved) {
            if (resolved.error() == ErrorCode::dependency_cycle || resolved.error() == ErrorCode::limit_exceeded) {
                return std::unexpected(resolved.error());
            }
            // 대상 키가 아직 등록되지 않은 경우에도 순환만 없으면 등록을 허용하되,
            // 자기 자신 참조는 위에서 이미 dependency_cycle로 차단되었다.
        } else {
            if (const auto typed = validateTypeConstraint(key, *resolved); !typed) {
                return std::unexpected(typed.error());
            }
        }
    } else {
        if (const auto typed = validateTypeConstraint(key, value); !typed) {
            return std::unexpected(typed.error());
        }
        // 기존에 이 키를 가리키는 별칭이 존재하는 경우 타입 제약 위반이 없는지 확인한다.
        const auto staged = std::make_pair((*slot)->id, std::make_pair(key, static_cast<const ResourceValue*>(&value)));
        for (const auto& [constrained_key, _] : type_constraints_) {
            if (constrained_key == key) continue;
            const auto resolved = resolveWithOverrides(**slot, constrained_key, active_theme_entries_, staged);
            if (resolved) {
                if (const auto typed = validateTypeConstraint(constrained_key, *resolved); !typed) {
                    return std::unexpected(typed.error());
                }
            }
        }
    }

    try {
        (*slot)->entries[std::string(key)] = std::move(value);
        ++generation_;
        return {};
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<void> ResourceDictionary::removeResource(ResourceScopeHandle scope, std::string_view key) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    if (!isValidIdentifier(key)) return std::unexpected(ErrorCode::invalid_argument);
    const auto slot = findScopeMutable(scope);
    if (!slot) return std::unexpected(slot.error());

    const auto it = (*slot)->entries.find(std::string(key));
    if (it == (*slot)->entries.end()) return std::unexpected(ErrorCode::invalid_argument);
    (*slot)->entries.erase(it);
    ++generation_;
    return {};
}

Result<ResourceValue> ResourceDictionary::resolve(ResourceScopeHandle scope, std::string_view key) const {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    const auto slot = findScope(scope);
    if (!slot) return std::unexpected(slot.error());

    const auto resolved = resolveWithOverrides(**slot, key, active_theme_entries_, std::nullopt);
    if (!resolved) return std::unexpected(resolved.error());
    if (const auto typed = validateTypeConstraint(key, *resolved); !typed) {
        return std::unexpected(typed.error());
    }
    return resolved;
}

Result<std::string> ResourceDictionary::resolveText(ResourceScopeHandle scope, std::string_view key) const {
    const auto value = resolve(scope, key);
    if (!value) return std::unexpected(value.error());
    if (const auto* text = std::get_if<std::string>(&*value)) return *text;
    return std::unexpected(ErrorCode::invalid_argument);
}

Result<RenderColor> ResourceDictionary::resolveColor(ResourceScopeHandle scope, std::string_view key) const {
    const auto value = resolve(scope, key);
    if (!value) return std::unexpected(value.error());
    if (const auto* color = std::get_if<RenderColor>(&*value)) return *color;
    return std::unexpected(ErrorCode::invalid_argument);
}

Result<FontResource> ResourceDictionary::resolveFont(ResourceScopeHandle scope, std::string_view key) const {
    const auto value = resolve(scope, key);
    if (!value) return std::unexpected(value.error());
    if (const auto* font = std::get_if<FontResource>(&*value)) return *font;
    return std::unexpected(ErrorCode::invalid_argument);
}

Result<double> ResourceDictionary::resolveLength(ResourceScopeHandle scope, std::string_view key) const {
    const auto value = resolve(scope, key);
    if (!value) return std::unexpected(value.error());
    if (const auto* length = std::get_if<double>(&*value)) return *length;
    return std::unexpected(ErrorCode::invalid_argument);
}

Result<void> ResourceDictionary::registerTheme(ThemeSpec spec) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    if (!isValidIdentifier(spec.name)) return std::unexpected(ErrorCode::invalid_argument);
    if (themes_.find(spec.name) == themes_.end() && themes_.size() >= max_themes) {
        return std::unexpected(ErrorCode::limit_exceeded);
    }

    std::unordered_set<std::string> seen_keys;
    for (const auto& entry : spec.overrides) {
        if (!isValidIdentifier(entry.key) || !seen_keys.insert(entry.key).second) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (const auto valid = validateValueBasic(entry.value); !valid) {
            return std::unexpected(valid.error());
        }
    }

    try {
        std::string name = spec.name;
        themes_[std::move(name)] = std::move(spec);
        return {};
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<void> ResourceDictionary::applyTheme(std::string_view name) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    if (!isValidIdentifier(name)) return std::unexpected(ErrorCode::invalid_argument);
    const auto theme_it = themes_.find(std::string(name));
    if (theme_it == themes_.end()) return std::unexpected(ErrorCode::invalid_argument);

    // 원자적 사전 검증(preflight): 임시 테마 레이어를 구성해 모든 항목의 순환·미해결 별칭·타입 제약을 검사한다.
    std::unordered_map<std::string, ResourceValue> staged_theme;
    try {
        staged_theme.reserve(theme_it->second.overrides.size());
        for (const auto& entry : theme_it->second.overrides) {
            staged_theme.emplace(entry.key, entry.value);
        }
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }

    const auto root_it = scopes_.find(root_scope_.id);
    if (root_it == scopes_.end()) return std::unexpected(ErrorCode::stale_handle);

    for (const auto& entry : theme_it->second.overrides) {
        const auto resolved = resolveWithOverrides(root_it->second, entry.key, staged_theme, std::nullopt);
        if (!resolved) {
            // 순환 참조 또는 미해결 별칭 대상 → 롤백(상태 및 세대 무변경)
            return std::unexpected(resolved.error());
        }
        if (const auto typed = validateTypeConstraint(entry.key, *resolved); !typed) {
            return std::unexpected(typed.error());
        }
    }

    // 모든 살아 있는 스코프의 기존 항목에서도 테마 전환 후 순환이나 타입 제약 위반이 생기지 않는지 검증한다.
    for (const auto& [_, slot] : scopes_) {
        if (!slot.alive) continue;
        for (const auto& [key, _val] : slot.entries) {
            const auto resolved = resolveWithOverrides(slot, key, staged_theme, std::nullopt);
            if (!resolved) {
                if (resolved.error() == ErrorCode::dependency_cycle || resolved.error() == ErrorCode::limit_exceeded) {
                    return std::unexpected(resolved.error());
                }
            } else {
                if (const auto typed = validateTypeConstraint(key, *resolved); !typed) {
                    return std::unexpected(typed.error());
                }
            }
        }
    }

    try {
        ThemeSnapshot backup{active_theme_, active_theme_entries_};
        previous_theme_snapshot_ = std::move(backup);
        active_theme_entries_ = std::move(staged_theme);
        active_theme_ = theme_it->second.name;
        ++generation_;
        return {};
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<void> ResourceDictionary::rollbackTheme() {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    if (!previous_theme_snapshot_.has_value()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    active_theme_ = std::move(previous_theme_snapshot_->theme_name);
    active_theme_entries_ = std::move(previous_theme_snapshot_->theme_entries);
    previous_theme_snapshot_.reset();
    ++generation_;
    return {};
}

// ============================================================================
// TemplateRegistry
// ============================================================================

TemplateRegistry::TemplateRegistry(std::thread::id owner) noexcept : owner_thread_(owner) {
    ScopeSlot root;
    root.id = root_scope_.id;
    root.generation = root_scope_.generation;
    root.parent_id = 0;
    root.depth = 0;
    root.alive = true;
    scopes_.emplace(root.id, std::move(root));
}

Result<std::unique_ptr<TemplateRegistry>> TemplateRegistry::create() {
    try {
        return std::unique_ptr<TemplateRegistry>(new TemplateRegistry(std::this_thread::get_id()));
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<void> TemplateRegistry::checkOwner() const noexcept {
    if (std::this_thread::get_id() != owner_thread_) {
        return std::unexpected(ErrorCode::wrong_thread);
    }
    return {};
}

Result<const TemplateRegistry::ScopeSlot*> TemplateRegistry::findScope(ResourceScopeHandle handle) const noexcept {
    if (!handle.valid()) return std::unexpected(ErrorCode::invalid_argument);
    const auto it = scopes_.find(handle.id);
    if (it == scopes_.end() || !it->second.alive || it->second.generation != handle.generation) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    return &it->second;
}

Result<TemplateRegistry::ScopeSlot*> TemplateRegistry::findScopeMutable(ResourceScopeHandle handle) noexcept {
    if (!handle.valid()) return std::unexpected(ErrorCode::invalid_argument);
    const auto it = scopes_.find(handle.id);
    if (it == scopes_.end() || !it->second.alive || it->second.generation != handle.generation) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    return &it->second;
}

Result<ResourceScopeHandle> TemplateRegistry::createScope(ResourceScopeHandle parent) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    const auto parent_slot = findScope(parent);
    if (!parent_slot) return std::unexpected(parent_slot.error());

    std::size_t alive_count = 0;
    for (const auto& [_, slot] : scopes_) {
        if (slot.alive) ++alive_count;
    }
    if (alive_count >= max_scopes || (*parent_slot)->depth + 1 >= max_scope_depth) {
        return std::unexpected(ErrorCode::limit_exceeded);
    }

    try {
        ScopeSlot child;
        child.id = next_scope_id_++;
        child.generation = 1;
        child.parent_id = (*parent_slot)->id;
        child.depth = (*parent_slot)->depth + 1;
        child.alive = true;
        const ResourceScopeHandle handle{child.id, child.generation};
        scopes_.emplace(child.id, std::move(child));
        return handle;
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<void> TemplateRegistry::removeScope(ResourceScopeHandle scope) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    if (scope == root_scope_) return std::unexpected(ErrorCode::invalid_argument);
    const auto slot = findScopeMutable(scope);
    if (!slot) return std::unexpected(slot.error());

    std::vector<std::uint64_t> to_remove;
    collectSubtreeIds(scopes_, (*slot)->id, to_remove);
    for (const std::uint64_t id : to_remove) {
        auto it = scopes_.find(id);
        if (it != scopes_.end() && it->second.alive) {
            it->second.alive = false;
            ++it->second.generation;
            it->second.templates.clear();
        }
    }
    ++generation_;
    return {};
}

const ControlTemplate* TemplateRegistry::lookupTemplate(
    const ScopeSlot& start_scope,
    std::string_view id,
    std::uint64_t staged_scope_id,
    const ControlTemplate* staged_template) const noexcept {
    const ScopeSlot* cursor = &start_scope;
    while (cursor != nullptr) {
        if (staged_template != nullptr && cursor->id == staged_scope_id && staged_template->id == id) {
            return staged_template;
        }
        const auto it = cursor->templates.find(std::string(id));
        if (it != cursor->templates.end()) {
            return &it->second;
        }
        if (cursor->parent_id == 0) break;
        const auto parent_it = scopes_.find(cursor->parent_id);
        if (parent_it == scopes_.end() || !parent_it->second.alive) break;
        cursor = &parent_it->second;
    }
    return nullptr;
}

Result<void> TemplateRegistry::detectCycle(
    const ScopeSlot& start_scope,
    std::string_view root_id,
    std::uint64_t staged_scope_id,
    const ControlTemplate* staged_template) const {
    struct Frame {
        std::string id;
        std::size_t dep_index{};
    };

    std::vector<Frame> stack;
    std::unordered_set<std::string> on_path;
    std::unordered_set<std::string> done;

    stack.push_back({std::string(root_id), 0});
    on_path.insert(std::string(root_id));

    while (!stack.empty()) {
        if (stack.size() > max_dependency_depth) {
            return std::unexpected(ErrorCode::limit_exceeded);
        }
        auto& top = stack.back();
        const ControlTemplate* tmpl = lookupTemplate(start_scope, top.id, staged_scope_id, staged_template);
        if (tmpl == nullptr || top.dep_index >= tmpl->dependencies.size()) {
            on_path.erase(top.id);
            done.insert(top.id);
            stack.pop_back();
            continue;
        }

        const std::string& dep_id = tmpl->dependencies[top.dep_index++];
        if (on_path.find(dep_id) != on_path.end()) {
            return std::unexpected(ErrorCode::dependency_cycle);
        }
        if (done.find(dep_id) != done.end()) {
            continue;
        }
        on_path.insert(dep_id);
        stack.push_back({dep_id, 0});
    }

    return {};
}

Result<void> TemplateRegistry::registerTemplate(ResourceScopeHandle scope, ControlTemplate spec) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    if (!isValidIdentifier(spec.id) || !isValidIdentifier(spec.target_kind) || !isValidIdentifier(spec.root_element)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    for (const auto& dep : spec.dependencies) {
        if (!isValidIdentifier(dep)) return std::unexpected(ErrorCode::invalid_argument);
    }
    for (const auto& [prop, _val] : spec.defaults) {
        if (!isValidIdentifier(prop)) return std::unexpected(ErrorCode::invalid_argument);
    }

    const auto slot = findScopeMutable(scope);
    if (!slot) return std::unexpected(slot.error());

    // 사전 순환 검증: 현재 스코프 및 모든 살아 있는 하위 스코프에서 순환이 발생하지 않아야 한다.
    if (const auto cycle = detectCycle(**slot, spec.id, (*slot)->id, &spec); !cycle) {
        return std::unexpected(cycle.error());
    }
    std::vector<std::uint64_t> subtree;
    collectSubtreeIds(scopes_, (*slot)->id, subtree);
    for (const std::uint64_t child_id : subtree) {
        const auto child_it = scopes_.find(child_id);
        if (child_it == scopes_.end() || !child_it->second.alive) continue;
        if (const auto cycle = detectCycle(child_it->second, spec.id, (*slot)->id, &spec); !cycle) {
            return std::unexpected(cycle.error());
        }
    }

    try {
        std::string id = spec.id;
        (*slot)->templates[std::move(id)] = std::move(spec);
        ++generation_;
        return {};
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<void> TemplateRegistry::removeTemplate(ResourceScopeHandle scope, std::string_view id) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    if (!isValidIdentifier(id)) return std::unexpected(ErrorCode::invalid_argument);
    const auto slot = findScopeMutable(scope);
    if (!slot) return std::unexpected(slot.error());

    const auto it = (*slot)->templates.find(std::string(id));
    if (it == (*slot)->templates.end()) return std::unexpected(ErrorCode::invalid_argument);
    (*slot)->templates.erase(it);
    ++generation_;
    return {};
}

Result<ControlTemplate> TemplateRegistry::resolveTemplate(ResourceScopeHandle scope, std::string_view id) const {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    if (!isValidIdentifier(id)) return std::unexpected(ErrorCode::invalid_argument);
    const auto slot = findScope(scope);
    if (!slot) return std::unexpected(slot.error());

    const ControlTemplate* found = lookupTemplate(**slot, id, 0, nullptr);
    if (found == nullptr) return std::unexpected(ErrorCode::invalid_argument);
    return *found;
}

Result<void> TemplateRegistry::validateDependencies(ResourceScopeHandle scope, std::string_view id) const {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    if (!isValidIdentifier(id)) return std::unexpected(ErrorCode::invalid_argument);
    const auto slot = findScope(scope);
    if (!slot) return std::unexpected(slot.error());

    const ControlTemplate* root = lookupTemplate(**slot, id, 0, nullptr);
    if (root == nullptr) return std::unexpected(ErrorCode::invalid_argument);

    if (const auto cycle = detectCycle(**slot, id, 0, nullptr); !cycle) {
        return std::unexpected(cycle.error());
    }

    std::vector<std::string> queue{std::string(id)};
    std::unordered_set<std::string> visited{std::string(id)};
    for (std::size_t index = 0; index < queue.size(); ++index) {
        const ControlTemplate* current = lookupTemplate(**slot, queue[index], 0, nullptr);
        if (current == nullptr) return std::unexpected(ErrorCode::invalid_argument);
        for (const auto& dep : current->dependencies) {
            if (lookupTemplate(**slot, dep, 0, nullptr) == nullptr) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
            if (visited.insert(dep).second) {
                queue.push_back(dep);
            }
        }
    }
    return {};
}

} // namespace graphics_ui::core
