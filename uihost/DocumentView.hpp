#pragma once
// GXML 화면의 호스트 (UI-R2-02, ADR-0175 · 0255) — GraphicsUI 의 DocumentSession (GXML · GCSS 를 컴파일한 Document 를 실행 — 자기 트리 ·
// 상태 · 입력) 을 UiHost 와 같은 창 계약으로 감싼다: 포인터 · 키 (InputRouting 과 같은 변환), UI 배율, 확정 글자 → 포커스된 TextBox,
// IME 자리, frame → DisplayList (UI 단위 — 렌더 어댑터가 배율을 곱한다).
//
// DocumentSession 1.0.0 의 호스트 API (GUI-UP-14) 를 쓴다:
//   포커스            focusedId — 누르기 · 키 · Tab 뒤에 Core 에 묻는다 (TextBox 일 때만 글자 대상)
//   Tab · Shift+Tab   아무도 처리하지 않은 Tab 이면 moveFocus (UiHost 와 같은 호스트 몫)
//   IME 자리          selection(id) 의 캐럿 바이트 위치 → 그 TextBox 가 그린 글자 (DisplayList 의 DrawText) 의 앞부분 너비 (ITextMeasure)
//   클립보드          DocumentHost::read/write_clipboard — 화면이 주지 않았으면 이 뷰의 setClipboard (창의 것) 로 잇는다 (Ctrl+C · X · V)
//   휠               scroll(포인터 자리, dx, dy) — 오프셋은 Core 가 클램프 · 보관한다. 1.0.0 의 render 는 오프셋을 그리기에
//                    반영하지 않는다 (GUI-UP-15) — 스크롤이 필요한 화면은 아직 C++ (MIGRATION_GUIDE)
// 호스트 트리에 문서를 마운트 (DocumentSession::mount — C++ 화면과 한 트리) 는 쓰지 않는다: 혼합 트리의 배치 · 그리기를 누가 하나가
// 업스트림에서 계획 (P14-03 · 04) 이라 문서는 자기 트리로 돈다 (ADR-0255).

#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <graphics-ui/core/document.hpp>

#include "foundation/types/Error.hpp"
#include "platform/common/PlatformEvent.hpp"
#include "uihost/UiHost.hpp"

namespace sbx::uihost {

class DocumentView {
public:
    // 휠 한 칸의 스크롤 (UI 단위 — 글자 줄 셋쯤)
    static constexpr double kWheelStep = 48.0;

    // setup = DocumentSession 의 필드 · 명령 등록 (화면이 준다). 문서 검증 실패 · 등록 불일치는 오류.
    // text = IME 자리 (캐럿 앞 글자 너비) 를 재는 글꼴 — nullptr 이면 ApproxTextMeasure. 뷰보다 오래 살아야 한다
    [[nodiscard]] static Expected<std::unique_ptr<DocumentView>> create(gui::Document document,
                                                                        gui::DocumentSession::Setup setup,
                                                                        const ITextMeasure* text = nullptr);

    void setScale(f32 scale) noexcept { m_scale = scale > 0.f ? scale : 1.f; }
    [[nodiscard]] f32 scale() const noexcept { return m_scale; }
    // 창의 클립보드 — 화면의 Setup 이 클립보드 콜백을 주지 않았을 때 GXML 글자 칸의 복사 · 잘라내기 · 붙여넣기가 쓴다
    void setClipboard(Clipboard clipboard) { m_clipboard = std::move(clipboard); }
    [[nodiscard]] bool hasClipboard() const noexcept { return static_cast<bool>(m_clipboard.read); }

    void feed(std::span<const platform::PlatformEvent> events);
    // logical = 창의 논리 크기. 실패하면 앞 frame 의 그리기가 남는다 (DocumentSession 계약)
    Expected<const gui::DisplayList*> frame(gui::LayoutSize logical);

    [[nodiscard]] TextInputState textInput() const;
    [[nodiscard]] bool textFocused() const noexcept { return m_focusText.has_value(); }
    [[nodiscard]] const std::optional<std::string>& focusedTextId() const noexcept { return m_focusText; }
    [[nodiscard]] gui::DocumentSession& session() noexcept { return *m_session; }
    [[nodiscard]] const UiFrameStats& stats() const noexcept { return m_stats; }
    // 창 좌표가 루트가 아닌 노드 위인가
    [[nodiscard]] bool hitsUi(f32 x, f32 y) const noexcept;

private:
    DocumentView() = default;
    // Core 의 포커스 → 글자 대상 (TextBox 일 때만)
    void syncFocus();
    [[nodiscard]] std::optional<gui::LayoutRect> boundsOf(std::string_view id) const;

    std::unique_ptr<gui::DocumentSession> m_session;
    const ITextMeasure* m_text = nullptr;
    std::vector<std::string> m_textBoxes; // 문서의 TextBox id
    std::optional<std::string> m_focusText;
    Clipboard m_clipboard;
    platform::Modifiers m_mods;
    gui::LayoutPoint m_pointer{}; // 마지막 포인터 자리 (UI 단위) — 휠의 대상
    f32 m_scale = 1.f;
    bool m_rendered = false;
    UiFrameStats m_stats;
};

} // namespace sbx::uihost
