#pragma once
// GenesyraIDE 의 프로젝트 · 문서 서비스 (IDE-P1-03 · P4 일부, ADR-0217). UI 를 모른다 — GraphicsUI · Platform · Render · ImGui 헤더 금지
// (tools/check_includes 의 ide/services 규칙). 이미 있는 Studio 서비스를 다시 쓴다:
//
//   폴더 트리   editor::services::listProjectFiles (숨김 · 심볼릭 링크 빼기 · 2 만 개 상한 — Project Explorer 와 같은 규칙)
//   경로 검사   editor::services::checkProjectEdit (프로젝트 밖 · '..' · 절대 경로 · 심볼릭 링크를 지나는 경로 거절)
//   문서        editor::services::DocumentService (원자적 저장 · 저장 전 검사 (.json) · 바깥 변경 감지 — 덮어쓰지 않는다 · 값싼 살피기 pollDisk)
//
// 파일 종류 (확장자) 마다 이 IDE 가 지금 하는 일을 숨기지 않는다 (ideSupport) — 의미 분석이 없는 형식을 "지원" 이라 하지 않는다.

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "editor/services/DocumentService.hpp"
#include "editor/services/ProjectFiles.hpp"
#include "foundation/types/Error.hpp"
#include "foundation/types/Types.hpp"

namespace sbx::ide::services {

enum class IdeFileType : u8 { GenesyraScript, Json, Yaml, Markdown, Gxml, Gcss, Text, Binary };

// 이 IDE 가 그 형식에 지금 주는 것 (2026-11-30 — 구현된 것만 true)
struct IdeSupport {
    bool edit = false;     // 글로 열고 고치고 저장
    bool syntax = false;   // 구문 색
    bool validate = false; // 저장 전 검사 (.json — 읽히지 않으면 쓰지 않는다)
    bool semantic = false; // GenesyraScript 검사기의 진단 (팩 스크립트 — ADR-0218). 완성 · 정의로는 IDE-P7-02 [계획]
};

[[nodiscard]] IdeFileType ideFileType(std::string_view name) noexcept;
[[nodiscard]] std::string_view ideFileTypeName(IdeFileType type) noexcept; // 상태 표시줄 이름 ("GenesyraScript" · "JSON" …)
[[nodiscard]] IdeSupport ideSupport(IdeFileType type) noexcept;

inline constexpr u64 kMaxOpenFileBytes = 16ull * 1024 * 1024; // 이보다 큰 파일은 열지 않는다 (창이 멈추지 않게)

class IdeProject {
public:
    // 폴더를 연다 — 있는 폴더여야 한다. sandbox.project.json 이 있으면 Genesyra 프로젝트 (없어도 폴더로 연다)
    [[nodiscard]] static Expected<IdeProject> open(const std::filesystem::path& dir);

    [[nodiscard]] const std::filesystem::path& root() const noexcept { return m_root; }
    [[nodiscard]] const std::string& name() const noexcept { return m_name; }
    [[nodiscard]] bool sandboxProject() const noexcept { return m_sandboxProject; }
    [[nodiscard]] const std::vector<editor::services::ProjectFileEntry>& files() const noexcept { return m_files; }
    void refresh(); // 트리를 다시 읽는다

    // rel ('/' 경로) 을 프로젝트 안 절대 경로로 — 검사를 지나지 못하면 그 이유
    [[nodiscard]] Expected<std::filesystem::path> resolve(std::string_view rel) const;

private:
    std::filesystem::path m_root;
    std::string m_name;
    bool m_sandboxProject = false;
    std::vector<editor::services::ProjectFileEntry> m_files;
};

// 열린 문서 — DocumentService 위의 얇은 층 (프로젝트 기준 경로 · 형식)
class IdeDocuments {
public:
    using DocId = editor::services::DocId;

    IdeDocuments();

    // 열기 (이미 열렸으면 같은 문서). 이진 · 너무 큰 파일 · 프로젝트 밖은 거절
    Expected<DocId> open(const IdeProject& project, std::string_view rel);
    // 편집기 글을 문서로 (되돌리기 한 칸) — 같으면 아무 일 없음
    Expected<void> setText(DocId id, std::string text);
    // 저장 (검사 · 바깥 변경 확인 — force 가 아니면 바깥에서 고친 파일을 덮어쓰지 않는다)
    Expected<void> save(DocId id, bool force = false);
    Expected<void> close(DocId id, bool force = false);
    // 바깥 변경 (IDE-P4-04, ADR-0232) — 값싼 살피기 (수정 시각 · 크기, full 이면 바이트까지) · 디스크의 것으로 다시 읽기
    editor::services::DiskState pollDisk(DocId id, bool full = false) { return m_docs.pollDisk(id, full); }
    Expected<void> reload(DocId id) { return m_docs.reload(id); }

    [[nodiscard]] const std::string& text(DocId id) const { return m_docs.text(id); }
    [[nodiscard]] bool dirty(DocId id) const { return m_docs.dirty(id); }
    [[nodiscard]] bool isOpen(DocId id) const { return m_docs.isOpen(id); }
    [[nodiscard]] std::string rel(DocId id) const;
    [[nodiscard]] IdeFileType type(DocId id) const;
    [[nodiscard]] std::vector<DocId> openDocuments() const { return m_docs.openDocuments(); }
    [[nodiscard]] editor::services::DocumentService& service() noexcept { return m_docs; }

private:
    struct Info {
        DocId id = 0;
        std::string rel;
        IdeFileType type = IdeFileType::Text;
    };
    [[nodiscard]] const Info* info(DocId id) const;

    editor::services::DocumentService m_docs;
    std::vector<Info> m_info;
};

} // namespace sbx::ide::services
