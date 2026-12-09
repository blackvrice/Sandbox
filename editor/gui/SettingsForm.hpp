#pragma once
// 설정 폼 (ADR-0228 — IDE-P3-10) — GraphicsUI PropertyGridModel (스키마 · 묶음 · min/max · 검증기 · 거르기) 위의 떠 있는 설정 화면.
// DockWorkspace 의 떠 있는 창 (openModal — ADR-0227) 에 띄운다. GenesyraIDE 가 쓴다 (Studio 의 GraphicsUI 작업 공간은 [계획]).
//
//   위    제목 · 부제 (설정 파일 자리), 찾기 칸 — 치는 대로 이름 · 묶음 · id 로 거른다 (PropertyGridModel::rows)
//   몸    묶음 머리 · 줄 (이름 + 도움말 | 컨트롤). 컨트롤은 칸의 종류로:
//           boolean                         켜짐 · 꺼짐 (GraphicsUI Toggle — 누르기 · Space)
//           text + choices · 좁은 integer   고르기 띠 (‹ 어둡게 | 밝게 | 고대비 › — 누르기 · ←→ · Home · End)
//           integer · floating · text       글 칸 (TextField) — 치는 대로 읽어 검사, 틀리면 그 줄에 이유 (모델 값은 마지막 옳은 값)
//   아래  오류 · 안내 줄, 일 단추 (예: 최근 목록 비우기) · 취소 · 확인
//   키    Tab · Shift+Tab (호스트 포커스 순회) · ↑↓ = 칸, Enter = 확인 (틀린 칸이 있으면 거절), Esc = 취소. 찾기 칸의 ↓ = 첫 칸
//
// 고친 값은 확인할 때만 쓰는 곳 (apply) 에 간다 — 취소 · 밖 누르기는 버린다. 넘치면 아래가 잘린다 (스크롤 [계획] — 지금 쓰는 곳은 한 화면).

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <graphics-ui/core/controls.hpp>
#include <graphics-ui/core/property_grid.hpp>

#include "editor/gui/TextField.hpp"
#include "editor/services/StudioTokens.hpp"
#include "uihost/UiHost.hpp"

namespace sbx::editor::gui {

struct SettingsField {
    gui::PropertySchema schema;            // id · 이름 · 묶음 · 종류 · min/max · 검증기
    std::vector<std::string> choices;      // text 칸의 값 목록 — 있으면 고르기 띠
    std::vector<std::string> choiceLabels; // 보이는 이름 (비면 choices)
    std::string help;                      // 이름 아래 작은 글
};

struct SettingsAction {
    std::string id;
    std::string label;
};

class SettingsForm final : public uihost::IUiScreen {
public:
    static constexpr gui::LayoutSize kSize{680, 600}; // openModal 의 크기 (논리 단위)
    static constexpr double kRowHeight = 44.0;
    static constexpr double kHeaderHeight = 26.0;
    static constexpr i64 kMaxSegments = 8; // integer 의 min ~ max 가 이만큼 이하면 고르기 띠

    using Values = std::vector<std::pair<std::string, gui::PropertyValue>>;
    struct Hooks {
        std::function<Expected<void>(const Values&)> apply;       // 확인 — 오류면 창은 그대로 (오류 줄)
        std::function<std::string(const std::string& id)> action; // 일 단추 — 돌려준 글은 안내 줄
        std::function<void()> close;                              // 닫아 달라 (확인 뒤 · 취소)
    };

    // initial 은 fields 의 값 모두 (범위 안) — 아니면 InvalidArgument. theme 는 빌린다
    [[nodiscard]] static Expected<std::unique_ptr<SettingsForm>> create(const services::StudioTheme& theme, std::string title,
                                                                        std::string subtitle, std::vector<SettingsField> fields,
                                                                        const Values& initial, std::vector<SettingsAction> actions, Hooks hooks);
    ~SettingsForm() override;
    SettingsForm(const SettingsForm&) = delete;
    SettingsForm& operator=(const SettingsForm&) = delete;

