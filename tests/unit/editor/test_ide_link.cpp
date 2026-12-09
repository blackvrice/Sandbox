// Studio ↔ GenesyraIDE 연결 (IDE-P10-01, ADR-0235) — 사용자 설정 폴더의 우편함 (IDE 기록 · 받은 편지함). 요청 글 · 판 · 거절, 기록 ·
// heartbeat · 죽은 것 치우기, 보내기 · 받기 (차례 · 쓰는 중 · 틀린 파일), "IDE 에서 열기" (보내기 · 띄우기 · 이미 열림).

#include <doctest/doctest.h>

#include <filesystem>
#include <format>
#include <fstream>
#include <random>
#include <string>
#include <vector>

#include "editor/services/IdeLink.hpp"

using namespace sbx;
using namespace sbx::editor::services;
namespace fs = std::filesystem;

namespace {

struct TempDir {
    fs::path path;
    TempDir() {
        std::random_device rd;
        path = fs::temp_directory_path() / std::format("sbx_idelink_{:08x}", rd());
        fs::create_directories(path);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};

void writeText(const fs::path& p, std::string_view text) {
    std::ofstream(p, std::ios::binary) << text;
}

usize countFiles(const fs::path& dir) {
    usize n = 0;
    std::error_code ec;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        ++n;
    }
    return n;
}

} // namespace

