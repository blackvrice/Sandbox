#pragma once
// 실행 파일 기준 데이터 폴더 (v0.5 M1-T4 — 배포 묶음, docs/20-CREATOR-ALPHA.md 7.7). 빌드는 저장소의 content/ · assets/
// 절대 경로를 실행 파일에 넣는다 (SBX_DEFAULT_*_DIR) — 그대로 zip 으로 옮기면 다른 PC 에서 찾지 못한다. 배포 묶음은
// 실행 파일 옆에 content/ · assets/ 를 둔다:
//
//   dataDir("content", 빌드 때 경로)  =  <실행 파일 폴더>/content 가 폴더면 그것, 아니면 빌드 때 경로 (개발 빌드)
//
// 실행 파일 경로: Windows GetModuleFileNameW, Linux /proc/self/exe, macOS _NSGetExecutablePath. 얻지 못하면 빈 경로 (그러면 늘
// 빌드 때 경로).
// 구현은 Axiontela 바이너리 패키지 — 여기서는 Genesyra 이름 (sbx::) 으로 전달만 한다 (ADR-0292).
#include <filesystem>

#include <axiontela/platform/AppPaths.hpp>
namespace sbx::io {
using axiontela::platform::dataDir;
using axiontela::platform::executablePath;
// 사용자 설정 폴더 (클라이언트 · Studio · GenesyraIDE 가 같이 — ADR-0221): SBX_CONFIG_DIR 이 있으면 그것, 아니면 플랫폼 기본
// (Windows %APPDATA% · macOS ~/Library/Application Support · $XDG_CONFIG_HOME · ~/.config) 아래 "sandbox" — 폴더 이름은 옛
// 설정을 그대로 읽게 바꾸지 않는다. 폴더를 만들지는 않는다
[[nodiscard]] inline std::filesystem::path userConfigDir() {
    return axiontela::platform::userConfigDir("sandbox", "SBX_CONFIG_DIR");
}
} // namespace sbx::io
