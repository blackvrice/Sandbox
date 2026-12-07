#pragma once
// GraphicsUI 콘텐츠 패널의 보기 · 일 (ADR-0182) — ImGui "콘텐츠" 창 (drawContentPanel) 과 같은 원천 · 같은 함수:
//   보기  패널이 고른 종류의 항목 (contentItems → groupByPack), 고른 항목의 지금 값 (currentContentText) · 오버레이 여부 · 요약 줄,
//         역할 (permissions().content), Prefab 폼의 카탈로그 · 더할 수 있는 컴포넌트, Editor 의 콘텐츠 거절
//   일    ContentCheck = checkContentEdit, ContentApply = 검사 → Editor::editContent, ContentRevert = editContent(null),
//         ContentNew = 이미 있으면 그 값, 아니면 contentTemplate — 결과는 패널의 setResult · openItem 으로

#include "editor/Editor.hpp"
#include "editor/gui/ContentPanel.hpp"

namespace sbx::client {

[[nodiscard]] editor::gui::ContentView makeGuiContentView(const editor::gui::ContentPanel& panel, const editor::Editor& editor,
                                                          editor::IEditorHost& host);

// 보기가 기대는 것 전부 (UI-R9-03, ADR-0200) — 같으면 makeGuiContentView 가 같은 보기를 만든다 (frame 마다 항목 전부를 다시 만들지
// 않게). host 의 contentRevision 이 0 (모름) 이면 known = false — 쓰는 쪽이 매번 만든다
struct GuiContentKey {
    bool known = false;
    const void* db = nullptr;
    u64 revision = 0;
    u32 generation = 0;
    content::ContentKind kind = content::ContentKind::Rule;
    std::string selected;
    bool editable = false;
    const void* catalog = nullptr;
    std::string message;
    bool operator==(const GuiContentKey&) const = default;
};
[[nodiscard]] GuiContentKey guiContentKey(const editor::gui::ContentPanel& panel, const editor::Editor& editor,
                                          const editor::IEditorHost& host);

// 요약 줄 (ImGui 창의 요약과 같은 내용 — 트리 노드 대신 줄)
[[nodiscard]] std::vector<std::string> contentSummaryLines(const content::ContentDatabase& db, content::ContentKind kind,
                                                           std::string_view id);

// 콘텐츠 의도 하나를 처리한다 (ContentCheck · ContentApply · ContentRevert · ContentNew)
void runGuiContentIntent(const editor::gui::WorkspaceIntent& intent, editor::gui::ContentPanel& panel, editor::Editor& editor,
                         editor::IEditorHost& host);

// 실시간 진단 (ADR-0204) — 패널이 물으면 (입력이 300 ms 멈춤 · 처음) ImGui 편집기와 같은 scriptWorkspace · analyzeScript 로 답한다.
// 완성 (ADR-0205) 도 — '.' · Ctrl+Space 로 물으면 같은 scriptWorkspace 로 openScriptCompletion. hover · 서명 (ADR-0206) 도 — 물은
// 자리의 script::hover 를 setScriptHover (작업 공간이 없어도 nullopt 로 답한다). now = 앱의 벽시계 (초)
void runGuiScriptAnalysis(editor::gui::ContentPanel& panel, const editor::IEditorHost& host, f64 now);

} // namespace sbx::client