TEST_SUITE("editor") {
    TEST_CASE("ide link (ADR-0235): 요청 글 왕복 · 판 · 거절 · 띄울 인자") {
        IdeOpenRequest q;
        q.project = fs::path(u8"D:/게임/proj");
        q.path = "content/a/scripts/b.ts";
        q.line = 12;
        q.column = 3;
        q.from = "GenesyraStudio";
        const auto back = parseOpenRequest(formatOpenRequest(q));
        REQUIRE(back.has_value());
        CHECK(*back == q);

        CHECK_FALSE(parseOpenRequest("{}").has_value());
        CHECK_FALSE(parseOpenRequest("not json").has_value());
        const auto v2 = parseOpenRequest(R"({"format":"sandbox.ipc.request","version":2,"kind":"openFile","project":"p","path":"a"})");
        REQUIRE_FALSE(v2.has_value());
        CHECK(v2.error().code == ErrorCode::VersionMismatch);
        const auto run = parseOpenRequest(R"({"format":"sandbox.ipc.request","version":1,"kind":"run","project":"p","path":"a"})");
        REQUIRE_FALSE(run.has_value());
        CHECK(run.error().code == ErrorCode::Unsupported); // 파일 열기 말고는 받지 않는다
        CHECK_FALSE(parseOpenRequest(R"({"format":"sandbox.ipc.request","version":1,"kind":"openFile","project":"p","path":"a","line":-1})").has_value());
        CHECK_FALSE(parseOpenRequest(R"({"format":"sandbox.ipc.request","version":1,"kind":"openFile","project":"","path":"a"})").has_value());

        CHECK(ideLaunchArgs(q) == std::vector<std::string>{"--project", "D:/게임/proj", "--open", "content/a/scripts/b.ts", "--line", "12", "--column", "3"});
        q.column = 0;
        CHECK(ideLaunchArgs(q) == std::vector<std::string>{"--project", "D:/게임/proj", "--open", "content/a/scripts/b.ts", "--line", "12"});
        q.path.clear();
        CHECK(ideLaunchArgs(q) == std::vector<std::string>{"--project", "D:/게임/proj"});

        CHECK(sameProjectPath("C:/a/b", "C:/a/b/"));
        CHECK(sameProjectPath("C:/a/./b", "C:/a/b"));
        CHECK_FALSE(sameProjectPath("C:/a/b", "C:/a/c"));
        CHECK_FALSE(sameProjectPath("", ""));
#ifdef _WIN32
        CHECK(sameProjectPath("C:/A/B", "c:/a/b"));
#endif
    }

    TEST_CASE("ide link (ADR-0235): 기록 · heartbeat · 살아 있는 IDE · 죽은 것 치우기 · 끝나면 지운다") {
        TempDir t;
        const fs::path project = t.path / "proj";
        fs::create_directories(project);
        const i64 now = 1'000'000;
        fs::path record;
        fs::path inbox;
        {
            auto e = IdeLinkEndpoint::open(t.path, now);
            REQUIRE(e.has_value());
            record = e->record();
            inbox = e->inbox();
            CHECK(fs::exists(record));
            CHECK(fs::is_directory(inbox));
            // 프로젝트 없음 — 살아 있지만 그 프로젝트의 IDE 는 아니다
            REQUIRE(liveIdeInstances(t.path, now).size() == 1);
            CHECK_FALSE(findIdeFor(t.path, project, now).has_value());
            // 프로젝트를 알리면 곧 (heartbeat 전이어도)
            CHECK(e->announce(project, now + 100));
            CHECK_FALSE(e->announce(project, now + 200)); // 같은 프로젝트 · heartbeat 전 — 쓰지 않는다
            const auto found = findIdeFor(t.path, project, now + 200);
            REQUIRE(found.has_value());
            CHECK(found->id == e->id());
            // heartbeat 가 kIdeStaleSeconds 넘게 그대로면 죽은 것
            CHECK_FALSE(findIdeFor(t.path, project, now + 100 + 7000).has_value());
            CHECK(e->announce(project, now + 100 + 2500)); // heartbeat
            CHECK(findIdeFor(t.path, project, now + 100 + 7000).has_value());
            // 1 분 넘은 다른 IDE 기록은 새 IDE 가 열 때 치운다
            auto old = IdeLinkEndpoint::open(t.path, now);
            REQUIRE(old.has_value());
            const fs::path oldRecord = old->record();
            const fs::path oldInbox = old->inbox();
            // 끝내지 않고 죽은 것처럼 — 기록을 옛 heartbeat 로 남긴다
            fs::copy_file(oldRecord, t.path / "keep.json");
            old = IdeLinkEndpoint::open(t.path, now); // 옮겨 담기 = 앞 것 닫기 (기록 지움)
            CHECK_FALSE(fs::exists(oldRecord));
            fs::create_directories(oldInbox);
            fs::rename(t.path / "keep.json", oldRecord);
            CHECK(IdeLinkEndpoint::sweepStale(t.path, now + 30'000) == 0);
            CHECK(IdeLinkEndpoint::sweepStale(t.path, now + 61'000) == 2); // 죽은 것 + 옮겨 담은 old (둘 다 heartbeat 가 now)
            CHECK_FALSE(fs::exists(oldRecord));
            CHECK_FALSE(fs::exists(oldInbox));
            CHECK(fs::exists(record)); // 이 IDE 는 heartbeat 가 now + 2600 — 1 분 안
            // 다른 판의 기록 (읽지 못함) 은 파일 시각이 새로우면 그대로
            writeText(t.path / "ide-future.json", R"({"format":"sandbox.ipc.ide","version":9,"id":"future"})");
            CHECK(IdeLinkEndpoint::sweepStale(t.path, now + 61'000) == 0);
            CHECK(fs::exists(t.path / "ide-future.json"));
        }
        // 끝나면 기록 · 받은 편지함을 지운다
        CHECK_FALSE(fs::exists(record));
        CHECK_FALSE(fs::exists(inbox));
    }

    TEST_CASE("ide link (ADR-0235): 보내기 · 받기 — 보낸 차례, 쓰는 중 (.tmp) 은 다음에, 틀린 파일은 까닭과 함께 지운다") {
        TempDir t;
        const fs::path project = t.path / "proj";
        fs::create_directories(project);
        const i64 now = 5'000'000;
        auto e = IdeLinkEndpoint::open(t.path, now);
        REQUIRE(e.has_value());
        (void)e->announce(project, now);
        const auto ide = findIdeFor(t.path, project, now);
        REQUIRE(ide.has_value());
        IdeOpenRequest q;
        q.project = project;
        q.from = "test";
        q.path = "a.ts";
        q.line = 1;
        REQUIRE(sendOpenRequest(t.path, *ide, q, now + 1).has_value());
        q.path = "b.ts";
        q.line = 2;
        REQUIRE(sendOpenRequest(t.path, *ide, q, now + 2).has_value());
        writeText(e->inbox() / "9999999999999998-x.json.tmp", "{"); // 아직 쓰는 중
        writeText(e->inbox() / "9999999999999999-bad.json", "{\"format\":\"nope\"}");
        const auto got = e->receive();
        REQUIRE(got.size() == 3);
        REQUIRE(got[0].request.has_value());
        CHECK(got[0].request->path == "a.ts");
        REQUIRE(got[1].request.has_value());
        CHECK(got[1].request->path == "b.ts");
        CHECK(got[1].request->line == 2);
        CHECK_FALSE(got[2].request.has_value());
        CHECK(got[2].error.starts_with("요청이 아니다"));
        CHECK(countFiles(e->inbox()) == 1); // .tmp 만 남는다
        CHECK(e->receive().empty());
        // 끝난 IDE 에는 보내지 못한다
        IdeInstance gone = *ide;
        gone.id = "0000000000000000";
        CHECK_FALSE(sendOpenRequest(t.path, gone, q, now).has_value());
    }

    TEST_CASE("ide link (ADR-0235): IDE 에서 열기 — 그 프로젝트의 IDE 가 있으면 보내고, 없으면 띄우고, 프로젝트만이면 이미 열림") {
        TempDir t;
        const fs::path project = t.path / "proj";
        const fs::path other = t.path / "other";
        fs::create_directories(project);
        fs::create_directories(other);
        const i64 now = 9'000'000;
        std::vector<std::vector<std::string>> launched;
        const IdeLauncher launch = [&launched](const std::vector<std::string>& args) -> Expected<void> {
            launched.push_back(args);
            return {};
        };
        IdeOpenRequest q;
        q.project = project;
        q.path = "content/x/scripts/y.ts";
        q.line = 4;

        // IDE 없음 → 띄운다
        auto r = openInIde(t.path, q, launch, now);
        REQUIRE(r.has_value());
        CHECK(*r == IdeOpenResult::Launched);
        REQUIRE(launched.size() == 1);
        CHECK(launched[0] == ideLaunchArgs(q));
        // 실행 파일이 없으면 까닭
        CHECK_FALSE(openInIde(t.path, q, {}, now).has_value());

        // 다른 프로젝트의 IDE 만 있다 → 띄운다
        auto e = IdeLinkEndpoint::open(t.path, now);
        REQUIRE(e.has_value());
        (void)e->announce(other, now);
        CHECK(*openInIde(t.path, q, launch, now) == IdeOpenResult::Launched);
        CHECK(launched.size() == 2);
        // 그 프로젝트의 IDE → 보낸다 (띄우지 않는다)
        (void)e->announce(project, now + 10);
        CHECK(*openInIde(t.path, q, launch, now + 20) == IdeOpenResult::Sent);
        CHECK(launched.size() == 2);
        const auto got = e->receive();
        REQUIRE(got.size() == 1);
        REQUIRE(got[0].request.has_value());
        CHECK(got[0].request->line == 4);
        // 프로젝트만 — 이미 열려 있다
        q.path.clear();
        CHECK(*openInIde(t.path, q, launch, now + 30) == IdeOpenResult::AlreadyOpen);
        CHECK(e->receive().empty());
    }
}
