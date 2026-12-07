// 게임 패키지 (v0.2 M5-T2, ADR-0054): 빌드 (담는 것 · 빼는 것 · 같은 프로젝트 = 같은 바이트), 검증 (고친 · 자른 ·
// 머리가 다른 패키지 거절), 캐시에 풀기 (다시 쓰기 · 고친 캐시는 다시 풀기), --world <패키지> (openWorldSource), 검사
// 오류 프로젝트는 빌드 거절.
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <optional>
#include <random>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "core/asset/AssetDatabase.hpp"
#include "core/components/RegisterCoreComponents.hpp"
#include "core/package/GamePackage.hpp"
#include "core/package/PackSource.hpp"
#include "core/project/ExportProfile.hpp"
#include "core/project/GameProject.hpp"
#include "core/scenarios/WorldSource.hpp"
#include "foundation/io/FileIo.hpp"

using namespace sbx;
namespace fs = std::filesystem;

namespace {

struct TempDir {
    fs::path path;
    explicit TempDir(std::string_view tag) {
        path = fs::temp_directory_path() / std::format("sbx_pkg_{}_{:x}", tag, std::random_device{}());
        fs::remove_all(path);
        fs::create_directories(path);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;
};

// 범위 동안 이 프로세스의 임시 폴더 (fs::temp_directory_path — Windows TMP · TEMP, POSIX TMPDIR) 를 dir 로. 패키지 빌드의
// 잠깐 폴더 (.sbx-build-*) 를 세는 시험이 같이 도는 다른 프로세스 (패키지를 빌드하는 ctest 시험들) 의 폴더를 세지 않게 한다
class ScopedTempEnv {
public:
    explicit ScopedTempEnv(const fs::path& dir) {
        for (usize i = 0; i < kNames.size(); ++i) {
            m_saved[i] = read(kNames[i]);
            write(kNames[i], dir.string());
        }
    }
    ~ScopedTempEnv() {
        for (usize i = 0; i < kNames.size(); ++i) {
            write(kNames[i], m_saved[i]);
        }
    }
    ScopedTempEnv(const ScopedTempEnv&) = delete;
    ScopedTempEnv& operator=(const ScopedTempEnv&) = delete;

private:
#if defined(_WIN32)
    static constexpr std::array<const char*, 2> kNames{"TMP", "TEMP"};
#else
    static constexpr std::array<const char*, 1> kNames{"TMPDIR"};
#endif
    static std::optional<std::string> read(const char* name) {
#if defined(_WIN32)
        char* value = nullptr;
        usize len = 0;
        if (_dupenv_s(&value, &len, name) != 0 || value == nullptr) {
            return std::nullopt;
        }
        std::string s(value);
        std::free(value);
        return s;
#else
        const char* value = std::getenv(name);
        return value != nullptr ? std::optional<std::string>(value) : std::nullopt;
#endif
    }
    static void write(const char* name, const std::optional<std::string>& value) {
#if defined(_WIN32)
        (void)_putenv_s(name, value ? value->c_str() : ""); // 빈 값 = 지우기
#else
        if (value) {
            (void)::setenv(name, value->c_str(), 1);
        } else {
            (void)::unsetenv(name);
        }
#endif
    }
    std::array<std::optional<std::string>, kNames.size()> m_saved{};
};

const ecs::ComponentCatalog& catalog() {
    static const ecs::ComponentCatalog cat = [] {
        ecs::ComponentCatalog c;
        (void)comp::registerCoreComponents(c);
        return c;
    }();
    return cat;
}

const SemVer kEngine{0, 1, 0, {}, {}};

fs::path makeDemo(const fs::path& root) {
    const fs::path dir = root / "Demo";
    project::NewProjectOptions o;
    o.gameId = "studio.demo";
    o.fromScenario = "ecosystem_small";
    o.contentRoot = SBX_CONTENT_DIR;
    o.gameMode = "eco.protect";
    auto made = project::createProject(dir, o, kEngine, catalog());
    REQUIRE_MESSAGE(made.has_value(), made.error().describe());
    return dir;
}

bool hasFile(const package::PackageIndex& idx, std::string_view path) {
    return std::any_of(idx.files.begin(), idx.files.end(),
                       [&](const package::PackageEntry& e) { return e.path == path; });
}

void flipByte(const fs::path& file, std::streamoff fromEnd) {
    std::string bytes = *io::readFile(file);
    bytes[bytes.size() - static_cast<usize>(fromEnd)] ^= 0x5A;
    std::ofstream(file, std::ios::binary | std::ios::trunc) << bytes;
}

} // namespace

TEST_SUITE("project") {

    TEST_CASE("package: 빌드 — 매니페스트 · 팩 (presentation 포함) · 시작 월드만, 같은 프로젝트면 같은 바이트") {
        TempDir root("build");
        const fs::path dir = makeDemo(root.path);
        // 다른 세이브 · 쓰레기는 담지 않는다
        fs::create_directories(dir / "worlds" / "other");
        std::ofstream(dir / "worlds" / "other" / "world.json") << "{}";
        std::ofstream(dir / "notes.txt") << "메모";

        const auto a = package::buildPackage(dir, {}, kEngine, catalog());
        REQUIRE_MESSAGE(a.has_value(), a.error().describe());
        CHECK(a->file == dir / "build" / "studio.demo-0.1.0.sbpkg");
        const package::PackageIndex& idx = a->index;
        CHECK(idx.gameId == "studio.demo");
        CHECK(idx.version == "0.1.0");
        CHECK(idx.entryWorld == "worlds/main");
        CHECK(idx.gameMode == "eco.protect");
        CHECK(hasFile(idx, "sandbox.project.json"));
        CHECK(hasFile(idx, "content/ecosystem/pack.json"));
        CHECK(hasFile(idx, "content/ecosystem/presentation/input.json"));
        CHECK(hasFile(idx, "content/ecosystem/triggers/rabbit_lost.json"));
        CHECK(hasFile(idx, "worlds/main/world.json"));
        CHECK_FALSE(hasFile(idx, "worlds/other/world.json"));
        CHECK_FALSE(hasFile(idx, "notes.txt"));
        CHECK(idx.digest == package::packageDigest(idx.files));
        CHECK(std::is_sorted(idx.files.begin(), idx.files.end(),
                             [](const auto& x, const auto& y) { return x.path < y.path; }));

        // 두 번째 빌드 (첫 빌드의 build/ 가 있어도 담지 않는다) — 같은 바이트
        const auto b = package::buildPackage(dir, root.path / "again.sbpkg", kEngine, catalog());
        REQUIRE(b.has_value());
        CHECK(b->index.digest == idx.digest);
        CHECK(*io::readFile(a->file) == *io::readFile(b->file));

        const auto read = package::readPackageIndex(a->file);
        REQUIRE(read.has_value());
        CHECK(read->digest == idx.digest);
        CHECK(read->files.size() == idx.files.size());
        CHECK(package::verifyPackage(a->file).has_value());
    }

    TEST_CASE("package: 고친 · 자른 · 머리가 다른 · index 가 틀린 패키지는 열지 않는다") {
        TempDir root("tamper");
        const auto built = package::buildPackage(makeDemo(root.path), root.path / "g.sbpkg", kEngine, catalog());
        REQUIRE(built.has_value());
        const std::string good = *io::readFile(built->file);
        const auto variant = [&](std::string_view tag, auto&& mutate) {
            const fs::path f = root.path / std::format("{}.sbpkg", tag);
            std::string bytes = good;
            mutate(bytes);
            std::ofstream(f, std::ios::binary | std::ios::trunc) << bytes;
            return f;
        };
        // 파일 내용 한 바이트 — 색인은 맞아도 그 파일의 sha256 이 다르다
        const fs::path flipped = variant("flip", [](std::string& b) { b[b.size() - 5] ^= 0x01; });
        CHECK(package::readPackageIndex(flipped).has_value()); // 모양은 맞다
        const auto v = package::verifyPackage(flipped);
        REQUIRE_FALSE(v.has_value());
        CHECK(v.error().message.find("sha256 과 다르다") != std::string::npos);
        CHECK_FALSE(package::extractPackage(flipped, root.path / "cache").has_value());
        // 잘림 · 덧붙임 · 머리
        CHECK(package::readPackageIndex(variant("cut", [](std::string& b) { b.pop_back(); }))
                  .error()
                  .message.find("길이") != std::string::npos);
        CHECK_FALSE(package::readPackageIndex(variant("tail", [](std::string& b) { b += "x"; })).has_value());
        CHECK(package::readPackageIndex(variant("magic", [](std::string& b) { b[0] = 'X'; }))
                  .error()
                  .message.find("게임 패키지") != std::string::npos);
        CHECK(package::readPackageIndex(variant("format", [](std::string& b) { b[8] = 4; })).error().code ==
              ErrorCode::VersionMismatch); // 3 은 v0.6 부터 읽는다 (에셋)
        CHECK(package::readPackageIndex(variant("format0", [](std::string& b) { b[8] = 0; })).error().code ==
              ErrorCode::VersionMismatch);
        // index 의 digest 를 바꾸면 (파일은 그대로) — digest 가 목록과 다르다
        const fs::path digest = variant("digest", [](std::string& b) {
            const usize at = b.find("\"digest\":\"") + 10;
            b[at] = b[at] == 'a' ? 'b' : 'a';
        });
        CHECK(package::readPackageIndex(digest).error().message.find("digest") != std::string::npos);
        CHECK_FALSE(package::readPackageIndex(root.path / "nope.sbpkg").has_value());
    }

    TEST_CASE("package: 라이선스 요약 (형식 2 — v0.4 M5-T2) — 팩마다 version · license · 팩 digest, 고친 요약은 거절, "
              "형식 1 도 읽는다") {
        TempDir root("sbom");
        const fs::path dir = makeDemo(root.path);
        const auto built = package::buildPackage(dir, root.path / "g.sbpkg", kEngine, catalog());
        REQUIRE(built.has_value());
        CHECK(built->index.format == 2);
        REQUIRE(built->index.packs.size() == 1);
        const package::PackageIndex::Pack& eco = built->index.packs[0];
        CHECK(eco.id == "eco");
        CHECK(eco.version == "0.1.0");
        CHECK(eco.license.empty()); // 저장소의 eco 팩은 라이선스를 적지 않았다
        CHECK(eco.path == "content/ecosystem");
        CHECK(eco.digest == package::snapshotPack(dir / "content/ecosystem")->digest); // PackSource 와 같은 규칙
        const auto read = package::verifyPackage(built->file);
        REQUIRE(read.has_value());
        CHECK(read->packs == built->index.packs);

        const std::string good = *io::readFile(built->file);
        const auto variant = [&](std::string_view tag, auto&& mutate) {
            const fs::path f = root.path / std::format("{}.sbpkg", tag);
            std::string bytes = good;
            mutate(bytes);
            std::ofstream(f, std::ios::binary | std::ios::trunc) << bytes;
            return f;
        };
        // 요약의 version 만 고친다 (파일은 그대로) — 모양은 맞지만 pack.json 과 다르다
        const fs::path lied = variant("lied", [](std::string& b) {
            const std::string key = R"("path":"content/ecosystem","version":"0.1.0")";
            const usize at = b.find(key);
            REQUIRE(at != std::string::npos);
            b[at + key.size() - 2] = '9';
        });
        CHECK(package::readPackageIndex(lied).has_value());
        CHECK(package::verifyPackage(lied).error().message.find("라이선스 요약") != std::string::npos);
        CHECK_FALSE(package::extractPackage(lied, root.path / "cache").has_value());
        // 요약의 팩 digest 를 고친다 — 파일 목록에서 다시 계산한 것과 다르다
        const fs::path badDigest = variant("pack-digest", [&](std::string& b) {
            const usize at = b.find(eco.digest);
            REQUIRE(at != std::string::npos);
            b[at] = b[at] == 'a' ? 'b' : 'a';
        });
        CHECK(package::readPackageIndex(badDigest).error().message.find("팩 'eco' 의 digest") != std::string::npos);

        // 형식 1 (v0.2 · v0.3 이 만든 패키지 — packs 없음) 도 읽고 푼다
        const fs::path v1 = variant("v1", [](std::string& b) {
            u64 n = 0;
            for (int i = 0; i < 8; ++i) {
                n |= static_cast<u64>(static_cast<u8>(b[12 + i])) << (8 * i);
            }
            auto j = nlohmann::json::parse(b.substr(20, static_cast<usize>(n)));
            j.erase("packs");
            j["format"] = 1;
            const std::string index = j.dump();
            std::string out = b.substr(0, 8);
            for (int i = 0; i < 4; ++i) {
                out += static_cast<char>((1u >> (8 * i)) & 0xFF);
            }
            for (int i = 0; i < 8; ++i) {
                out += static_cast<char>((static_cast<u64>(index.size()) >> (8 * i)) & 0xFF);
            }
            b = out + index + b.substr(20 + static_cast<usize>(n));
        });
        const auto old = package::verifyPackage(v1);
        REQUIRE_MESSAGE(old.has_value(), old.error().describe());
        CHECK(old->format == 1);
        CHECK(old->packs.empty());
        CHECK(old->digest == built->index.digest);
        CHECK(package::extractPackage(v1, root.path / "cache-v1").has_value());
    }

    TEST_CASE("package: 캐시에 풀기 — 같은 digest 는 다시 쓴다, 캐시를 고치면 다시 푼다, --world <패키지>") {
        TempDir root("extract");
        const auto built = package::buildPackage(makeDemo(root.path), root.path / "g.sbpkg", kEngine, catalog());
        REQUIRE(built.has_value());
        const fs::path cache = root.path / "cache";
        const auto first = package::extractPackage(built->file, cache);
        REQUIRE_MESSAGE(first.has_value(), first.error().describe());
        CHECK_FALSE(first->reused);
        CHECK(first->dir == cache / built->index.digest.substr(0, 16));
        CHECK(project::isProjectFolder(first->dir));
        CHECK(fs::exists(first->dir / "worlds" / "main" / "world.json"));
        const auto second = package::extractPackage(built->file, cache);
        REQUIRE(second.has_value());
        CHECK(second->reused);
        // 풀어 둔 파일을 누가 고쳤다 — 다시 푼다
        std::ofstream(first->dir / "sandbox.project.json", std::ios::trunc) << "{}";
        const auto third = package::extractPackage(built->file, cache);
        REQUIRE(third.has_value());
        CHECK_FALSE(third->reused);
        CHECK(*io::readFile(third->dir / "sandbox.project.json") != "{}");

        // --world <패키지>: 프로젝트처럼 연다 (game · package · projectDir)
        CHECK(package::isPackageFile(built->file));
        CHECK_FALSE(package::isPackageFile(root.path / "Demo"));
        CHECK(package::packageSavesRoot(built->file) == root.path / "g-saves");
        auto src = scenario::openWorldSource(built->file.string(), {}, 1, catalog());
        REQUIRE_MESSAGE(src.has_value(), src.error().describe());
        REQUIRE(src->game);
        CHECK(src->game->gameId == "studio.demo");
        REQUIRE(src->package);
        CHECK(src->package->digest == built->index.digest);
        CHECK(project::isProjectFolder(src->projectDir));
        CHECK(src->runner->world().content().findMode("eco.protect") != nullptr);

        // 고친 패키지는 --world 도 거절
        flipByte(built->file, 3);
        CHECK_FALSE(scenario::openWorldSource(built->file.string(), {}, 1, catalog()).has_value());
    }

    TEST_CASE("package: 검사 오류가 있는 프로젝트는 빌드하지 않는다") {
        TempDir root("invalid");
        const fs::path dir = makeDemo(root.path);
        std::ofstream(dir / "content" / "ecosystem" / "modes" / "broken.json") << R"({"id": "eco.broken"})";
        const auto r = package::buildPackage(dir, {}, kEngine, catalog());
        REQUIRE_FALSE(r.has_value());
        CHECK(r.error().code == ErrorCode::ValidationFailed);
        CHECK_FALSE(fs::exists(dir / "build"));
    }

    TEST_CASE("package: 대소문자만 다른 경로 · 심볼릭 링크는 담지 않는다 (v0.6 NG-13)") {
        TempDir root("paths");
        const fs::path dir = makeDemo(root.path);
        const fs::path presentation = dir / "content" / "ecosystem" / "presentation";

        // 대소문자: 대소문자를 가르는 파일 시스템 (Linux 기본) 에서만 두 파일을 만들 수 있다
        std::ofstream(presentation / "Notes.txt") << "a";
        std::ofstream(presentation / "notes.txt") << "b";
        if (fs::exists(presentation / "Notes.txt") && fs::exists(presentation / "notes.txt") &&
            *io::readFile(presentation / "Notes.txt") != *io::readFile(presentation / "notes.txt")) {
            const auto r = package::buildPackage(dir, root.path / "case.sbpkg", kEngine, catalog());
            REQUIRE_FALSE(r.has_value());
            CHECK(r.error().message.find("대소문자만 다른 경로") != std::string::npos);
            CHECK_FALSE(fs::exists(root.path / "case.sbpkg"));
        } else {
            MESSAGE("대소문자를 가르지 않는 파일 시스템 — 빌드 쪽은 건너뛴다 (findCaseConflict 단위 시험이 본다)");
        }
        fs::remove(presentation / "Notes.txt");
        fs::remove(presentation / "notes.txt");

        // 심볼릭 링크 — 프로젝트 밖 파일을 가리켜도 담지 않는다 (만들 권한이 없는 기계에서는 건너뛴다)
        std::ofstream(root.path / "secret.txt") << "열쇠";
        std::error_code ec;
        fs::create_symlink(root.path / "secret.txt", presentation / "link.txt", ec);
        if (ec) {
            MESSAGE("심볼릭 링크를 만들 수 없어 건너뛴다: " << ec.message());
        } else {
            const auto r = package::buildPackage(dir, root.path / "link.sbpkg", kEngine, catalog());
            REQUIRE_FALSE(r.has_value());
            CHECK(r.error().message.find("심볼릭 링크") != std::string::npos);
            fs::remove(presentation / "link.txt");
        }
        CHECK(package::buildPackage(dir, root.path / "ok.sbpkg", kEngine, catalog()).has_value());
    }

    TEST_CASE("package: 형식 3 — 프로젝트 에셋 (원본 · .meta · 목록), 에셋이 없으면 형식 2 그대로 (v0.6 M6-T9)") {
        TempDir root("assets");
        const fs::path dir = makeDemo(root.path);
        const auto put = [](const fs::path& f, std::string_view bytes) {
            fs::create_directories(f.parent_path());
            std::ofstream(f, std::ios::binary | std::ios::trunc) << bytes;
        };
        const auto counter = [n = 1u]() mutable { return std::format("{:032x}", n++); };

        // 에셋이 없으면 형식 2 (0.5 엔진도 연다)
        const auto plain = package::buildPackage(dir, root.path / "plain.sbpkg", kEngine, catalog());
        REQUIRE(plain.has_value());
        CHECK(plain->index.format == 2);
        CHECK(plain->index.assets.empty());

        // id 없는 원본은 싣지 않고 멈춘다 — 받는 쪽이 id 로 찾는다
        put(dir / "assets/art/hero.png", "PNG-hero");
        const auto noId = package::buildPackage(dir, root.path / "noid.sbpkg", kEngine, catalog());
        REQUIRE_FALSE(noId.has_value());
        CHECK(noId.error().message.find("sbx asset import") != std::string::npos);
        REQUIRE(asset::importAssets(dir, counter).has_value());
        // 같은 id · 같은 내용의 사본 (실는다) · 짝 없는 .meta (싣지 않는다)
        put(dir / "assets/backup/hero.png", "PNG-hero");
        fs::copy_file(dir / "assets/art/hero.png.meta", dir / "assets/backup/hero.png.meta");
        put(dir / "assets/gone.png.meta", std::format(R"({{"id": "{:032x}", "importer": "image@1"}})", 99));
        const std::string id = asset::scanProjectAssets(dir).assets.at(0).id;

        const auto built = package::buildPackage(dir, root.path / "g.sbpkg", kEngine, catalog());
        REQUIRE_MESSAGE(built.has_value(), built.error().describe());
        const package::PackageIndex& idx = built->index;
        CHECK(idx.format == 3);
        REQUIRE(idx.assets.size() == 2);
        CHECK(idx.assets[0].path == "assets/art/hero.png");
        CHECK(idx.assets[1].path == "assets/backup/hero.png");
        CHECK(idx.assets[0].id == id);
        CHECK(idx.assets[1].id == id);
        CHECK(hasFile(idx, "assets/art/hero.png.meta"));
        CHECK(hasFile(idx, "assets/backup/hero.png.meta"));
        CHECK_FALSE(hasFile(idx, "assets/gone.png.meta"));

        const auto read = package::readPackageIndex(built->file);
        REQUIRE(read.has_value());
        CHECK(read->format == 3);
        CHECK(read->assets == idx.assets);
        CHECK(package::verifyPackage(built->file).has_value());
        const auto extracted = package::extractPackage(built->file, root.path / "cache");
        REQUIRE(extracted.has_value());
        const auto scan = asset::scanProjectAssets(extracted->dir);
        CHECK(scan.ok());
        REQUIRE(scan.find(id) != nullptr);
        CHECK(scan.find(id)->copies.size() == 1);
        // 같은 프로젝트 → 같은 바이트
        const auto again = package::buildPackage(dir, root.path / "again.sbpkg", kEngine, catalog());
        REQUIRE(again.has_value());
        CHECK(*io::readFile(built->file) == *io::readFile(again->file));

        // 목록의 id 를 바꾼 패키지 (같은 길이 — 파일 목록 digest 는 그대로) 는 .meta 와 달라 열지 않는다
        std::string bytes = *io::readFile(built->file);
        const usize at = bytes.find("\"id\":\"") + 6 + 31; // index 의 첫 "id" = 첫 에셋 (키 순 — assets 가 packs 앞)
        REQUIRE(at < bytes.size());
        bytes[at] = bytes[at] == 'f' ? 'e' : 'f';
        std::ofstream(root.path / "tampered.sbpkg", std::ios::binary | std::ios::trunc) << bytes;
        CHECK(package::readPackageIndex(root.path / "tampered.sbpkg").has_value()); // 모양은 맞다
        const auto v = package::verifyPackage(root.path / "tampered.sbpkg");
        REQUIRE_FALSE(v.has_value());
        CHECK(v.error().message.find(".meta 와 다르다") != std::string::npos);
        CHECK_FALSE(package::extractPackage(root.path / "tampered.sbpkg", root.path / "cache2").has_value());

        // 같은 id · 다른 내용 (A3) 이면 만들지 않는다
        put(dir / "assets/backup/hero.png", "PNG-red");
        const auto clash = package::buildPackage(dir, root.path / "clash.sbpkg", kEngine, catalog());
        REQUIRE_FALSE(clash.has_value());
        CHECK(clash.error().message.find("A3") != std::string::npos);
    }

    TEST_CASE("package: 빌드 스냅숏 (v0.6 NG-01) — 읽은 뒤 바뀐 원본 · 검사와 읽기 사이의 고침은 만들지 않고, 옛 "
              "출력은 그대로") {
        TempDir root("snapshot");
        const fs::path dir = makeDemo(root.path);
        const fs::path out = root.path / "g.sbpkg";
        const auto first = package::buildPackage(dir, out, kEngine, catalog());
        REQUIRE(first.has_value());
        const std::string good = *io::readFile(out);
        // 이 시험만의 임시 폴더 — 같이 도는 패키지 빌드 (다른 ctest 프로세스) 의 잠깐 폴더가 셈에 섞이지 않는다
        fs::create_directories(root.path / "tmp");
        const ScopedTempEnv privateTemp(root.path / "tmp");
        const auto stagingDirs = [] {
            usize n = 0;
            std::error_code ec;
            for (const auto& e : fs::directory_iterator(fs::temp_directory_path(), ec)) {
                n += e.path().filename().string().starts_with(".sbx-build-") ? 1 : 0;
            }
            return n;
        };
        const usize stagingBefore = stagingDirs();
        const fs::path world = dir / "worlds/main/world.json";
        const std::string worldText = *io::readFile(world);

        // 읽은 뒤 저장 (편집기가 빌드 중에 저장) → 실패, 옛 출력 바이트 그대로 · 임시 파일 없음
        package::BuildOptions save;
        save.afterRead = [&] { std::ofstream(world, std::ios::binary | std::ios::trunc) << worldText << " "; };
        const auto changed = package::buildPackage(dir, out, kEngine, catalog(), save);
        REQUIRE_FALSE(changed.has_value());
        CHECK(changed.error().message.find("빌드 중 바뀐 파일 'worlds/main/world.json'") != std::string::npos);
        CHECK(*io::readFile(out) == good);
        CHECK_FALSE(fs::exists(fs::path(out.string() + ".tmp")));
        std::ofstream(world, std::ios::binary | std::ios::trunc) << worldText;

        // 검사와 읽기 사이에 콘텐츠를 깨뜨림 → 실을 바이트로 다시 연 검사가 잡는다 (첫 검사는 옛 내용을 봤다)
        const fs::path prefab = dir / "content/ecosystem/prefabs/rabbit.json";
        const std::string prefabText = *io::readFile(prefab);
        package::BuildOptions broke;
        broke.beforeRead = [&] { std::ofstream(prefab, std::ios::binary | std::ios::trunc) << "{ broken"; };
        const auto invalid = package::buildPackage(dir, out, kEngine, catalog(), broke);
        REQUIRE_FALSE(invalid.has_value());
        CHECK(invalid.error().message.find("실을 내용이 검사를 지나지 못했다") != std::string::npos);
        CHECK(*io::readFile(out) == good);
        std::ofstream(prefab, std::ios::binary | std::ios::trunc) << prefabText;

        // 에셋을 훑은 뒤 · 읽기 전에 바꿈 → 만든 바이트의 검증 (목록 sha256 ≠ 파일) 이 잡는다
        fs::create_directories(dir / "assets");
        std::ofstream(dir / "assets/a.png", std::ios::binary) << "A";
        REQUIRE(asset::importAssets(dir, [] { return std::string(32, 'c'); }).has_value());
        package::BuildOptions swap;
        swap.beforeRead = [&] { std::ofstream(dir / "assets/a.png", std::ios::binary | std::ios::trunc) << "B"; };
        const auto swapped = package::buildPackage(dir, out, kEngine, catalog(), swap);
        REQUIRE_FALSE(swapped.has_value());
        CHECK(swapped.error().message.find("만든 패키지가 검증을 지나지 못했다") != std::string::npos);
        CHECK(*io::readFile(out) == good);

        // 바뀌지 않으면 그대로 만든다 · 잠깐 만든 폴더는 남지 않는다
        CHECK(package::buildPackage(dir, root.path / "ok.sbpkg", kEngine, catalog()).has_value());
        CHECK(stagingDirs() == stagingBefore);
    }

    TEST_CASE("package: Export Profile (v0.6 NG-08) — --profile 은 그 파일만 싣고 index 에 대상, 고친 대상 · 없는 · "
              "오류 프로필은 거절, 다른 플랫폼은 경고") {
        TempDir root("profile");
        const fs::path dir = makeDemo(root.path);
        const auto plain = package::buildPackage(dir, root.path / "plain.sbpkg", kEngine, catalog());
        REQUIRE(plain.has_value());
        CHECK_FALSE(plain->index.profile.has_value());
        fs::create_directories(dir / "export");
        std::ofstream(dir / "export" / "win.json")
            << R"({"platform": "windows", "arch": "x64", "renderBackends": ["d3d12", "vulkan"]})";
        std::ofstream(dir / "export" / "broken.json")
            << R"({"platform": "linux", "arch": "x64", "renderBackends": ["d3d12"]})";
        // 프로필 없이 — export/ 는 싣지 않는다 (같은 바이트)
        const auto again = package::buildPackage(dir, root.path / "again.sbpkg", kEngine, catalog());
        REQUIRE(again.has_value());
        CHECK(again->index.digest == plain->index.digest);
        // 프로젝트 검사는 export/ 를 모두 본다 (P10) — 여는 길은 보지 않는다
        const project::ProjectReport report = project::validateProject(dir, kEngine, catalog());
        CHECK(report.exportProfiles == 1);
        CHECK(std::any_of(report.issues.begin(), report.issues.end(), [](const content::ContentIssue& i) {
            return i.rule == "P10" && i.file == "export/broken.json" &&
                   i.severity == content::ContentIssue::Severity::Error;
        }));
        CHECK(project::openProject(dir, kEngine, catalog()).has_value());

        const auto built = package::buildPackage(dir, root.path / "win.sbpkg", kEngine, catalog(), {.profile = "win"});
        REQUIRE_MESSAGE(built.has_value(), built.error().describe());
        CHECK(built->index.format == 2); // 프로필은 형식 번호와 무관한 선택 키
        REQUIRE(built->index.profile.has_value());
        CHECK(built->index.profile->name == "win");
        CHECK(built->index.profile->platform == "windows");
        CHECK(built->index.profile->renderBackends == std::vector<std::string>{"d3d12", "vulkan"});
        CHECK(hasFile(built->index, "export/win.json"));
        CHECK_FALSE(hasFile(built->index, "export/broken.json"));
        CHECK(built->profileIssues.size() == 2); // 미검증 경고 (백엔드마다)
        const auto read = package::verifyPackage(built->file);
        REQUIRE(read.has_value());
        CHECK(read->profile == built->index.profile);
        CHECK(package::extractPackage(built->file, root.path / "cache").has_value());

        // index 의 대상만 고친다 — 파일을 보는 검증 · 풀기가 거절한다
        const std::string good = *io::readFile(built->file);
        const auto rewriteIndex = [&](std::string_view tag, auto&& mutate) {
            u64 n = 0;
            for (int i = 0; i < 8; ++i) {
                n |= static_cast<u64>(static_cast<u8>(good[12 + i])) << (8 * i);
            }
            auto j = nlohmann::json::parse(good.substr(20, static_cast<usize>(n)));
            mutate(j);
            const std::string index = j.dump();
            std::string out = good.substr(0, 12);
            for (int i = 0; i < 8; ++i) {
                out += static_cast<char>((static_cast<u64>(index.size()) >> (8 * i)) & 0xFF);
            }
            const fs::path f = root.path / std::format("{}.sbpkg", tag);
            std::ofstream(f, std::ios::binary | std::ios::trunc)
                << out + index + good.substr(20 + static_cast<usize>(n));
            return f;
        };
        const fs::path lied = rewriteIndex("lied", [](nlohmann::json& j) { j["profile"]["platform"] = "linux"; });
        CHECK(package::readPackageIndex(lied).has_value());
        CHECK(package::verifyPackage(lied).error().message.find("profile 'win' 이 export/win.json 와 다르다") !=
              std::string::npos);
        CHECK_FALSE(package::extractPackage(lied, root.path / "cache-lied").has_value());
        const fs::path missing = rewriteIndex("missing", [](nlohmann::json& j) { j["profile"]["name"] = "other"; });
        CHECK(package::readPackageIndex(missing).error().message.find("export/other.json 가 패키지에 없다") !=
              std::string::npos);

        // 없는 · 오류 있는 프로필 — 만들지 않는다
        const auto none = package::buildPackage(dir, root.path / "x.sbpkg", kEngine, catalog(), {.profile = "mac"});
        REQUIRE_FALSE(none.has_value());
        CHECK(none.error().code == ErrorCode::NotFound);
        const auto broken =
            package::buildPackage(dir, root.path / "x.sbpkg", kEngine, catalog(), {.profile = "broken"});
        REQUIRE_FALSE(broken.has_value());
        CHECK(broken.error().message.find("Export Profile 문제") != std::string::npos);
        CHECK_FALSE(fs::exists(root.path / "x.sbpkg"));

        // 이 실행 파일의 대상과 다르면 경고 (막지 않는다)
        package::PackageIndex idx;
        CHECK(package::profileHostWarning(idx).empty());
        const project::ExportTarget host = project::hostTarget();
        idx.profile = package::PackageIndex::Profile{"here", host.platform, host.arch, {"vulkan"}};
        CHECK(package::profileHostWarning(idx).empty());
        idx.profile->platform = host.platform == "macos" ? "linux" : "macos";
        CHECK(package::profileHostWarning(idx).find("프로필 'here'") != std::string::npos);
    }

    TEST_CASE(
        "package: Asset Group (v0.6 NG-02) — 빌드 보고 (그룹 · 부르지 않는 에셋), groups.json 은 싣지 않는다, 그룹 "
        "오류면 만들지 않는다, 프로필의 그룹") {
        TempDir root("groups");
        const fs::path dir = makeDemo(root.path);
        const auto put = [](const fs::path& f, std::string_view bytes) {
            fs::create_directories(f.parent_path());
            std::ofstream(f, std::ios::binary | std::ios::trunc) << bytes;
        };
        put(dir / "assets/enemies/a.png", "AAAA");
        put(dir / "assets/enemies/a.png.meta", std::format(R"({{"id": "{:032x}", "importer": "image@1"}})", 1));
        put(dir / "assets/misc/x.png", "X");
        put(dir / "assets/misc/x.png.meta", std::format(R"({{"id": "{:032x}", "importer": "image@1"}})", 2));
        put(dir / "assets/groups.json", R"({"groups": [{"name": "enemies", "include": ["enemies/*.png"]}]})");
        const auto built = package::buildPackage(dir, root.path / "g.sbpkg", kEngine, catalog());
        REQUIRE_MESSAGE(built.has_value(), built.error().describe());
        REQUIRE(built->assetGroups.size() == 1);
        CHECK(built->assetGroups[0].name == "enemies");
        CHECK(built->assetGroups[0].bytes == 4);
        CHECK(built->unreferencedAssets == std::vector<std::string>{"assets/misc/x.png"});
        CHECK(hasFile(built->index, "assets/misc/x.png")); // 부르지 않아도 싣는다
        CHECK_FALSE(hasFile(built->index, "assets/groups.json"));
        CHECK(package::verifyPackage(built->file).has_value());
        // 프로젝트 검사: 그룹 한 줄 · A8 경고
        const project::ProjectReport report = project::validateProject(dir, kEngine, catalog());
        CHECK(report.assetGroups == std::vector<std::string>{"enemies — 1 개 · 4 바이트"});
        CHECK(report.unreferencedAssets == 1);
        CHECK(std::any_of(report.issues.begin(), report.issues.end(),
                          [](const content::ContentIssue& i) { return i.rule == "A8"; }));
        // 프로필은 있는 그룹만 부를 수 있다
        fs::create_directories(dir / "export");
        std::ofstream(dir / "export" / "win.json")
            << R"({"platform": "windows", "arch": "x64", "renderBackends": ["d3d12"], "assetGroups": ["enemies"]})";
        std::ofstream(dir / "export" / "bad.json")
            << R"({"platform": "windows", "arch": "x64", "renderBackends": ["d3d12"], "assetGroups": ["ui"]})";
        const auto withProfile =
            package::buildPackage(dir, root.path / "w.sbpkg", kEngine, catalog(), {.profile = "win"});
        REQUIRE_MESSAGE(withProfile.has_value(), withProfile.error().describe());
        CHECK(package::verifyPackage(withProfile->file).has_value()); // 받는 쪽은 그룹을 보지 않고 견준다
        // 푼 패키지의 검사 (sbx check <패키지>) — groups.json 은 싣지 않았다: 그룹 · A8 을 보지 않고, 프로필의 그룹도
        // 묻지 않는다
        const auto opened = package::extractPackage(withProfile->file, root.path / "cache");
        REQUIRE(opened.has_value());
        const project::ProjectReport fromPackage =
            project::validateProject(opened->dir, kEngine, catalog(), {.toolFiles = false});
        CHECK_MESSAGE(fromPackage.ok(),
                      (fromPackage.issues.empty() ? std::string() : fromPackage.issues.front().describe()));
        CHECK(fromPackage.warningCount() == 1); // P10 미검증만
        CHECK(fromPackage.unreferencedAssets == 0);
        const auto badProfile =
            package::buildPackage(dir, root.path / "b.sbpkg", kEngine, catalog(), {.profile = "bad"});
        REQUIRE_FALSE(badProfile.has_value());
        CHECK(badProfile.error().message.find("Asset Group 'ui' 이 없다") != std::string::npos);
        // 깨진 groups.json — 만들지 않는다 (게임을 여는 길은 막지 않는다)
        put(dir / "assets/groups.json", R"({"groups": [{"name": "Bad", "include": ["*"]}]})");
        const auto broken = package::buildPackage(dir, root.path / "x.sbpkg", kEngine, catalog());
        REQUIRE_FALSE(broken.has_value());
        CHECK(broken.error().message.find("Asset Group 문제") != std::string::npos);
        CHECK(project::openProject(dir, kEngine, catalog()).has_value());
    }
}
