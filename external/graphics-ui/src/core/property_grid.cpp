#include <graphics-ui/core/property_grid.hpp>

#include "utf8.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <deque>
#include <new>
#include <unordered_map>
#include <unordered_set>

namespace graphics_ui::core {
namespace {

bool containsCaseInsensitive(std::string_view haystack, std::string_view needle) noexcept {
    if (needle.empty()) return true;
    if (needle.size() > haystack.size()) return false;
    for (std::size_t i = 0; i + needle.size() <= haystack.size(); ++i) {
        bool match = true;
        for (std::size_t j = 0; j < needle.size(); ++j) {
            const auto a = static_cast<unsigned char>(haystack[i + j]);
            const auto b = static_cast<unsigned char>(needle[j]);
            if (std::tolower(a) != std::tolower(b)) {
                match = false;
                break;
            }
        }
        if (match) return true;
    }
    return false;
}

Result<void> validateValueAgainstSchema(const PropertySchema& spec, const PropertyValue& value) {
    if (propertyValueKind(value) != spec.kind) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (const auto* i = std::get_if<std::int64_t>(&value)) {
        const auto d = static_cast<double>(*i);
        if (spec.min_number && d < *spec.min_number) return std::unexpected(ErrorCode::invalid_argument);
        if (spec.max_number && d > *spec.max_number) return std::unexpected(ErrorCode::invalid_argument);
    } else if (const auto* d = std::get_if<double>(&value)) {
        if (!std::isfinite(*d)) return std::unexpected(ErrorCode::invalid_argument);
        if (spec.min_number && *d < *spec.min_number) return std::unexpected(ErrorCode::invalid_argument);
        if (spec.max_number && *d > *spec.max_number) return std::unexpected(ErrorCode::invalid_argument);
    } else if (const auto* s = std::get_if<std::string>(&value)) {
        if (!detail::validUtf8(*s)) return std::unexpected(ErrorCode::invalid_argument);
        if (spec.max_text_bytes && s->size() > *spec.max_text_bytes) {
            return std::unexpected(ErrorCode::limit_exceeded);
        }
    }
    if (spec.validator) {
        return spec.validator(value);
    }
    return {};
}

struct TargetMutation {
    PropertyTargetId target_id{};
    std::string property_id;
    PropertyValue before;
    PropertyValue after;
};

struct UndoTransaction {
    std::vector<TargetMutation> mutations;
};

} // namespace

struct PropertyGridModel::Impl {
    PropertyGridOptions options;
    std::vector<PropertySchema> schema;
    std::unordered_map<std::string, std::size_t> schema_index;
    std::unordered_map<PropertyTargetId, std::unordered_map<std::string, PropertyValue>> targets;
    std::vector<PropertyTargetId> selected;
    std::deque<UndoTransaction> undo_stack;
    std::deque<UndoTransaction> redo_stack;
    std::uint64_t revision{};

    explicit Impl(PropertyGridOptions opt) noexcept : options(opt) {}

