#include "core/version/ProgramVersion.hpp"

#include <nlohmann/json.hpp>

#include "core/package/GamePackage.hpp"
#include "core/package/Lockfile.hpp"
#include "core/persist/WorldSave.hpp"
#include "core/project/GameProject.hpp"
#include "core/replay/Replay.hpp"
#include "core/simulation/SimVersion.hpp"
#include "foundation/BuildInfo.hpp"
#include <semantoryta/sbs/api/HostApi.hpp>
#include <semantoryta/sbs/vm/Bytecode.hpp>
#include "script/GenesyraScript.hpp"

namespace sbx::version {

std::vector<FormatVersion> coreFormatVersions() {
    return {
        {"sim", sim::kSimVersion, sim::kSimVersion},
        {"bytecode", script::bc::kFormatVersion, script::bc::kFormatVersion},
        {"hostApi", script::api::kHostApiVersion, script::api::kHostApiVersion},
        {"package", package::kMinFormatVersion, package::kFormatVersion},
        {"manifest", project::kMinManifestSchemaVersion, project::kManifestSchemaVersion},
        {"world", persist::kWorldVersion, persist::kWorldVersion},
        {"worldSchema", persist::kSchemaVersion, persist::kSchemaVersion},
        {"replay", replay::kReplayVersion, replay::kReplayVersion},
        {"lock", package::kLockVersion, package::kLockVersion},
    };
}

std::string programVersionJson(std::string_view program, std::span<const FormatVersion> extra) {
    nlohmann::ordered_json formats = nlohmann::ordered_json::object();
    const auto put = [&formats](const FormatVersion& f) {
        const std::string key(f.key);
        if (f.min == f.max) {
            formats[key] = f.max;
        } else {
            formats[key] = {{"min", f.min}, {"max", f.max}};
        }
    };
    for (const FormatVersion& f : coreFormatVersions()) {
        put(f);
    }
    for (const FormatVersion& f : extra) {
        put(f);
    }
    nlohmann::ordered_json j;
    j["schema"] = kProgramVersionSchema;
    j["program"] = std::string(program);
    j["version"] = std::string(build::kVersionString);
    j["commit"] = std::string(build::kGitCommit);
    j["system"] = std::string(build::kSystemName);
    j["compiler"] = std::string(build::kCompilerId);
    j["toolchain"] = std::string(build::kToolchainKey);
    j["formats"] = std::move(formats);
    return j.dump();
}

} // namespace sbx::version
