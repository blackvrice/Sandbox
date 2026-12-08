#pragma once
// 사용자 설정 · 안전 모드 (v0.5 M1-T3 — docs/20-CREATOR-ALPHA.md 7.5). 게임 데이터가 아니라 사람의 것 — 프로젝트 ·
// 패키지 밖의 설정 폴더 (ADR-0083):
//
//   설정 폴더   SBX_CONFIG_DIR, 아니면 Windows %APPDATA%\sandbox, macOS ~/Library/Application Support/sandbox,
//               그 밖 $XDG_CONFIG_HOME/sandbox · ~/.config/sandbox
//     client.json   {"schemaVersion": 1, "uiScale": 1.0, "updateCheck": true, "updateFeed": "<파일>", "locale": "ko"}
//                   — 모두 선택. locale = 게임 UI 문자열 표의 로케일 (v0.7 M4-T1 — --locale 이 이긴다, 없으면 OS),
//                   "fonts": ["<파일>", …] = 대체 폰트 (v0.7 M4-T2 — --font 뒤 · OS 기본 앞, 8 개까지),
//                   "gameUiScale": 0.75~2 = 게임 UI 배율 (v0.7 M4-T4 — offset · size · gap · 여백 · 글꼴 · 테두리에
//                   곱한다,
//                   --game-ui-scale 이 이긴다. 좌표는 논리 단위라 DPI 는 따로 — 프레임버퍼 배율)
//                   "audio": {"master" · "sfx" · "ambient" · "ui": 0 ~ 1} = 버스 볼륨 시작 값 (v0.12 RT-06-15 — client
//                   스크립트 ctx.setVolume 이 그 위에 바꾼다, 저장하지 않는다)
//                   uiScale 0.5~3 (GraphicsUI — DPI 배율에 곱한다), updateCheck false 면 새 버전 알림을 끈다, updateFeed =
//                   릴리스 피드 파일 (ReleaseFeed.hpp — --update-feed 가 이긴다). 모르는 키는 경고 (새 클라이언트가
//                   쓴 키일 수 있다)
//     input.json    키 바인딩 (settings/input.json 형식 — 기본 바인딩 위, --input 아래)
//
//   깨진 파일 (JSON 이 아니다 · 타입 · 범위) 은 같은 폴더의 "<이름>.broken-<UTC yyyyMMdd-HHmmss>" 로 옮기고 알림,
//   기본값으로 시작한다. 더 새 schemaVersion 은 옮기지 않고 읽지도 않는다 (새 클라이언트의 파일 — 알림만).
//   --safe-mode: 둘 다 읽지 않는다 (옮기지도 않는다), UI 배율 1, 패키지 캐시는 빈 임시 폴더 (main 이 정한다).

#include <array>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "foundation/types/Error.hpp"
#include "platform/common/ActionMap.hpp"

namespace sbx::client {

inline constexpr std::string_view kClientSettingsFile = "client.json";
inline constexpr std::string_view kUserInputFile = "input.json";
inline constexpr u32 kClientSettingsVersion = 1;
inline constexpr f32 kMinUiScale = 0.5f;
inline constexpr f32 kMaxUiScale = 3.f;
inline constexpr f32 kMinGameUiScale = 0.75f; // v0.7 M4-T4 (20 5장 — UI 배율 0.75 ~ 2.0)
inline constexpr f32 kMaxGameUiScale = 2.f;

struct ClientSettings {
    f32 uiScale = 1.f;
    bool updateCheck = true;
    std::string updateFeed;         // 비면 없음
    std::string locale;             // 비면 OS 로케일 (v0.7 M4-T1)
    std::vector<std::string> fonts; // 대체 폰트 파일 (v0.7 M4-T2 — 차례대로)
    f32 gameUiScale = 1.f;          // 게임 UI 배율 (v0.7 M4-T4)
    // 오디오 버스 볼륨 (v0.12 RT-06-15) — "audio": {"master" · "sfx" · "ambient" · "ui": 0 ~ 1}, platform::AudioBus
    // 차례
    std::array<f32, 4> busVolume{1.f, 1.f, 1.f, 1.f};
};

struct ClientSettingsParse {
    ClientSettings settings;           // errors 가 비었을 때만 믿는다
    std::vector<std::string> errors;   // 깨짐 — 옮긴다
    std::vector<std::string> warnings; // 모르는 키
    bool newerVersion = false;         // 더 새 schemaVersion — 옮기지 않고 기본값
};

[[nodiscard]] ClientSettingsParse parseClientSettings(std::string_view jsonText);

[[nodiscard]] std::filesystem::path defaultConfigRoot();

// 깨진 설정 파일을 같은 폴더의 "<이름>.broken-<UTC>" 로 옮긴다 (같은 초면 -2 …). 옮긴 경로
[[nodiscard]] Expected<std::filesystem::path> moveAside(const std::filesystem::path& file);

struct UserSettings {
    ClientSettings settings;
    std::optional<platform::ActionMap> input; // <설정 폴더>/input.json 이 있고 성했을 때
    std::vector<std::string> notices;         // 사람에게 보일 알림 (깨진 파일을 옮김 · 더 새 판 · 모르는 키)
};

// 설정 폴더를 읽는다. 없는 파일은 기본값 (알림 없음)
[[nodiscard]] UserSettings loadUserSettings(const std::filesystem::path& configRoot);

} // namespace sbx::client
