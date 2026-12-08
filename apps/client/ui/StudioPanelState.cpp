#include "apps/client/ui/StudioPanelState.hpp"

#include <algorithm>
#include <format>

#include "network/server/CommandValidator.hpp"

namespace sbx::client {

namespace {
constexpr u8 kOwner = 4;
} // namespace

void PanelState::pushFrame(f64 ms) noexcept {
    frameMs[head] = static_cast<float>(ms);
    head = (head + 1) % kHistory;
    count = std::min(count + 1, kHistory);
}

std::string_view roleLabel(u8 role) noexcept {
    switch (role) {
    case 0:
        return "observer (관찰)";
    case 1:
        return "player (플레이어)";
    case 2:
        return "editor (편집)";
    case 3:
        return "admin (관리)";
    case 4:
        return "owner (주인)";
    default:
        return "?";
    }
}

bool canAssignRole(u8 me, u8 target, u8 role) noexcept {
    if (me > kOwner || target > kOwner || role > kOwner) {
        return false;
    }
    return net::roleCanAssign(static_cast<net::Role>(me), static_cast<net::Role>(target), static_cast<net::Role>(role));
}

std::string worldModeLine(const WorldOpsInfo& info) {
    switch (info.mode) {
    case 1:
        return std::format("기록 중 '{}' — {} call", info.modeName, info.replayCall);
    case 2:
        return std::format("재생 '{}' {}/{} call · 해시 {} {}{}", info.modeName, info.replayCall, info.replayCalls,
                           info.hashesChecked, info.mismatch ? "불일치!" : "일치",
                           info.replayPaused ? " · 멈춤" : std::format(" · ×{}", info.replaySpeed));
    case 3:
        return "테스트 플레이 — 멈추면 편집 월드로";
    default:
        return "보통";
    }
}

} // namespace sbx::client
