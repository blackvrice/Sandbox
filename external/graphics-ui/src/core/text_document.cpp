#include <graphics-ui/core/text_document.hpp>

#include "utf8.hpp"

#include <algorithm>
#include <cstring>
#include <deque>
#include <limits>
#include <new>
#include <stdexcept>
#include <utility>

namespace graphics_ui::core {
namespace {

constexpr std::size_t default_add_chunk_bytes = 64 * 1024;

// 생성 시 고정 용량을 한 번만 할당하고 재할당하지 않는 추가/원본 바이트 청크.
// 스냅샷은 [piece.offset, piece.offset + piece.length) 범위만 읽으므로 추가 기록과 충돌하지 않는다.
struct StorageChunk {
    StorageChunk(std::size_t cap, std::pmr::memory_resource* mem)
        : memory(mem), capacity(cap) {
        if (capacity > 0) {
            data = static_cast<char*>(memory->allocate(capacity, alignof(char)));
        }
    }
    StorageChunk(const StorageChunk&) = delete;
    StorageChunk& operator=(const StorageChunk&) = delete;
    ~StorageChunk() noexcept {
        if (data && capacity > 0) {
            memory->deallocate(data, capacity, alignof(char));
        }
    }

    std::pmr::memory_resource* memory{};
    char* data{};
    std::size_t capacity{};
    std::size_t used{};
};

struct Piece {
    std::uint32_t chunk_index{}; // 0 = original, >= 1 = added_chunks[chunk_index - 1]
    std::size_t offset{};
    std::size_t length{};
};

bool piecesAdjacent(const Piece& left, const Piece& right) noexcept {
    return left.chunk_index == right.chunk_index && left.offset + left.length == right.offset;
}

std::size_t countPotentialLineBreaks(std::string_view text) noexcept {
    std::size_t count = 0;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\n') {
            ++count;
        } else if (text[i] == '\r') {
            ++count;
            if (i + 1 < text.size() && text[i + 1] == '\n') ++i;
        }
    }
    return count;
}

struct DocumentView {
    const StorageChunk* original{};
    std::span<const std::shared_ptr<const StorageChunk>> const_added;
    std::span<const std::shared_ptr<StorageChunk>> mutable_added;
    std::span<const Piece> pieces;
    std::span<const std::size_t> line_starts;
    std::size_t byte_length{};

    const char* chunkData(std::uint32_t chunk_index) const noexcept {
        if (chunk_index == 0) return original ? original->data : nullptr;
        const std::size_t idx = static_cast<std::size_t>(chunk_index) - 1;
        if (!const_added.empty()) return const_added[idx]->data;
        return mutable_added[idx]->data;
    }

    char byteAt(std::size_t offset) const noexcept {
        for (const auto& piece : pieces) {
            if (offset < piece.length) {
                return chunkData(piece.chunk_index)[piece.offset + offset];
            }
            offset -= piece.length;
        }
        return '\0';
    }

    Result<void> copyRange(std::size_t begin, std::span<char> output) const noexcept {
        if (begin > byte_length || output.size() > byte_length - begin) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (output.empty()) return {};
        std::size_t pos = begin;
        std::size_t written = 0;
        for (const auto& piece : pieces) {
            if (written == output.size()) break;
            if (pos >= piece.length) {
                pos -= piece.length;
                continue;
            }
            const std::size_t avail = piece.length - pos;
            const std::size_t take = std::min(output.size() - written, avail);
            std::memcpy(output.data() + written, chunkData(piece.chunk_index) + piece.offset + pos, take);
            written += take;
            pos = 0;
        }
        return {};
    }

    Result<std::string> readRange(std::size_t begin, std::size_t length) const {
        if (begin > byte_length || length > byte_length - begin) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        try {
            std::string out(length, '\0');
            if (length > 0) {
                const auto copied = copyRange(begin, std::span<char>(out.data(), out.size()));
                if (!copied) return std::unexpected(copied.error());
            }
            return out;
        } catch (const std::bad_alloc&) {
            return std::unexpected(ErrorCode::out_of_memory);
        } catch (const std::length_error&) {
            return std::unexpected(ErrorCode::limit_exceeded);
        }
    }

    Result<TextDocumentLineRange> lineRange(std::size_t line) const noexcept {
        if (line >= line_starts.size()) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        const std::size_t start = line_starts[line];
        const std::size_t end = (line + 1 < line_starts.size()) ? line_starts[line + 1] : byte_length;
        std::size_t content_end = end;
        if (content_end > start) {
            const char last = byteAt(content_end - 1);
            if (last == '\n') {
                --content_end;
                if (content_end > start && byteAt(content_end - 1) == '\r') {
                    --content_end;
                }
            } else if (last == '\r') {
                --content_end;
            }
        }
        return TextDocumentLineRange{start, content_end, end};
    }

    Result<std::size_t> lineAtByte(std::size_t byte_offset) const noexcept {
        if (byte_offset > byte_length) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        const auto it = std::upper_bound(line_starts.begin(), line_starts.end(), byte_offset);
        if (it == line_starts.begin()) return std::size_t{0};
        return static_cast<std::size_t>((it - line_starts.begin()) - 1);
    }

    Result<std::string> lineText(std::size_t line, bool include_line_ending) const {
        const auto range = lineRange(line);
        if (!range) return std::unexpected(range.error());
        const std::size_t stop = include_line_ending ? range->end : range->content_end;
        return readRange(range->start, stop - range->start);
    }

    Result<TextBoundaries> lineBoundaries(std::size_t line, bool include_line_ending) const {
        const auto range = lineRange(line);
        if (!range) return std::unexpected(range.error());
        const std::size_t stop = include_line_ending ? range->end : range->content_end;
        auto slice = readRange(range->start, stop - range->start);
        if (!slice) return std::unexpected(slice.error());
        auto boundaries = textBoundaries(*slice);
        if (!boundaries) return std::unexpected(boundaries.error());
        for (auto& off : boundaries->scalars) off += range->start;
        for (auto& off : boundaries->graphemes) off += range->start;
        return boundaries;
    }

