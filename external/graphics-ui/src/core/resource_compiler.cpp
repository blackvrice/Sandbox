#include <graphics-ui/core/resource_compiler.hpp>
#include <graphics-ui/core/theme_resource_loader.hpp>
#include "utf8.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace graphics_ui::core {

namespace {

constexpr std::array<std::uint8_t, 4> kGurcMagic{'G', 'U', 'R', 'C'};
constexpr std::uint32_t kGurcVersion = 1u;

void appendU8(std::vector<std::uint8_t>& out, std::uint8_t v) {
    out.push_back(v);
}

void appendU32Le(std::vector<std::uint8_t>& out, std::uint32_t v) {
    out.push_back(static_cast<std::uint8_t>(v & 0xFFu));
    out.push_back(static_cast<std::uint8_t>((v >> 8u) & 0xFFu));
    out.push_back(static_cast<std::uint8_t>((v >> 16u) & 0xFFu));
    out.push_back(static_cast<std::uint8_t>((v >> 24u) & 0xFFu));
}

void appendU64Le(std::vector<std::uint8_t>& out, std::uint64_t v) {
    for (int i = 0; i < 8; ++i) {
        out.push_back(static_cast<std::uint8_t>((v >> (i * 8)) & 0xFFu));
    }
}

void appendBytes(std::vector<std::uint8_t>& out, std::span<const std::uint8_t> data) {
    appendU32Le(out, static_cast<std::uint32_t>(data.size()));
    out.insert(out.end(), data.begin(), data.end());
}

void appendString(std::vector<std::uint8_t>& out, std::string_view s) {
    appendU32Le(out, static_cast<std::uint32_t>(s.size()));
    out.insert(out.end(), s.begin(), s.end());
}

bool readU8(std::span<const std::uint8_t> buf, std::size_t& off, std::uint8_t& out) {
    if (off + 1 > buf.size()) return false;
    out = buf[off++];
    return true;
}

bool readU32Le(std::span<const std::uint8_t> buf, std::size_t& off, std::uint32_t& out) {
    if (off + 4 > buf.size()) return false;
    out = static_cast<std::uint32_t>(buf[off]) |
          (static_cast<std::uint32_t>(buf[off + 1]) << 8u) |
          (static_cast<std::uint32_t>(buf[off + 2]) << 16u) |
          (static_cast<std::uint32_t>(buf[off + 3]) << 24u);
    off += 4;
    return true;
}

bool readU64Le(std::span<const std::uint8_t> buf, std::size_t& off, std::uint64_t& out) {
    if (off + 8 > buf.size()) return false;
    out = 0;
    for (int i = 0; i < 8; ++i) {
        out |= (static_cast<std::uint64_t>(buf[off + i]) << (i * 8));
    }
    off += 8;
    return true;
}

bool readBytes(std::span<const std::uint8_t> buf, std::size_t& off, std::vector<std::uint8_t>& out, std::size_t max_len) {
    std::uint32_t len = 0;
    if (!readU32Le(buf, off, len)) return false;
    if (len > max_len || len > buf.size() - off) return false;
    out.assign(buf.begin() + static_cast<std::ptrdiff_t>(off),
               buf.begin() + static_cast<std::ptrdiff_t>(off + len));
    off += len;
    return true;
}

bool readString(std::span<const std::uint8_t> buf, std::size_t& off, std::string& out, std::size_t max_len) {
    std::uint32_t len = 0;
    if (!readU32Le(buf, off, len)) return false;
    if (len > max_len || len > buf.size() - off) return false;
    const std::string_view sv(reinterpret_cast<const char*>(buf.data() + off), len);
    if (!detail::validUtf8(sv)) return false;
    out.assign(sv);
    off += len;
    return true;
}

bool containsMaliciousResourcePayload(std::string_view text) {
    std::string lower;
    lower.reserve(text.size());
    for (char ch : text) {
        lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
    }
    static constexpr std::string_view kBlocked[] = {
        "<script", "javascript:", "url(http://", "url(https://", "url(file://",
        "@shader", "shader-code", "hlsl:", "glsl:", "spirv:", "eval(", "expression(",
    };
    for (const auto pat : kBlocked) {
        if (lower.find(pat) != std::string::npos) return true;
    }
    return false;
}

std::string toLowerAscii(std::string_view s) {
    std::string out(s);
    for (char& ch : out) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return out;
}

std::string_view trimAscii(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.remove_suffix(1);
    return s;
}

std::string bytesToString(std::span<const std::uint8_t> bytes) {
    return std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size());
}

// 간단한 Localization 포맷("key = value" 행 또는 평탄 JSON {"key":"value"}) 파서.
Result<std::unordered_map<std::string, std::string>> parseLocalizationBytes(std::span<const std::uint8_t> bytes) {
    std::unordered_map<std::string, std::string> table;
    const std::string text = bytesToString(bytes);
    const std::string_view trimmed = trimAscii(text);
    if (trimmed.empty()) return std::unexpected(ErrorCode::invalid_argument);

    if (trimmed.front() == '{') {
        if (trimmed.back() != '}') return std::unexpected(ErrorCode::invalid_argument);
        std::size_t pos = 1;
        while (pos < trimmed.size()) {
            const std::size_t kq1 = trimmed.find('"', pos);
            if (kq1 == std::string_view::npos) break;
            const std::size_t kq2 = trimmed.find('"', kq1 + 1);
            if (kq2 == std::string_view::npos) return std::unexpected(ErrorCode::invalid_argument);
            const std::size_t colon = trimmed.find(':', kq2 + 1);
            if (colon == std::string_view::npos) return std::unexpected(ErrorCode::invalid_argument);
            const std::size_t vq1 = trimmed.find('"', colon + 1);
            if (vq1 == std::string_view::npos) return std::unexpected(ErrorCode::invalid_argument);
            const std::size_t vq2 = trimmed.find('"', vq1 + 1);
            if (vq2 == std::string_view::npos) return std::unexpected(ErrorCode::invalid_argument);
            std::string key(trimmed.substr(kq1 + 1, kq2 - kq1 - 1));
            std::string val(trimmed.substr(vq1 + 1, vq2 - vq1 - 1));
            if (key.empty()) return std::unexpected(ErrorCode::invalid_argument);
            table[std::move(key)] = std::move(val);
            pos = vq2 + 1;
        }
        if (table.empty()) return std::unexpected(ErrorCode::invalid_argument);
        return table;
    }

    // key=value 줄 단위 파싱.
    std::istringstream iss(text);
    std::string line;
    while (std::getline(iss, line)) {
        const std::string_view sv = trimAscii(line);
        if (sv.empty() || sv.front() == '#' || sv.starts_with("//")) continue;
        const std::size_t eq = sv.find('=');
        if (eq == std::string_view::npos) return std::unexpected(ErrorCode::invalid_argument);
        const std::string_view k = trimAscii(sv.substr(0, eq));
        const std::string_view v = trimAscii(sv.substr(eq + 1));
        if (k.empty()) return std::unexpected(ErrorCode::invalid_argument);
        table[std::string(k)] = std::string(v);
    }
    if (table.empty()) return std::unexpected(ErrorCode::invalid_argument);
    return table;
}

