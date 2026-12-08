#include "apps/client/studio/StudioHome.hpp"

#include <string_view>

#include "core/project/GameProject.hpp"

namespace sbx::client {
namespace {

std::string trimmed(const char* text) {
    std::string_view s(text);
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) {
        s.remove_prefix(1);
    }
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) {
        s.remove_suffix(1);
    }
    return std::string(s);
}

std::filesystem::path pathOf(const char* text) {
    const std::string s = trimmed(text);
    return std::filesystem::path(std::u8string(s.begin(), s.end()));
}

} // namespace

editor::services::NewProjectRequest newProjectRequest(const StudioHomeState& state,
                                                      const editor::services::ProjectService& projects) {
    editor::services::NewProjectRequest r;
    r.dir = pathOf(state.newDir.data());
    r.gameId = trimmed(state.newGameId.data());
    r.name = trimmed(state.newName.data());
    const auto& t = projects.templates();
    if (state.templateIndex >= 0 && static_cast<usize>(state.templateIndex) < t.size()) {
        r.templateId = t[static_cast<usize>(state.templateIndex)].id;
    }
    return r;
}

std::filesystem::path openProjectDir(const StudioHomeState& state) {
    return pathOf(state.openDir.data());
}

bool canCreate(const StudioHomeState& state) {
    return !trimmed(state.newDir.data()).empty() && project::isValidGameId(trimmed(state.newGameId.data()));
}

bool canOpen(const StudioHomeState& state) {
    return !trimmed(state.openDir.data()).empty();
}

} // namespace sbx::client