    Result<std::size_t> snapToGraphemeBoundary(std::size_t byte_offset) const {
        if (byte_offset > byte_length) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        const auto line = lineAtByte(byte_offset);
        if (!line) return std::unexpected(line.error());
        const auto boundaries = lineBoundaries(*line, true);
        if (!boundaries) return std::unexpected(boundaries.error());
        const auto it = std::upper_bound(boundaries->graphemes.begin(), boundaries->graphemes.end(), byte_offset);
        if (it == boundaries->graphemes.begin()) return boundaries->graphemes.front();
        return *(it - 1);
    }

    Result<std::size_t> previousGraphemeBoundary(std::size_t byte_offset) const {
        if (byte_offset > byte_length) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (byte_offset == 0) return std::size_t{0};
        const auto line = lineAtByte(byte_offset);
        if (!line) return std::unexpected(line.error());
        if (byte_offset == line_starts[*line] && *line > 0) {
            const auto prev_boundaries = lineBoundaries(*line - 1, true);
            if (!prev_boundaries) return std::unexpected(prev_boundaries.error());
            if (prev_boundaries->graphemes.size() >= 2) {
                return prev_boundaries->graphemes[prev_boundaries->graphemes.size() - 2];
            }
            return prev_boundaries->graphemes.front();
        }
        const auto boundaries = lineBoundaries(*line, true);
        if (!boundaries) return std::unexpected(boundaries.error());
        const auto it = std::lower_bound(boundaries->graphemes.begin(), boundaries->graphemes.end(), byte_offset);
        if (it == boundaries->graphemes.begin()) return boundaries->graphemes.front();
        return *(it - 1);
    }

    Result<std::size_t> nextGraphemeBoundary(std::size_t byte_offset) const {
        if (byte_offset > byte_length) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (byte_offset == byte_length) return byte_length;
        const auto line = lineAtByte(byte_offset);
        if (!line) return std::unexpected(line.error());
        const auto boundaries = lineBoundaries(*line, true);
        if (!boundaries) return std::unexpected(boundaries.error());
        const auto it = std::upper_bound(boundaries->graphemes.begin(), boundaries->graphemes.end(), byte_offset);
        if (it == boundaries->graphemes.end()) return boundaries->graphemes.back();
        return *it;
    }

    Result<TextDocumentPosition> positionAtByte(std::size_t byte_offset) const {
        if (byte_offset > byte_length) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        const auto line = lineAtByte(byte_offset);
        if (!line) return std::unexpected(line.error());
        const auto range = lineRange(*line);
        if (!range) return std::unexpected(range.error());
        const auto boundaries = lineBoundaries(*line, true);
        if (!boundaries) return std::unexpected(boundaries.error());
        const auto scalar_it = std::upper_bound(boundaries->scalars.begin(), boundaries->scalars.end(), byte_offset);
        const auto grapheme_it = std::upper_bound(boundaries->graphemes.begin(), boundaries->graphemes.end(), byte_offset);
        const std::size_t scalar_col = scalar_it == boundaries->scalars.begin()
            ? 0
            : static_cast<std::size_t>((scalar_it - boundaries->scalars.begin()) - 1);
        const std::size_t grapheme_col = grapheme_it == boundaries->graphemes.begin()
            ? 0
            : static_cast<std::size_t>((grapheme_it - boundaries->graphemes.begin()) - 1);
        return TextDocumentPosition{*line, byte_offset - range->start, scalar_col, grapheme_col};
    }

    Result<std::size_t> byteAtLineColumn(std::size_t line, std::size_t grapheme_column) const {
        const auto boundaries = lineBoundaries(line, false);
        if (!boundaries) return std::unexpected(boundaries.error());
        if (grapheme_column >= boundaries->graphemes.size()) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        return boundaries->graphemes[grapheme_column];
    }
};

struct SingleStep {
    std::size_t position{};
    std::pmr::string removed;
    std::pmr::string inserted;

    SingleStep(std::size_t pos, std::pmr::memory_resource* mem)
        : position(pos), removed(mem), inserted(mem) {}
};

std::size_t stepTrackedBytes(const SingleStep& step) noexcept {
    return sizeof(SingleStep) + step.removed.size() + step.inserted.size();
}

struct UndoGroup {
    std::pmr::vector<SingleStep> steps;
    std::size_t tracked_bytes{sizeof(UndoGroup)};
    bool sealed{};

    explicit UndoGroup(std::pmr::memory_resource* mem) : steps(mem) {}
};

} // namespace

// ---------- TextDocumentSnapshot ----------

struct TextDocumentSnapshot::State {
    std::uint64_t revision{};
    std::size_t byte_length{};
    std::shared_ptr<const StorageChunk> original;
    std::pmr::vector<std::shared_ptr<const StorageChunk>> added_chunks;
    std::pmr::vector<Piece> pieces;
    std::pmr::vector<std::size_t> line_starts;

    State(std::uint64_t rev,
          std::size_t bytes,
          std::shared_ptr<const StorageChunk> orig,
          std::span<const std::shared_ptr<StorageChunk>> added,
          std::span<const Piece> pcs,
          std::span<const std::size_t> lines,
          std::pmr::memory_resource* mem)
        : revision(rev),
          byte_length(bytes),
          original(std::move(orig)),
          added_chunks(mem),
          pieces(pcs.begin(), pcs.end(), mem),
          line_starts(lines.begin(), lines.end(), mem) {
        added_chunks.reserve(added.size());
        for (const auto& chunk : added) {
            added_chunks.push_back(chunk);
        }
    }

    DocumentView view() const noexcept {
        return DocumentView{
            original.get(),
            added_chunks,
            {},
            pieces,
            line_starts,
            byte_length,
        };
    }
};

TextDocumentSnapshot::TextDocumentSnapshot(std::shared_ptr<const State> state) noexcept
    : state_(std::move(state)) {}

bool TextDocumentSnapshot::valid() const noexcept { return static_cast<bool>(state_); }
std::uint64_t TextDocumentSnapshot::revision() const noexcept { return state_ ? state_->revision : 0; }
std::size_t TextDocumentSnapshot::byteLength() const noexcept { return state_ ? state_->byte_length : 0; }
std::size_t TextDocumentSnapshot::lineCount() const noexcept { return state_ ? state_->line_starts.size() : 0; }