std::string inferLocaleFromPath(std::string_view logical_path) {
    const std::string lower = toLowerAscii(logical_path);
    const std::size_t slash = lower.find_last_of('/');
    const std::string file = (slash == std::string::npos) ? lower : lower.substr(slash + 1);
    const std::size_t dot = file.find('.');
    if (dot != std::string::npos && dot > 0) {
        return file.substr(0, dot);
    }
    return "default";
}

bool isValidCppIdentifier(std::string_view name) {
    if (name.empty()) return false;
    const unsigned char first = static_cast<unsigned char>(name.front());
    if (!(std::isalpha(first) || first == '_')) return false;
    for (char ch : name) {
        const unsigned char u = static_cast<unsigned char>(ch);
        if (!(std::isalnum(u) || u == '_')) return false;
    }
    return true;
}

} // namespace

bool ResourceCompiler::validateLogicalPath(std::string_view logical_path) noexcept {
    if (logical_path.empty() || logical_path.size() > 512) return false;
    if (logical_path.front() == '/' || logical_path.front() == '\\') return false;
    if (logical_path.back() == '/' || logical_path.back() == '\\') return false;

    std::size_t seg_start = 0;
    for (std::size_t i = 0; i <= logical_path.size(); ++i) {
        if (i < logical_path.size()) {
            const char ch = logical_path[i];
            if (ch == '\0' || ch == '\\' || ch == ':') return false;
        }
        if (i == logical_path.size() || logical_path[i] == '/') {
            const std::string_view seg = logical_path.substr(seg_start, i - seg_start);
            if (seg.empty() || seg == "." || seg == "..") return false;
            seg_start = i + 1;
        }
    }
    return true;
}

std::optional<ResourceAssetKind> ResourceCompiler::inferAssetKind(std::string_view logical_path) noexcept {
    if (!validateLogicalPath(logical_path)) return std::nullopt;
    const std::string lower = toLowerAscii(logical_path);
    const std::size_t slash = lower.find_last_of('/');
    const std::string filename = (slash == std::string::npos) ? lower : lower.substr(slash + 1);

    if (filename == "manifest.json" || lower.ends_with(".manifest.json")) {
        return ResourceAssetKind::manifest;
    }
    if (filename == "templates.gxml" || lower.find("templates/") != std::string::npos) {
        if (lower.ends_with(".gxml")) return ResourceAssetKind::control_template;
    }
    if (lower.ends_with(".gxml")) return ResourceAssetKind::gxml;
    if (lower.ends_with(".gcss")) {
        if (lower.find("materials/") != std::string::npos || filename.find("material") != std::string::npos) {
            return ResourceAssetKind::material;
        }
        if (lower.find("animations/") != std::string::npos || filename.find("animation") != std::string::npos) {
            return ResourceAssetKind::animation;
        }
        return ResourceAssetKind::gcss;
    }
    if (lower.ends_with(".ttf") || lower.ends_with(".otf") || lower.ends_with(".woff2") || lower.ends_with(".font")) {
        return ResourceAssetKind::font;
    }
    if (lower.ends_with(".svg") || lower.ends_with(".ico") || lower.find("icons/") != std::string::npos) {
        return ResourceAssetKind::icon;
    }
    if (lower.ends_with(".png") || lower.ends_with(".jpg") || lower.ends_with(".jpeg") ||
        lower.ends_with(".webp") || lower.ends_with(".bmp")) {
        return ResourceAssetKind::image;
    }
    if (lower.ends_with(".loc") || lower.ends_with(".strings") ||
        (lower.find("locales/") != std::string::npos && lower.ends_with(".json"))) {
        return ResourceAssetKind::localization;
    }
    return std::nullopt;
}

std::uint64_t ResourceCompiler::computeFnv1a64(std::span<const std::uint8_t> bytes) noexcept {
    std::uint64_t hash = 14695981039346656037ULL;
    for (std::uint8_t b : bytes) {
        hash ^= static_cast<std::uint64_t>(b);
        hash *= 1099511628211ULL;
    }
    return hash;
}

