// sbx 명령 구현 (v0.2 M1-T4, ADR-0043). APP-E-03 에 main.cpp 에서 옮겼다 — sbx · sandbox 가 같이 (ADR-0245).
// Core 만 링크한다 (서버처럼 그래픽 · 창 · 네트워크 없음).
//
//   sbx new MyGame --id studio.mygame --from ecosystem_small    템플릿에서 새 프로젝트
//   sbx check MyGame                                            프로젝트 검사 (오류면 종료 코드 1)
//   sbx build MyGame                                            게임 패키지 (v0.2 M5-T2) — check 는 .sbpkg 도
//   sbx doctor MyGame · sbx report                              진단 · 충돌 보고 묶음 보기 (v0.5 M1-T2)
#include <algorithm>
#include <charconv>
#include <cstdio>
#include <filesystem>
#include <format>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "core/asset/AssetDatabase.hpp"
#include "core/components/RegisterCoreComponents.hpp"
#include "core/package/GamePackage.hpp"
#include "core/package/GitSource.hpp"
#include "core/package/Install.hpp"
#include "core/package/PackSource.hpp"
#include "core/package/PackTemplate.hpp"
#include "core/package/Resolve.hpp"
#include "core/persist/WorldSave.hpp"
#include "core/project/Diagnostics.hpp"
#include "core/project/ExportProfile.hpp"
#include "core/project/GameProject.hpp"
#include "core/project/ProjectTemplate.hpp"
#include "core/replay/WorldHash.hpp"
#include "core/scenarios/PlayScript.hpp"
#include "core/scenarios/Scenario.hpp"
#include "core/scenarios/WorldSource.hpp"
#include "core/version/ProgramVersion.hpp"
#include "editor/services/DocumentService.hpp"
#include "editor/services/UiDesignService.hpp"
#include "foundation/BuildInfo.hpp"
#include "foundation/diag/Report.hpp"
#include "foundation/io/AppPaths.hpp"
#include "foundation/io/FileIo.hpp"
#include <semantoryta/sbs/sdk/SdkGenerator.hpp>
#include "script/GenesyraScript.hpp"
#include "tools/sbx/Process.hpp"
#include "tools/sbx/SbxCli.hpp"
#include "tools/sbx/SbxOptions.hpp"

