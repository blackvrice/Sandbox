#include "editor/services/PrefabIds.hpp"

#include <algorithm>
#include <format>

#include "foundation/types/Types.hpp"

namespace sbx::editor {

namespace {

bool idChar(char c) noexcept {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '.';
}

} // namespace

std::optional<std::string> checkNewPrefabId(std::string_view id, const std::function<bool(std::string_view)>& packLoaded,
                                            const std::function<bool(std::string_view)>& prefabExists) {
    const usize dot = id.find('.');
    if (id.empty() || dot == std::string_view::npos || dot == 0 || dot + 1 >= id.size() || id.back() == '.' ||
        !std::ranges::all_of(id, idChar) || id.find("..") != std::string_view::npos) {
        return std::format("'{}' — Prefab id 는 \"<팩>.<이름>\" (소문자 · 숫자 · '_', 예: game.enemy_fast)", id);
    }
    const std::string_view pack = id.substr(0, dot);
    if (!packLoaded(pack)) {
        return std::format("팩 '{}' 은 이 월드가 읽은 팩이 아니다", pack);
    }
    if (prefabExists(id)) {
        return std::format("Prefab '{}' 가 이미 있다", id);
    }
    return std::nullopt;
}

} // namespace sbx::editor
