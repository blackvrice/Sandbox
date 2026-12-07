#pragma once

#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/layout.hpp>
#include <graphics-ui/core/render.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace graphics_ui::core {

// PDF 페이지 크기 상수(포인트 단위, 1pt = 1/72 inch)다.
struct PdfPageSize {
    double width_pt{595.28};  // A4 기본 폭.
    double height_pt{841.89}; // A4 기본 높이.
    bool operator==(const PdfPageSize&) const = default;
};

// PDF 페이지에 기록되는 벡터/텍스트 명령이다.
struct PdfPage {
    PdfPageSize size;
    std::string content_stream;
};

// 외부 라이브러리 없이 표준 PDF 1.4 바이트 스트림을 생성하는 빌더다.
class PdfDocumentBuilder {
public:
    PdfDocumentBuilder() = default;

    [[nodiscard]] Result<std::size_t> addPage(PdfPageSize size = {});
    [[nodiscard]] Result<void> drawFilledRect(
        std::size_t page_index,
        LayoutRect rect_top_down,
        RenderColor color);
    [[nodiscard]] Result<void> drawLine(
        std::size_t page_index,
        LayoutPoint start_top_down,
        LayoutPoint end_top_down,
        double line_width,
        RenderColor color);
    [[nodiscard]] Result<void> drawText(
        std::size_t page_index,
        LayoutPoint position_top_down,
        double font_size_pt,
        std::string_view text,
        RenderColor color);

    // GraphicsUI DisplayList를 단일 PDF 페이지로 직접 변환해 추가한다.
    [[nodiscard]] Result<std::size_t> addDisplayListPage(
        const DisplayList& display_list,
        PdfPageSize size = {});

    [[nodiscard]] std::size_t pageCount() const noexcept { return pages_.size(); }

    // 표준 PDF 1.4 바이트열(xref 테이블 및 trailer 포함)을 직렬화한다.
    [[nodiscard]] Result<std::vector<std::uint8_t>> finalize() const;

private:
    std::vector<PdfPage> pages_;
};

// 생성된 바이트열이 유효한 PDF 1.4 헤더·xref·trailer·%%EOF 구조를 갖추었는지 검증한다.
[[nodiscard]] Result<void> validatePdfBytes(std::span<const std::uint8_t> pdf_bytes) noexcept;

} // namespace graphics_ui::core
