#pragma once

#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/render.hpp>
#include <graphics-ui/core/resources.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace graphics_ui::core {

// 숫자 증감 입력 컨트롤(NumericUpDown) 모델이다.
class NumericUpDownModel {
public:
    NumericUpDownModel(double min_val = 0.0, double max_val = 100.0, double step = 1.0, std::uint8_t precision = 0);

    [[nodiscard]] double value() const noexcept { return value_; }
    [[nodiscard]] double minValue() const noexcept { return min_; }
    [[nodiscard]] double maxValue() const noexcept { return max_; }
    [[nodiscard]] Result<void> setValue(double v) noexcept;
    void increment() noexcept;
    void decrement() noexcept;
    [[nodiscard]] Result<void> parseText(std::string_view text) noexcept;
    [[nodiscard]] std::string formatText() const;

private:
    double min_{0.0};
    double max_{100.0};
    double step_{1.0};
    double value_{0.0};
    std::uint8_t precision_{0};
};

// 양방향 범위 선택 슬라이더(RangeSlider) 모델이다.
class RangeSliderModel {
public:
    RangeSliderModel(double min_val = 0.0, double max_val = 100.0, double low_val = 20.0, double high_val = 80.0);

    [[nodiscard]] double low() const noexcept { return low_; }
    [[nodiscard]] double high() const noexcept { return high_; }
    [[nodiscard]] Result<void> setLow(double v) noexcept;
    [[nodiscard]] Result<void> setHigh(double v) noexcept;
    [[nodiscard]] Result<void> setRange(double low_val, double high_val) noexcept;

private:
    double min_{0.0};
    double max_{100.0};
    double low_{20.0};
    double high_{80.0};
};

// 단일 선택 라디오 버튼 그룹(RadioButton) 모델이다.
struct RadioOption {
    std::string id;
    std::string label;
    bool enabled{true};
    bool operator==(const RadioOption&) const = default;
};

class RadioGroupModel {
public:
    void setOptions(std::vector<RadioOption> options);
    [[nodiscard]] Result<void> selectIndex(std::size_t index) noexcept;
    [[nodiscard]] std::optional<std::size_t> selectedIndex() const noexcept { return selected_; }
    [[nodiscard]] std::optional<std::size_t> moveSelection(int delta) noexcept;

private:
    std::vector<RadioOption> options_;
    std::optional<std::size_t> selected_;
};

// 비밀번호 입력(PasswordBox) 모델이다.
class PasswordBoxModel {
public:
    [[nodiscard]] Result<void> setPassword(std::string utf8);
    [[nodiscard]] std::string_view rawPassword() const noexcept { return raw_; }
    [[nodiscard]] std::string displayText() const;
    void setRevealed(bool revealed) noexcept { revealed_ = revealed; }
    [[nodiscard]] bool isRevealed() const noexcept { return revealed_; }
    void setMaskChar(char ch) noexcept { mask_char_ = ch; }
    [[nodiscard]] bool canCopyToClipboard() const noexcept { return allow_copy_; }
    void clear() noexcept { raw_.clear(); }

private:
    std::string raw_;
    bool revealed_{false};
    bool allow_copy_{false};
    char mask_char_{'*'};
};

// 접기/펼치기(Expander) 및 아코디언(Accordion) 모델이다.
struct AccordionSection {
    std::string id;
    std::string header;
    bool expanded{false};
    bool operator==(const AccordionSection&) const = default;
};

class AccordionModel {
public:
    explicit AccordionModel(bool allow_multiple = false) noexcept : allow_multiple_(allow_multiple) {}
    void setSections(std::vector<AccordionSection> sections);
    [[nodiscard]] Result<void> toggleSection(std::size_t index) noexcept;
    [[nodiscard]] const std::vector<AccordionSection>& sections() const noexcept { return sections_; }

private:
    bool allow_multiple_{false};
    std::vector<AccordionSection> sections_;
};

// 로딩 스피너(Spinner) 상태 모델이다.
class SpinnerModel {
public:
    void setActive(bool active) noexcept { active_ = active; }
    [[nodiscard]] bool isActive() const noexcept { return active_; }
    void tick(double elapsed_ms) noexcept;
    [[nodiscard]] double angleDegrees() const noexcept { return angle_deg_; }

private:
    bool active_{true};
    double angle_deg_{0.0};
};

// 드롭다운 선택(ComboBox) 및 자동완성 검색(SearchBox/AutoCompleteBox) 모델이다.
class ComboBoxModel {
public:
    void setItems(std::vector<std::string> items);
    void setOpen(bool open) noexcept { open_ = open; }
    [[nodiscard]] bool isOpen() const noexcept { return open_; }
    [[nodiscard]] Result<void> selectIndex(std::size_t index) noexcept;
    [[nodiscard]] std::optional<std::size_t> selectedIndex() const noexcept { return selected_; }
    [[nodiscard]] std::string_view selectedText() const noexcept;
    [[nodiscard]] std::vector<std::size_t> filterIndices(std::string_view query) const;

private:
    std::vector<std::string> items_;
    std::optional<std::size_t> selected_;
    bool open_{false};
};

// 날짜·시간·달력(DatePicker/TimePicker/Calendar) 모델이다.
struct CalendarDateTime {
    std::int32_t year{2026};
    std::uint8_t month{1};  // 1..12.
    std::uint8_t day{1};    // 1..31.
    std::uint8_t hour{0};   // 0..23.
    std::uint8_t minute{0}; // 0..59.
    std::uint8_t second{0}; // 0..59.
    bool operator==(const CalendarDateTime&) const = default;
};

