#pragma once
// Studio 레이아웃 (v0.8 M6-T6 — docs/25-STUDIO-ARCHITECTURE.md 4장, ADR-0114 · UI-R2-07 ADR-0178 · UI-R10-04 ADR-0290). GraphicsUI
// Dock 작업 공간의 배치 (DockLayout 저장 바이트 "GUIDOCK") 를 사용자 설정 폴더 studio/layouts/<이름>.guidock 에. 바이트의 뜻은
// 모른다 (GraphicsUI 를 모른다) — 크기 · 머리 글자만 보고, 모양 검사는 DockLayout::restore. 복원이 거절하면 앱이 quarantineDock
// 으로 옆에 옮긴다.
//
//   이름       [a-z0-9_-] 1 ~ 32 자 (파일 이름 그대로 — 대소문자 · 경로 문자 없음). "default" = 기본
//              (파일이 없으면 그 이름의 프리셋 — 앱의 몫)
//   지금 것    studio.json "layout" (StudioSettings — 없거나 틀린 이름이면 default). 다른 이름을 고르면 바뀐다
//   깨진 파일  16 KiB 넘음 · "GUIDOCK" 으로 시작하지 않음 → "<이름>.guidock.broken" 으로 옮기고 프리셋 + 경고 (M1-T3 의 규칙)
//   폴더가 비면 (안전 모드) 아무 파일도 읽거나 쓰지 않는다 — 이 실행만 프리셋
//   예전 배치  ImGui 셸의 <이름>.ini (ImGui 창 배치 텍스트 — ADR-0289 로 ImGui 가 없다) 는 읽지 않는다. retireLegacyLayouts 가
//              <이름>.ini.old 로 한 번 옮긴다 (지우지 않는다 — 형식이 달라 .guidock 으로 바꿀 수 없다)

#include <cstddef>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "foundation/types/Error.hpp"

namespace sbx::editor::services {

class LayoutService {
public:
    static constexpr std::string_view kDefault = "default";
    static constexpr usize kMaxName = 32;
    // GraphicsUI dock_layout_byte_limit 과 같다 (editor/gui/StudioWorkspace 가 static_assert)
    static constexpr usize kMaxDockBytes = 16 * 1024;
    static constexpr std::string_view kDockMagic = "GUIDOCK";

    // folder = <설정 폴더>/studio/layouts, settingsFile = studio.json (비면 지금 레이아웃을 기억하지 않는다), active =
    // studio.json 에서 읽은 이름 (틀리면 default + 경고)
    LayoutService(std::filesystem::path folder, std::filesystem::path settingsFile, std::string active);

    [[nodiscard]] static bool isName(std::string_view name) noexcept;

    [[nodiscard]] bool enabled() const noexcept { return !m_folder.empty(); }
    [[nodiscard]] const std::string& active() const noexcept { return m_active; }
    [[nodiscard]] std::filesystem::path dockFileFor(std::string_view name) const;
    // GraphicsUI 배치 바이트 같은가 — 1 ~ kMaxDockBytes, "GUIDOCK" 로 시작 (나머지 모양은 DockLayout::restore 가 본다)
    [[nodiscard]] static bool isDockBytes(std::span<const std::byte> bytes) noexcept;
    // default + 저장된 이름들 (이름 순 — .guidock 이 있는 이름)
    [[nodiscard]] std::vector<std::string> names() const;

    // 예전 ImGui 배치 옮기기 (UI-R10-04) — 폴더의 *.ini 를 *.ini.old 로 (같은 이름의 .old 는 바꾼다). 옮긴 파일들 (옮긴 뒤 이름 —
    // 앱이 알린다). 옮기지 못한 파일은 경고. 안전 모드 · 없는 폴더 · .ini 가 없으면 아무 것도 하지 않는다 (한 번 옮기면 끝)
    [[nodiscard]] std::vector<std::filesystem::path> retireLegacyLayouts();

    // 다른 레이아웃으로 (없는 파일 = 그 이름의 프리셋에서 시작해 그 이름으로 저장된다). 지금 것을 기억한다
    Expected<void> select(std::string_view name);

    // 지금 레이아웃의 GraphicsUI 배치 (없으면 nullopt = 프리셋으로 시작, 깨졌으면 옮기고 nullopt + 경고)
    [[nodiscard]] std::optional<std::vector<std::byte>> loadDock();
    // 지금 레이아웃에 쓴다. 같은 바이트면 쓰지 않는다
    Expected<void> saveDock(std::span<const std::byte> bytes);
    // 복원이 거절한 지금 레이아웃의 .guidock → .guidock.broken + 경고 (why = 거절 까닭)
    void quarantineDock(std::string_view why);

    // 깨진 파일 · 기억 실패 같은 경고 — 꺼내면 비운다
    [[nodiscard]] std::vector<std::string> takeWarnings();

private:
    void remember();
    // file → file.broken (경고 한 줄)
    void moveAside(const std::filesystem::path& file, std::string_view why);

    std::filesystem::path m_folder;
    std::filesystem::path m_settingsFile;
    std::string m_active;
    std::vector<std::string> m_warnings;
    std::string m_dockFor;               // m_lastDock 이 어느 이름의 것인가 (지금 이름이 바뀌면 다르다)
    std::vector<std::byte> m_lastDock;   // 마지막으로 쓰거나 읽은 그 이름의 배치 바이트
};

} // namespace sbx::editor::services
