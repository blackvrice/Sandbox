#include <graphics-ui/core/pdf_export.hpp>

#include <cmath>
#include <iomanip>
#include <sstream>
#include <variant>

namespace graphics_ui::core {
namespace {

std::string fmtNum(double v) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2) << v;
    return oss.str();
}

std::string escapePdfText(std::string_view text) {
    std::string out;
    out.reserve(text.size() + 8);
    for (const unsigned char ch : text) {
        if (ch == '(' || ch == ')' || ch == '\\') {
            out.push_back('\\');
            out.push_back(static_cast<char>(ch));
        } else if (ch >= 0x20u && ch < 0x7Fu) {
            out.push_back(static_cast<char>(ch));
        } else {
            // 비-ASCII 바이트는 표준 PDF 8진수 이스케이프로 안전하게 인코딩한다.
            char oct[5]{'\\',
                        static_cast<char>('0' + ((ch >> 6) & 7u)),
                        static_cast<char>('0' + ((ch >> 3) & 7u)),
                        static_cast<char>('0' + (ch & 7u)),
                        '\0'};
            out.append(oct, 4);
        }
    }
    return out;
}

} // namespace

Result<std::size_t> PdfDocumentBuilder::addPage(PdfPageSize size) {
    if (!std::isfinite(size.width_pt) || !std::isfinite(size.height_pt) ||
        size.width_pt < 36.0 || size.height_pt < 36.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    pages_.push_back(PdfPage{size, {}});
    return pages_.size() - 1;
}

Result<void> PdfDocumentBuilder::drawFilledRect(
    std::size_t page_index,
    LayoutRect rect_top_down,
    RenderColor color) {
    if (page_index >= pages_.size()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!std::isfinite(rect_top_down.x) || !std::isfinite(rect_top_down.y) ||
        !std::isfinite(rect_top_down.width) || !std::isfinite(rect_top_down.height) ||
        rect_top_down.width < 0.0 || rect_top_down.height < 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    auto& page = pages_[page_index];
    const double pdf_y = page.size.height_pt - (rect_top_down.y + rect_top_down.height);
    std::ostringstream oss;
    oss << fmtNum(color.red / 255.0) << ' ' << fmtNum(color.green / 255.0) << ' '
        << fmtNum(color.blue / 255.0) << " rg\n"
        << fmtNum(rect_top_down.x) << ' ' << fmtNum(pdf_y) << ' '
        << fmtNum(rect_top_down.width) << ' ' << fmtNum(rect_top_down.height) << " re f\n";
    page.content_stream.append(oss.str());
    return {};
}

Result<void> PdfDocumentBuilder::drawLine(
    std::size_t page_index,
    LayoutPoint start_top_down,
    LayoutPoint end_top_down,
    double line_width,
    RenderColor color) {
    if (page_index >= pages_.size()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!std::isfinite(line_width) || line_width <= 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    auto& page = pages_[page_index];
    const double y0 = page.size.height_pt - start_top_down.y;
    const double y1 = page.size.height_pt - end_top_down.y;
    std::ostringstream oss;
    oss << fmtNum(line_width) << " w "
        << fmtNum(color.red / 255.0) << ' ' << fmtNum(color.green / 255.0) << ' '
        << fmtNum(color.blue / 255.0) << " RG\n"
        << fmtNum(start_top_down.x) << ' ' << fmtNum(y0) << " m "
        << fmtNum(end_top_down.x) << ' ' << fmtNum(y1) << " l S\n";
    page.content_stream.append(oss.str());
    return {};
}

Result<void> PdfDocumentBuilder::drawText(
    std::size_t page_index,
    LayoutPoint position_top_down,
    double font_size_pt,
    std::string_view text,
    RenderColor color) {
    if (page_index >= pages_.size()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!std::isfinite(font_size_pt) || font_size_pt <= 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    auto& page = pages_[page_index];
    const double pdf_y = page.size.height_pt - position_top_down.y - font_size_pt;
    std::ostringstream oss;
    oss << "BT\n/F1 " << fmtNum(font_size_pt) << " Tf\n"
        << fmtNum(color.red / 255.0) << ' ' << fmtNum(color.green / 255.0) << ' '
        << fmtNum(color.blue / 255.0) << " rg\n"
        << fmtNum(position_top_down.x) << ' ' << fmtNum(pdf_y) << " Td\n"
        << '(' << escapePdfText(text) << ") Tj\nET\n";
    page.content_stream.append(oss.str());
    return {};
}

Result<std::size_t> PdfDocumentBuilder::addDisplayListPage(
    const DisplayList& display_list,
    PdfPageSize size) {
    auto page_res = addPage(size);
    if (!page_res) {
        return page_res;
    }
    const std::size_t idx = page_res.value();
    for (const auto& cmd : display_list.commands()) {
        if (const auto* fill = std::get_if<FillRect>(&cmd)) {
            auto r = drawFilledRect(idx, fill->bounds, fill->color);
            if (!r) return std::unexpected(r.error());
        } else if (const auto* grad = std::get_if<LinearGradient>(&cmd)) {
            auto r = drawFilledRect(idx, grad->bounds, grad->start);
            if (!r) return std::unexpected(r.error());
        } else if (const auto* txt = std::get_if<DrawText>(&cmd)) {
            auto r = drawText(idx, LayoutPoint{txt->bounds.x, txt->bounds.y}, txt->em_size, txt->utf8, txt->color);
            if (!r) return std::unexpected(r.error());
        }
    }
    return idx;
}

Result<std::vector<std::uint8_t>> PdfDocumentBuilder::finalize() const {
    if (pages_.empty()) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }

    // 객체 번호 배치:
    // 1: Catalog, 2: Pages, 3: Helvetica Font, 4..(3 + 2*N): 각 페이지의 Page(2i+4) & Content Stream(2i+5)
    std::string out = "%PDF-1.4\n%\xE2\xE3\xCF\xD3\n";
    std::vector<std::size_t> offsets;
    offsets.push_back(0); // 객체 0 (free head)

    auto beginObj = [&](std::size_t obj_num) {
        offsets.push_back(out.size());
        out.append(std::to_string(obj_num));
        out.append(" 0 obj\n");
    };

    // 1: Catalog
    beginObj(1);
    out.append("<< /Type /Catalog /Pages 2 0 R >>\nendobj\n");

    // 2: Pages
    beginObj(2);
    out.append("<< /Type /Pages /Kids [");
    for (std::size_t i = 0; i < pages_.size(); ++i) {
        if (i > 0) out.push_back(' ');
        out.append(std::to_string(4 + i * 2));
        out.append(" 0 R");
    }
    out.append("] /Count ");
    out.append(std::to_string(pages_.size()));
    out.append(" >>\nendobj\n");

    // 3: Standard Type1 Font (Helvetica)
    beginObj(3);
    out.append("<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>\nendobj\n");

    for (std::size_t i = 0; i < pages_.size(); ++i) {
        const std::size_t page_obj = 4 + i * 2;
        const std::size_t stream_obj = page_obj + 1;
        const auto& page = pages_[i];

        beginObj(page_obj);
        out.append("<< /Type /Page /Parent 2 0 R /MediaBox [0 0 ");
        out.append(fmtNum(page.size.width_pt));
        out.push_back(' ');
        out.append(fmtNum(page.size.height_pt));
        out.append("] /Resources << /Font << /F1 3 0 R >> >> /Contents ");
        out.append(std::to_string(stream_obj));
        out.append(" 0 R >>\nendobj\n");

        beginObj(stream_obj);
        out.append("<< /Length ");
        out.append(std::to_string(page.content_stream.size()));
        out.append(" >>\nstream\n");
        out.append(page.content_stream);
        out.append("endstream\nendobj\n");
    }

    const std::size_t xref_offset = out.size();
    out.append("xref\n0 ");
    out.append(std::to_string(offsets.size()));
    out.append("\n0000000000 65535 f \n");
    for (std::size_t i = 1; i < offsets.size(); ++i) {
        std::ostringstream entry;
        entry << std::setw(10) << std::setfill('0') << offsets[i] << " 00000 n \n";
        out.append(entry.str());
    }

    out.append("trailer\n<< /Size ");
    out.append(std::to_string(offsets.size()));
    out.append(" /Root 1 0 R >>\nstartxref\n");
    out.append(std::to_string(xref_offset));
    out.append("\n%%EOF\n");

    std::vector<std::uint8_t> bytes(out.begin(), out.end());
    return std::move(bytes);
}

Result<void> validatePdfBytes(std::span<const std::uint8_t> pdf_bytes) noexcept {
    if (pdf_bytes.size() < 64) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const std::string_view view(reinterpret_cast<const char*>(pdf_bytes.data()), pdf_bytes.size());
    if (!view.starts_with("%PDF-1.4")) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (view.find("\nxref\n") == std::string_view::npos ||
        view.find("\ntrailer\n") == std::string_view::npos ||
        view.find("\nstartxref\n") == std::string_view::npos ||
        view.find("%%EOF") == std::string_view::npos) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    return {};
}

} // namespace graphics_ui::core
