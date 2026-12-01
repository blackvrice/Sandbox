#pragma once
// SandboxIDE 사용자 설정 (IDE-P3-07 · P3-08, ADR-0221) — 사용자 설정 폴더의 ide.json (io::userConfigDir — 클라이언트 · Studio 와 같은
// 폴더, 파일은 따로). 게임 프로젝트 데이터는 쓰지 않는다.
//
//   {"format": "sandbox.ide.settings", "version": 1,
//    "recentProjects": [{"path": "...", "name": "...", "sandbox": true, "openedAt": "2026-11-30T09:12:03Z"}],
//    "theme": "dark", "layoutVersion": 1, "layout": "<DockWorkspace::save 바이트의 16 진수>", "runConfig": "2 latency=80",
//    "reopenLast": false, "recovery": true, "toolbar": true}
//
//   reopenLast · recovery 는 설정 화면 (IDE-P3-10, ADR-0228), toolbar 는 툴바 (IDE-P3-06, ADR-0229) 가 더했다 — 없으면 기본값 (판은 그대로 1: 더한 열쇠만, 옛 IDE 는 무시한다)
//
//   최근       연 것이 맨 앞, 같은 폴더는 하나, 10 개까지. 읽을 때 없어진 폴더는 missing (지우지 않는다 — 외장 디스크)
//   깨진 파일  옆으로 옮기고 (ide.json.broken) 기본값 + 경고. 더 새 판이면 읽기만 하고 덮어쓰지 않는다 (경고)
//   파일 없음  file 이 비면 읽지도 쓰지도 않는다 (헤드리스 시험 · --no-settings)

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "foundation/types/Error.hpp"

namespace sbx::ide::services {

struct IdeRecent {
    std::filesystem::path dir;
    std::string name;
    bool sandbox = false;  // sandbox.project.json 이 있는 프로젝트 (아니면 그냥 폴더)
    std::string openedAt;  // UTC "2026-11-30T09:12:03Z"
    bool missing = false;  // 읽을 때 폴더가 없었다
};

class IdeSettings {
public:
    static constexpr usize kMaxRecent = 10;
    static constexpr int kVersion = 1;

    IdeSettings() = default;
    explicit IdeSettings(std::filesystem::path file) : m_file(std::move(file)) {}

    void load(); // 경고는 takeWarnings
    Expected<void> save() const;
    [[nodiscard]] const std::filesystem::path& file() const noexcept { return m_file; }

    void remember(const std::filesystem::path& dir, std::string name, bool sandbox);
    void forget(const std::filesystem::path& dir);
    [[nodiscard]] const std::vector<IdeRecent>& recent() const noexcept { return m_recent; }

    [[nodiscard]] const std::string& theme() const noexcept { return m_theme; }
    void setTheme(std::string theme) { m_theme = std::move(theme); }
    // 배치 (DockWorkspace::save 바이트) 와 그 판 — 패널을 더하거나 빼면 IDE 가 판을 올리고, 다른 판의 배치는 쓰지 않는다
    [[nodiscard]] const std::vector<std::byte>& layout() const noexcept { return m_layout; }
    [[nodiscard]] u32 layoutVersion() const noexcept { return m_layoutVersion; }
    void setLayout(std::vector<std::byte> layout, u32 version) {
        m_layout = std::move(layout);
        m_layoutVersion = version;
    }

    // 테스트 세션 구성 글 (IdeRunConfig — 비면 기본 "2")
    [[nodiscard]] const std::string& runConfig() const noexcept { return m_runConfig; }
    void setRunConfig(std::string text) { m_runConfig = std::move(text); }

    // 최근 목록을 비운다 (설정 화면의 일)
    void clearRecent() { m_recent.clear(); }

    // 시작할 때 마지막 프로젝트 다시 열기 (명령줄 --project 가 없을 때) · 작업 복구 (ADR-0225 의 복구본) 켜기
    [[nodiscard]] bool reopenLast() const noexcept { return m_reopenLast; }
    void setReopenLast(bool on) noexcept { m_reopenLast = on; }
    [[nodiscard]] bool recovery() const noexcept { return m_recovery; }
    void setRecovery(bool on) noexcept { m_recovery = on; }
    [[nodiscard]] bool toolbar() const noexcept { return m_toolbar; } // 툴바 보이기
    void setToolbar(bool on) noexcept { m_toolbar = on; }

    [[nodiscard]] std::vector<std::string> takeWarnings();

private:
    std::filesystem::path m_file;
    std::vector<IdeRecent> m_recent;
    std::string m_theme;
    std::vector<std::byte> m_layout;
    u32 m_layoutVersion = 0;
    std::string m_runConfig;
    bool m_reopenLast = false;
    bool m_recovery = true;
    bool m_toolbar = true;
    bool m_readOnly = false; // 더 새 판 — 덮어쓰지 않는다
    std::vector<std::string> m_warnings;
};

// 새 Sandbox 프로젝트 (IDE-P3-07) — sbx new 와 같은 core::createProject (빈 월드 · 엔진 컴포넌트 카탈로그 · 이 빌드의 엔진 판).
// dir 은 없거나 비어 있어야 한다 (덮어쓰지 않는다). name 이 비면 gameId 의 마지막 마디
[[nodiscard]] Expected<void> createSandboxProject(const std::filesystem::path& dir, std::string_view gameId, std::string_view name = {});

} // namespace sbx::ide::services
