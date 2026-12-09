#pragma once
// [Axiontela 이전] SBX_USE_AXIONTELA=1 이면 Axiontela 로 전달하고, 0 이면 아래의 원래 구현을 쓴다 (feature/axiontela-integration).
#if SBX_USE_AXIONTELA
#include <filesystem>

#include <axiontela/platform/AppPaths.hpp>
namespace sbx::io {
using axiontela::platform::dataDir;
using axiontela::platform::executablePath;
// Sandbox 의 설정 폴더: SBX_CONFIG_DIR 이 있으면 그것, 아니면 플랫폼 기본 아래 "sandbox" (옛 구현과 같은 결과)
[[nodiscard]] inline std::filesystem::path userConfigDir() {
    return axiontela::platform::userConfigDir("sandbox", "SBX_CONFIG_DIR");
}
} // namespace sbx::io
#else
// 실행 파일 기준 데이터 폴더 (v0.5 M1-T4 — 배포 묶음, docs/20-CREATOR-ALPHA.md 7.7). 빌드는 저장소의 content/ · assets/
// 절대 경로를 실행 파일에 넣는다 (SBX_DEFAULT_*_DIR) — 그대로 zip 으로 옮기면 다른 PC 에서 찾지 못한다. 배포 묶음은
// 실행 파일 옆에 content/ · assets/ 를 둔다:
//
//   dataDir("content", 빌드 때 경로)  =  <실행 파일 폴더>/content 가 폴더면 그것, 아니면 빌드 때 경로 (개발 빌드)
//
// 실행 파일 경로: Windows GetModuleFileNameW (windows.h 없이 선언 — Console.cpp 와 같다), Linux /proc/self/exe, macOS
// _NSGetExecutablePath. 얻지 못하면 빈 경로 (그러면 늘 빌드 때 경로).

#include <filesystem>
#include <string_view>

namespace sbx::io {

[[nodiscard]] std::filesystem::path executablePath();

[[nodiscard]] std::filesystem::path dataDir(std::string_view name, const std::filesystem::path& buildDefault);

// 사용자 설정 폴더 (클라이언트 · Studio · GenesyraIDE 가 같이 — ADR-0221 에서 클라이언트의 defaultConfigRoot 를 옮겼다, 규칙 그대로):
// SBX_CONFIG_DIR 이 있으면 그것, Windows %APPDATA%/sandbox, macOS ~/Library/Application Support/sandbox,
// 그 밖 $XDG_CONFIG_HOME/sandbox · ~/.config/sandbox, 모두 없으면 임시 폴더/sandbox-config. 폴더를 만들지는 않는다
[[nodiscard]] std::filesystem::path userConfigDir();

} // namespace sbx::io
#endif // SBX_USE_AXIONTELA
