#include <graphics-ui/core/package_catalog.hpp>

#include <algorithm>
#include <charconv>
#include <new>
#include <unordered_map>

namespace graphics_ui::core {

namespace {

bool isValidUtf8(std::string_view text) noexcept {
    const auto* bytes = reinterpret_cast<const unsigned char*>(text.data());
    const std::size_t n = text.size();
    std::size_t i = 0;
    while (i < n) {
        const unsigned char b0 = bytes[i];
        if (b0 <= 0x7Fu) {
            ++i;
            continue;
        }
        if (b0 >= 0xC2u && b0 <= 0xDFu) {
            if (i + 1 >= n || (bytes[i + 1] & 0xC0u) != 0x80u) return false;
            i += 2;
            continue;
        }
        if (b0 >= 0xE0u && b0 <= 0xEFu) {
            if (i + 2 >= n) return false;
            const unsigned char b1 = bytes[i + 1];
            const unsigned char b2 = bytes[i + 2];
            if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u) return false;
            if (b0 == 0xE0u && b1 < 0xA0u) return false;
            if (b0 == 0xEDu && b1 >= 0xA0u) return false;
            i += 3;
            continue;
        }
        if (b0 >= 0xF0u && b0 <= 0xF4u) {
            if (i + 3 >= n) return false;
            const unsigned char b1 = bytes[i + 1];
            const unsigned char b2 = bytes[i + 2];
            const unsigned char b3 = bytes[i + 3];
            if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u || (b3 & 0xC0u) != 0x80u) return false;
            if (b0 == 0xF0u && b1 < 0x90u) return false;
            if (b0 == 0xF4u && b1 > 0x8Fu) return false;
            i += 4;
            continue;
        }
        return false;
    }
    return true;
}

bool isSafeRelativePath(std::string_view path) noexcept {
    if (path.empty() || !isValidUtf8(path)) return false;
    if (path.front() == '/' || path.front() == '\\') return false;
    if (path.find(':') != std::string_view::npos) return false;

    std::size_t pos = 0;
    while (pos <= path.size()) {
        std::size_t slash = path.find_first_of("/\\", pos);
        if (slash == std::string_view::npos) slash = path.size();
        const std::string_view seg = path.substr(pos, slash - pos);
        if (seg.empty() || seg == "." || seg == "..") return false;
        if (slash == path.size()) break;
        pos = slash + 1;
    }
    return true;
}

bool isValidProjectName(std::string_view name) noexcept {
    if (name.empty() || name.size() > 128u || !isValidUtf8(name)) return false;
    for (const char c : name) {
        const unsigned char uc = static_cast<unsigned char>(c);
        if (uc < 0x20u || c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' ||
            c == '"' || c == '<' || c == '>' || c == '|') {
            return false;
        }
    }
    if (name == "." || name == "..") return false;
    return true;
}

std::string replaceAll(std::string_view text, std::string_view from, std::string_view to) {
    std::string out;
    out.reserve(text.size());
    std::size_t pos = 0;
    while (pos < text.size()) {
        const std::size_t found = text.find(from, pos);
        if (found == std::string_view::npos) {
            out.append(text.substr(pos));
            break;
        }
        out.append(text.substr(pos, found - pos));
        out.append(to);
        pos = found + from.size();
    }
    return out;
}

} // namespace