Result<TextDocumentLineRange> TextDocumentSnapshot::lineRange(std::size_t line) const noexcept {
    if (!state_) return std::unexpected(ErrorCode::invalid_argument);
    return state_->view().lineRange(line);
}

Result<std::size_t> TextDocumentSnapshot::lineAtByte(std::size_t byte_offset) const noexcept {
    if (!state_) return std::unexpected(ErrorCode::invalid_argument);
    return state_->view().lineAtByte(byte_offset);
}

Result<std::string> TextDocumentSnapshot::readRange(std::size_t begin, std::size_t length) const {
    if (!state_) return std::unexpected(ErrorCode::invalid_argument);
    return state_->view().readRange(begin, length);
}

Result<void> TextDocumentSnapshot::copyRange(std::size_t begin, std::span<char> output) const noexcept {
    if (!state_) return std::unexpected(ErrorCode::invalid_argument);
    return state_->view().copyRange(begin, output);
}

Result<std::string> TextDocumentSnapshot::lineText(std::size_t line, bool include_line_ending) const {
    if (!state_) return std::unexpected(ErrorCode::invalid_argument);
    return state_->view().lineText(line, include_line_ending);
}

Result<std::string> TextDocumentSnapshot::fullText() const {
    if (!state_) return std::unexpected(ErrorCode::invalid_argument);
    return state_->view().readRange(0, state_->byte_length);
}

Result<TextBoundaries> TextDocumentSnapshot::lineBoundaries(std::size_t line, bool include_line_ending) const {
    if (!state_) return std::unexpected(ErrorCode::invalid_argument);
    return state_->view().lineBoundaries(line, include_line_ending);
}

Result<std::size_t> TextDocumentSnapshot::snapToGraphemeBoundary(std::size_t byte_offset) const {
    if (!state_) return std::unexpected(ErrorCode::invalid_argument);
    return state_->view().snapToGraphemeBoundary(byte_offset);
}

Result<std::size_t> TextDocumentSnapshot::previousGraphemeBoundary(std::size_t byte_offset) const {
    if (!state_) return std::unexpected(ErrorCode::invalid_argument);
    return state_->view().previousGraphemeBoundary(byte_offset);
}

Result<std::size_t> TextDocumentSnapshot::nextGraphemeBoundary(std::size_t byte_offset) const {
    if (!state_) return std::unexpected(ErrorCode::invalid_argument);
    return state_->view().nextGraphemeBoundary(byte_offset);
}

Result<TextDocumentPosition> TextDocumentSnapshot::positionAtByte(std::size_t byte_offset) const {
    if (!state_) return std::unexpected(ErrorCode::invalid_argument);
    return state_->view().positionAtByte(byte_offset);
}

Result<std::size_t> TextDocumentSnapshot::byteAtLineColumn(std::size_t line, std::size_t grapheme_column) const {
    if (!state_) return std::unexpected(ErrorCode::invalid_argument);
    return state_->view().byteAtLineColumn(line, grapheme_column);
}

// ---------- TextDocument::Impl ----------

struct TextDocument::Impl {
    std::pmr::memory_resource* memory;
    std::size_t max_undo_groups;
    std::size_t max_history_bytes;

    std::shared_ptr<const StorageChunk> original;
    std::pmr::vector<std::shared_ptr<StorageChunk>> added_chunks;
    std::pmr::vector<Piece> pieces;
    std::pmr::vector<std::size_t> line_starts;

    std::pmr::deque<UndoGroup> undo_stack;
    std::pmr::deque<UndoGroup> redo_stack;
    std::size_t history_bytes{};
    std::size_t undo_group_depth{};
    bool current_group_started{};
    bool current_group_dropped{};

    std::uint64_t revision{};
    std::size_t byte_length{};
    std::size_t added_bytes{};
    std::size_t added_capacity{};
    mutable std::shared_ptr<const TextDocumentSnapshot::State> cached_snapshot;

    Impl(TextDocumentOptions options)
        : memory(options.memory),
          max_undo_groups(options.max_undo_groups),
          max_history_bytes(options.max_history_bytes),
          added_chunks(options.memory),
          pieces(options.memory),
          line_starts(options.memory),
          undo_stack(options.memory),
          redo_stack(options.memory) {}

    DocumentView view() const noexcept {
        return DocumentView{
            original.get(),
            {},
            added_chunks,
            pieces,
            line_starts,
            byte_length,
        };
    }

    bool isScalarBoundary(std::size_t offset) const noexcept {
        if (offset == 0 || offset == byte_length) return true;
        if (offset > byte_length) return false;
        const auto byte = static_cast<unsigned char>(view().byteAt(offset));
        return (byte & 0xc0u) != 0x80u;
    }

    // piece 분할 (호출 전 pieces.reserve로 충분한 용량이 보장되어야 함 — noexcept)
    std::size_t splitPieceAtNoexcept(std::size_t position) noexcept {
        for (std::size_t i = 0; i < pieces.size(); ++i) {
            if (position == 0) return i;
            const auto piece = pieces[i];
            if (position < piece.length) {
                pieces[i].length = position;
                pieces.insert(
                    pieces.begin() + static_cast<std::ptrdiff_t>(i + 1),
                    Piece{piece.chunk_index, piece.offset + position, piece.length - position});
                return i + 1;
            }
            position -= piece.length;
        }
        return pieces.size();
    }

    bool mergePiecesAtNoexcept(std::size_t index) noexcept {
        if (index + 1 >= pieces.size()) return false;
        if (!piecesAdjacent(pieces[index], pieces[index + 1])) return false;
        pieces[index].length += pieces[index + 1].length;
        pieces.erase(pieces.begin() + static_cast<std::ptrdiff_t>(index + 1));
        return true;
    }

