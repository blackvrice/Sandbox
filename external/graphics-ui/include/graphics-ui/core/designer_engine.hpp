#pragma once

#include <graphics-ui/core/core.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace graphics_ui::core {

/// Designer가 편집하는 소스 문서 종류.
enum class DesignerSourceKind : std::uint8_t {
    gxml,
    gcss,
};

/// 바이트 오프셋 기반 최소 범위 텍스트 패치.
struct DesignerTextPatch {
    DesignerSourceKind target{DesignerSourceKind::gxml};
    std::size_t start_byte{};
    std::size_t end_byte{};
    std::string replacement;

    bool operator==(const DesignerTextPatch&) const = default;
};

/// GXML 문서 내 id가 부여된 노드의 소스 바이트 범위.
struct DesignerNodeSpan {
    std::string id;
    std::string tag;
    std::size_t start_byte{};
    std::size_t open_tag_end_byte{};
    std::size_t end_byte{};
    std::optional<std::string> parent_id;

    bool operator==(const DesignerNodeSpan&) const = default;
};

/// 트랜잭션 적용 결과(신규 리비전 및 적용된 최소 패치 목록).
struct DesignerTransactionResult {
    std::uint64_t new_revision{};
    std::vector<DesignerTextPatch> applied_patches;

    bool operator==(const DesignerTransactionResult&) const = default;
};

/// IDE 비의존 재사용 Designer 엔진.
/// 버전형 GXML/GCSS 최소 범위 패치, 선택, 트랜잭션, stale/invalid 원자적 롤백 및 Undo/Redo를 제공한다.
class DesignerEngine {
public:
    static constexpr std::size_t max_undo_entries = 256;

    using CandidateValidator = std::function<bool(std::string_view candidate_gxml, std::string_view candidate_gcss)>;

    [[nodiscard]] static Result<std::unique_ptr<DesignerEngine>> create();

    DesignerEngine(const DesignerEngine&) = delete;
    DesignerEngine& operator=(const DesignerEngine&) = delete;
    ~DesignerEngine() = default;

    /// GXML/GCSS 소스를 로드하고 노드 스팬 인덱스를 구축한다(오류 시 이전 문서·리비전 보존).
    [[nodiscard]] Result<std::uint64_t> loadDocument(std::string_view gxml_source, std::string_view gcss_source = {});

    /// 활성 선택 노드 ID 목록을 갱신한다(존재하지 않는 ID 포함 시 stale_handle 거부).
    [[nodiscard]] Result<void> selectNodes(std::vector<std::string> node_ids);

    /// 지정 노드의 시작 태그 내부만 최소 범위로 패치해 GXML 속성을 설정한다.
    [[nodiscard]] Result<DesignerTransactionResult> setAttribute(
        std::uint64_t expected_revision,
        std::string_view node_id,
        std::string_view attr_name,
        std::string_view attr_value,
        const CandidateValidator& validator = {});

    /// 지정 GCSS 선택자 블록 내부만 최소 범위로 패치해 스타일 속성을 설정한다.
    [[nodiscard]] Result<DesignerTransactionResult> setStyleProperty(
        std::uint64_t expected_revision,
        std::string_view selector,
        std::string_view property,
        std::string_view value,
        const CandidateValidator& validator = {});

    /// 임의의 최소 범위 패치 배치를 단일 트랜잭션으로 적용한다(오류·검증 실패 시 원자적 롤백).
    [[nodiscard]] Result<DesignerTransactionResult> applyPatches(
        std::uint64_t expected_revision,
        std::vector<DesignerTextPatch> patches,
        const CandidateValidator& validator = {});

    /// 직전 트랜잭션을 되돌린다(expected_revision 불일치 시 stale_handle).
    [[nodiscard]] Result<std::uint64_t> undo(std::uint64_t expected_revision);

    /// 되돌린 트랜잭션을 다시 적용한다(expected_revision 불일치 시 stale_handle).
    [[nodiscard]] Result<std::uint64_t> redo(std::uint64_t expected_revision);

    [[nodiscard]] std::uint64_t revision() const noexcept { return revision_; }
    [[nodiscard]] const std::string& gxmlSource() const noexcept { return gxml_; }
    [[nodiscard]] const std::string& gcssSource() const noexcept { return gcss_; }
    [[nodiscard]] const std::vector<DesignerNodeSpan>& nodes() const noexcept { return nodes_; }
    [[nodiscard]] const DesignerNodeSpan* findNode(std::string_view node_id) const noexcept;
    [[nodiscard]] const std::vector<std::string>& selectedIds() const noexcept { return selected_ids_; }
    [[nodiscard]] bool canUndo() const noexcept { return !undo_stack_.empty(); }
    [[nodiscard]] bool canRedo() const noexcept { return !redo_stack_.empty(); }

private:
    struct HistoryEntry {
        std::string before_gxml;
        std::string before_gcss;
        std::vector<std::string> before_selection;
        std::string after_gxml;
        std::string after_gcss;
        std::vector<std::string> after_selection;
    };

    explicit DesignerEngine(std::thread::id owner) noexcept : owner_thread_(owner) {}

    [[nodiscard]] Result<void> checkOwner() const noexcept;
    [[nodiscard]] static Result<std::vector<DesignerNodeSpan>> parseGxmlNodes(std::string_view gxml);
    [[nodiscard]] static Result<std::string> applySourcePatches(
        std::string_view source,
        std::vector<DesignerTextPatch> patches);
    void pruneSelectionToNodes();

    std::thread::id owner_thread_;
    std::uint64_t revision_{0};
    std::string gxml_;
    std::string gcss_;
    std::vector<DesignerNodeSpan> nodes_;
    std::vector<std::string> selected_ids_;
    std::vector<HistoryEntry> undo_stack_;
    std::vector<HistoryEntry> redo_stack_;
};

} // namespace graphics_ui::core