Result<CompiledResourceBundle> ResourceCompiler::compileFromSources(
    const std::vector<ResourceSourceEntry>& entries,
    const ResourceCompileOptions& options) {
    if (options.bundle_id.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    CompiledResourceBundle bundle{};
    bundle.format_version = kGurcVersion;
    bundle.bundle_id = options.bundle_id;
    bundle.loaded_mode = ResourceLoadMode::runtime;
    bundle.revision = 1;
    bundle.entries.reserve(entries.size());

    std::uint64_t total_bytes = 0;
    std::unordered_map<std::string, bool> seen_paths;

    for (const auto& src : entries) {
        if (!validateLogicalPath(src.logical_path)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (seen_paths.contains(src.logical_path)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        seen_paths[src.logical_path] = true;

        if (src.raw_bytes.empty() || src.raw_bytes.size() > options.max_entry_bytes) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        total_bytes += src.raw_bytes.size();
        if (total_bytes > options.max_total_bytes) {
            return std::unexpected(ErrorCode::invalid_argument);
        }

        CompiledResourceEntry out{};
        out.logical_path = src.logical_path;
        out.kind = src.kind;
        out.locale = src.locale;
        out.raw_bytes = src.raw_bytes;
        out.content_hash_fnv64 = computeFnv1a64(src.raw_bytes);

        if (options.strict_validation) {
            switch (src.kind) {
                case ResourceAssetKind::gxml:
                case ResourceAssetKind::control_template: {
                    const std::string txt = bytesToString(src.raw_bytes);
                    if (!detail::validUtf8(txt) || containsMaliciousResourcePayload(txt)) {
                        return std::unexpected(ErrorCode::invalid_argument);
                    }
                    auto aot = compileGxmlGcssToAot(txt, "");
                    if (!aot) return std::unexpected(aot.error());
                    if (aot->size() > options.max_entry_bytes) {
                        return std::unexpected(ErrorCode::limit_exceeded);
                    }
                    out.compiled_payload.resize(aot->size());
                    for (std::size_t bi = 0; bi < aot->size(); ++bi) {
                        out.compiled_payload[bi] = std::to_integer<std::uint8_t>((*aot)[bi]);
                    }
                    break;
                }
                case ResourceAssetKind::gcss:
                case ResourceAssetKind::material:
                case ResourceAssetKind::animation: {
                    const std::string txt = bytesToString(src.raw_bytes);
                    if (!detail::validUtf8(txt) || containsMaliciousResourcePayload(txt)) {
                        return std::unexpected(ErrorCode::invalid_argument);
                    }
                    auto aot = compileGxmlGcssToAot("<Panel/>", txt);
                    if (!aot) return std::unexpected(aot.error());
                    if (aot->size() > options.max_entry_bytes) {
                        return std::unexpected(ErrorCode::limit_exceeded);
                    }
                    out.compiled_payload.resize(aot->size());
                    for (std::size_t bi = 0; bi < aot->size(); ++bi) {
                        out.compiled_payload[bi] = std::to_integer<std::uint8_t>((*aot)[bi]);
                    }
                    break;
                }
                case ResourceAssetKind::manifest: {
                    const std::string txt = bytesToString(src.raw_bytes);
                    if (!detail::validUtf8(txt) || containsMaliciousResourcePayload(txt)) {
                        return std::unexpected(ErrorCode::invalid_argument);
                    }
                    const std::string_view tv = trimAscii(txt);
                    if (tv.size() < 2 || tv.front() != '{' || tv.back() != '}' ||
                        tv.find("\"id\"") == std::string_view::npos) {
                        return std::unexpected(ErrorCode::invalid_argument);
                    }
                    out.compiled_payload = src.raw_bytes;
                    break;
                }
                case ResourceAssetKind::localization: {
                    const std::string txt = bytesToString(src.raw_bytes);
                    if (!detail::validUtf8(txt)) {
                        return std::unexpected(ErrorCode::invalid_argument);
                    }
                    auto loc = parseLocalizationBytes(src.raw_bytes);
                    if (!loc) return std::unexpected(loc.error());
                    if (out.locale.empty()) {
                        out.locale = inferLocaleFromPath(src.logical_path);
                    }
                    // 정규화된 바이너리 KV 테이블로 저장.
                    std::vector<std::pair<std::string, std::string>> sorted_kv(loc->begin(), loc->end());
                    std::sort(sorted_kv.begin(), sorted_kv.end());
                    appendU32Le(out.compiled_payload, static_cast<std::uint32_t>(sorted_kv.size()));
                    for (const auto& [k, v] : sorted_kv) {
                        appendString(out.compiled_payload, k);
                        appendString(out.compiled_payload, v);
                    }
                    break;
                }
                case ResourceAssetKind::font:
                case ResourceAssetKind::icon:
                case ResourceAssetKind::image: {
                    // 바이너리/벡터 에셋은 비어있지 않음 및 해시 무결성으로 검증하고 페이로드 보존.
                    out.compiled_payload = src.raw_bytes;
                    break;
                }
            }
        } else {
            out.compiled_payload = src.raw_bytes;
        }

        bundle.entries.push_back(std::move(out));
    }

    // 결정적 순서를 위해 logical_path 기준 정렬 후 인덱스 구축.
    std::sort(bundle.entries.begin(), bundle.entries.end(),
              [](const CompiledResourceEntry& a, const CompiledResourceEntry& b) {
                  return a.logical_path < b.logical_path;
              });
    for (std::size_t i = 0; i < bundle.entries.size(); ++i) {
        bundle.index_by_path[bundle.entries[i].logical_path] = i;
    }
    return bundle;
}

Result<std::vector<std::uint8_t>> ResourceCompiler::serializeAot(const CompiledResourceBundle& bundle) {
    if (bundle.bundle_id.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    std::vector<std::uint8_t> body;
    body.reserve(256);

    appendString(body, bundle.bundle_id);
    appendU64Le(body, bundle.revision);
    appendU32Le(body, static_cast<std::uint32_t>(bundle.entries.size()));

    for (const auto& e : bundle.entries) {
        if (!validateLogicalPath(e.logical_path)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        appendString(body, e.logical_path);
        appendU8(body, static_cast<std::uint8_t>(e.kind));
        appendString(body, e.locale);
        appendU64Le(body, e.content_hash_fnv64);
        appendBytes(body, e.raw_bytes);
        appendBytes(body, e.compiled_payload);
    }

    const std::uint64_t body_checksum = computeFnv1a64(body);
    std::vector<std::uint8_t> out;
    out.reserve(16 + body.size());
    out.insert(out.end(), kGurcMagic.begin(), kGurcMagic.end());
    appendU32Le(out, kGurcVersion);
    appendU64Le(out, body_checksum);
    out.insert(out.end(), body.begin(), body.end());
    return out;
}

Result<CompiledResourceBundle> ResourceCompiler::deserializeAot(
    std::span<const std::uint8_t> aot_bytes,
    ResourceLoadMode target_mode) {
    if (aot_bytes.size() < 16) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!std::equal(kGurcMagic.begin(), kGurcMagic.end(), aot_bytes.begin())) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    std::size_t off = 4;
    std::uint32_t ver = 0;
    std::uint64_t expected_checksum = 0;
    if (!readU32Le(aot_bytes, off, ver) || ver != kGurcVersion) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!readU64Le(aot_bytes, off, expected_checksum)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    const std::span<const std::uint8_t> body = aot_bytes.subspan(off);
    if (computeFnv1a64(body) != expected_checksum) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    CompiledResourceBundle bundle{};
    bundle.format_version = ver;
    bundle.loaded_mode = target_mode;

    std::size_t boff = 0;
    if (!readString(body, boff, bundle.bundle_id, 512) || bundle.bundle_id.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!readU64Le(body, boff, bundle.revision)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    std::uint32_t count = 0;
    if (!readU32Le(body, boff, count) || count > 65536u) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    constexpr std::size_t kMaxEntryBytes = 32ULL * 1024ULL * 1024ULL;
    bundle.entries.reserve(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        CompiledResourceEntry e{};
        std::uint8_t kind_raw = 0;
        if (!readString(body, boff, e.logical_path, 512) || !validateLogicalPath(e.logical_path)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (!readU8(body, boff, kind_raw) || kind_raw > static_cast<std::uint8_t>(ResourceAssetKind::localization)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        e.kind = static_cast<ResourceAssetKind>(kind_raw);
        if (!readString(body, boff, e.locale, 64)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (!readU64Le(body, boff, e.content_hash_fnv64)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (!readBytes(body, boff, e.raw_bytes, kMaxEntryBytes)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (!readBytes(body, boff, e.compiled_payload, kMaxEntryBytes)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (computeFnv1a64(e.raw_bytes) != e.content_hash_fnv64) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (bundle.index_by_path.contains(e.logical_path)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        bundle.index_by_path[e.logical_path] = bundle.entries.size();
        bundle.entries.push_back(std::move(e));
    }

    if (boff != body.size()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    return bundle;
}

Result<std::string> ResourceCompiler::emitEmbeddedCppHeader(
    const CompiledResourceBundle& bundle,
    std::string_view symbol_name) {
    if (!isValidCppIdentifier(symbol_name)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    auto aot = serializeAot(bundle);
    if (!aot) return std::unexpected(aot.error());

    std::ostringstream oss;
    oss << "#pragma once\n"
        << "// Auto-generated by GraphicsUI ResourceCompiler (GURC v1).\n"
        << "#include <array>\n"
        << "#include <cstdint>\n\n"
        << "inline constexpr std::array<std::uint8_t, " << aot->size() << "> " << symbol_name << " = {\n";
    for (std::size_t i = 0; i < aot->size(); ++i) {
        if (i % 16 == 0) oss << "    ";
        oss << "0x" << std::hex << std::setw(2) << std::setfill('0') << static_cast<unsigned>((*aot)[i]) << std::dec;
        if (i + 1 < aot->size()) oss << ",";
        if (i % 16 == 15 || i + 1 == aot->size()) oss << "\n";
        else oss << " ";
    }
    oss << "};\n";
    return oss.str();
}

Result<CompiledResourceBundle> ResourceCompiler::loadFromDirectory(
    std::string_view root_directory,
    const ResourceCompileOptions& options) {
    namespace fs = std::filesystem;
    if (root_directory.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    std::error_code ec;
    const fs::path root = fs::weakly_canonical(fs::path(root_directory), ec);
    if (ec || !fs::exists(root, ec) || !fs::is_directory(root, ec)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    std::vector<ResourceSourceEntry> sources;
    for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
         !ec && it != end; it.increment(ec)) {
        if (it->is_symlink(ec)) {
            // 심볼릭 링크 탈출 방지.
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (!it->is_regular_file(ec)) continue;

        const fs::path rel = fs::relative(it->path(), root, ec);
        if (ec) return std::unexpected(ErrorCode::invalid_argument);
        const std::string logical = rel.generic_string();
        if (!validateLogicalPath(logical)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }

        const auto kind = inferAssetKind(logical);
        if (!kind) {
            // LICENSE/README 등 비리소스 보조 파일은 스킵한다.
            continue;
        }

        std::ifstream ifs(it->path(), std::ios::binary);
        if (!ifs) return std::unexpected(ErrorCode::evaluation_failed);
        std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
        if (bytes.empty()) continue;

        ResourceSourceEntry src{};
        src.logical_path = logical;
        src.kind = *kind;
        src.raw_bytes = std::move(bytes);
        if (*kind == ResourceAssetKind::localization) {
            src.locale = inferLocaleFromPath(logical);
        }
        sources.push_back(std::move(src));
    }

    if (sources.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    auto compiled = compileFromSources(sources, options);
    if (!compiled) return std::unexpected(compiled.error());
    compiled->loaded_mode = ResourceLoadMode::external;
    return compiled;
}

Result<void> ResourcePipeline::loadRuntime(
    const std::vector<ResourceSourceEntry>& entries,
    const ResourceCompileOptions& options) {
    auto compiled = ResourceCompiler::compileFromSources(entries, options);
    if (!compiled) return std::unexpected(compiled.error());
    bundle_ = std::move(*compiled);
    bundle_.loaded_mode = ResourceLoadMode::runtime;
    external_root_.clear();
    external_hashes_.clear();
    rebuildLocalizationIndex();
    return {};
}

Result<void> ResourcePipeline::loadAot(std::span<const std::uint8_t> aot_bytes) {
    auto loaded = ResourceCompiler::deserializeAot(aot_bytes, ResourceLoadMode::aot);
    if (!loaded) return std::unexpected(loaded.error());
    bundle_ = std::move(*loaded);
    external_root_.clear();
    external_hashes_.clear();
    rebuildLocalizationIndex();
    return {};
}

Result<void> ResourcePipeline::loadEmbedded(std::span<const std::uint8_t> embedded_bytes) {
    auto loaded = ResourceCompiler::deserializeAot(embedded_bytes, ResourceLoadMode::embedded);
    if (!loaded) return std::unexpected(loaded.error());
    bundle_ = std::move(*loaded);
    external_root_.clear();
    external_hashes_.clear();
    rebuildLocalizationIndex();
    return {};
}

Result<void> ResourcePipeline::loadExternal(
    std::string_view root_directory,
    const ResourceCompileOptions& options) {
    auto loaded = ResourceCompiler::loadFromDirectory(root_directory, options);
    if (!loaded) return std::unexpected(loaded.error());
    bundle_ = std::move(*loaded);
    external_root_ = std::string(root_directory);
    external_options_ = options;
    external_hashes_.clear();
    for (const auto& e : bundle_.entries) {
        external_hashes_[e.logical_path] = e.content_hash_fnv64;
    }
    rebuildLocalizationIndex();
    return {};
}

Result<ResourceHotReloadReport> ResourcePipeline::pollHotReload() {
    if (bundle_.loaded_mode != ResourceLoadMode::external || external_root_.empty()) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }

    auto next = ResourceCompiler::loadFromDirectory(external_root_, external_options_);
    if (!next) {
        // 재컴파일 실패 시 기존 유효 번들을 그대로 보존(원자적 롤백)한다.
        return std::unexpected(next.error());
    }

    ResourceHotReloadReport report{};
    std::unordered_map<std::string, std::uint64_t> next_hashes;
    for (const auto& e : next->entries) {
        next_hashes[e.logical_path] = e.content_hash_fnv64;
        auto it = external_hashes_.find(e.logical_path);
        if (it == external_hashes_.end()) {
            report.added_paths.push_back(e.logical_path);
        } else if (it->second != e.content_hash_fnv64) {
            report.changed_paths.push_back(e.logical_path);
        }
    }
    for (const auto& [old_path, _] : external_hashes_) {
        if (!next_hashes.contains(old_path)) {
            report.removed_paths.push_back(old_path);
        }
    }

    if (!report.added_paths.empty() || !report.changed_paths.empty() || !report.removed_paths.empty()) {
        const std::uint64_t next_rev = bundle_.revision + 1;
        next->revision = next_rev;
        bundle_ = std::move(*next);
        external_hashes_ = std::move(next_hashes);
        rebuildLocalizationIndex();
        report.reloaded = true;
        report.new_revision = next_rev;
    } else {
        report.reloaded = false;
        report.new_revision = bundle_.revision;
    }
    return report;
}

Result<const CompiledResourceEntry*> ResourcePipeline::getEntry(std::string_view logical_path) const {
    const auto it = bundle_.index_by_path.find(std::string(logical_path));
    if (it == bundle_.index_by_path.end() || it->second >= bundle_.entries.size()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    return &bundle_.entries[it->second];
}

Result<std::string> ResourcePipeline::getText(std::string_view logical_path) const {
    auto entry = getEntry(logical_path);
    if (!entry) return std::unexpected(entry.error());
    return bytesToString((*entry)->raw_bytes);
}

Result<CompiledGxmlPackage> ResourcePipeline::instantiateGxmlPackage(
    std::string_view gxml_logical_path,
    std::string_view gcss_logical_path) const {
    auto gxml_entry = getEntry(gxml_logical_path);
    if (!gxml_entry) return std::unexpected(gxml_entry.error());
    if ((*gxml_entry)->kind != ResourceAssetKind::gxml &&
        (*gxml_entry)->kind != ResourceAssetKind::control_template) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    auto toByteSpan = [](const std::vector<std::uint8_t>& v) {
        return std::span<const std::byte>(reinterpret_cast<const std::byte*>(v.data()), v.size());
    };

    if (gcss_logical_path.empty()) {
        // AOT/Embedded/Runtime/External 모두 동일한 GUIA v1 페이로드 경로로 인스턴스화.
        if (!(*gxml_entry)->compiled_payload.empty()) {
            return loadGxmlGcssFromAot(toByteSpan((*gxml_entry)->compiled_payload));
        }
        return parseGxmlGcssRuntime(bytesToString((*gxml_entry)->raw_bytes), "");
    }

    auto gcss_entry = getEntry(gcss_logical_path);
    if (!gcss_entry) return std::unexpected(gcss_entry.error());
    if ((*gcss_entry)->kind != ResourceAssetKind::gcss &&
        (*gcss_entry)->kind != ResourceAssetKind::material &&
        (*gcss_entry)->kind != ResourceAssetKind::animation) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    // GXML(AOT)과 GCSS(AOT)를 결합하거나 텍스트에서 동일 패키지로 구성.
    if (!(*gxml_entry)->compiled_payload.empty() && !(*gcss_entry)->compiled_payload.empty()) {
        auto gxml_pkg = loadGxmlGcssFromAot(toByteSpan((*gxml_entry)->compiled_payload));
        auto gcss_pkg = loadGxmlGcssFromAot(toByteSpan((*gcss_entry)->compiled_payload));
        if (gxml_pkg && gcss_pkg) {
            gxml_pkg->rules = std::move(gcss_pkg->rules);
            gxml_pkg->keyframes = std::move(gcss_pkg->keyframes);
            return gxml_pkg;
        }
    }
    return parseGxmlGcssRuntime(bytesToString((*gxml_entry)->raw_bytes),
                                bytesToString((*gcss_entry)->raw_bytes));
}

Result<std::string> ResourcePipeline::lookupLocalizedString(
    std::string_view key,
    std::string_view locale) const {
    if (key.empty()) return std::unexpected(ErrorCode::invalid_argument);

    const std::string key_str(key);
    if (!locale.empty()) {
        const auto lit = localization_tables_.find(toLowerAscii(locale));
        if (lit != localization_tables_.end()) {
            const auto kit = lit->second.find(key_str);
            if (kit != lit->second.end()) return kit->second;
        }
    }
    for (const auto& [loc_name, tbl] : localization_tables_) {
        (void)loc_name;
        const auto kit = tbl.find(key_str);
        if (kit != tbl.end()) return kit->second;
    }
    return std::unexpected(ErrorCode::invalid_argument);
}

void ResourcePipeline::rebuildLocalizationIndex() {
    localization_tables_.clear();
    for (const auto& e : bundle_.entries) {
        if (e.kind != ResourceAssetKind::localization) continue;
        const std::string loc_key = toLowerAscii(e.locale.empty() ? "default" : e.locale);
        auto& tbl = localization_tables_[loc_key];

        // 정규화된 바이너리 페이로드 우선 복원, 없으면 raw_bytes 파싱.
        std::size_t off = 0;
        std::uint32_t count = 0;
        bool parsed_bin = false;
        if (!e.compiled_payload.empty() && readU32Le(e.compiled_payload, off, count)) {
            parsed_bin = true;
            for (std::uint32_t i = 0; i < count; ++i) {
                std::string k, v;
                if (!readString(e.compiled_payload, off, k, 4096) ||
                    !readString(e.compiled_payload, off, v, 65536)) {
                    parsed_bin = false;
                    break;
                }
                tbl[std::move(k)] = std::move(v);
            }
        }
        if (!parsed_bin) {
            if (auto parsed = parseLocalizationBytes(e.raw_bytes)) {
                for (auto& [k, v] : *parsed) {
                    tbl[k] = std::move(v);
                }
            }
        }
    }
}

namespace {

std::string documentKindToTag(DocumentKind k) {
    switch (k) {
        case DocumentKind::window: return "Window";
        case DocumentKind::panel: return "Panel";
        case DocumentKind::stack_panel: return "StackPanel";
        case DocumentKind::grid: return "Grid";
        case DocumentKind::flex_panel: return "FlexPanel";
        case DocumentKind::text_block: return "Label";
        case DocumentKind::text_box: return "TextBox";
        case DocumentKind::button: return "Button";
        case DocumentKind::menu_bar: return "MenuBar";
        case DocumentKind::menu_item: return "MenuItem";
        case DocumentKind::toolbar: return "ToolBar";
        case DocumentKind::status_bar: return "StatusBar";
        case DocumentKind::ribbon: return "Ribbon";
        case DocumentKind::dialog: return "Dialog";
        case DocumentKind::splitter: return "Splitter";
        case DocumentKind::tab_control: return "TabControl";
        case DocumentKind::tab_item: return "TabItem";
        case DocumentKind::property_grid: return "PropertyGrid";
        case DocumentKind::node_graph: return "NodeGraph";
        case DocumentKind::virtual_canvas: return "VirtualCanvas";
        case DocumentKind::code_editor: return "CodeEditor";
    }
    return "Panel";
}

GcssPseudoState documentStateToPseudo(DocumentState st) noexcept {
    switch (st) {
        case DocumentState::none: return GcssPseudoState::none;
        case DocumentState::disabled: return GcssPseudoState::disabled;
        case DocumentState::focus: return GcssPseudoState::focus;
        case DocumentState::hover: return GcssPseudoState::hover;
        case DocumentState::pressed: return GcssPseudoState::active;
    }
    return GcssPseudoState::none;
}

std::string serializeGxmlPackageToSource(const CompiledGxmlPackage& pkg) {
    std::ostringstream oss;
    // 간단한 계층 또는 평탄 GXML 직렬화(parent_index 기반 재귀).
    auto emitNode = [&](auto&& self, std::size_t idx) -> void {
        const auto& n = pkg.nodes[idx];
        oss << "<" << n.tag;
        if (!n.id.empty()) oss << " id=\"" << n.id << "\"";
        if (!n.class_name.empty()) {
            oss << " class=\"" << n.class_name << "\"";
        }
        for (const auto& [k, v] : n.attributes) {
            if (k == "id" || k == "class") continue;
            oss << " " << k << "=\"" << v << "\"";
        }
        std::vector<std::size_t> children;
        for (std::size_t j = 0; j < pkg.nodes.size(); ++j) {
            if (pkg.nodes[j].parent_index && *pkg.nodes[j].parent_index == static_cast<std::uint32_t>(idx)) {
                children.push_back(j);
            }
        }
        if (children.empty() && n.text_template.empty()) {
            oss << "/>";
        } else {
            oss << ">";
            if (!n.text_template.empty()) oss << n.text_template;
            for (std::size_t ch : children) {
                self(self, ch);
            }
            oss << "</" << n.tag << ">";
        }
    };

    bool emitted_any = false;
    for (std::size_t i = 0; i < pkg.nodes.size(); ++i) {
        if (!pkg.nodes[i].parent_index) {
            emitNode(emitNode, i);
            emitted_any = true;
        }
    }
    if (!emitted_any) return "<Panel/>";
    return oss.str();
}

std::string themeVariantName(ThemeVariant v) {
    switch (v) {
        case ThemeVariant::light: return "light";
        case ThemeVariant::dark: return "dark";
        case ThemeVariant::high_contrast_dark: return "high_contrast_dark";
        case ThemeVariant::high_contrast_light: return "high_contrast_light";
    }
    return "dark";
}

} // namespace

AotFormatKind detectAotFormat(std::span<const std::uint8_t> bytes) noexcept {
    if (bytes.size() >= 8) {
        const std::string_view sv8(reinterpret_cast<const char*>(bytes.data()), 8);
        if (sv8 == std::string_view("GUIIR\r\n\x1a", 8)) return AotFormatKind::document_ir_binary;
        if (sv8 == std::string_view("GUIBC\r\n\x1a", 8)) return AotFormatKind::document_ir_bytecode;
        if (sv8 == std::string_view("GUIHY\r\n\x1a", 8)) return AotFormatKind::document_ir_hybrid;
    }
    if (bytes.size() >= 4) {
        const std::string_view sv4(reinterpret_cast<const char*>(bytes.data()), 4);
        if (sv4 == "GUIA") return AotFormatKind::gxml_guia_v1;
        if (sv4 == "GUIT") return AotFormatKind::theme_guit_v1;
        if (sv4 == "GURC") return AotFormatKind::resource_bundle_gurc_v1;
    }
    return AotFormatKind::unknown;
}

Result<CompiledGxmlPackage> AotFormatMigrator::convertDocumentIrToGxmlPackage(const DocumentIr& ir) {
    if (ir.document.nodes.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    CompiledGxmlPackage pkg{};
    pkg.version = 1;
    pkg.nodes.reserve(ir.document.nodes.size());

    for (std::size_t i = 0; i < ir.document.nodes.size(); ++i) {
        const auto& dn = ir.document.nodes[i];
        GxmlTemplateNode tn{};
        tn.tag = documentKindToTag(dn.type);
        tn.id = dn.id;
        for (std::size_t ci = 0; ci < dn.classes.size(); ++ci) {
            if (ci > 0) tn.class_name += " ";
            tn.class_name += dn.classes[ci];
        }
        if (dn.parent && *dn.parent < ir.document.nodes.size()) {
            tn.parent_index = static_cast<std::uint32_t>(*dn.parent);
        }
        if (!dn.text.empty()) {
            tn.attributes["label"] = dn.text;
            tn.text_template = dn.text;
        }
        if (!dn.enabled) {
            tn.attributes["disabled"] = "true";
        }
        if (!dn.command.empty()) {
            tn.attributes["command"] = dn.command;
        }
        if (dn.horizontal) {
            tn.attributes["orientation"] = "horizontal";
        }
        pkg.nodes.push_back(std::move(tn));
    }

    std::uint32_t order = 0;
    for (const auto& dr : ir.document.rules) {
        if (dr.selector.empty()) continue;
        const auto& leaf = dr.selector.back();
        GcssAdvancedRule r{};
        if (leaf.type) r.tag = documentKindToTag(*leaf.type);
        r.id = leaf.id;
        if (!leaf.classes.empty()) r.class_name = leaf.classes.front();
        r.pseudo = documentStateToPseudo(leaf.state);
        r.source_order = order++;
        r.color = dr.style.color;
        r.background = dr.style.background;
        if (dr.style.width) r.extended.width = dr.style.width;
        if (dr.style.height) r.extended.height = dr.style.height;
        if (dr.style.gap) r.extended.gap = dr.style.gap;
        if (dr.style.font_size) r.extended.font_size = dr.style.font_size;
        if (dr.min_width || dr.max_width) {
            GcssMediaCondition mc{};
            mc.min_width = dr.min_width;
            mc.max_width = dr.max_width;
            r.media = mc;
        }
        pkg.rules.push_back(std::move(r));
    }
    return pkg;
}

Result<CompiledResourceBundle> AotFormatMigrator::migrateDocumentIrToGurc(
    std::span<const std::byte> guir_bytes,
    std::string_view bundle_id) {
    const std::span<const std::uint8_t> u8(reinterpret_cast<const std::uint8_t*>(guir_bytes.data()), guir_bytes.size());
    const AotFormatKind kind = detectAotFormat(u8);
    Result<DocumentIr> ir = std::unexpected(ErrorCode::invalid_argument);
    if (kind == AotFormatKind::document_ir_binary) {
        ir = loadDocumentIr(guir_bytes);
    } else if (kind == AotFormatKind::document_ir_bytecode) {
        ir = loadDocumentBytecode(guir_bytes);
    } else {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!ir) return std::unexpected(ir.error());

    auto pkg = convertDocumentIrToGxmlPackage(*ir);
    if (!pkg) return std::unexpected(pkg.error());

    const std::string gxml_src = serializeGxmlPackageToSource(*pkg);
    std::vector<ResourceSourceEntry> entries;
    entries.push_back(ResourceSourceEntry{
        "views/main.gxml",
        ResourceAssetKind::gxml,
        std::vector<std::uint8_t>(gxml_src.begin(), gxml_src.end()),
        ""});

    ResourceCompileOptions opts{};
    opts.bundle_id = bundle_id.empty() ? "migrated.guir.bundle" : std::string(bundle_id);
    return ResourceCompiler::compileFromSources(entries, opts);
}

Result<CompiledResourceBundle> AotFormatMigrator::migrateGuiaToGurc(
    std::span<const std::byte> guia_bytes,
    std::string_view bundle_id) {
    auto pkg = loadGxmlGcssFromAot(guia_bytes);
    if (!pkg) return std::unexpected(pkg.error());

    const std::string gxml_src = serializeGxmlPackageToSource(*pkg);
    CompiledResourceBundle bundle{};
    bundle.format_version = kGurcVersion;
    bundle.bundle_id = bundle_id.empty() ? "migrated.guia.bundle" : std::string(bundle_id);
    bundle.loaded_mode = ResourceLoadMode::aot;
    bundle.revision = 1;

    CompiledResourceEntry e{};
    e.logical_path = "views/main.gxml";
    e.kind = ResourceAssetKind::gxml;
    e.raw_bytes.assign(gxml_src.begin(), gxml_src.end());
    e.content_hash_fnv64 = ResourceCompiler::computeFnv1a64(e.raw_bytes);
    e.compiled_payload.resize(guia_bytes.size());
    for (std::size_t i = 0; i < guia_bytes.size(); ++i) {
        e.compiled_payload[i] = std::to_integer<std::uint8_t>(guia_bytes[i]);
    }
    bundle.index_by_path[e.logical_path] = 0;
    bundle.entries.push_back(std::move(e));
    return bundle;
}

Result<CompiledResourceBundle> AotFormatMigrator::migrateThemeGuitToGurc(
    std::span<const std::uint8_t> guit_bytes,
    std::string_view bundle_id) {
    auto profile = loadThemeFromBinaryAot(guit_bytes);
    if (!profile) return std::unexpected(profile.error());

    std::ostringstream manifest;
    manifest << "{\n"
             << "  \"id\": \"" << profile->id << "\",\n"
             << "  \"version\": \"1.0.0\",\n"
             << "  \"min_graphics_ui_version\": \"1.0.0\",\n"
             << "  \"license\": \"MIT\",\n"
             << "  \"display_name\": \"" << profile->display_name << "\",\n"
             << "  \"design_language\": \"" << profile->design_language << "\",\n"
             << "  \"variant\": \"" << themeVariantName(profile->variant) << "\",\n"
             << "  \"parent_theme_id\": \"" << profile->parent_theme_id << "\"\n"
             << "}\n";
    const std::string manifest_str = manifest.str();
    const std::string tokens_str = exportThemeProfileToTokensGcss(*profile);
    const std::string controls_str = defaultCommonControlsGcss();
    const std::string templates_str = defaultCommonTemplatesGxml();

    auto toVec = [](const std::string& s) {
        return std::vector<std::uint8_t>(s.begin(), s.end());
    };
    std::vector<ResourceSourceEntry> entries = {
        {"manifest.json", ResourceAssetKind::manifest, toVec(manifest_str), ""},
        {"tokens.gcss", ResourceAssetKind::gcss, toVec(tokens_str), ""},
        {"controls.gcss", ResourceAssetKind::gcss, toVec(controls_str), ""},
        {"templates.gxml", ResourceAssetKind::control_template, toVec(templates_str), ""},
    };

    ResourceCompileOptions opts{};
    opts.bundle_id = bundle_id.empty() ? ("theme." + profile->id) : std::string(bundle_id);
    return ResourceCompiler::compileFromSources(entries, opts);
}

Result<CompiledGxmlPackage> UnifiedAotRuntimeFactory::loadPackageFromAnyAot(
    std::span<const std::uint8_t> aot_bytes,
    std::string_view gxml_logical_path,
    std::string_view gcss_logical_path) {
    const AotFormatKind kind = detectAotFormat(aot_bytes);
    const std::span<const std::byte> bspan(reinterpret_cast<const std::byte*>(aot_bytes.data()), aot_bytes.size());

    switch (kind) {
        case AotFormatKind::gxml_guia_v1:
            return loadGxmlGcssFromAot(bspan);
        case AotFormatKind::resource_bundle_gurc_v1: {
            ResourcePipeline pipe;
            if (auto r = pipe.loadAot(aot_bytes); !r) return std::unexpected(r.error());
            return pipe.instantiateGxmlPackage(gxml_logical_path, gcss_logical_path);
        }
        case AotFormatKind::document_ir_binary: {
            auto ir = loadDocumentIr(bspan);
            if (!ir) return std::unexpected(ir.error());
            return AotFormatMigrator::convertDocumentIrToGxmlPackage(*ir);
        }
        case AotFormatKind::document_ir_bytecode: {
            auto ir = loadDocumentBytecode(bspan);
            if (!ir) return std::unexpected(ir.error());
            return AotFormatMigrator::convertDocumentIrToGxmlPackage(*ir);
        }
        default:
            return std::unexpected(ErrorCode::invalid_argument);
    }
}

Result<std::size_t> UnifiedAotRuntimeFactory::mountIntoHost(
    UiControlHost& host,
    const CompiledGxmlPackage& pkg) {
    static const std::unordered_map<std::string, bool> kEmptyBools;
    static const std::unordered_map<std::string, std::vector<std::string>> kEmptyLists;
    return host.mountGxmlPackage(pkg, kEmptyBools, kEmptyLists);
}

Result<ThemeProfile> UnifiedAotRuntimeFactory::loadThemeFromAnyAot(
    std::span<const std::uint8_t> aot_bytes,
    const ThemeManager& base_manager) {
    const AotFormatKind kind = detectAotFormat(aot_bytes);
    if (kind == AotFormatKind::theme_guit_v1) {
        return loadThemeFromBinaryAot(aot_bytes);
    }
    if (kind == AotFormatKind::resource_bundle_gurc_v1) {
        ResourcePipeline pipe;
        if (auto r = pipe.loadAot(aot_bytes); !r) return std::unexpected(r.error());
        auto manifest_txt = pipe.getText("manifest.json");
        auto tokens_txt = pipe.getText("tokens.gcss");
        if (!manifest_txt || !tokens_txt) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        auto extractStr = [](std::string_view json, std::string_view key) -> std::string {
            const std::string pat = "\"" + std::string(key) + "\"";
            const std::size_t kpos = json.find(pat);
            if (kpos == std::string_view::npos) return {};
            const std::size_t colon = json.find(':', kpos + pat.size());
            if (colon == std::string_view::npos) return {};
            const std::size_t q1 = json.find('"', colon + 1);
            if (q1 == std::string_view::npos) return {};
            const std::size_t q2 = json.find('"', q1 + 1);
            if (q2 == std::string_view::npos) return {};
            return std::string(json.substr(q1 + 1, q2 - q1 - 1));
        };

        ThemeResourceDocument doc{};
        doc.manifest.id = extractStr(*manifest_txt, "id");
        doc.manifest.version = extractStr(*manifest_txt, "version");
        doc.manifest.min_graphics_ui_version = extractStr(*manifest_txt, "min_graphics_ui_version");
        doc.manifest.license = extractStr(*manifest_txt, "license");
        doc.manifest.parent_theme_id = extractStr(*manifest_txt, "parent_theme_id");
        if (doc.manifest.version.empty()) doc.manifest.version = "1.0.0";
        if (doc.manifest.min_graphics_ui_version.empty()) doc.manifest.min_graphics_ui_version = "1.0.0";
        if (doc.manifest.license.empty()) doc.manifest.license = "MIT";
        doc.display_name = extractStr(*manifest_txt, "display_name");
        doc.design_language = extractStr(*manifest_txt, "design_language");
        const std::string vs = extractStr(*manifest_txt, "variant");
        if (vs == "light") doc.variant = ThemeVariant::light;
        else if (vs == "high_contrast_dark") doc.variant = ThemeVariant::high_contrast_dark;
        else if (vs == "high_contrast_light") doc.variant = ThemeVariant::high_contrast_light;
        else doc.variant = ThemeVariant::dark;

        doc.tokens_gcss = std::move(*tokens_txt);
        doc.manifest.resource_files.push_back("tokens.gcss");
        doc.manifest.total_bytes += doc.tokens_gcss.size();
        if (auto ctrl = pipe.getText("controls.gcss")) {
            doc.controls_gcss = std::move(*ctrl);
            doc.manifest.resource_files.push_back("controls.gcss");
            doc.manifest.total_bytes += doc.controls_gcss.size();
        }
        if (auto tpl = pipe.getText("templates.gxml")) {
            doc.templates_gxml = std::move(*tpl);
            doc.manifest.resource_files.push_back("templates.gxml");
            doc.manifest.total_bytes += doc.templates_gxml.size();
        }
        auto loaded = ThemeResourceLoader::loadFromDocument(doc, base_manager);
        if (!loaded) return std::unexpected(loaded.error());
        return loaded->profile;
    }
    return std::unexpected(ErrorCode::invalid_argument);
}

} // namespace graphics_ui::core