namespace {

using namespace sbx;
using namespace sbx::tool;

// 오류 줄 앞 이름 — runSbxCli 가 정한다 (sbx · sandbox)
std::string_view g_program = "sbx";

void printErr(std::string_view s) {
    std::fprintf(stderr, "%.*s: %.*s\n", static_cast<int>(g_program.size()), g_program.data(), static_cast<int>(s.size()),
                 s.data());
}

SemVer engineVersion() {
    return SemVer{build::kVersionMajor, build::kVersionMinor, build::kVersionPatch, {}, {}};
}

int runCheck(std::filesystem::path dir, const ecs::ComponentCatalog& catalog) {
    const SemVer engine = engineVersion();
    // 패키지: 파일마다 SHA-256 · digest 를 확인하고 캐시에 풀어 그 프로젝트를 검사한다 (서버가 여는 길과 같다)
    const bool fromPackage = package::isPackageFile(dir);
    if (fromPackage) {
        auto extracted = package::extractPackage(dir, package::defaultPackageCache());
        if (!extracted) {
            std::printf("패키지 검사: 실패 — %s\n", extracted.error().describe().c_str());
            return kExitCheckFailed;
        }
        std::printf("패키지 %s %s (\"%s\") — 파일 %zu 개, digest sha256:%s\n", extracted->index.gameId.c_str(),
                    extracted->index.version.c_str(), extracted->index.name.c_str(), extracted->index.files.size(),
                    extracted->index.digest.c_str());
        // 라이선스 요약 (v0.4 M5-T2 — 형식 2, 풀 때 pack.json 과 견줬다)
        for (const auto& p : extracted->index.packs) {
            std::printf("  팩 %s %s · %s · %s · digest %.16s…\n", p.id.c_str(),
                        p.version.empty() ? "?" : p.version.c_str(),
                        p.license.empty() ? "라이선스 없음" : p.license.c_str(), p.path.c_str(), p.digest.c_str());
        }
        if (extracted->index.format < 2) {
            std::printf("  (형식 %u 패키지 — 라이선스 요약이 없다)\n", extracted->index.format);
        }
        // Export Profile (v0.6 NG-08 — 풀 때 프로필 파일과 견줬다). 다른 플랫폼이면 경고 (막지 않는다)
        if (const auto& p = extracted->index.profile) {
            std::printf("  프로필 %s — %s\n", p->name.c_str(), project::describeTarget(p->platform, p->arch).c_str());
            if (const std::string w = package::profileHostWarning(extracted->index); !w.empty()) {
                std::printf("  경고: %s\n", w.c_str());
            }
        }
        dir = extracted->dir;
    }
    // 패키지는 도구 파일 (sdk/ · tsconfig.json) 을 싣지 않는다 — P6 를 보지 않는다
    // 엔진 에셋 루트 — 게임 UI 의 material 검사 (U8, v0.7 M3-T1). 배포 묶음은 실행 파일 옆 assets/ (M1-T4)
    const auto r = project::validateProject(
        dir, engine, catalog,
        {.toolFiles = !fromPackage, .engineAssets = io::dataDir("assets", SBX_DEFAULT_ASSETS_DIR)});
    for (const content::ContentIssue& i : r.issues) {
        std::printf("%s\n", i.describeWithHelp().c_str());
    }
    if (r.manifestRead) {
        std::printf("프로젝트 %s %s (\"%s\", 엔진 %s 범위 \"%s\")\n", r.manifest.gameId.c_str(),
                    r.manifest.version.toString().c_str(), r.manifest.name.c_str(), engine.toString().c_str(),
                    r.manifest.engine.text.c_str());
        if (!r.manifest.gameMode.empty()) {
            std::printf("게임 모드 %s\n", r.manifest.gameMode.c_str());
        }
    }
    // 의존 (v0.4 M1-T2) — 매니페스트 dependencies 마다 한 줄 (진단 P7 · V2 · V12 은 위의 문제 목록)
    if (!r.dependencies.empty()) {
        std::printf("의존: %zu\n", r.dependencies.size());
        for (const std::string& d : r.dependencies) {
            std::printf("  %s\n", d.c_str());
        }
    }
    // 스크립트 (v0.3 M5-T1) — 진단은 위의 문제 목록 (S* · V1 · V7 · P6), 여기는 요약과 시스템 목록
    if (r.scriptPacks > 0 || r.scriptComponents > 0 || r.sdk != project::ProjectReport::SdkState::Missing) {
        const char* sdk = r.sdk == project::ProjectReport::SdkState::Current ? "최신"
                          : r.sdk == project::ProjectReport::SdkState::Stale ? "다름 — sbx sdk 로 다시"
                                                                             : "없음";
        std::printf("스크립트: 팩 %zu · 컴포넌트 %zu · 시스템 %zu · SDK sdk/sandbox.d.ts %s\n", r.scriptPacks,
                    r.scriptComponents, r.scriptSystems.size(), sdk);
        for (const std::string& s : r.scriptSystems) {
            std::printf("  시스템 %s\n", s.c_str());
        }
    }
    if (r.hasAssets) {
        std::printf("에셋: id %zu · id 없음 %zu (assets/ — .meta)\n", r.assets, r.unidentifiedAssets);
        for (const std::string& g : r.assetGroups) {
            std::printf("  그룹 %s\n", g.c_str());
        }
    }
    if (r.uiDocuments > 0) {
        std::printf("게임 UI: 문서 %zu · 노드 %zu (presentation/ui)\n", r.uiDocuments, r.uiNodes);
    }
    if (r.uiLocales > 0) {
        std::printf("문자열 표: 로케일 %zu · 키 %zu (presentation/strings)\n", r.uiLocales, r.uiStrings);
    }
    if (r.exportProfiles > 0) {
        std::printf("Export Profile: %zu (export/ — sbx build --profile <이름>)\n", r.exportProfiles);
    }
    const std::string world = r.worldOpened ? std::format("열림 — tick {}, 엔티티 {}", r.worldTick, r.worldEntities)
                                            : std::string("열지 못함");
    std::printf("프로젝트 검사: 오류 %zu, 경고 %zu (Prefab %zu, contentHash %s, 시작 월드 %s)\n", r.errorCount(),
                r.warningCount(), r.prefabs, replay::formatHash(r.contentHash).c_str(), world.c_str());
    return r.ok() ? kExitOk : kExitCheckFailed;
}

int runBuild(const SbxOptions& opt, const ecs::ComponentCatalog& catalog) {
    const auto built = package::buildPackage(std::filesystem::path(opt.dir), std::filesystem::path(opt.out),
                                             engineVersion(), catalog, {.profile = opt.profile});
    if (!built) {
        printErr(built.error().describe());
        return kExitError;
    }
    std::printf("패키지를 만들었습니다: %s — %s %s, 파일 %zu 개, %llu 바이트\n", built->file.generic_string().c_str(),
                built->index.gameId.c_str(), built->index.version.c_str(), built->index.files.size(),
                static_cast<unsigned long long>(built->bytes));
    std::printf("  digest sha256:%s\n", built->index.digest.c_str());
    // Export Profile (v0.6 NG-08) — 대상과 미검증 경고
    if (const auto& p = built->index.profile) {
        std::string backends;
        for (const std::string& b : p->renderBackends) {
            backends += (backends.empty() ? "" : " · ") + b;
        }
        std::printf("  프로필 %s — %s · %s\n", p->name.c_str(), project::describeTarget(p->platform, p->arch).c_str(),
                    backends.c_str());
        for (const content::ContentIssue& i : built->profileIssues) {
            std::printf("  %s\n", i.describe().c_str());
        }
    }
    // 빌드 보고 (v0.6 NG-02) — Asset Group 마다 개수 · 크기, 어디서도 부르지 않는 에셋 (그래도 실었다)
    for (const asset::GroupSummary& g : built->assetGroups) {
        std::printf("  에셋 그룹 %s — %zu 개 · %llu 바이트\n", g.name.c_str(), g.ids.size(),
                    static_cast<unsigned long long>(g.bytes));
    }
    if (!built->unreferencedAssets.empty()) {
        std::printf("  경고: 어디서도 부르지 않는 에셋 %zu 개 (첫째 '%s') — 실었다. 스크립트가 이름으로 부르면 "
                    "assets/groups.json 그룹에\n",
                    built->unreferencedAssets.size(), built->unreferencedAssets.front().c_str());
    }
    // 라이선스 요약 (v0.4 M5-T2) — 라이선스마다 팩 수
    std::map<std::string, usize> licenses;
    for (const auto& p : built->index.packs) {
        ++licenses[p.license.empty() ? std::string("라이선스 없음") : p.license];
    }
    std::string summary;
    for (const auto& [license, n] : licenses) {
        summary += std::format("{}{} {}", summary.empty() ? "" : " · ", license, n);
    }
    std::printf("  팩 %zu%s%s\n", built->index.packs.size(), summary.empty() ? "" : " — ", summary.c_str());
    std::printf("  실행: GenesyraServer --world %s  ·  GenesyraClient --world %s\n", built->file.generic_string().c_str(),
                built->file.generic_string().c_str());
    return kExitOk;
}

// 패키지 명령 (v0.4 M3-T3, ADR-0071 7): 매니페스트 → (add · remove 는 고친 매니페스트로) 해결 · 설치 → 성공하면 그때
// 매니페스트를 쓴다 (설치가 실패하면 프로젝트는 그대로 — Install 의 트랜잭션)
int runPackages(const SbxOptions& opt, const ecs::ComponentCatalog& catalog) {
    const std::filesystem::path dir(opt.dir);
    const auto text = io::readFile(dir / std::string(project::kManifestFile));
    if (!text) {
        printErr(text.error().describe());
        return kExitError;
    }
    const project::ManifestParseResult parsed = project::parseManifest(*text);
    if (!parsed.ok()) {
        for (const auto& i : parsed.issues) {
            printErr(i.describe());
        }
        return kExitCheckFailed;
    }
    project::GameManifest m = parsed.manifest;
    const package::ResolveOptions resolve{
        opt.cacheDir.empty() ? package::defaultUserCache() : std::filesystem::path(opt.cacheDir), &runProcess};
    const auto findDep = [&](std::string_view id) {
        return std::find_if(m.dependencies.begin(), m.dependencies.end(),
                            [&](const content::PackDependency& d) { return d.pack == id; });
    };
    bool manifestChanged = false;
    Expected<package::InstallResult> done = makeError(ErrorCode::Unknown, "명령 없음");
    switch (opt.command) {
    case SbxCommand::Install:
        done = package::installProject(dir, m, resolve, catalog);
        break;
    case SbxCommand::Update:
        done = package::updateProject(dir, m, opt.packId.empty() ? package::Refresh::All : package::Refresh::One,
                                      opt.packId, resolve, catalog);
        break;
    case SbxCommand::Add: {
        if (findDep(opt.packId) != m.dependencies.end()) {
            printErr(std::format("'{}' 는 이미 의존에 있다 — sbx update <폴더> {} 또는 remove 뒤 add", opt.packId,
                                 opt.packId));
            return kExitError;
        }
        content::PackDependency d;
        d.pack = opt.packId;
        if (!opt.depVersion.empty()) {
            auto range = parseVersionRange(opt.depVersion);
            if (!range) {
                printErr(std::format("--version '{}': {}", opt.depVersion, range.error().describe()));
                return kExitError;
            }
            d.range = std::move(*range);
        }
        if (!opt.depPath.empty()) {
            d.source = content::PackSource::Path;
            d.path = opt.depPath;
        } else if (!opt.gitUrl.empty()) {
            d.source = content::PackSource::Git;
            d.git = opt.gitUrl;
            d.rev = opt.gitRev;
        }
        m.dependencies.push_back(std::move(d));
        std::sort(m.dependencies.begin(), m.dependencies.end(),
                  [](const content::PackDependency& a, const content::PackDependency& b) { return a.pack < b.pack; });
        m.schemaVersion = std::max(m.schemaVersion, u32{3}); // dependencies 는 schemaVersion 3 의 키
        // 매니페스트 규칙 (팩 id · 경로 · url · rev 모양 — P7) 은 다시 읽어서 본다
        const project::ManifestParseResult again = project::parseManifest(project::writeManifest(m));
        if (!again.ok()) {
            for (const auto& i : again.issues) {
                printErr(i.describe());
            }
            return kExitError;
        }
        m = again.manifest;
        manifestChanged = true;
        done = package::updateProject(dir, m, package::Refresh::One, opt.packId, resolve, catalog);
        break;
    }
    case SbxCommand::Remove: {
        const auto it = findDep(opt.packId);
        if (it == m.dependencies.end()) {
            printErr(std::format("'{}' 는 매니페스트 dependencies 에 없다", opt.packId));
            return kExitError;
        }
        m.dependencies.erase(it);
        manifestChanged = true;
        done = package::updateProject(dir, m, package::Refresh::None, {}, resolve, catalog);
        break;
    }
    default:
        break;
    }
    if (!done) {
        printErr(done.error().describe());
        return kExitError;
    }
    if (manifestChanged) {
        if (auto w = project::saveManifest(dir, m); !w) {
            printErr(std::format("설치는 끝났지만 매니페스트를 쓰지 못했다 — {}", w.error().describe()));
            return kExitError;
        }
    }
    // IDE 의 "@<팩>/…" import (v0.4 M4-T1) — 만든 그대로의 tsconfig.json 만 고친다. 실패해도 설치는 끝났다 (경고)
    const auto ts = project::refreshTsconfig(dir);
    if (!ts) {
        printErr(std::format("tsconfig.json 을 고치지 못했다 — {}", ts.error().describe()));
    }
    std::printf("설치: .sandbox/packages 에 팩 %zu · 잠금 sandbox.lock 팩 %zu%s%s\n", done->installed,
                done->lock.packs.size(), manifestChanged ? " · 매니페스트 갱신" : "",
                ts && *ts ? " · tsconfig.json paths 갱신" : "");
    for (const package::LockedPack& p : done->lock.packs) {
        const std::string source =
            p.source.kind == content::PackSource::Root ? std::string("content/")
            : p.source.kind == content::PackSource::Path
                ? "path " + p.source.path
                : std::format("git {} @ {} ({:.12})", p.source.git, p.source.rev, p.source.commit);
        std::printf("  %s %s · %s · %s%s\n", p.id.c_str(), p.version.empty() ? "?" : p.version.c_str(),
                    p.license.empty() ? "라이선스 없음" : p.license.c_str(), source.c_str(),
                    p.installed() ? std::format(" · digest {:.16}…", p.digest).c_str() : "");
    }
    return kExitOk;
}

// sbx test (v0.4 M4-T2): 프로젝트 검사 → 자동 플레이 스크립트마다 새로 연 월드에서 끝까지 · expect (같은 프로세스 —
// 헤드리스 서버 --script 와 같은 러너 · 단계)
int runTest(const SbxOptions& opt, const ecs::ComponentCatalog& catalog) {
    const std::filesystem::path dir(opt.dir);
    const auto r = project::validateProject(dir, engineVersion(), catalog);
    for (const content::ContentIssue& i : r.issues) {
        if (i.severity == content::ContentIssue::Severity::Error) {
            std::printf("%s\n", i.describeWithHelp().c_str());
        }
    }
    std::printf("프로젝트 검사: 오류 %zu, 경고 %zu\n", r.errorCount(), r.warningCount());
    if (!r.ok()) {
        std::printf("시험: 실패 — 검사 오류 (자동 플레이를 돌리지 않았다)\n");
        return kExitCheckFailed;
    }
    const auto scripts = scenario::projectPlayScripts(dir);
    std::printf("자동 플레이 %zu 개 (playthrough.json · tests/*.json)\n", scripts.size());
    usize passed = 0;
    for (const std::filesystem::path& file : scripts) {
        const std::string name = std::filesystem::relative(file, dir).generic_string();
        const auto fail = [&](const std::string& why) { std::printf("  실패 %s — %s\n", name.c_str(), why.c_str()); };
        auto script = scenario::loadPlayScript(file);
        if (!script) {
            fail(script.error().describe());
            continue;
        }
        auto src = scenario::openWorldSource(dir.string(), {}, 1, catalog);
        if (!src) {
            fail(src.error().describe());
            continue;
        }
        if (auto ran = scenario::runPlayScript(*src->runner, *script, scenario::playStepLimit(*script)); !ran) {
            fail(ran.error().describe());
            continue;
        }
        const auto diff = scenario::checkPlayExpectation(src->runner->world(), script->expect);
        const std::string result = scenario::describePlayResult(src->runner->world());
        if (!diff.empty()) {
            std::string why = result;
            for (const std::string& d : diff) {
                why += " · " + d;
            }
            fail(why);
            continue;
        }
        ++passed;
        std::printf("  통과 %s — %s\n", name.c_str(), result.c_str());
    }
    std::printf("시험: 통과 %zu · 실패 %zu\n", passed, scripts.size() - passed);
    return passed == scripts.size() ? kExitOk : kExitCheckFailed;
}

// sbx asset (v0.6 M6-T9, ADR-0090) — import: id 없는 원본마다 .meta, newid: 복제본에 새 id. 끝에 훑기 요약
int runAsset(const SbxOptions& opt) {
    const std::filesystem::path dir(opt.dir);
    if (!project::isProjectFolder(dir)) {
        printErr(std::format("{} 는 게임 프로젝트가 아니다 ({} 이 없다)", opt.dir, project::kManifestFile));
        return kExitError;
    }
    if (opt.assetAction == "import") {
        const auto written = asset::importAssets(dir);
        if (!written) {
            printErr(written.error().describe());
            return kExitError;
        }
        std::printf("에셋 .meta 를 썼습니다: %zu 개\n", *written);
    } else {
        const auto id = asset::assignNewAssetId(dir, opt.assetPath);
        if (!id) {
            printErr(id.error().describe());
            return kExitError;
        }
        std::printf("새 id %s — %s.meta\n", id->c_str(), opt.assetPath.c_str());
    }
    const asset::AssetScan scan = asset::scanProjectAssets(dir);
    for (const content::ContentIssue& i : scan.issues) {
        std::printf("%s\n", i.describe().c_str());
    }
    std::printf("에셋: id %zu · id 없음 %zu\n", scan.assets.size(), scan.unidentified.size());
    return scan.ok() ? kExitOk : kExitCheckFailed;
}

// sbx ui (v0.10 NG-18, ADR-0147) — UI 문서를 UI 디자이너의 모델 (UiDesignService) 로 화면 없이 고친다.
// 경로: "/" = root, "/0/2" = root 의 0 번 자식의 2 번 자식 (list 의 항목 틀 = 0 번)
Expected<editor::services::UiNodePath> parseUiPath(std::string_view s) {
    if (s.empty() || s.front() != '/') {
        return makeError(ErrorCode::InvalidArgument, std::format("경로는 '/' 로 시작한다 (/ · /0 · /0/2): '{}'", s));
    }
    editor::services::UiNodePath path;
    s.remove_prefix(1);
    while (!s.empty()) {
        const usize slash = s.find('/');
        const std::string_view part = s.substr(0, slash);
        u32 index = 0;
        const auto [p, ec] = std::from_chars(part.data(), part.data() + part.size(), index);
        if (part.empty() || ec != std::errc{} || p != part.data() + part.size()) {
            return makeError(ErrorCode::InvalidArgument, std::format("경로의 '{}' 는 0 이상의 번호가 아니다", part));
        }
        path.push_back(index);
        s = slash == std::string_view::npos ? std::string_view() : s.substr(slash + 1);
    }
    return path;
}

std::string formatUiPath(const editor::services::UiNodePath& path) {
    std::string out;
    for (const u32 i : path) {
        out += std::format("/{}", i);
    }
    return out.empty() ? "/" : out;
}

int runUi(const SbxOptions& opt) {
    namespace es = editor::services;
    const std::filesystem::path dir(opt.dir);
    if (!project::isProjectFolder(dir)) {
        printErr(std::format("{} 는 게임 프로젝트가 아니다 ({} 이 없다)", opt.dir, project::kManifestFile));
        return kExitError;
    }
    es::DocumentService documents;
    es::UiDesignService design(documents);
    if (auto opened = design.open(dir / opt.uiArgs[0]); !opened) {
        printErr(opened.error().describe());
        return kExitError;
    }
    if (!design.parseError().empty()) {
        printErr(std::format("{}: {}", opt.uiArgs[0], design.parseError()));
        return kExitCheckFailed;
    }
    const auto printIssues = [&] {
        bool errors = false;
        for (const ui::UiIssue& i : design.issues()) {
            const bool error = i.severity == ui::UiIssue::Severity::Error;
            errors = errors || error;
            std::printf("%s %s %s: %s\n", error ? "오류" : "경고", i.rule.c_str(), i.pointer.c_str(),
                        i.message.c_str());
        }
        return errors;
    };
    if (opt.uiAction == "list") {
        for (const es::UiDesignNode& n : design.nodes()) {
            std::printf("%*s%s  %s\n", static_cast<int>(n.depth * 2), "", formatUiPath(n.path).c_str(),
                        n.label.c_str());
        }
        return printIssues() ? kExitCheckFailed : kExitOk;
    }
    Expected<void> edited;
    if (opt.uiAction == "add") {
        auto parent = parseUiPath(opt.uiArgs[1]);
        if (!parent) {
            printErr(parent.error().describe());
            return kExitError;
        }
        auto added = design.addChild(*parent, opt.uiArgs[2]);
        if (added) {
            std::printf("추가: %s %s\n", formatUiPath(*added).c_str(), opt.uiArgs[2].c_str());
        } else {
            edited = std::unexpected(added.error());
        }
    } else {
        auto path = parseUiPath(opt.uiArgs[1]);
        if (!path) {
            printErr(path.error().describe());
            return kExitError;
        }
        if (opt.uiAction == "remove") {
            edited = design.remove(*path);
        } else {
            auto value = nlohmann::ordered_json::parse(opt.uiArgs[3], nullptr, false);
            if (value.is_discarded()) {
                printErr(std::format("'{}' 는 JSON 값이 아니다 (글자는 따옴표째: '\"글\"')", opt.uiArgs[3]));
                return kExitError;
            }
            edited = design.setProperty(*path, opt.uiArgs[2], std::move(value));
        }
    }
    if (!edited) {
        printErr(edited.error().describe());
        return kExitError;
    }
    if (auto saved = design.save(); !saved) {
        printIssues();
        printErr(saved.error().describe());
        return kExitCheckFailed; // 파일은 그대로
    }
    std::printf("저장: %s\n", opt.uiArgs[0].c_str());
    printIssues();
    return kExitOk;
}

// sbx new --pack (v0.4 M4-T2) — 패키지 틀
int runNewPack(const SbxOptions& opt, const ecs::ComponentCatalog& catalog) {
    const auto made = package::createPack(std::filesystem::path(opt.dir), opt.gameId, opt.license, catalog);
    if (!made) {
        printErr(made.error().describe());
        return kExitError;
    }
    std::printf("패키지 틀을 만들었습니다: %s — 팩 %s 0.1.0 · %s · 파일 %zu · digest %.16s…\n", opt.dir.c_str(),
                made->id.c_str(), made->license.c_str(), made->files, made->digest.c_str());
    std::printf(
        "  scripts/main.ts (컴포넌트 %s.counter · bump) · scripts/tick.ts (시스템 %s.tick) · prefabs/thing.json\n",
        made->id.c_str(), made->id.c_str());
    std::printf("  게임에서 쓰기: sbx add <게임 프로젝트> %s --path <이 폴더> · 스크립트는 import { Counter } from "
                "\"@%s/main\"\n",
                made->id.c_str(), made->id.c_str());
    if (opt.license.empty()) {
        std::printf("  라이선스 %.*s — 배포 전에 pack.json 의 license 를 SPDX 식으로 바꾼다 (예: MIT)\n",
                    static_cast<int>(package::kDefaultPackLicense.size()), package::kDefaultPackLicense.data());
    }
    return kExitOk;
}

// sbx new --template (v0.10 M6-T2, ADR-0144) — samples/ (배포 묶음 · 저장소) 의 template.json 이 있는 게임 프로젝트
int runNewFromTemplate(const SbxOptions& opt, const ecs::ComponentCatalog& catalog) {
    std::vector<std::string> warnings;
    const auto templates = project::listProjectTemplates(io::dataDir("samples", SBX_DEFAULT_SAMPLES_DIR), &warnings);
    for (const std::string& w : warnings) {
        printErr("템플릿 목록: " + w);
    }
    const auto it = std::ranges::find(templates, opt.templateId, &project::ProjectTemplateInfo::id);
    if (it == templates.end()) {
        std::string ids;
        for (const project::ProjectTemplateInfo& t : templates) {
            ids += (ids.empty() ? "" : ", ") + t.id;
        }
        printErr(std::format("템플릿 '{}' 가 없습니다 (있는 것: {})", opt.templateId, ids.empty() ? "없음" : ids));
        return kExitError;
    }
    const auto made = project::createProjectFromTemplate(*it, std::filesystem::path(opt.dir), opt.gameId, opt.name,
                                                         engineVersion(), catalog, opt.templatePackId);
    if (!made) {
        printErr(made.error().describe());
        return kExitError;
    }
    std::printf("프로젝트를 만들었습니다: %s — %s %s \"%s\" (엔진 \"%s\")\n", opt.dir.c_str(),
                made->manifest.gameId.c_str(), made->manifest.version.toString().c_str(), made->manifest.name.c_str(),
                made->manifest.engine.text.c_str());
    std::printf("  템플릿 %s (%s) · 시작 월드 %s (tick %llu, 엔티티 %zu)%s%s\n", it->id.c_str(), it->title.c_str(),
                made->manifest.entryWorld.c_str(), static_cast<unsigned long long>(made->worldTick),
                made->worldEntities, made->manifest.gameMode.empty() ? "" : " · 게임 모드 ",
                made->manifest.gameMode.c_str());
    std::printf("  자동 플레이: sbx test %s  ·  실행: GenesyraClient --world %s\n", opt.dir.c_str(), opt.dir.c_str());
    return kExitOk;
}

int runNew(const SbxOptions& opt, const ecs::ComponentCatalog& catalog) {
    if (opt.pack) {
        return runNewPack(opt, catalog);
    }
    if (!opt.templateId.empty()) {
        return runNewFromTemplate(opt, catalog);
    }
    project::NewProjectOptions n;
    n.gameId = opt.gameId;
    n.name = opt.name;
    n.fromScenario = opt.from;
    n.contentRoot = opt.contentRoot.empty() ? io::dataDir("content", SBX_DEFAULT_CONTENT_DIR) // 배포 묶음 — M1-T4
                                            : std::filesystem::path(opt.contentRoot);
    n.seed = opt.seed;
    n.gameMode = opt.mode;
    const auto made = project::createProject(std::filesystem::path(opt.dir), n, engineVersion(), catalog);
    if (!made) {
        printErr(made.error().describe());
        return kExitError;
    }
    std::string packs;
    for (const auto& id : made->copiedPacks) {
        packs += (packs.empty() ? "" : ", ") + id;
    }
    std::printf("프로젝트를 만들었습니다: %s — %s %s \"%s\" (엔진 \"%s\")\n", opt.dir.c_str(),
                made->manifest.gameId.c_str(), made->manifest.version.toString().c_str(), made->manifest.name.c_str(),
                made->manifest.engine.text.c_str());
    std::printf("  템플릿 %s · 팩 %s · 시작 월드 %s (tick %llu, 엔티티 %zu)\n",
                opt.from.empty() ? "빈 월드" : opt.from.c_str(), packs.empty() ? "내장" : packs.c_str(),
                made->manifest.entryWorld.c_str(), static_cast<unsigned long long>(made->worldTick),
                made->worldEntities);
    if (!made->manifest.gameMode.empty()) {
        std::printf("  게임 모드 %s (Lobby 로 열린다 — 클라이언트 \"게임\" 패널의 시작 · 서버 --start-game)\n",
                    made->manifest.gameMode.c_str());
    }
    std::printf("  스크립트 SDK: sdk/sandbox.d.ts · tsconfig.json (팩의 scripts/*.ts — IDE 자동 완성 · tsc 검사)\n");
    std::printf("  실행: GenesyraClient --world %s  ·  서버: GenesyraServer --world %s\n", opt.dir.c_str(),
                opt.dir.c_str());
    return kExitOk;
}

// sbx resave (v0.10 M6-T2) — 시작 월드를 지금 프로젝트 콘텐츠로 다시 저장한다 (Studio 의 Ctrl+S 와 같다). 개체 · 지형 ·
// 틱은 그대로, world.json 의 콘텐츠 해시 · 태그 · 머티리얼 표가 지금 것이 된다. 세이브의 게임 결속은 그대로 둔다
int runResave(const SbxOptions& opt, const ecs::ComponentCatalog& catalog) {
    const std::filesystem::path dir(opt.dir);
    auto opened = project::openProject(dir, engineVersion(), catalog);
    if (!opened) {
        printErr(opened.error().describe());
        return kExitError;
    }
    const auto name = project::entryWorldSaveName(opened->manifest);
    if (!name) {
        printErr(std::format("시작 월드 '{}' 가 worlds/<이름> 이 아니다 — 다시 저장하지 않는다",
                             opened->manifest.entryWorld));
        return kExitError;
    }
    const std::filesystem::path worldDir = dir / opened->manifest.entryWorld;
    if (opt.resume && opened->world->clock().paused()) {
        // 편집 단계 (멈춘 월드 · 게임이 잡은 월드) 는 명령만 적용하고 틱을 나아가지 않는다 — 개체 · 틱 그대로
        sim::SimulationWorld& w = *opened->world;
        w.enqueue(
            cmd::SimCommand{cmd::CommandHeader{w.currentTick() + 1, cmd::kServerIssuer, 1}, cmd::ResumeSimulation{}});
        w.tick();
    }
    persist::SaveOptions so{*name};
    if (const auto summary = scenario::readSaveSummary(worldDir); summary && summary->game) {
        so.game = summary->game; // 결속 그대로
    }
    const auto saved = persist::saveWorld(*opened->world, worldDir, so);
    if (!saved) {
        printErr(saved.error().describe());
        return kExitError;
    }
    std::printf("시작 월드를 다시 저장했습니다: %s — tick %llu · 엔티티 %zu · contentHash 0x%016llx%s\n",
                (dir / opened->manifest.entryWorld).string().c_str(),
                static_cast<unsigned long long>(opened->world->currentTick()), saved->entities,
                static_cast<unsigned long long>(opened->content->contentHash()),
                opened->world->clock().paused() ? " · 일시정지" : " · 도는 중");
    return kExitOk;
}

// 진단 (v0.5 M1-T2) — 검사는 check 와 같고 항목마다 문장 · 고치는 법으로 묶는다
int runDoctor(const SbxOptions& opt, const ecs::ComponentCatalog& catalog) {
    project::DiagnoseOptions o;
    o.engine = engineVersion();
    o.engineBuild = std::format("commit {} · {}", build::kGitCommit, build::kToolchainKey);
    o.system = std::string(build::kSystemName);
    o.packageCache = package::defaultPackageCache();
    const project::DiagnosticReport r = project::diagnose(std::filesystem::path(opt.dir), o, catalog);
    std::fputs(project::formatDiagnosticReport(r).c_str(), stdout);
    return r.ok() ? kExitOk : kExitCheckFailed;
}

// 충돌 보고 묶음 (v0.5 M1-T2): 묶음을 주면 보고, 없으면 보고 폴더의 목록 (새것부터). 이름만 주면 보고 폴더 안에서
// 찾는다
int runReport(const SbxOptions& opt) {
    const std::filesystem::path root =
        opt.reportsDir.empty() ? diag::defaultReportsRoot() : std::filesystem::path(opt.reportsDir);
    if (opt.dir.empty()) {
        const auto bundles = project::listReportBundles(root);
        std::printf("보고 폴더 %s — 묶음 %zu\n", io::displayPath(root).c_str(), bundles.size());
        for (const auto& dir : bundles) {
            const auto b = project::readReportBundle(dir);
            std::printf("  %s  %s\n", dir.filename().string().c_str(),
                        b ? b->reason.c_str() : b.error().message.c_str());
        }
        if (!bundles.empty()) {
            std::printf("보기: sbx report <묶음 이름>\n");
        }
        return kExitOk;
    }
    std::filesystem::path dir(opt.dir);
    std::error_code ec;
    if (!std::filesystem::is_directory(dir, ec) && std::filesystem::is_directory(root / dir, ec)) {
        dir = root / dir;
    }
    const auto b = project::readReportBundle(dir);
    if (!b) {
        printErr(b.error().describe());
        return kExitError;
    }
    std::fputs(project::formatReportBundle(*b, opt.lines, build::kVersionString).c_str(), stdout);
    return kExitOk;
}

} // namespace

