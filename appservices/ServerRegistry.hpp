#pragma once
// 띄운 서버의 기록 — genesyra server start · stop · list (APP-E-03, ADR-0245) · GenesyraHub 의 서버 목록 (APP-E-01, ADR-0246 —
// tools/genesyra 에서 GenesyraAppServices 로 옮겼다). <사용자 설정 폴더>/servers/ 에 서버 이름마다:
//
//   <이름>.json   기록 — pid · 포트 · 대상 · 멈춤 파일 (genesyra 가 쓴다, 원자적으로)
//   <이름>.ready  GenesyraServer --ready-file 이 듣기 시작하면 쓴다 — {"port": 실제 포트, "world": 이름}
//   <이름>.stop   genesyra server stop 이 만든다 — GenesyraServer --stop-file 이 보고 깨끗이 멈춘 뒤 지운다
//
// 같은 사용자의 프로그램끼리만 (권한은 사용자 폴더 그대로 — PLATFORM_SECURITY). 프로세스가 살아 있는지는 pid 로 (proc::processAlive).

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "foundation/types/Error.hpp"

namespace sbx::apps {

struct ServerRecord {
    std::string name;
    u64 pid = 0;
    u16 port = 0;
    std::string target; // 프로젝트 폴더 · .sbpkg (절대 경로, UTF-8)
    std::string world;  // 서버가 알린 월드 이름
};

[[nodiscard]] std::filesystem::path serverStateDir(); // <userConfigDir>/servers
[[nodiscard]] std::filesystem::path serverRecordPath(const std::filesystem::path& dir, const std::string& name);
[[nodiscard]] std::filesystem::path serverReadyPath(const std::filesystem::path& dir, const std::string& name);
[[nodiscard]] std::filesystem::path serverStopPath(const std::filesystem::path& dir, const std::string& name);

[[nodiscard]] Expected<void> writeServerRecord(const std::filesystem::path& dir, const ServerRecord& r);
[[nodiscard]] Expected<ServerRecord> readServerRecord(const std::filesystem::path& dir, const std::string& name);
// 폴더의 기록 전부 (이름 순). 읽지 못한 파일은 건너뛴다
[[nodiscard]] std::vector<ServerRecord> listServerRecords(const std::filesystem::path& dir);
void removeServerFiles(const std::filesystem::path& dir, const std::string& name); // 기록 · 준비 · 멈춤 파일

// 멈춤 요청 — 멈춤 파일을 원자적으로 쓴다. GenesyraServer --stop-file 이 보고 Ctrl+C 처럼 깨끗이 끝낸 뒤 지운다 (genesyra server stop · Hub)
[[nodiscard]] Expected<void> requestServerStop(const std::filesystem::path& dir, const std::string& name);

// 준비 파일 (GenesyraServer 가 쓴 것) — {"port", "world"}. 아직 없거나 덜 쓰였으면 nullopt
struct ServerReady {
    u16 port = 0;
    std::string world;
};
[[nodiscard]] std::optional<ServerReady> readServerReady(const std::filesystem::path& file);

} // namespace sbx::apps
