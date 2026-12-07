#include "ide/services/IdeProject.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <format>
#include <system_error>
#include <utility>

namespace sbx::ide::services {

namespace fs = std::filesystem;

namespace {

std::string lowerExtension(std::string_view name) {
    const usize dot = name.rfind('.');
    if (dot == std::string_view::npos || dot == 0) {
        return {};
    }
    std::string ext(name.substr(dot + 1));
    std::ranges::transform(ext, ext.begin(), [](char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); });
    return ext;
}

std::string utf8Of(const fs::path& p) {
    const std::u8string s = p.generic_u8string();
    return std::string(s.begin(), s.end());
}

} // namespace

IdeFileType ideFileType(std::string_view name) noexcept {
    const std::string ext = lowerExtension(name);
    if (ext == "ts" || ext == "sbs") {
        return IdeFileType::GenesyraScript;
    }
    if (ext == "json") {
        return IdeFileType::Json;
    }
    if (ext == "yaml" || ext == "yml") {
        return IdeFileType::Yaml;
    }
    if (ext == "md" || ext == "markdown") {
        return IdeFileType::Markdown;
    }
    if (ext == "gxml") {
        return IdeFileType::Gxml;
    }
    if (ext == "gcss") {
        return IdeFileType::Gcss;
    }
    // 알려진 이진 형식 — 글로 열지 않는다
    static constexpr std::array<std::string_view, 16> kBinary{"png", "jpg", "jpeg", "bmp", "gif", "wav", "ogg", "mp3",
                                                              "ttf", "otf", "ttc", "sbpkg", "sbc", "sbxr", "zip", "dds"};
    if (std::ranges::find(kBinary, ext) != kBinary.end()) {
        return IdeFileType::Binary;
    }
    return IdeFileType::Text;
}

std::string_view ideFileTypeName(IdeFileType type) noexcept {
    switch (type) {
    case IdeFileType::GenesyraScript:
        return "GenesyraScript";
    case IdeFileType::Json:
        return "JSON";
    case IdeFileType::Yaml:
        return "YAML";
    case IdeFileType::Markdown:
        return "Markdown";
    case IdeFileType::Gxml:
        return "GXML";
    case IdeFileType::Gcss:
        return "GCSS";
    case IdeFileType::Text:
        return "텍스트";
    case IdeFileType::Binary:
        return "이진";
    }
    return "텍스트";
}

IdeSupport ideSupport(IdeFileType type) noexcept {
    IdeSupport s;
    s.edit = type != IdeFileType::Binary;
    // 구문 색 — GenesyraScript · JSON 은 editor/services/SyntaxTokens, GXML · GCSS 는 GraphicsUI 강조기 (ADR-0236)
    s.syntax = type == IdeFileType::GenesyraScript || type == IdeFileType::Json || type == IdeFileType::Gxml || type == IdeFileType::Gcss;
    s.validate = type == IdeFileType::Json; // DocumentService 의 .json 검사
    s.semantic = type == IdeFileType::GenesyraScript; // 진단 (팩의 scripts/ 안 파일 — IdeScriptIndex · ADR-0218). 완성 · 정의로는 IDE-P7-02
    return s;
}

Expected<IdeProject> IdeProject::open(const fs::path& dir) {
    std::error_code ec;
    if (dir.empty() || !fs::is_directory(dir, ec)) {
        return makeError(ErrorCode::NotFound, std::format("프로젝트 폴더가 없다: {}", utf8Of(dir)));
    }
    IdeProject p;
    p.m_root = fs::weakly_canonical(fs::absolute(dir, ec), ec);
    if (ec) {
        p.m_root = fs::absolute(dir);
    }
    p.m_name = utf8Of(p.m_root.filename());
    if (p.m_name.empty()) {
        p.m_name = utf8Of(p.m_root);
    }
    p.m_sandboxProject = fs::is_regular_file(p.m_root / "sandbox.project.json", ec);
    p.refresh();
    return p;
}

void IdeProject::refresh() {
    m_files = editor::services::listProjectFiles(m_root);
}

Expected<fs::path> IdeProject::resolve(std::string_view rel) const {
    if (rel.empty()) {
        return makeError(ErrorCode::InvalidArgument, "빈 경로");
    }
    const fs::path relPath = fs::path(std::u8string(rel.begin(), rel.end())).lexically_normal();
    if (relPath.is_absolute() || relPath.has_root_name() || relPath.has_root_directory()) {
        return makeError(ErrorCode::InvalidArgument, std::format("프로젝트 기준 경로가 아니다: {}", rel));
    }
    for (const fs::path& part : relPath) {
        if (part == "..") {
            return makeError(ErrorCode::InvalidArgument, std::format("프로젝트 밖을 가리킨다: {}", rel));
        }
    }
    // 심볼릭 링크를 지나는 경로는 거절 (프로젝트 밖을 읽고 쓰지 않는다 — ProjectFiles 와 같은 규칙)
    fs::path at = m_root;
    std::error_code ec;
    for (const fs::path& part : relPath) {
        at /= part;
        if (fs::is_symlink(at, ec)) {
            return makeError(ErrorCode::InvalidArgument, std::format("심볼릭 링크를 지난다: {}", rel));
        }
    }
    return at;
}

IdeDocuments::IdeDocuments() = default;

const IdeDocuments::Info* IdeDocuments::info(DocId id) const {
    const auto it = std::ranges::find(m_info, id, &Info::id);
    return it != m_info.end() ? &*it : nullptr;
}

std::string IdeDocuments::rel(DocId id) const {
    const Info* i = info(id);
    return i != nullptr ? i->rel : std::string();
}

IdeFileType IdeDocuments::type(DocId id) const {
    const Info* i = info(id);
    return i != nullptr ? i->type : IdeFileType::Text;
}

Expected<IdeDocuments::DocId> IdeDocuments::open(const IdeProject& project, std::string_view rel) {
    const IdeFileType type = ideFileType(rel);
    if (type == IdeFileType::Binary) {
        return makeError(ErrorCode::Unsupported, std::format("이진 파일은 글로 열지 않는다: {}", rel));
    }
    auto path = project.resolve(rel);
    if (!path) {
        return std::unexpected(path.error());
    }
    std::error_code ec;
    if (!fs::is_regular_file(*path, ec)) {
        return makeError(ErrorCode::NotFound, std::format("파일이 없다: {}", rel));
    }
    if (const auto size = fs::file_size(*path, ec); !ec && size > kMaxOpenFileBytes) {
        return makeError(ErrorCode::Unsupported, std::format("파일이 너무 크다 ({} 바이트 — 상한 {}): {}", size, kMaxOpenFileBytes, rel));
    }
    auto id = m_docs.open(*path);
    if (!id) {
        return std::unexpected(id.error());
    }
    if (info(*id) == nullptr) {
        m_info.push_back({*id, std::string(rel), type});
    }
    return *id;
}

Expected<void> IdeDocuments::setText(DocId id, std::string text) {
    if (!m_docs.isOpen(id)) {
        return makeError(ErrorCode::NotFound, "열리지 않은 문서");
    }
    if (m_docs.text(id) == text) {
        return {};
    }
    return m_docs.setText(id, std::move(text), "편집");
}

Expected<void> IdeDocuments::save(DocId id, bool force) {
    return m_docs.save(id, force);
}

Expected<void> IdeDocuments::close(DocId id, bool force) {
    if (auto r = m_docs.close(id, force); !r) {
        return r;
    }
    std::erase_if(m_info, [id](const Info& i) { return i.id == id; });
    return {};
}

} // namespace sbx::ide::services