    // [scan_begin, scan_end) 범위의 바이트를 읽어 개행 직후의 행 시작 오프셋을 temp_starts에 기록한다.
    void scanLineStartsInRangeNoexcept(
        std::size_t scan_begin,
        std::size_t scan_end,
        std::pmr::vector<std::size_t>& temp_starts) const noexcept {
        temp_starts.clear();
        if (scan_begin >= scan_end) return;

        // scan_begin을 포함하는 첫 piece로 이동
        std::size_t piece_idx = 0;
        std::size_t piece_off = scan_begin;
        while (piece_idx < pieces.size() && piece_off >= pieces[piece_idx].length) {
            piece_off -= pieces[piece_idx].length;
            ++piece_idx;
        }

        const auto v = view();
        std::size_t doc_off = scan_begin;
        bool pending_cr = false;

        while (doc_off < scan_end && piece_idx < pieces.size()) {
            const auto& piece = pieces[piece_idx];
            const char* ptr = v.chunkData(piece.chunk_index) + piece.offset;
            const std::size_t avail = std::min(piece.length - piece_off, scan_end - doc_off);
            for (std::size_t i = 0; i < avail; ++i) {
                const char ch = ptr[piece_off + i];
                const std::size_t cur = doc_off + i;
                if (pending_cr) {
                    if (ch == '\n') {
                        temp_starts.push_back(cur + 1);
                        pending_cr = false;
                        continue;
                    }
                    // 직전 '\r'이 단독 개행이었음
                    temp_starts.push_back(cur);
                    pending_cr = false;
                }
                if (ch == '\n') {
                    temp_starts.push_back(cur + 1);
                } else if (ch == '\r') {
                    pending_cr = true;
                }
            }
            doc_off += avail;
            piece_off = 0;
            ++piece_idx;
        }
        if (pending_cr) {
            temp_starts.push_back(scan_end);
        }
    }

    // 단일 스텝을 noexcept로 적용한다.
    // 호출 전 pieces, line_starts, temp_starts, added_chunks 용량과 활성 청크 공간이 확보되어 있어야 한다.
    void applySingleStepNoexcept(
        std::size_t pos,
        std::size_t removed,
        std::string_view inserted,
        std::pmr::vector<std::size_t>& temp_starts,
        std::size_t& min_first_changed_line,
        std::size_t& min_untouched_suffix) noexcept {
        const auto v = view();
        const bool prev_is_cr = pos > 0 && v.byteAt(pos - 1) == '\r';
        const bool old_ends_cr = (removed > 0 && v.byteAt(pos + removed - 1) == '\r') ||
                                 (removed == 0 && prev_is_cr);
        const bool new_ends_cr = (!inserted.empty() && inserted.back() == '\r') ||
                                 (inserted.empty() && prev_is_cr);
        const bool next_is_lf = (old_ends_cr || new_ends_cr) &&
                                pos + removed < byte_length && v.byteAt(pos + removed) == '\n';
        const std::size_t scan_begin = prev_is_cr ? pos - 1 : pos;
        const std::size_t scan_end = next_is_lf ? pos + removed + 1 : pos + removed;

        const std::size_t first_line = *v.lineAtByte(scan_begin);
        const auto erase_begin_it = std::upper_bound(line_starts.begin(), line_starts.end(), scan_begin);
        const auto erase_end_it = std::upper_bound(line_starts.begin(), line_starts.end(), scan_end);
        const std::size_t erase_begin_idx = static_cast<std::size_t>(erase_begin_it - line_starts.begin());
        const std::size_t erase_end_idx = static_cast<std::size_t>(erase_end_it - line_starts.begin());

        // 1) Piece table 갱신
        const std::size_t first_piece = splitPieceAtNoexcept(pos);
        const std::size_t past_piece = splitPieceAtNoexcept(pos + removed);
        pieces.erase(
            pieces.begin() + static_cast<std::ptrdiff_t>(first_piece),
            pieces.begin() + static_cast<std::ptrdiff_t>(past_piece));

        if (!inserted.empty()) {
            auto& active_chunk = added_chunks.back();
            const std::size_t chunk_offset = active_chunk->used;
            std::memcpy(active_chunk->data + chunk_offset, inserted.data(), inserted.size());
            active_chunk->used += inserted.size();
            added_bytes += inserted.size();
            const auto chunk_idx = static_cast<std::uint32_t>(added_chunks.size());
            pieces.insert(
                pieces.begin() + static_cast<std::ptrdiff_t>(first_piece),
                Piece{chunk_idx, chunk_offset, inserted.size()});
        }

        std::size_t join = first_piece;
        if (join > 0 && join < pieces.size() && mergePiecesAtNoexcept(join - 1)) --join;
        if (join + 1 < pieces.size()) (void)mergePiecesAtNoexcept(join);

        byte_length = byte_length - removed + inserted.size();

        // 2) Line index 증분 갱신 (예약된 용량 내 noexcept)
        const std::size_t new_scan_end = scan_end - removed + inserted.size();
        scanLineStartsInRangeNoexcept(scan_begin, new_scan_end, temp_starts);

        const std::ptrdiff_t delta =
            static_cast<std::ptrdiff_t>(inserted.size()) - static_cast<std::ptrdiff_t>(removed);
        for (std::size_t i = erase_end_idx; i < line_starts.size(); ++i) {
            line_starts[i] = static_cast<std::size_t>(static_cast<std::ptrdiff_t>(line_starts[i]) + delta);
        }

        const std::size_t old_span = erase_end_idx - erase_begin_idx;
        const std::size_t new_span = temp_starts.size();
        const std::size_t tail_count = line_starts.size() - erase_end_idx;

        if (new_span > old_span) {
            const std::size_t grow = new_span - old_span;
            line_starts.resize(line_starts.size() + grow);
            if (tail_count > 0) {
                std::move_backward(
                    line_starts.begin() + static_cast<std::ptrdiff_t>(erase_end_idx),
                    line_starts.begin() + static_cast<std::ptrdiff_t>(erase_end_idx + tail_count),
                    line_starts.end());
            }
        } else if (new_span < old_span) {
            if (tail_count > 0) {
                std::move(
                    line_starts.begin() + static_cast<std::ptrdiff_t>(erase_end_idx),
                    line_starts.end(),
                    line_starts.begin() + static_cast<std::ptrdiff_t>(erase_begin_idx + new_span));
            }
            line_starts.resize(erase_begin_idx + new_span + tail_count);
        }
        if (new_span > 0) {
            std::copy(
                temp_starts.begin(),
                temp_starts.end(),
                line_starts.begin() + static_cast<std::ptrdiff_t>(erase_begin_idx));
        }

        const std::size_t step_new_end = std::max(first_line + 1, erase_begin_idx + new_span);
        const std::size_t step_suffix = line_starts.size() - step_new_end;
        min_first_changed_line = std::min(min_first_changed_line, first_line);
        min_untouched_suffix = std::min(min_untouched_suffix, step_suffix);
    }