    void setQuery(std::string query); // 찾기 칸 (시험 · 처음 글 — 예: "테스트 세션")
    [[nodiscard]] const std::string& query() const noexcept { return m_search.value(); }
    [[nodiscard]] std::vector<std::string> visibleFields() const; // 거른 뒤 보이는 칸 id (차례)
    [[nodiscard]] std::optional<gui::PropertyValue> value(const std::string& id) const;
    // 코드 · 시험의 쓰기 — 화면 입력과 같은 검사 (틀리면 그 칸의 이유 · false)
    bool setValue(const std::string& id, const gui::PropertyValue& v);
    [[nodiscard]] std::string fieldText(const std::string& id) const;  // 글 칸의 지금 글
    [[nodiscard]] std::string fieldError(const std::string& id) const; // 비면 옳다
    [[nodiscard]] const std::string& error() const noexcept { return m_error; }
    [[nodiscard]] const std::string& message() const noexcept { return m_message; }
    [[nodiscard]] bool changed() const; // 처음 값과 다르다
    [[nodiscard]] std::optional<std::string> focusedField() const;
    void focusField(const std::string& id);
    // 화면 기준 자리 (그린 뒤) — 컨트롤 · 단추 ("apply" · "cancel" · 일 id)
    [[nodiscard]] std::optional<gui::LayoutRect> controlBounds(const std::string& id) const;
    [[nodiscard]] std::optional<gui::LayoutRect> buttonBounds(const std::string& id) const;

    bool apply(); // 확인 — 닫았으면 true
    void cancel();

    Expected<void> mount(uihost::UiHost& host) override;
    Expected<void> layout(uihost::UiHost& host, const gui::ComponentSnapshot& tree, std::vector<gui::LayoutNode>& out) override;
    Expected<void> paint(uihost::UiHost& host, const gui::LayoutFrame& frame, uihost::PaintList& out) override;

private:
    enum class Control : u8 { Toggle, Segments, Text };
    struct Field {
        SettingsField spec;
        Control control = Control::Text;
        usize category = 0;
        bool visible = true;
        std::unique_ptr<TextField> text;   // Text
        std::unique_ptr<gui::Toggle> toggle; // Toggle
        std::string error;                 // 글 칸이 틀렸다 (모델은 마지막 옳은 값)
        gui::ComponentHandle row, label, node; // node = 컨트롤
        gui::LayoutRect bounds;           // 컨트롤 (화면 기준 — 그린 뒤)
    };
    struct Button {
        std::string id, label;
        bool accent = false;
        gui::ComponentHandle node;
        std::unique_ptr<gui::Button> control;
        gui::LayoutRect bounds;
    };

    SettingsForm(const services::StudioTheme& theme, std::unique_ptr<gui::PropertyGridModel> model);
    [[nodiscard]] Field* find(const std::string& id);
    [[nodiscard]] const Field* find(const std::string& id) const;
    bool write(Field& f, const gui::PropertyValue& v); // 모델에 — 틀리면 f.error
    void textChanged(Field& f, const std::string& text);
    [[nodiscard]] std::vector<std::string> segmentLabels(const Field& f) const;
    [[nodiscard]] std::optional<usize> segmentIndex(const Field& f) const;
    void pickSegment(Field& f, usize index);
    bool commonKeys(const gui::KeyEvent& k); // ↑↓ · Enter · Esc — 칸마다 같다
    void moveFocus(int dir);
    void refilter();
    gui::EventReply controlEvent(Field& f, const gui::RoutedEvent& ev);
    [[nodiscard]] std::string formatValue(const gui::PropertyValue& v) const;

    const services::StudioTheme& m_theme;
    std::unique_ptr<gui::PropertyGridModel> m_model;
    std::string m_title, m_subtitle;
    std::vector<std::string> m_categories;
    std::vector<gui::ComponentHandle> m_headers;
    std::vector<Field> m_fields;
    std::vector<Button> m_buttons; // 일 단추 … · 취소 · 확인
    Values m_initial;
    Hooks m_hooks;
    TextField m_search{"설정 찾기 — 이름 · 묶음 (예: 테마 · 테스트 세션)", 14.0};
    std::string m_error, m_message;
    uihost::UiHost* m_host = nullptr;
    gui::ComponentHandle m_root, m_titleNode, m_searchNode, m_body, m_status, m_footer, m_spacer;
};

} // namespace sbx::editor::gui