int sbx::tool::runSbxCli(std::span<const std::string_view> args, std::string_view program) {
    g_program = program;
    const auto parsed = parseSbxOptions(args);
    if (!parsed) {
        printErr(parsed.error().describe());
        if (program == "sbx") {
            std::fputs(sbxUsage().c_str(), stderr);
        } else { // sandbox 가 넘긴 명령 — 플랫폼 명령줄의 도움말로
            std::fprintf(stderr, "명령 목록: %.*s help · %.*s help-sbx\n", static_cast<int>(program.size()), program.data(),
                         static_cast<int>(program.size()), program.data());
        }
        return kExitError;
    }
    const SbxOptions& opt = *parsed;
    switch (opt.command) {
    case SbxCommand::Help:
        std::fputs(sbxUsage().c_str(), stdout);
        return kExitOk;
    case SbxCommand::Version:
        std::printf("sbx %.*s (%.*s)\n", static_cast<int>(build::kVersionString.size()), build::kVersionString.data(),
                    static_cast<int>(build::kGitCommit.size()), build::kGitCommit.data());
        return kExitOk;
    case SbxCommand::VersionJson:
        std::printf("%s\n", version::programVersionJson("sbx").c_str());
        return kExitOk;
    case SbxCommand::Templates: {
        std::printf("%-18s %s\n", "-", "(--from 없음) 빈 월드 — 내장 콘텐츠, 16 × 16 청크, 일시정지");
        for (const auto& s : scenario::scenarioList()) {
            std::printf("%-18.*s %.*s\n", static_cast<int>(s.name.size()), s.name.data(),
                        static_cast<int>(s.description.size()), s.description.data());
        }
        // 게임 템플릿 (v0.10 M6-T2) — new --template <id>
        for (const project::ProjectTemplateInfo& t :
             project::listProjectTemplates(io::dataDir("samples", SBX_DEFAULT_SAMPLES_DIR))) {
            std::printf("--template %-7s %s — %s\n", t.id.c_str(), t.title.c_str(), t.description.c_str());
        }
        return kExitOk;
    }
    case SbxCommand::Digest: {
        // 패키지 (팩) digest · 캐시 (v0.4 M2-T1, ADR-0071) — 해결 · 설치 (M3) 가 쓰는 것과 같은 함수
        const std::filesystem::path dir(opt.dir);
        auto snap = package::snapshotPack(dir);
        if (!snap) {
            printErr(snap.error().describe());
            return kExitError;
        }
        std::printf("팩 %s %s — 파일 %zu · %llu 바이트\n", snap->id.c_str(),
                    snap->version.empty() ? "(version 없음)" : snap->version.c_str(), snap->files.size(),
                    static_cast<unsigned long long>(snap->bytes));
        std::printf("digest %s\n", snap->digest.c_str());
        if (opt.cache) {
            const std::filesystem::path root =
                opt.cacheDir.empty() ? package::defaultUserCache() : std::filesystem::path(opt.cacheDir);
            auto cached = package::cacheLocalPack(dir, snap->id, root);
            if (!cached) {
                printErr(cached.error().describe());
                return kExitError;
            }
            std::printf("캐시 %s (%s)\n", io::displayPath(cached->dir).c_str(), cached->reused ? "이미 있음" : "넣음");
        }
        return kExitOk;
    }
    case SbxCommand::Resolve: {
        // 의존 그래프 (v0.4 M3-T1, ADR-0071 4) — 매니페스트 dependencies 에서 출발해 소스를 받는다
        const std::filesystem::path dir(opt.dir);
        const auto text = io::readFile(dir / std::string(project::kManifestFile));
        if (!text) {
            printErr(text.error().describe());
            return kExitError;
        }
        const project::ManifestParseResult m = project::parseManifest(*text);
        if (!m.ok()) {
            for (const auto& i : m.issues) {
                printErr(i.describe());
            }
            return kExitCheckFailed;
        }
        const std::filesystem::path root =
            opt.cacheDir.empty() ? package::defaultUserCache() : std::filesystem::path(opt.cacheDir);
        const package::Resolution r = package::resolveDependencies(dir, m.manifest.dependencies, {root, &runProcess});
        std::printf("의존 그래프: 팩 %zu · 오류 %zu\n", r.packs.size(), r.errors.size());
        for (const package::ResolvedPack& p : r.packs) {
            std::string by;
            for (const std::string& b : p.requiredBy) {
                by += (by.empty() ? "" : ", ") + b;
            }
            const char* kind = p.source.kind == content::PackSource::Root   ? "content/"
                               : p.source.kind == content::PackSource::Path ? "path"
                                                                            : "git";
            std::printf(
                "  %s %s · %s · %s%s · digest %.16s… ← %s\n", p.id.c_str(), p.version.empty() ? "?" : p.version.c_str(),
                p.license.empty() ? "라이선스 없음" : p.license.c_str(), kind,
                p.source.kind == content::PackSource::Path  ? (" " + p.source.path).c_str()
                : p.source.kind == content::PackSource::Git ? (" " + p.source.git + " @ " + p.source.rev).c_str()
                                                            : "",
                p.digest.c_str(), by.c_str());
        }
        for (const std::string& e : r.errors) {
            std::printf("  오류: %s\n", e.c_str());
        }
        return r.ok() ? kExitOk : kExitCheckFailed;
    }
    case SbxCommand::Fetch: {
        // Git 소스 (v0.4 M2-T2, ADR-0072) — 시스템 git 을 셸 없이 띄운다 (tools/sbx/Process)
        const std::filesystem::path root =
            opt.cacheDir.empty() ? package::defaultUserCache() : std::filesystem::path(opt.cacheDir);
        auto got = package::fetchGitPack(opt.gitUrl, opt.gitRev, opt.packId, root, &runProcess);
        if (!got) {
            printErr(got.error().describe());
            return kExitError;
        }
        const package::PackSnapshot& s = got->pack.snapshot;
        std::printf("팩 %s %s — 파일 %zu · %llu 바이트\n", s.id.c_str(),
                    s.version.empty() ? "(version 없음)" : s.version.c_str(), s.files.size(),
                    static_cast<unsigned long long>(s.bytes));
        std::printf("commit %s\ndigest %s\n", got->commit.c_str(), s.digest.c_str());
        std::printf("캐시 %s (%s)\n", io::displayPath(got->pack.dir).c_str(), got->pack.reused ? "이미 있음" : "넣음");
        return kExitOk;
    }
    case SbxCommand::Sdk: {
        // SDK 선언 — Host API 표에서 만든다 (v0.3 M2-T2, ADR-0057 2). 저장소의 sdk/ 를 갱신할 때도 이것으로
        const std::filesystem::path out = std::filesystem::path(opt.dir) / script::sdk::kDtsFileName;
        if (auto made = io::createDirectories(out.parent_path()); !made) {
            printErr(made.error().describe());
            return kExitError;
        }
        if (auto w = io::writeFileAtomic(out, script::sdk::generateSandboxDts()); !w) {
            printErr(w.error().describe());
            return kExitError;
        }
        std::printf("SDK 선언을 썼습니다: %s\n", out.string().c_str());
        return kExitOk;
    }
    case SbxCommand::Report:
        return runReport(opt);
    case SbxCommand::Asset:
        return runAsset(opt);
    case SbxCommand::Ui:
        return runUi(opt);
    case SbxCommand::New:
    case SbxCommand::Check:
    case SbxCommand::Build:
    case SbxCommand::Install:
    case SbxCommand::Update:
    case SbxCommand::Add:
    case SbxCommand::Remove:
    case SbxCommand::Test:
    case SbxCommand::Doctor:
    case SbxCommand::Resave:
        break;
    }
    ecs::ComponentCatalog catalog;
    if (auto r = comp::registerCoreComponents(catalog); !r) {
        printErr(r.error().describe());
        return kExitError;
    }
    switch (opt.command) {
    case SbxCommand::New:
        return runNew(opt, catalog);
    case SbxCommand::Build:
        return runBuild(opt, catalog);
    case SbxCommand::Install:
    case SbxCommand::Update:
    case SbxCommand::Add:
    case SbxCommand::Remove:
        return runPackages(opt, catalog);
    case SbxCommand::Test:
        return runTest(opt, catalog);
    case SbxCommand::Doctor:
        return runDoctor(opt, catalog);
    case SbxCommand::Resave:
        return runResave(opt, catalog);
    default:
        return runCheck(std::filesystem::path(opt.dir), catalog);
    }
}