[[nodiscard]] bool isLeapYear(std::int32_t year) noexcept;
[[nodiscard]] std::uint8_t daysInMonth(std::int32_t year, std::uint8_t month) noexcept;
[[nodiscard]] Result<void> validateCalendarDateTime(const CalendarDateTime& dt) noexcept;
[[nodiscard]] std::string formatIsoDateTime(const CalendarDateTime& dt);

class CalendarModel {
public:
    [[nodiscard]] Result<void> setDateTime(CalendarDateTime dt) noexcept;
    [[nodiscard]] const CalendarDateTime& value() const noexcept { return value_; }
    void nextMonth() noexcept;
    void previousMonth() noexcept;

private:
    CalendarDateTime value_{};
};

// 색상 선택기(ColorPicker) HSV/RGB/Hex 모델이다.
struct HsvColor {
    double hue{};        // 0..360.
    double saturation{}; // 0..1.
    double value{};      // 0..1.
    std::uint8_t alpha{255};
    bool operator==(const HsvColor&) const = default;
};

[[nodiscard]] HsvColor rgbToHsv(RenderColor rgba) noexcept;
[[nodiscard]] RenderColor hsvToRgb(HsvColor hsv) noexcept;
[[nodiscard]] Result<RenderColor> parseHexColor(std::string_view hex) noexcept;
[[nodiscard]] std::string formatHexColor(RenderColor rgba, bool include_alpha = false);

// 글꼴 선택기(FontPicker) 모델이다.
class FontPickerModel {
public:
    void setAvailableFamilies(std::vector<std::string> families);
    [[nodiscard]] std::vector<std::string> filterFamilies(std::string_view query) const;
    [[nodiscard]] Result<void> selectFont(FontResource font);
    [[nodiscard]] const FontResource& selectedFont() const noexcept { return selected_; }

private:
    std::vector<std::string> families_;
    FontResource selected_{"Segoe UI", 14.0, 400, false};
};

// 계층 경로 탐색(Breadcrumb) 모델이다.
struct BreadcrumbSegment {
    std::string id;
    std::string label;
    bool operator==(const BreadcrumbSegment&) const = default;
};

class BreadcrumbModel {
public:
    void push(BreadcrumbSegment segment);
    [[nodiscard]] Result<void> navigateToIndex(std::size_t index);
    [[nodiscard]] const std::vector<BreadcrumbSegment>& segments() const noexcept { return segments_; }

private:
    std::vector<BreadcrumbSegment> segments_;
};

// 명령 팔레트(CommandPalette) 퍼지 검색 모델이다.
struct PaletteCommandItem {
    std::string id;
    std::string title;
    std::string category;
    std::string shortcut;
    bool enabled{true};
    bool operator==(const PaletteCommandItem&) const = default;
};

class CommandPaletteModel {
public:
    void setCommands(std::vector<PaletteCommandItem> commands);
    [[nodiscard]] std::vector<PaletteCommandItem> search(std::string_view query) const;

private:
    std::vector<PaletteCommandItem> commands_;
};

// 토스트·알림 패널(Toast / NotificationPanel) 관리자다.
enum class ToastSeverity : std::uint8_t {
    info = 0,
    success,
    warning,
    error,
};

struct ToastItem {
    std::uint64_t id{};
    ToastSeverity severity{ToastSeverity::info};
    std::string title;
    std::string body;
    std::uint64_t remaining_ms{4000};
    bool operator==(const ToastItem&) const = default;
};

class ToastNotificationManager {
public:
    explicit ToastNotificationManager(std::size_t max_visible = 5) noexcept : max_visible_(max_visible) {}

    std::uint64_t push(ToastSeverity severity, std::string title, std::string body, std::uint64_t ttl_ms = 4000);
    void dismiss(std::uint64_t id) noexcept;
    void tick(std::uint64_t elapsed_ms) noexcept;
    [[nodiscard]] const std::vector<ToastItem>& activeToasts() const noexcept { return items_; }

private:
    std::size_t max_visible_{5};
    std::uint64_t next_id_{1};
    std::vector<ToastItem> items_;
};

// 슬라이드 서랍(Drawer) 모델이다.
enum class DrawerPlacement : std::uint8_t { left = 0, right, top, bottom };

class DrawerModel {
public:
    explicit DrawerModel(DrawerPlacement placement = DrawerPlacement::left, double extent = 280.0) noexcept
        : placement_(placement), extent_(extent) {}

    void setOpen(bool open) noexcept { open_ = open; }
    [[nodiscard]] bool isOpen() const noexcept { return open_; }
    [[nodiscard]] DrawerPlacement placement() const noexcept { return placement_; }
    [[nodiscard]] double extent() const noexcept { return extent_; }

private:
    DrawerPlacement placement_{DrawerPlacement::left};
    double extent_{280.0};
    bool open_{false};
};

// 다단계 마법사(Wizard) 모델이다.
struct WizardStep {
    std::string id;
    std::string title;
    std::function<bool()> can_advance;
};

class WizardModel {
public:
    void setSteps(std::vector<WizardStep> steps);
    [[nodiscard]] std::size_t currentStepIndex() const noexcept { return current_; }
    [[nodiscard]] bool isFinished() const noexcept { return finished_; }
    [[nodiscard]] Result<void> next();
    [[nodiscard]] Result<void> back() noexcept;
    [[nodiscard]] Result<void> finish();

private:
    std::vector<WizardStep> steps_;
    std::size_t current_{0};
    bool finished_{false};
};

} // namespace graphics_ui::core
