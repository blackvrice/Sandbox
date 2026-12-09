#pragma once
// Studio ↔ GenesyraIDE 연결 (IDE-P10-01, ADR-0235) — 사용자 설정 폴더의 우편함. 소켓 · 파이프 없이 (플랫폼 구현 하나), 원자적 파일로.
//
//   <dir> = <사용자 설정 폴더>/ipc (defaultIdeLinkDir)
//     ide-<id>.json   살아 있는 IDE 하나의 기록 {"format": "sandbox.ipc.ide", "version": 1, "id", "project" (절대 · 빈 = 프로젝트 없음),
//                     "heartbeatMs" (유닉스 ms — 벽시계, 도구이지 시뮬레이션이 아니다)}. kIdeHeartbeatSeconds 마다 다시 쓴다.
//                     kIdeStaleSeconds 넘게 그대로면 죽은 것으로 본다 (끝날 때 지운다 — 죽으면 남는다, sweepStale 이 1 분 뒤 지운다)
//     ide-<id>/       그 IDE 의 받은 편지함 — 요청 하나 = 파일 하나 "<보낸 ms 16 자리>-<차례>-<무작위>.json"
//                     {"format": "sandbox.ipc.request", "version": 1, "kind": "openFile", "project", "path" (프로젝트 기준 '/'), "line",
//                     "column" (1 부터 · 0 = 없음), "from"}. writeFileAtomic (.tmp → 이름 바꾸기) — 받는 쪽은 .json 만 읽고 읽은 것은 지운다
//
//   보안 — 폴더는 사용자 계정의 것 (다른 사용자는 쓰지 못한다 — 파이프 · 소켓의 OS 권한과 같은 선). 요청은 "파일 열기" 뿐이고, IDE 는
//   지금 연 프로젝트 안의 있는 파일만 연다 (절대 경로 · .. · 다른 프로젝트는 거절). 실행 · 저장 같은 명령은 받지 않는다 ([계획] 그때는 토큰)

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "foundation/types/Error.hpp"
#include "foundation/types/Types.hpp"

namespace sbx::editor::services {

inline constexpr u32 kIdeLinkVersion = 1;
inline constexpr double kIdeHeartbeatSeconds = 2.0;
inline constexpr double kIdeStaleSeconds = 6.0;
inline constexpr double kIdeSweepSeconds = 60.0;
inline constexpr usize kIdeInboxLimit = 32; // 한 번에 읽는 요청 수 (나머지는 다음에)

struct IdeOpenRequest {
    std::filesystem::path project; // 프로젝트 폴더 (절대)
    std::string path;              // 프로젝트 기준 '/' 경로
    u32 line = 0;                  // 1 부터 (0 = 줄 없음)
    u32 column = 0;                // 1 부터 (0 = 줄 처음)
    std::string from;              // 보낸 프로그램 ("GenesyraStudio") — 출력에 보인다
    bool operator==(const IdeOpenRequest&) const = default;
};

struct IdeInstance {
    std::string id;
    std::filesystem::path project;
    i64 heartbeatMs = 0;
};

// 유닉스 ms (벽시계)
[[nodiscard]] i64 nowUnixMs();
[[nodiscard]] std::filesystem::path defaultIdeLinkDir();
// 같은 폴더인가 (절대 · 정규화 — Windows 는 대소문자를 가리지 않는다)
[[nodiscard]] bool sameProjectPath(const std::filesystem::path& a, const std::filesystem::path& b);

// ---- 보내는 쪽 (Studio) ----
// 살아 있는 IDE (heartbeat 가 kIdeStaleSeconds 안) — 최근 것부터
[[nodiscard]] std::vector<IdeInstance> liveIdeInstances(const std::filesystem::path& dir, i64 nowMs);
// 그 프로젝트를 연 살아 있는 IDE (가장 최근)
[[nodiscard]] std::optional<IdeInstance> findIdeFor(const std::filesystem::path& dir, const std::filesystem::path& project, i64 nowMs);
// 요청을 그 IDE 의 받은 편지함에 — 쓴 파일
[[nodiscard]] Expected<std::filesystem::path> sendOpenRequest(const std::filesystem::path& dir, const IdeInstance& to,
                                                              const IdeOpenRequest& request, i64 nowMs);
// 살아 있는 IDE 가 없을 때 띄울 인자 (실행 파일 뒤) — --project <폴더> [--open <경로> [--line n [--column c]]] (path 가 비면 프로젝트만)
[[nodiscard]] std::vector<std::string> ideLaunchArgs(const IdeOpenRequest& request);

// Studio 의 "IDE 에서 열기" — 그 프로젝트를 연 살아 있는 IDE 가 있으면 요청을 보내고 (path 가 비면 보낼 것 없음 = AlreadyOpen), 없으면
// launch(ideLaunchArgs) 로 새 IDE 를 띄운다 (앱이 실행 파일 · 분리 띄우기를 안다)
enum class IdeOpenResult : u8 { Sent, Launched, AlreadyOpen };
using IdeLauncher = std::function<Expected<void>(const std::vector<std::string>& args)>;
[[nodiscard]] Expected<IdeOpenResult> openInIde(const std::filesystem::path& dir, const IdeOpenRequest& request, const IdeLauncher& launch,
                                                i64 nowMs);

// 요청 파일 글 · 읽기 (시험 · 받는 쪽)
[[nodiscard]] std::string formatOpenRequest(const IdeOpenRequest& request);
[[nodiscard]] Expected<IdeOpenRequest> parseOpenRequest(std::string_view json);

// ---- 받는 쪽 (GenesyraIDE) ----
class IdeLinkEndpoint {
public:
    struct Received {
        std::string file;                     // 받은 파일 이름
        std::optional<IdeOpenRequest> request; // 없으면 error
        std::string error;
    };