    void clearRedoNoexcept() noexcept {
        for (const auto& group : redo_stack) {
            history_bytes -= group.tracked_bytes;
        }
        redo_stack.clear();
    }

    void enforceHistoryBoundsNoexcept() noexcept {
        while (!undo_stack.empty() &&
               (undo_stack.size() > max_undo_groups || history_bytes > max_history_bytes)) {
            const bool dropping_only_group = undo_stack.size() == 1;
            history_bytes -= undo_stack.front().tracked_bytes;
            undo_stack.pop_front();
            if (dropping_only_group && undo_group_depth > 0) {
                current_group_dropped = true;
            }
        }
    }

    // total_inserted 바이트를 수용할 새 청크가 필요하면 사전 할당한다.
    Result<std::shared_ptr<StorageChunk>> prepareAddChunk(std::size_t total_inserted) {
        if (total_inserted == 0) return std::shared_ptr<StorageChunk>{};
        if (!added_chunks.empty()) {
            const auto& back = added_chunks.back();
            if (back->capacity - back->used >= total_inserted) {
                return std::shared_ptr<StorageChunk>{};
            }
        }
        if (added_chunks.size() >= static_cast<std::size_t>(std::numeric_limits<std::uint32_t>::max())) {
            return std::unexpected(ErrorCode::limit_exceeded);
        }
        const std::size_t cap = std::max(default_add_chunk_bytes, total_inserted);
        try {
            added_chunks.reserve(added_chunks.size() + 1);
            return std::allocate_shared<StorageChunk>(
                std::pmr::polymorphic_allocator<StorageChunk>(memory), cap, memory);
        } catch (const std::bad_alloc&) {
            return std::unexpected(ErrorCode::out_of_memory);
        } catch (const std::length_error&) {
            return std::unexpected(ErrorCode::limit_exceeded);
        }
    }
};

// ---------- TextDocument ----------

TextDocument::TextDocument(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}
TextDocument::~TextDocument() noexcept = default;

Result<std::unique_ptr<TextDocument>> TextDocument::create(
    std::string_view initial_utf8,
    TextDocumentOptions options) {
    if (!options.memory) return std::unexpected(ErrorCode::invalid_argument);
    if (!detail::validUtf8(initial_utf8)) return std::unexpected(ErrorCode::invalid_argument);

    try {
        auto impl = std::make_unique<Impl>(options);
        if (!initial_utf8.empty()) {
            auto orig = std::allocate_shared<StorageChunk>(
                std::pmr::polymorphic_allocator<StorageChunk>(options.memory),
                initial_utf8.size(),
                options.memory);
            std::memcpy(orig->data, initial_utf8.data(), initial_utf8.size());
            orig->used = initial_utf8.size();
            impl->original = std::move(orig);
            impl->pieces.push_back(Piece{0, 0, initial_utf8.size()});
            impl->byte_length = initial_utf8.size();
        }
        const std::size_t breaks = countPotentialLineBreaks(initial_utf8);
        impl->line_starts.reserve(breaks + 1);
        impl->line_starts.push_back(0);
        for (std::size_t i = 0; i < initial_utf8.size(); ++i) {
            if (initial_utf8[i] == '\n') {
                impl->line_starts.push_back(i + 1);
            } else if (initial_utf8[i] == '\r') {
                if (i + 1 < initial_utf8.size() && initial_utf8[i + 1] == '\n') {
                    ++i;
                }
                impl->line_starts.push_back(i + 1);
            }
        }
        return std::unique_ptr<TextDocument>(new TextDocument(std::move(impl)));
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    } catch (const std::length_error&) {
        return std::unexpected(ErrorCode::limit_exceeded);
    }
}

std::uint64_t TextDocument::revision() const noexcept { return impl_->revision; }
std::size_t TextDocument::byteLength() const noexcept { return impl_->byte_length; }
std::size_t TextDocument::lineCount() const noexcept { return impl_->line_starts.size(); }
bool TextDocument::canUndo() const noexcept { return !impl_->undo_stack.empty() && impl_->undo_group_depth == 0; }
bool TextDocument::canRedo() const noexcept { return !impl_->redo_stack.empty() && impl_->undo_group_depth == 0; }
std::size_t TextDocument::undoGroupDepth() const noexcept { return impl_->undo_group_depth; }

TextDocumentMemoryUsage TextDocument::memoryUsage() const noexcept {
    return TextDocumentMemoryUsage{
        impl_->byte_length,
        impl_->original ? impl_->original->capacity : 0,
        impl_->added_bytes,
        impl_->added_capacity,
        impl_->pieces.size(),
        impl_->pieces.capacity() * sizeof(Piece),
        impl_->line_starts.capacity() * sizeof(std::size_t),
        impl_->undo_stack.size(),
        impl_->redo_stack.size(),
        impl_->history_bytes,
    };
}

Result<TextDocumentSnapshot> TextDocument::snapshot() const {
    if (impl_->cached_snapshot) {
        return TextDocumentSnapshot(impl_->cached_snapshot);
    }
    try {
        auto state = std::allocate_shared<TextDocumentSnapshot::State>(
            std::pmr::polymorphic_allocator<TextDocumentSnapshot::State>(impl_->memory),
            impl_->revision,
            impl_->byte_length,
            impl_->original,
            std::span<const std::shared_ptr<StorageChunk>>(impl_->added_chunks),
            std::span<const Piece>(impl_->pieces),
            std::span<const std::size_t>(impl_->line_starts),
            impl_->memory);
        impl_->cached_snapshot = state;
        return TextDocumentSnapshot(std::move(state));
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    } catch (const std::length_error&) {
        return std::unexpected(ErrorCode::limit_exceeded);
    }
}

