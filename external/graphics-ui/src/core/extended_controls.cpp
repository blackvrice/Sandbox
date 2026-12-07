#include <graphics-ui/core/extended_controls.hpp>

#include <graphics-ui/core/text.hpp>

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <utility>

namespace graphics_ui::core {
namespace {

std::string toLowerAscii(std::string_view s) {
    std::string out(s);
    for (char& ch : out) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return out;
}

int hexNibble(char ch) noexcept {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return 10 + (ch - 'a');
    if (ch >= 'A' && ch <= 'F') return 10 + (ch - 'A');
    return -1;
}

} // namespace

NumericUpDownModel::NumericUpDownModel(double min_val, double max_val, double step, std::uint8_t precision)
    : min_(std::min(min_val, max_val)),
      max_(std::max(min_val, max_val)),
      step_(step > 0.0 ? step : 1.0),
      value_(std::clamp(0.0, min_, max_)),
      precision_(precision) {}

Result<void> NumericUpDownModel::setValue(double v) noexcept {
    if (!std::isfinite(v)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    value_ = std::clamp(v, min_, max_);
    return {};
}

void NumericUpDownModel::increment() noexcept {
    value_ = std::clamp(value_ + step_, min_, max_);
}

void NumericUpDownModel::decrement() noexcept {
    value_ = std::clamp(value_ - step_, min_, max_);
}

Result<void> NumericUpDownModel::parseText(std::string_view text) noexcept {
    if (text.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    double parsed = 0.0;
    const auto [ptr, ec] = std::from_chars(text.data(), text.data() + text.size(), parsed);
    if (ec != std::errc{} || ptr != text.data() + text.size() || !std::isfinite(parsed)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    value_ = std::clamp(parsed, min_, max_);
    return {};
}

std::string NumericUpDownModel::formatText() const {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(precision_) << value_;
    return oss.str();
}

RangeSliderModel::RangeSliderModel(double min_val, double max_val, double low_val, double high_val)
    : min_(std::min(min_val, max_val)),
      max_(std::max(min_val, max_val)) {
    const double l = std::clamp(low_val, min_, max_);
    const double h = std::clamp(high_val, min_, max_);
    low_ = std::min(l, h);
    high_ = std::max(l, h);
}

Result<void> RangeSliderModel::setLow(double v) noexcept {
    if (!std::isfinite(v)) return std::unexpected(ErrorCode::invalid_argument);
    low_ = std::clamp(v, min_, high_);
    return {};
}

Result<void> RangeSliderModel::setHigh(double v) noexcept {
    if (!std::isfinite(v)) return std::unexpected(ErrorCode::invalid_argument);
    high_ = std::clamp(v, low_, max_);
    return {};
}

Result<void> RangeSliderModel::setRange(double low_val, double high_val) noexcept {
    if (!std::isfinite(low_val) || !std::isfinite(high_val) || low_val > high_val) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    low_ = std::clamp(low_val, min_, max_);
    high_ = std::clamp(high_val, low_, max_);
    return {};
}

void RadioGroupModel::setOptions(std::vector<RadioOption> options) {
    options_ = std::move(options);
    selected_.reset();
    for (std::size_t i = 0; i < options_.size(); ++i) {
        if (options_[i].enabled) {
            selected_ = i;
            break;
        }
    }
}

Result<void> RadioGroupModel::selectIndex(std::size_t index) noexcept {
    if (index >= options_.size() || !options_[index].enabled) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    selected_ = index;
    return {};
}

std::optional<std::size_t> RadioGroupModel::moveSelection(int delta) noexcept {
    if (options_.empty() || delta == 0) return selected_;
    const std::size_t n = options_.size();
    std::size_t cur = selected_.value_or(0);
    const int step = (delta > 0) ? 1 : -1;
    for (std::size_t attempts = 0; attempts < n; ++attempts) {
        cur = static_cast<std::size_t>((static_cast<std::ptrdiff_t>(cur) + step + static_cast<std::ptrdiff_t>(n)) %
                                       static_cast<std::ptrdiff_t>(n));
        if (options_[cur].enabled) {
            selected_ = cur;
            return selected_;
        }
    }
    return selected_;
}

Result<void> PasswordBoxModel::setPassword(std::string utf8) {
    if (!textBoundaries(utf8)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    raw_ = std::move(utf8);
    return {};
}

std::string PasswordBoxModel::displayText() const {
    if (revealed_) return raw_;
    auto b = textBoundaries(raw_);
    const std::size_t count = (b && b.value().graphemes.size() > 1) ? (b.value().graphemes.size() - 1) : 0;
    return std::string(count, mask_char_);
}

void AccordionModel::setSections(std::vector<AccordionSection> sections) {
    sections_ = std::move(sections);
}

Result<void> AccordionModel::toggleSection(std::size_t index) noexcept {
    if (index >= sections_.size()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const bool next_state = !sections_[index].expanded;
    if (!allow_multiple_ && next_state) {
        for (auto& s : sections_) s.expanded = false;
    }
    sections_[index].expanded = next_state;
    return {};
}

void SpinnerModel::tick(double elapsed_ms) noexcept {
    if (!active_ || !std::isfinite(elapsed_ms) || elapsed_ms <= 0.0) return;
    angle_deg_ = std::fmod(angle_deg_ + elapsed_ms * 0.36, 360.0);
}

void ComboBoxModel::setItems(std::vector<std::string> items) {
    items_ = std::move(items);
    if (selected_.has_value() && *selected_ >= items_.size()) {
        selected_.reset();
    }
}

Result<void> ComboBoxModel::selectIndex(std::size_t index) noexcept {
    if (index >= items_.size()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    selected_ = index;
    open_ = false;
    return {};
}

std::string_view ComboBoxModel::selectedText() const noexcept {
    if (!selected_.has_value() || *selected_ >= items_.size()) return {};
    return items_[*selected_];
}

std::vector<std::size_t> ComboBoxModel::filterIndices(std::string_view query) const {
    const std::string q = toLowerAscii(query);
    std::vector<std::size_t> out;
    for (std::size_t i = 0; i < items_.size(); ++i) {
        if (q.empty() || toLowerAscii(items_[i]).find(q) != std::string::npos) {
            out.push_back(i);
        }
    }
    return out;
}

bool isLeapYear(std::int32_t year) noexcept {
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

std::uint8_t daysInMonth(std::int32_t year, std::uint8_t month) noexcept {
    switch (month) {
    case 1: case 3: case 5: case 7: case 8: case 10: case 12: return 31;
    case 4: case 6: case 9: case 11: return 30;
    case 2: return isLeapYear(year) ? 29 : 28;
    default: return 0;
    }
}

Result<void> validateCalendarDateTime(const CalendarDateTime& dt) noexcept {
    if (dt.month < 1 || dt.month > 12) return std::unexpected(ErrorCode::invalid_argument);
    const std::uint8_t dim = daysInMonth(dt.year, dt.month);
    if (dt.day < 1 || dt.day > dim) return std::unexpected(ErrorCode::invalid_argument);
    if (dt.hour > 23 || dt.minute > 59 || dt.second > 59) return std::unexpected(ErrorCode::invalid_argument);
    return {};
}

std::string formatIsoDateTime(const CalendarDateTime& dt) {
    std::ostringstream oss;
    oss << std::setfill('0') << std::setw(4) << dt.year << '-'
        << std::setw(2) << static_cast<unsigned>(dt.month) << '-'
        << std::setw(2) << static_cast<unsigned>(dt.day) << ' '
        << std::setw(2) << static_cast<unsigned>(dt.hour) << ':'
        << std::setw(2) << static_cast<unsigned>(dt.minute) << ':'
        << std::setw(2) << static_cast<unsigned>(dt.second);
    return oss.str();
}

Result<void> CalendarModel::setDateTime(CalendarDateTime dt) noexcept {
    auto valid = validateCalendarDateTime(dt);
    if (!valid) return valid;
    value_ = dt;
    return {};
}

void CalendarModel::nextMonth() noexcept {
    if (value_.month == 12) {
        value_.month = 1;
        ++value_.year;
    } else {
        ++value_.month;
    }
    value_.day = std::min(value_.day, daysInMonth(value_.year, value_.month));
}

void CalendarModel::previousMonth() noexcept {
    if (value_.month == 1) {
        value_.month = 12;
        --value_.year;
    } else {
        --value_.month;
    }
    value_.day = std::min(value_.day, daysInMonth(value_.year, value_.month));
}

HsvColor rgbToHsv(RenderColor rgba) noexcept {
    const double r = rgba.red / 255.0;
    const double g = rgba.green / 255.0;
    const double b = rgba.blue / 255.0;
    const double cmax = std::max({r, g, b});
    const double cmin = std::min({r, g, b});
    const double delta = cmax - cmin;
    double h = 0.0;
    if (delta > 1e-9) {
        if (cmax == r) h = 60.0 * std::fmod(((g - b) / delta), 6.0);
        else if (cmax == g) h = 60.0 * (((b - r) / delta) + 2.0);
        else h = 60.0 * (((r - g) / delta) + 4.0);
        if (h < 0.0) h += 360.0;
    }
    const double s = (cmax > 1e-9) ? (delta / cmax) : 0.0;
    return HsvColor{h, s, cmax, rgba.alpha};
}

RenderColor hsvToRgb(HsvColor hsv) noexcept {
    const double h = std::fmod(std::fmod(hsv.hue, 360.0) + 360.0, 360.0);
    const double s = std::clamp(hsv.saturation, 0.0, 1.0);
    const double v = std::clamp(hsv.value, 0.0, 1.0);
    const double c = v * s;
    const double x = c * (1.0 - std::fabs(std::fmod(h / 60.0, 2.0) - 1.0));
    const double m = v - c;
    double r = 0, g = 0, b = 0;
    if (h < 60.0) { r = c; g = x; }
    else if (h < 120.0) { r = x; g = c; }
    else if (h < 180.0) { g = c; b = x; }
    else if (h < 240.0) { g = x; b = c; }
    else if (h < 300.0) { r = x; b = c; }
    else { r = c; b = x; }
    auto toByte = [](double u) noexcept -> std::uint8_t {
        return static_cast<std::uint8_t>(std::lround(std::clamp(u, 0.0, 1.0) * 255.0));
    };
    return RenderColor{toByte(r + m), toByte(g + m), toByte(b + m), hsv.alpha};
}

Result<RenderColor> parseHexColor(std::string_view hex) noexcept {
    if (!hex.empty() && hex.front() == '#') hex.remove_prefix(1);
    if (hex.size() != 6 && hex.size() != 8) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    auto byteAt = [&](std::size_t pos) noexcept -> int {
        const int hi = hexNibble(hex[pos]);
        const int lo = hexNibble(hex[pos + 1]);
        return (hi < 0 || lo < 0) ? -1 : ((hi << 4) | lo);
    };
    const int r = byteAt(0);
    const int g = byteAt(2);
    const int b = byteAt(4);
    const int a = (hex.size() == 8) ? byteAt(6) : 255;
    if (r < 0 || g < 0 || b < 0 || a < 0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    return RenderColor{
        static_cast<std::uint8_t>(r), static_cast<std::uint8_t>(g),
        static_cast<std::uint8_t>(b), static_cast<std::uint8_t>(a)};
}

std::string formatHexColor(RenderColor rgba, bool include_alpha) {
    std::ostringstream oss;
    oss << '#' << std::uppercase << std::hex << std::setfill('0')
        << std::setw(2) << static_cast<unsigned>(rgba.red)
        << std::setw(2) << static_cast<unsigned>(rgba.green)
        << std::setw(2) << static_cast<unsigned>(rgba.blue);
    if (include_alpha) {
        oss << std::setw(2) << static_cast<unsigned>(rgba.alpha);
    }
    return oss.str();
}

void FontPickerModel::setAvailableFamilies(std::vector<std::string> families) {
    families_ = std::move(families);
}

std::vector<std::string> FontPickerModel::filterFamilies(std::string_view query) const {
    const std::string q = toLowerAscii(query);
    std::vector<std::string> out;
    for (const auto& f : families_) {
        if (q.empty() || toLowerAscii(f).find(q) != std::string::npos) {
            out.push_back(f);
        }
    }
    return out;
}

Result<void> FontPickerModel::selectFont(FontResource font) {
    if (font.family.empty() || !std::isfinite(font.size) || font.size <= 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    selected_ = std::move(font);
    return {};
}

void BreadcrumbModel::push(BreadcrumbSegment segment) {
    segments_.push_back(std::move(segment));
}

Result<void> BreadcrumbModel::navigateToIndex(std::size_t index) {
    if (index >= segments_.size()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    segments_.resize(index + 1);
    return {};
}

void CommandPaletteModel::setCommands(std::vector<PaletteCommandItem> commands) {
    commands_ = std::move(commands);
}

std::vector<PaletteCommandItem> CommandPaletteModel::search(std::string_view query) const {
    const std::string q = toLowerAscii(query);
    std::vector<std::pair<int, PaletteCommandItem>> scored;
    for (const auto& cmd : commands_) {
        if (!cmd.enabled) continue;
        const std::string low_title = toLowerAscii(cmd.title);
        const std::string low_cat = toLowerAscii(cmd.category);
        if (q.empty()) {
            scored.emplace_back(0, cmd);
            continue;
        }
        const auto pos = low_title.find(q);
        if (pos == 0) scored.emplace_back(100, cmd);
        else if (pos != std::string::npos) scored.emplace_back(60, cmd);
        else if (low_cat.find(q) != std::string::npos) scored.emplace_back(30, cmd);
    }
    std::stable_sort(scored.begin(), scored.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    std::vector<PaletteCommandItem> out;
    out.reserve(scored.size());
    for (auto& [_, item] : scored) out.push_back(std::move(item));
    return out;
}

std::uint64_t ToastNotificationManager::push(
    ToastSeverity severity,
    std::string title,
    std::string body,
    std::uint64_t ttl_ms) {
    const std::uint64_t id = next_id_++;
    if (items_.size() >= max_visible_ && !items_.empty()) {
        items_.erase(items_.begin());
    }
    items_.push_back(ToastItem{id, severity, std::move(title), std::move(body), ttl_ms});
    return id;
}

void ToastNotificationManager::dismiss(std::uint64_t id) noexcept {
    items_.erase(std::remove_if(items_.begin(), items_.end(), [id](const ToastItem& t) { return t.id == id; }),
                 items_.end());
}

void ToastNotificationManager::tick(std::uint64_t elapsed_ms) noexcept {
    for (auto& item : items_) {
        if (elapsed_ms >= item.remaining_ms) item.remaining_ms = 0;
        else item.remaining_ms -= elapsed_ms;
    }
    items_.erase(
        std::remove_if(items_.begin(), items_.end(), [](const ToastItem& t) { return t.remaining_ms == 0; }),
        items_.end());
}

void WizardModel::setSteps(std::vector<WizardStep> steps) {
    steps_ = std::move(steps);
    current_ = 0;
    finished_ = false;
}

Result<void> WizardModel::next() {
    if (steps_.empty() || current_ + 1 >= steps_.size()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (steps_[current_].can_advance && !steps_[current_].can_advance()) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    ++current_;
    return {};
}

Result<void> WizardModel::back() noexcept {
    if (current_ == 0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    --current_;
    finished_ = false;
    return {};
}

Result<void> WizardModel::finish() {
    if (steps_.empty() || current_ + 1 != steps_.size()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (steps_[current_].can_advance && !steps_[current_].can_advance()) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    finished_ = true;
    return {};
}

} // namespace graphics_ui::core