Result<SemVer> parseSemVer(std::string_view text) {
    const std::size_t d1 = text.find('.');
    if (d1 == std::string_view::npos) return std::unexpected(ErrorCode::invalid_argument);
    const std::size_t d2 = text.find('.', d1 + 1);
    if (d2 == std::string_view::npos || text.find('.', d2 + 1) != std::string_view::npos) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    auto parse_part = [](std::string_view s, std::uint32_t& out) -> bool {
        if (s.empty()) return false;
        std::uint32_t val = 0;
        const auto res = std::from_chars(s.data(), s.data() + s.size(), val);
        if (res.ec != std::errc{} || res.ptr != s.data() + s.size()) return false;
        out = val;
        return true;
    };

    SemVer v;
    if (!parse_part(text.substr(0, d1), v.major) ||
        !parse_part(text.substr(d1 + 1, d2 - d1 - 1), v.minor) ||
        !parse_part(text.substr(d2 + 1), v.patch)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    return v;
}

Result<std::unique_ptr<PackageCatalogModel>> PackageCatalogModel::create(SemVer host_core_version) {
    std::unique_ptr<PackageCatalogModel> model(
        new (std::nothrow) PackageCatalogModel(std::this_thread::get_id(), host_core_version));
    if (!model) return std::unexpected(ErrorCode::out_of_memory);
    return model;
}

Result<void> PackageCatalogModel::checkOwner() const noexcept {
    if (std::this_thread::get_id() != owner_thread_) return std::unexpected(ErrorCode::wrong_thread);
    return {};
}

bool PackageCatalogModel::isCompatible(const PackageManifest& manifest) const noexcept {
    if (host_core_version_ < manifest.min_core_version) return false;
    if (manifest.max_core_version && host_core_version_ > *manifest.max_core_version) return false;
    return true;
}

const PackageRecord* PackageCatalogModel::findPackage(std::string_view package_id) const noexcept {
    for (const auto& rec : packages_) {
        if (rec.manifest.id == package_id) return &rec;
    }
    return nullptr;
}

PackageRecord* PackageCatalogModel::findPackageMut(std::string_view package_id) noexcept {
    for (auto& rec : packages_) {
        if (rec.manifest.id == package_id) return &rec;
    }
    return nullptr;
}

bool PackageCatalogModel::hasDependencyCycle(std::string_view start_id) const {
    // 0 = unvisited, 1 = visiting, 2 = done
    std::unordered_map<std::string_view, int> state;
    auto dfs = [&](auto&& self, std::string_view id) -> bool {
        const auto it = state.find(id);
        if (it != state.end()) return it->second == 1;
        state[id] = 1;
        const PackageRecord* rec = findPackage(id);
        if (rec) {
            for (const auto& dep : rec->manifest.dependencies) {
                if (self(self, dep)) return true;
            }
        }
        state[id] = 2;
        return false;
    };
    return dfs(dfs, start_id);
}

Result<void> PackageCatalogModel::discoverPackage(PackageManifest manifest, PackageTrustState initial_trust) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (manifest.id.empty() || manifest.name.empty() ||
        !isValidUtf8(manifest.id) || !isValidUtf8(manifest.name)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (manifest.max_core_version && *manifest.max_core_version < manifest.min_core_version) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (findPackage(manifest.id) != nullptr) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    for (const auto& dep : manifest.dependencies) {
        if (dep.empty() || dep == manifest.id || !isValidUtf8(dep)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
    }
    for (const auto& tf : manifest.template_files) {
        if (!isSafeRelativePath(tf.relative_path) || !isValidUtf8(tf.content)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
    }

    // 네이티브 코드 포함 패키지는 발견 시 절대 암묵적 신뢰를 허용하지 않는다.
    const PackageTrustState effective_trust =
        manifest.contains_native_code ? PackageTrustState::untrusted : initial_trust;
    const bool compat = isCompatible(manifest);
    packages_.push_back(PackageRecord{std::move(manifest), effective_trust, compat, false});
    return {};
}

Result<void> PackageCatalogModel::grantTrust(std::string_view package_id, bool allow_native_code) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    PackageRecord* rec = findPackageMut(package_id);
    if (!rec) return std::unexpected(ErrorCode::stale_handle);
    if (rec->manifest.contains_native_code && !allow_native_code) {
        last_failure_reason_ = "native code execution requires explicit opt-in";
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    rec->trust = PackageTrustState::trusted_explicit;
    return {};
}

Result<void> PackageCatalogModel::activatePackage(std::string_view package_id) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    PackageRecord* rec = findPackageMut(package_id);
    if (!rec) return std::unexpected(ErrorCode::stale_handle);

    if (!rec->compatible) {
        last_failure_reason_ = "incompatible host Core version";
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    if (rec->trust == PackageTrustState::untrusted) {
        last_failure_reason_ = "package requires explicit trust before activation";
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    if (hasDependencyCycle(package_id)) {
        last_failure_reason_ = "package dependency cycle detected";
        return std::unexpected(ErrorCode::dependency_cycle);
    }
    for (const auto& dep_id : rec->manifest.dependencies) {
        const PackageRecord* dep = findPackage(dep_id);
        if (!dep || !dep->activated) {
            last_failure_reason_ = "missing or inactive dependency: " + dep_id;
            return std::unexpected(ErrorCode::evaluation_failed);
        }
    }

    rec->activated = true;
    last_failure_reason_.clear();
    return {};
}

Result<void> PackageCatalogModel::deactivatePackage(std::string_view package_id) {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    PackageRecord* rec = findPackageMut(package_id);
    if (!rec) return std::unexpected(ErrorCode::stale_handle);

    for (const auto& other : packages_) {
        if (!other.activated || other.manifest.id == package_id) continue;
        if (std::find(other.manifest.dependencies.begin(), other.manifest.dependencies.end(), package_id) !=
            other.manifest.dependencies.end()) {
            last_failure_reason_ = "package is required by active dependent: " + other.manifest.id;
            return std::unexpected(ErrorCode::busy);
        }
    }

    rec->activated = false;
    return {};
}

Result<std::vector<TemplateFileSpec>> PackageCatalogModel::instantiateOfflineTemplate(
    std::string_view package_id,
    std::string_view project_name) const {
    if (const auto own = checkOwner(); !own) return std::unexpected(own.error());
    if (!isValidProjectName(project_name)) return std::unexpected(ErrorCode::invalid_argument);
    const PackageRecord* rec = findPackage(package_id);
    if (!rec) return std::unexpected(ErrorCode::stale_handle);
    if (rec->manifest.kind != PackageKind::project_template) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!rec->compatible) return std::unexpected(ErrorCode::evaluation_failed);
    if (rec->trust == PackageTrustState::untrusted) return std::unexpected(ErrorCode::evaluation_failed);
    if (rec->manifest.template_files.empty()) return std::unexpected(ErrorCode::invalid_argument);

    std::vector<TemplateFileSpec> out;
    out.reserve(rec->manifest.template_files.size());
    for (const auto& tf : rec->manifest.template_files) {
        std::string rel = replaceAll(tf.relative_path, "{{PROJECT_NAME}}", project_name);
        std::replace(rel.begin(), rel.end(), '\\', '/');
        if (!isSafeRelativePath(rel)) return std::unexpected(ErrorCode::invalid_argument);
        out.push_back(TemplateFileSpec{
            std::move(rel),
            replaceAll(tf.content, "{{PROJECT_NAME}}", project_name),
        });
    }
    return out;
}

} // namespace graphics_ui::core