Result<TextDocumentLineRange> TextDocument::lineRange(std::size_t line) const noexcept {
    return impl_->view().lineRange(line);
}

Result<std::size_t> TextDocument::lineAtByte(std::size_t byte_offset) const noexcept {
    return impl_->view().lineAtByte(byte_offset);
}

Result<std::string> TextDocument::readRange(std::size_t begin, std::size_t length) const {
    return impl_->view().readRange(begin, length);
}

Result<void> TextDocument::copyRange(std::size_t begin, std::span<char> output) const noexcept {
    return impl_->view().copyRange(begin, output);
}

Result<std::string> TextDocument::lineText(std::size_t line, bool include_line_ending) const {
    return impl_->view().lineText(line, include_line_ending);
}

Result<std::string> TextDocument::fullText() const {
    return impl_->view().readRange(0, impl_->byte_length);
}

Result<TextBoundaries> TextDocument::lineBoundaries(std::size_t line, bool include_line_ending) const {
    return impl_->view().lineBoundaries(line, include_line_ending);
}

Result<std::size_t> TextDocument::snapToGraphemeBoundary(std::size_t byte_offset) const {
    return impl_->view().snapToGraphemeBoundary(byte_offset);
}

Result<std::size_t> TextDocument::previousGraphemeBoundary(std::size_t byte_offset) const {
    return impl_->view().previousGraphemeBoundary(byte_offset);
}

Result<std::size_t> TextDocument::nextGraphemeBoundary(std::size_t byte_offset) const {
    return impl_->view().nextGraphemeBoundary(byte_offset);
}

Result<TextDocumentPosition> TextDocument::positionAtByte(std::size_t byte_offset) const {
    return impl_->view().positionAtByte(byte_offset);
}

Result<std::size_t> TextDocument::byteAtLineColumn(std::size_t line, std::size_t grapheme_column) const {
    return impl_->view().byteAtLineColumn(line, grapheme_column);
}

Result<TextDocumentEditResult> TextDocument::applyEdit(
    std::uint64_t expected_revision,
    TextDocumentEdit edit,
    TextDocumentEditOptions options) {
    const std::span<const TextDocumentEdit> single(&edit, 1);
    return applyEdits(expected_revision, single, options);
}