    // dir 아래 이 IDE 의 기록 · 받은 편지함 (id 는 무작위). 오래된 다른 기록은 지운다 (sweepStale)
    [[nodiscard]] static Expected<IdeLinkEndpoint> open(std::filesystem::path dir, i64 nowMs);
    IdeLinkEndpoint(IdeLinkEndpoint&& other) noexcept;
    IdeLinkEndpoint& operator=(IdeLinkEndpoint&& other) noexcept;
    IdeLinkEndpoint(const IdeLinkEndpoint&) = delete;
    IdeLinkEndpoint& operator=(const IdeLinkEndpoint&) = delete;
    ~IdeLinkEndpoint(); // 기록 · 받은 편지함을 지운다 (보내는 쪽이 곧 죽은 것으로 안다)

    // 기록을 쓴다 — 프로젝트가 바뀌었거나 heartbeat 가 kIdeHeartbeatSeconds 지났으면 (force = 늘). 쓴 때 true
    bool announce(const std::filesystem::path& project, i64 nowMs, bool force = false);
    // 받은 요청 (파일 이름 차례 = 보낸 차례, kIdeInboxLimit 개까지) — 읽은 파일은 지운다 (틀린 것도)
    [[nodiscard]] std::vector<Received> receive();
    [[nodiscard]] const std::string& id() const noexcept { return m_id; }
    [[nodiscard]] const std::filesystem::path& record() const noexcept { return m_record; }
    [[nodiscard]] const std::filesystem::path& inbox() const noexcept { return m_inbox; }

    // 죽은 IDE (heartbeat 가 kIdeSweepSeconds 넘게 그대로 · 읽지 못하는 기록) 의 기록 · 받은 편지함을 지운다 — 지운 수
    static usize sweepStale(const std::filesystem::path& dir, i64 nowMs);

private:
    IdeLinkEndpoint() = default;
    void close() noexcept;

    std::filesystem::path m_dir;
    std::string m_id;
    std::filesystem::path m_record;
    std::filesystem::path m_inbox;
    std::filesystem::path m_project;
    i64 m_lastAnnounce = 0;
    bool m_announced = false;
};

} // namespace sbx::editor::services