    const PropertySchema* findSchema(std::string_view id) const noexcept {
        auto it = schema_index.find(std::string(id));
        if (it == schema_index.end()) return nullptr;
        return &schema[it->second];
    }
};

PropertyGridModel::PropertyGridModel(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}
PropertyGridModel::~PropertyGridModel() noexcept = default;

Result<std::unique_ptr<PropertyGridModel>> PropertyGridModel::create(
    std::span<const PropertySchema> schema,
    PropertyGridOptions options) {
    if (schema.empty()) return std::unexpected(ErrorCode::invalid_argument);
    try {
        auto impl = std::make_unique<Impl>(options);
        impl->schema.reserve(schema.size());
        impl->schema_index.reserve(schema.size());
        for (std::size_t i = 0; i < schema.size(); ++i) {
            const auto& s = schema[i];
            if (s.id.empty()) return std::unexpected(ErrorCode::invalid_argument);
            if (s.min_number && (!std::isfinite(*s.min_number))) return std::unexpected(ErrorCode::invalid_argument);
            if (s.max_number && (!std::isfinite(*s.max_number))) return std::unexpected(ErrorCode::invalid_argument);
            if (s.min_number && s.max_number && *s.min_number > *s.max_number) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
            if (!impl->schema_index.emplace(s.id, i).second) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
            impl->schema.push_back(s);
        }
        return std::unique_ptr<PropertyGridModel>(new PropertyGridModel(std::move(impl)));
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

std::uint64_t PropertyGridModel::revision() const noexcept { return impl_->revision; }
bool PropertyGridModel::canUndo() const noexcept { return !impl_->undo_stack.empty(); }
bool PropertyGridModel::canRedo() const noexcept { return !impl_->redo_stack.empty(); }
std::size_t PropertyGridModel::undoCount() const noexcept { return impl_->undo_stack.size(); }
std::size_t PropertyGridModel::redoCount() const noexcept { return impl_->redo_stack.size(); }

Result<void> PropertyGridModel::upsertTarget(const PropertyTargetEntry& entry) {
    if (entry.target_id == 0) return std::unexpected(ErrorCode::invalid_argument);
    try {
        std::unordered_map<std::string, PropertyValue> validated;
        validated.reserve(impl_->schema.size());
        for (const auto& [prop_id, val] : entry.values) {
            const auto* spec = impl_->findSchema(prop_id);
            if (!spec) return std::unexpected(ErrorCode::invalid_argument);
            const auto ok = validateValueAgainstSchema(*spec, val);
            if (!ok) return std::unexpected(ok.error());
            if (!validated.emplace(prop_id, val).second) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
        }
        if (validated.size() != impl_->schema.size()) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        impl_->targets[entry.target_id] = std::move(validated);
        return {};
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<void> PropertyGridModel::removeTarget(PropertyTargetId target_id) noexcept {
    auto it = impl_->targets.find(target_id);
    if (it == impl_->targets.end()) return std::unexpected(ErrorCode::stale_handle);
    impl_->targets.erase(it);
    std::erase(impl_->selected, target_id);
    ++impl_->revision;
    return {};
}

Result<void> PropertyGridModel::setSelectedTargets(std::span<const PropertyTargetId> target_ids) {
    try {
        std::vector<PropertyTargetId> next;
        std::unordered_set<PropertyTargetId> seen;
        next.reserve(target_ids.size());
        seen.reserve(target_ids.size());
        for (const auto id : target_ids) {
            if (impl_->targets.find(id) == impl_->targets.end()) {
                return std::unexpected(ErrorCode::stale_handle);
            }
            if (seen.insert(id).second) {
                next.push_back(id);
            }
        }
        impl_->selected = std::move(next);
        return {};
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

std::vector<PropertyTargetId> PropertyGridModel::selectedTargets() const {
    return impl_->selected;
}

Result<PropertyValue> PropertyGridModel::readTargetProperty(
    PropertyTargetId target_id,
    std::string_view property_id) const {
    auto tit = impl_->targets.find(target_id);
    if (tit == impl_->targets.end()) return std::unexpected(ErrorCode::stale_handle);
    auto pit = tit->second.find(std::string(property_id));
    if (pit == tit->second.end()) return std::unexpected(ErrorCode::invalid_argument);
    return pit->second;
}

Result<std::vector<PropertyRowView>> PropertyGridModel::rows(std::string_view filter_substring) const {
    try {
        std::vector<PropertyRowView> out;
        out.reserve(impl_->schema.size());
        for (const auto& spec : impl_->schema) {
            if (!filter_substring.empty() &&
                !containsCaseInsensitive(spec.id, filter_substring) &&
                !containsCaseInsensitive(spec.label, filter_substring) &&
                !containsCaseInsensitive(spec.category, filter_substring)) {
                continue;
            }
            PropertyRowView row;
            row.id = spec.id;
            row.label = spec.label;
            row.category = spec.category;
            row.kind = spec.kind;
            row.read_only = spec.read_only;

            if (!impl_->selected.empty()) {
                const auto& first_val = impl_->targets.at(impl_->selected.front()).at(spec.id);
                bool all_same = true;
                for (std::size_t i = 1; i < impl_->selected.size(); ++i) {
                    if (impl_->targets.at(impl_->selected[i]).at(spec.id) != first_val) {
                        all_same = false;
                        break;
                    }
                }
                row.mixed = !all_same;
                if (all_same) row.common_value = first_val;
            }
            out.push_back(std::move(row));
        }
        return out;
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<std::uint64_t> PropertyGridModel::applyWrite(
    std::uint64_t expected_revision,
    const PropertyWrite& write) {
    return applyWrites(expected_revision, std::span<const PropertyWrite>(&write, 1));
}

Result<std::uint64_t> PropertyGridModel::applyWrites(
    std::uint64_t expected_revision,
    std::span<const PropertyWrite> writes) {
    if (expected_revision != impl_->revision) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (writes.empty() || impl_->selected.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    // 1) 전체 쓰기 배치 사전 검증 (실패 시 단 하나의 객체도 수정하지 않음)
    try {
        std::unordered_set<std::string> seen_props;
        seen_props.reserve(writes.size());
        for (const auto& w : writes) {
            const auto* spec = impl_->findSchema(w.property_id);
            if (!spec || spec->read_only) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
            if (!seen_props.insert(w.property_id).second) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
            const auto valid = validateValueAgainstSchema(*spec, w.value);
            if (!valid) return std::unexpected(valid.error());
        }

        // 2) Undo 트랜잭션 사전 구성 (기존 다중 객체별 개별 값 스냅샷)
        UndoTransaction tx;
        tx.mutations.reserve(writes.size() * impl_->selected.size());
        for (const auto target_id : impl_->selected) {
            auto& prop_map = impl_->targets.at(target_id);
            for (const auto& w : writes) {
                const auto& cur = prop_map.at(w.property_id);
                if (cur != w.value) {
                    tx.mutations.push_back(TargetMutation{target_id, w.property_id, cur, w.value});
                }
            }
        }

        // 3) 커밋 적용
        for (const auto& m : tx.mutations) {
            impl_->targets.at(m.target_id).at(m.property_id) = m.after;
        }
        if (!tx.mutations.empty() && impl_->options.max_undo_entries > 0) {
            impl_->redo_stack.clear();
            impl_->undo_stack.push_back(std::move(tx));
            while (impl_->undo_stack.size() > impl_->options.max_undo_entries) {
                impl_->undo_stack.pop_front();
            }
        }
        return ++impl_->revision;
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<std::uint64_t> PropertyGridModel::undo(std::uint64_t expected_revision) {
    if (expected_revision != impl_->revision) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (impl_->undo_stack.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    try {
        UndoTransaction tx = std::move(impl_->undo_stack.back());
        impl_->undo_stack.pop_back();
        for (auto it = tx.mutations.rbegin(); it != tx.mutations.rend(); ++it) {
            if (auto tit = impl_->targets.find(it->target_id); tit != impl_->targets.end()) {
                tit->second.at(it->property_id) = it->before;
            }
        }
        impl_->redo_stack.push_back(std::move(tx));
        return ++impl_->revision;
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<std::uint64_t> PropertyGridModel::redo(std::uint64_t expected_revision) {
    if (expected_revision != impl_->revision) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (impl_->redo_stack.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    try {
        UndoTransaction tx = std::move(impl_->redo_stack.back());
        impl_->redo_stack.pop_back();
        for (const auto& m : tx.mutations) {
            if (auto tit = impl_->targets.find(m.target_id); tit != impl_->targets.end()) {
                tit->second.at(m.property_id) = m.after;
            }
        }
        impl_->undo_stack.push_back(std::move(tx));
        return ++impl_->revision;
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

void PropertyGridModel::clearHistory() noexcept {
    impl_->undo_stack.clear();
    impl_->redo_stack.clear();
}

} // namespace graphics_ui::core