Result<TextDocumentEditResult> TextDocument::applyEdits(
    std::uint64_t expected_revision,
    std::span<const TextDocumentEdit> edits,
    TextDocumentEditOptions options) {
    if (expected_revision != impl_->revision) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (edits.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    // 1) 모든 편집 항목 사전 검증 (문서 상태 변경 전)
    for (const auto& edit : edits) {
        if (edit.begin > edit.end || edit.end > impl_->byte_length) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (!detail::validUtf8(edit.text)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (!impl_->isScalarBoundary(edit.begin) || !impl_->isScalarBoundary(edit.end)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (options.require_grapheme_boundaries) {
            const auto snap_begin = snapToGraphemeBoundary(edit.begin);
            if (!snap_begin) return std::unexpected(snap_begin.error());
            const auto snap_end = snapToGraphemeBoundary(edit.end);
            if (!snap_end) return std::unexpected(snap_end.error());
            if (*snap_begin != edit.begin || *snap_end != edit.end) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
        }
    }

    try {
        // 2) 정렬 및 겹침·중복 삽입 검사
        std::pmr::vector<TextDocumentEdit> sorted(edits.begin(), edits.end(), impl_->memory);
        std::sort(sorted.begin(), sorted.end(), [](const TextDocumentEdit& a, const TextDocumentEdit& b) {
            return a.begin != b.begin ? a.begin < b.begin : a.end < b.end;
        });
        for (std::size_t i = 1; i < sorted.size(); ++i) {
            if (sorted[i - 1].end > sorted[i].begin ||
                (sorted[i - 1].begin == sorted[i].begin && sorted[i - 1].end == sorted[i].end)) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
        }

        // 3) 우측→좌측 순서로 스텝(삭제 원문·삽입 본문) 및 필요 메모리 사전 구성
        std::pmr::vector<SingleStep> staged_steps(impl_->memory);
        staged_steps.reserve(sorted.size());
        std::size_t total_inserted = 0;
        std::size_t total_new_breaks = 0;
        std::size_t max_single_breaks = 0;
        std::size_t staged_history_bytes = 0;

        for (auto it = sorted.rbegin(); it != sorted.rend(); ++it) {
            SingleStep step(it->begin, impl_->memory);
            const std::size_t removed_len = it->end - it->begin;
            if (removed_len > 0) {
                step.removed.resize(removed_len);
                const auto copied = impl_->view().copyRange(
                    it->begin, std::span<char>(step.removed.data(), step.removed.size()));
                if (!copied) return std::unexpected(copied.error());
            }
            if (!it->text.empty()) {
                step.inserted.assign(it->text.data(), it->text.size());
            }
            if (total_inserted > std::numeric_limits<std::size_t>::max() - it->text.size()) {
                return std::unexpected(ErrorCode::limit_exceeded);
            }
            total_inserted += it->text.size();
            const std::size_t breaks = countPotentialLineBreaks(it->text) + 2;
            total_new_breaks += breaks;
            max_single_breaks = std::max(max_single_breaks, breaks);
            staged_history_bytes += stepTrackedBytes(step);
            staged_steps.push_back(std::move(step));
        }

        // 4) 커밋 단계가 100% noexcept가 되도록 모든 메모리 사전 예약/할당
        auto prepared_chunk = impl_->prepareAddChunk(total_inserted);
        if (!prepared_chunk) return std::unexpected(prepared_chunk.error());

        impl_->pieces.reserve(impl_->pieces.size() + sorted.size() * 2 + 2);
        impl_->line_starts.reserve(impl_->line_starts.size() + total_new_breaks + 2);
        std::pmr::vector<std::size_t> temp_starts(impl_->memory);
        temp_starts.reserve(max_single_breaks + 2);

        // Undo 스택 기록 방식 결정 및 사전 공간 확보
        enum class HistoryAction { drop, merge_top, push_new };
        HistoryAction history_action = HistoryAction::drop;
        if (impl_->max_undo_groups > 0) {
            if (impl_->undo_group_depth > 0) {
                if (impl_->current_group_dropped) {
                    history_action = HistoryAction::drop;
                } else if (impl_->current_group_started && !impl_->undo_stack.empty()) {
                    history_action = HistoryAction::merge_top;
                } else {
                    history_action = HistoryAction::push_new;
                }
            } else if (options.merge_with_previous && !impl_->undo_stack.empty() && !impl_->undo_stack.back().sealed) {
                history_action = HistoryAction::merge_top;
            } else {
                history_action = HistoryAction::push_new;
            }
        }

        bool pushed_placeholder_group = false;
        if (history_action == HistoryAction::merge_top) {
            impl_->undo_stack.back().steps.reserve(
                impl_->undo_stack.back().steps.size() + staged_steps.size());
        } else if (history_action == HistoryAction::push_new) {
            UndoGroup new_group(impl_->memory);
            new_group.steps.reserve(staged_steps.size());
            impl_->undo_stack.push_back(std::move(new_group));
            pushed_placeholder_group = true;
        }
        (void)pushed_placeholder_group;

        // ---------- 5) 커밋 단계 (noexcept — 이후 예외 없음) ----------
        if (*prepared_chunk) {
            impl_->added_capacity += (*prepared_chunk)->capacity;
            impl_->added_chunks.push_back(std::move(*prepared_chunk));
        }

        const std::size_t old_line_count = impl_->line_starts.size();
        std::size_t min_first_changed_line = old_line_count;
        std::size_t min_untouched_suffix = old_line_count;

        for (const auto& step : staged_steps) {
            impl_->applySingleStepNoexcept(
                step.position,
                step.removed.size(),
                std::string_view(step.inserted.data(), step.inserted.size()),
                temp_starts,
                min_first_changed_line,
                min_untouched_suffix);
        }

        impl_->clearRedoNoexcept();

        if (history_action == HistoryAction::merge_top || history_action == HistoryAction::push_new) {
            auto& target_group = impl_->undo_stack.back();
            if (history_action == HistoryAction::push_new) {
                impl_->history_bytes += sizeof(UndoGroup);
                if (impl_->undo_group_depth > 0) {
                    impl_->current_group_started = true;
                }
            }
            for (auto& step : staged_steps) {
                target_group.steps.push_back(std::move(step));
            }
            target_group.tracked_bytes += staged_history_bytes;
            impl_->history_bytes += staged_history_bytes;
            impl_->enforceHistoryBoundsNoexcept();
        }

        ++impl_->revision;
        impl_->cached_snapshot.reset();

        const std::size_t new_line_count = impl_->line_starts.size();
        const std::size_t first_changed = std::min(min_first_changed_line, new_line_count - 1);
        const std::size_t old_end = std::clamp(old_line_count - min_untouched_suffix, first_changed + 1, old_line_count);
        const std::size_t new_end = std::clamp(new_line_count - min_untouched_suffix, first_changed + 1, new_line_count);
        return TextDocumentEditResult{
            impl_->revision,
            impl_->byte_length,
            new_line_count,
            first_changed,
            old_end,
            new_end,
        };
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    } catch (const std::length_error&) {
        return std::unexpected(ErrorCode::limit_exceeded);
    }
}

Result<void> TextDocument::beginUndoGroup() noexcept {
    if (impl_->undo_group_depth == std::numeric_limits<std::size_t>::max()) {
        return std::unexpected(ErrorCode::limit_exceeded);
    }
    if (impl_->undo_group_depth == 0) {
        if (!impl_->undo_stack.empty()) {
            impl_->undo_stack.back().sealed = true;
        }
        impl_->current_group_started = false;
        impl_->current_group_dropped = false;
    }
    ++impl_->undo_group_depth;
    return {};
}

Result<void> TextDocument::endUndoGroup() noexcept {
    if (impl_->undo_group_depth == 0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    --impl_->undo_group_depth;
    if (impl_->undo_group_depth == 0) {
        if (impl_->current_group_started && !impl_->current_group_dropped && !impl_->undo_stack.empty()) {
            impl_->undo_stack.back().sealed = true;
        }
        impl_->current_group_started = false;
        impl_->current_group_dropped = false;
    }
    return {};
}

void TextDocument::breakUndoGroup() noexcept {
    if (!impl_->undo_stack.empty()) {
        impl_->undo_stack.back().sealed = true;
    }
}

Result<TextDocumentEditResult> TextDocument::undo(std::uint64_t expected_revision) {
    if (expected_revision != impl_->revision) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (impl_->undo_group_depth > 0) {
        return std::unexpected(ErrorCode::busy);
    }
    if (impl_->undo_stack.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    try {
        const auto& group = impl_->undo_stack.back();
        std::size_t total_reinsert = 0;
        std::size_t total_breaks = 0;
        std::size_t max_single_breaks = 0;
        for (const auto& step : group.steps) {
            total_reinsert += step.removed.size();
            const std::size_t breaks = countPotentialLineBreaks(step.removed) + 2;
            total_breaks += breaks;
            max_single_breaks = std::max(max_single_breaks, breaks);
        }

        auto prepared_chunk = impl_->prepareAddChunk(total_reinsert);
        if (!prepared_chunk) return std::unexpected(prepared_chunk.error());

        impl_->pieces.reserve(impl_->pieces.size() + group.steps.size() * 2 + 2);
        impl_->line_starts.reserve(impl_->line_starts.size() + total_breaks + 2);
        std::pmr::vector<std::size_t> temp_starts(impl_->memory);
        temp_starts.reserve(max_single_breaks + 2);

        // redo_stack에 슬롯을 미리 확보하여 커밋 중 예외 가능성 제거
        impl_->redo_stack.emplace_back(impl_->memory);

        // ---------- 커밋 단계 (noexcept) ----------
        if (*prepared_chunk) {
            impl_->added_capacity += (*prepared_chunk)->capacity;
            impl_->added_chunks.push_back(std::move(*prepared_chunk));
        }

        const std::size_t old_line_count = impl_->line_starts.size();
        std::size_t min_first_changed_line = old_line_count;
        std::size_t min_untouched_suffix = old_line_count;

        UndoGroup moved_group = std::move(impl_->undo_stack.back());
        impl_->undo_stack.pop_back();
        moved_group.sealed = true;

        for (auto it = moved_group.steps.rbegin(); it != moved_group.steps.rend(); ++it) {
            impl_->applySingleStepNoexcept(
                it->position,
                it->inserted.size(),
                std::string_view(it->removed.data(), it->removed.size()),
                temp_starts,
                min_first_changed_line,
                min_untouched_suffix);
        }

        impl_->redo_stack.back() = std::move(moved_group);
        ++impl_->revision;
        impl_->cached_snapshot.reset();

        const std::size_t new_line_count = impl_->line_starts.size();
        const std::size_t first_changed = std::min(min_first_changed_line, new_line_count - 1);
        const std::size_t old_end = std::clamp(old_line_count - min_untouched_suffix, first_changed + 1, old_line_count);
        const std::size_t new_end = std::clamp(new_line_count - min_untouched_suffix, first_changed + 1, new_line_count);
        return TextDocumentEditResult{
            impl_->revision,
            impl_->byte_length,
            new_line_count,
            first_changed,
            old_end,
            new_end,
        };
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    } catch (const std::length_error&) {
        return std::unexpected(ErrorCode::limit_exceeded);
    }
}

Result<TextDocumentEditResult> TextDocument::redo(std::uint64_t expected_revision) {
    if (expected_revision != impl_->revision) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (impl_->undo_group_depth > 0) {
        return std::unexpected(ErrorCode::busy);
    }
    if (impl_->redo_stack.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    try {
        const auto& group = impl_->redo_stack.back();
        std::size_t total_insert = 0;
        std::size_t total_breaks = 0;
        std::size_t max_single_breaks = 0;
        for (const auto& step : group.steps) {
            total_insert += step.inserted.size();
            const std::size_t breaks = countPotentialLineBreaks(step.inserted) + 2;
            total_breaks += breaks;
            max_single_breaks = std::max(max_single_breaks, breaks);
        }

        auto prepared_chunk = impl_->prepareAddChunk(total_insert);
        if (!prepared_chunk) return std::unexpected(prepared_chunk.error());

        impl_->pieces.reserve(impl_->pieces.size() + group.steps.size() * 2 + 2);
        impl_->line_starts.reserve(impl_->line_starts.size() + total_breaks + 2);
        std::pmr::vector<std::size_t> temp_starts(impl_->memory);
        temp_starts.reserve(max_single_breaks + 2);

        // undo_stack에 슬롯을 미리 확보하여 커밋 중 예외 가능성 제거
        impl_->undo_stack.emplace_back(impl_->memory);

        // ---------- 커밋 단계 (noexcept) ----------
        if (*prepared_chunk) {
            impl_->added_capacity += (*prepared_chunk)->capacity;
            impl_->added_chunks.push_back(std::move(*prepared_chunk));
        }

        const std::size_t old_line_count = impl_->line_starts.size();
        std::size_t min_first_changed_line = old_line_count;
        std::size_t min_untouched_suffix = old_line_count;

        UndoGroup moved_group = std::move(impl_->redo_stack.back());
        impl_->redo_stack.pop_back();
        moved_group.sealed = true;

        for (const auto& step : moved_group.steps) {
            impl_->applySingleStepNoexcept(
                step.position,
                step.removed.size(),
                std::string_view(step.inserted.data(), step.inserted.size()),
                temp_starts,
                min_first_changed_line,
                min_untouched_suffix);
        }

        impl_->undo_stack.back() = std::move(moved_group);
        impl_->enforceHistoryBoundsNoexcept();
        ++impl_->revision;
        impl_->cached_snapshot.reset();

        const std::size_t new_line_count = impl_->line_starts.size();
        const std::size_t first_changed = std::min(min_first_changed_line, new_line_count - 1);
        const std::size_t old_end = std::clamp(old_line_count - min_untouched_suffix, first_changed + 1, old_line_count);
        const std::size_t new_end = std::clamp(new_line_count - min_untouched_suffix, first_changed + 1, new_line_count);
        return TextDocumentEditResult{
            impl_->revision,
            impl_->byte_length,
            new_line_count,
            first_changed,
            old_end,
            new_end,
        };
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    } catch (const std::length_error&) {
        return std::unexpected(ErrorCode::limit_exceeded);
    }
}

void TextDocument::clearHistory() noexcept {
    impl_->undo_stack.clear();
    impl_->redo_stack.clear();
    impl_->history_bytes = 0;
    impl_->current_group_started = false;
    impl_->current_group_dropped = false;
}

Result<void> TextDocument::compact() {
    try {
        std::shared_ptr<StorageChunk> new_original;
        std::pmr::vector<Piece> new_pieces(impl_->memory);
        if (impl_->byte_length > 0) {
            new_original = std::allocate_shared<StorageChunk>(
                std::pmr::polymorphic_allocator<StorageChunk>(impl_->memory),
                impl_->byte_length,
                impl_->memory);
            const auto copied = impl_->view().copyRange(
                0, std::span<char>(new_original->data, impl_->byte_length));
            if (!copied) return std::unexpected(copied.error());
            new_original->used = impl_->byte_length;
            new_pieces.push_back(Piece{0, 0, impl_->byte_length});
        }

        // 커밋 단계 (noexcept)
        impl_->original = std::move(new_original);
        impl_->added_chunks.clear();
        impl_->added_chunks.shrink_to_fit();
        impl_->added_bytes = 0;
        impl_->added_capacity = 0;
        impl_->pieces = std::move(new_pieces);
        impl_->cached_snapshot.reset();
        return {};
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    } catch (const std::length_error&) {
        return std::unexpected(ErrorCode::limit_exceeded);
    }
}

} // namespace graphics_ui::core
