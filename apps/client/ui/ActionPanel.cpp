#include "apps/client/ui/ActionPanel.hpp"

#include <algorithm>

namespace sbx::client {

void syncArmedAction(const ActionsInfo& info, ActionPanelState& state) {
    if (!state.armed.empty() &&
        (!info.canAct || std::none_of(info.actions.begin(), info.actions.end(),
                                      [&](const ActionRow& a) { return a.id == state.armed; }))) {
        state.armed.clear();
    }
}

} // namespace sbx::client
