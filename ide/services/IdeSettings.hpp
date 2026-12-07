#pragma once
// GenesyraIDE 사용자 설정 (IDE-P3-07 · P3-08, ADR-0221) — 사용자 설정 폴더의 ide.json (io::userConfigDir — 클라이언트 · Studio 와 같은
// 폴더, 파일은 따로). 게임 프로젝트 데이터는 쓰지 않는다.
//
//   {"format": "sandbox.ide.settings", "version": 1,
//    "recentProjects": [{"path": "...", "name": "...", "sandbox": true, "openedAt": "2026-11-30T09:12:03Z",
//                        "files": ["scripts/a.sbs", ...], "open": ["scripts/a.sbs", ...], "active": "scripts/a.sbs"}],
//    "theme": "dark", "layoutVersion": 1, "layout": "<DockWorkspace::save 바이트의 16 진수>", "runConfig": "2 latency=80",
//    "reopenLast": false, "recovery": true, "toolbar": true, "reopenFiles": true, "autoReload": true,
//    "autoClose": true}
//
//   reopenLast · recovery 는 설정 화면 (IDE-P3-10, ADR-0228), toolbar 는 툴바 (IDE-P3-06, ADR-0229), 최근 프로젝트의 files · open · active 와
//   reopenFiles 는 최근 파일 (IDE-P4-09, ADR-0230), autoReload 는 바깥 변경 (IDE-P4-04, ADR-0232),
//   autoClose 는 편집 도움 (IDE-P5-04, ADR-0233) 이 더했다 — 없으면 기본값 (판은 그대로 1: 더한 열쇠만, 옛 IDE 는 무시한다)
//
//   최근       연 것이 맨 앞, 같은 폴더는 하나, 10 개까지. 읽을 때 없어진 폴더는 missing (지우지 않는다 — 외장 디스크)
//   최근 파일  프로젝트마다 (그 최근 항목 안 — 최근 목록에서 빠지면 같이 잊는다). 프로젝트 기준 '/' 경로, 연 것이 맨 앞, 15 개까지.
//              open · active = 마지막으로 열려 있던 탭 (차례 그대로 · 32 개까지) 과 그중 지금 문서 — 다시 열 때 그대로 (reopenFiles)
//              절대 경로 · '..' 마디 · 빈 글은 읽지 않는다 (여는 쪽도 checkProjectEdit 로 다시 거른다)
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
    std::vector<std::string> files; // 최근 파일 (프로젝트 기준 '/' 경로, 연 것이 맨 앞)
    std::vector<std::string> open;  // 마지막으로 열려 있던 파일 (탭 차례)
    std::string active;             // 그중 지금 문서 (없으면 빈 글)
};

class IdeSettings {
public:
    static constexpr usize kMaxRecent = 10;
    static constexpr usize kMaxRecentFiles = 15; // 프로젝트마다
    static constexpr usize kMaxOpenFiles = 32;   // 다시 열 탭
    static constexpr int kVersion = 1;

    IdeSettings() = default;
    explicit IdeSettings(std::filesystem::path file) : m_file(std::move(file)) {}

    void load(); // 경고는 takeWarnings
    // 읽기만 — 깨진 파일을 옆으로 옮기지 않는다 (다른 프로그램 — GenesyraHub, APP-E-01 · ADR-0246). 경고는 같다
    void loadReadOnly();
    Expected<void> save() const;
    [[nodiscard]] const std::filesystem::path& file() const noexcept { return m_file; }

    void remember(const std::filesystem::path& dir, std::string name, bool sandbox);
    void forget(const std::filesystem::path& dir);
    [[nodiscard]] const std::vector<IdeRecent>& recent() const noexcept { return m_recent; }
    // 그 폴더의 최근 항목 (최근 목록에 없으면 nullptr)
    [[nodiscard]] const IdeRecent* project(const std::filesystem::path& dir) const;

    // 최근 파일 (IDE-P4-09, ADR-0230) — dir 이 최근 목록에 있어야 한다 (없으면 아무 일 없음 — openProject 가 먼저 remember 한다).
    // rel = 프로젝트 기준 '/' 경로
    void rememberFile(const std::filesystem::path& dir, std::string_view rel);       // 맨 앞으로 (같은 것은 하나)
    void forgetFile(const std::filesystem::path& dir, std::string_view rel);         // rel 과 그 아래 (최근 · 열린 목록 모두)
    void moveFile(const std::filesystem::path& dir, std::string_view from, std::string_view to); // from (과 그 아래) → to (이름 바꾸기 · 옮기기)
    void clearRecentFiles(const std::filesystem::path& dir);
    void setOpenFiles(const std::filesystem::path& dir, std::vector<std::string> open, std::string active); // 마지막 탭들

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
    [[nodiscard]] bool reopenFiles() const noexcept { return m_reopenFiles; } // 프로젝트를 열 때 마지막 탭 다시 열기
    void setReopenFiles(bool on) noexcept { m_reopenFiles = on; }
    [[nodiscard]] bool autoReload() const noexcept { return m_autoReload; } // 바깥에서 바뀐 파일을 곧 다시 읽기 (고치지 않은 문서만)
    void setAutoReload(bool on) noexcept { m_autoReload = on; }
    [[nodiscard]] bool autoClose() const noexcept { return m_autoClose; } // 괄호 · 따옴표 자동 닫기
    void setAutoClose(bool on) noexcept { m_autoClose = on; }

    [[nodiscard]] std::vector<std::string> takeWarnings();

private:
    IdeRecent* find(const std::filesystem::path& dir);

    std::filesystem::path m_file;
    std::vector<IdeRecent> m_recent;
    std::string m_theme;
    std::vector<std::byte> m_layout;
    u32 m_layoutVersion = 0;
    std::string m_runConfig;
    bool m_reopenLast = false;
    bool m_recovery = true;
    bool m_toolbar = true;
    bool m_reopenFiles = true;
    bool m_autoReload = true;
    bool m_autoClose = true;
    bool m_readOnly = false; // 더 새 판 — 덮어쓰지 않는다
    bool m_moveBrokenAside = true; // loadReadOnly 가 끈다
    std::vector<std::string> m_warnings;
};

// 새 Genesyra 프로젝트 (IDE-P3-07) — sbx new 와 같은 core::createProject (빈 월드 · 엔진 컴포넌트 카탈로그 · 이 빌드의 엔진 판).
// dir 은 없거나 비어 있어야 한다 (덮어쓰지 않는다). name 이 비면 gameId 의 마지막 마디
[[nodiscard]] Expected<void> createSandboxProject(const std::filesystem::path& dir, std::string_view gameId, std::string_view name = {});

} // namespace sbx::ide::services
