#pragma once
// Player 모드 화면의 상태 · 행동 (v0.8 NG-03 — docs/25-STUDIO-ARCHITECTURE.md 12장, ADR-0121): 받는 사람의 홈 (최근 게임 · 게임 파일
// 열기) 과 열지 못했을 때의 오류 화면 (무엇이 · 무엇을 하면 · 자세히 · 보고 묶음 만들기). 그리기는 GraphicsUI 화면 (PlayerScreen —
// 예전 ImGui 화면은 지웠다, ADR-0288). 화면은 고른 일만 돌려준다 — 여는 일 · 보고 묶음은 PlayerApplication.

#include <filesystem>
#include <string>

#include "appservices/PlayerLibrary.hpp"

namespace sbx::client {

struct PlayerHomeState {
    std::string message; // 결과 줄 (홈)
    bool failed = false;
    std::string reportPath; // 오류 화면에서 만든 보고 묶음
};

struct PlayerAction {
    enum class Kind : u8 { OpenGame, Forget, MakeReport, Back, Quit };
    Kind kind = Kind::OpenGame;
    std::filesystem::path path;
};

} // namespace sbx::client
