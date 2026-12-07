#pragma once
// Game UI Designer 의 모델 (v0.10 ST-06-4 조각 1 — docs/25-STUDIO-ARCHITECTURE.md 8장, ADR-0145). ImGui 를 모른다 —
// 패널 (editor/ui) 이 이것을 부른다.
//
// 편집하는 것은 팩의 UI 문서 JSON (presentation/ui/<이름>.json — ADR-0079) 그 자체다 (런타임과 디자이너 사이에 다른
// 형식이 없다). 문서는 DocumentService 로 열고, 편집 하나 = 문서 전체를 다시 쓴 글 (setText — 되돌리기 한 칸). 다시 쓴
// 글은 키 차례를 지킨 JSON (들여쓰기 2 · 끝 줄바꿈) — 손으로 맞춘 한 줄 배치는 처음 편집 때 풀린다. 편집하지 않고
// 저장하면 바이트 그대로.
//
//   노드 경로   root = {} · root 의 children[i] = {i} · 그 아래 = {i, j} … (문서 차례)
//   목록        nodes() — 앞 순서 (부모 먼저), 깊이 · 종류 · id · 표시 이름
//   편집        setProperty · removeProperty (노드의 키 하나) · addChild (요소 라이브러리의 기본값, 겹치지 않는 id) ·
//   remove ·
//               move (형제 사이) · setPlacement (앵커 · 오프셋 — 미리보기의 끌기가 값으로)
//   이벤트      setEvent (button 의 on.click · 입력 컨트롤의 on.change — 모양을 맞춰 쓴다, UI-R6-04)
//   바인딩      setBinding · removeBinding (값 칸 — 고정 수 · var · session · component, 식은 checkBinding 으로 본다)
//   스타일      문서 옆 styles.json 을 같은 DocumentService 로 연다 (되돌리기 같은 줄) — addStyle · setStyleField ·
//               removeStyleField (칸 하나씩, 값은 parseUiStyles 로 본다). 미리보기는 그 문서의 지금 글 (UI-R6-04)
//   미리보기    layout (해상도 · 배율 — ui/ 배치 엔진 그대로, 글자 재기는 고정 폭) → 노드 경로마다 사각형
//   저장        문서 검사 (parseUiDocument — 오류가 있으면 쓰지 않는다) → DocumentService::save (바깥 변경 거절 ·
//   원자적 쓰기). 스타일 문서를 고쳤으면 그것도 (parseUiStyles 오류면 둘 다 쓰지 않는다)

#include <array>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "editor/services/DocumentService.hpp"
#include "foundation/types/Error.hpp"
#include "ui/layout/UiLayout.hpp"
#include "ui/model/UiDocument.hpp"
#include "ui/render/UiDraw.hpp"

namespace sbx::editor::services {

using UiNodePath = std::vector<u32>;

struct UiDesignNode {
    UiNodePath path;
    std::string kind; // "panel" · "text" …
    std::string id;   // 없으면 빈 글자
    u32 depth = 0;
    std::string label; // 목록 표시 — "button #ring '울리기'"
};

struct UiDesignRect {
    UiNodePath path;
    sbx::ui::UiRect rect;
    u32 depth = 0;
};

// 요소 라이브러리 (25 8장) — addChild 의 kind
inline constexpr std::array<std::string_view, 13> kUiLibrary{"panel",     "text",     "image",    "button", "progress",
                                                             "list",      "scroll",   "checkbox", "toggle", "slider",
                                                             "textinput", "dropdown", "tabs"};

// 자식을 가질 수 있는 요소 (panel · scroll · list (항목 틀 하나) · tabs)
[[nodiscard]] bool uiKindHasChildren(std::string_view kind) noexcept;

// ---- UI 와 무관한 디자이너 도우미 (ImGui 창 · GraphicsUI 패널이 같이 쓴다 — UI-R6-03, ADR-0196) ----

// 프로젝트의 UI 문서 — content/<팩>/presentation/ui/*.json 중 styles.json 이 아닌 것 (팩 · 이름 순)
[[nodiscard]] std::vector<std::filesystem::path> uiDocumentFiles(const std::filesystem::path& projectDir);

// 미리보기 해상도
struct UiPreviewSize {
    const char* name;
    i32 width;
    i32 height;
};
// 화면 비율 (UI-R6-04): 16:9 둘 · 4:3 둘 · 세로 폰 · 21:9 — 앞 넷의 차례는 그대로 (ImGui 창의 고른 번호)
inline constexpr std::array<UiPreviewSize, 6> kUiPreviewSizes{{{"1280 × 720", 1280, 720},
                                                               {"1920 × 1080", 1920, 1080},
                                                               {"800 × 600", 800, 600},
                                                               {"390 × 844 (세로)", 390, 844},
                                                               {"1024 × 768 (4:3)", 1024, 768},
                                                               {"2560 × 1080 (21:9)", 2560, 1080}}};

// 화면 (canvasW × canvasH) 에 해상도를 맞춘 비율과 왼쪽 위 (가운데 맞춤 — 비율 < 1 이면 줄인다)
struct UiPreviewFit {
    f32 zoom = 1;
    f32 x = 0;
    f32 y = 0;
};
[[nodiscard]] UiPreviewFit fitPreview(f32 canvasW, f32 canvasH, i32 width, i32 height);

// 미리보기 점 (해상도 좌표) 아래의 가장 깊은 노드 — 같으면 나중 (위에 그려진) 것. 없으면 nullopt
[[nodiscard]] std::optional<UiNodePath> pickNode(const std::vector<UiDesignRect>& rects, f32 x, f32 y);

// 끌기 (해상도 좌표 dx · dy, 배율) → 새 오프셋 — 네 칸을 같이 옮긴다 (크기 그대로). 반올림
[[nodiscard]] std::array<f32, 4> dragOffset(const std::array<f32, 4>& offset, f32 dx, f32 dy, f32 scale);

// ---- 이벤트 · 바인딩 편집 (UI-R6-04 — 모양은 ui/model 의 검사와 같다) ----

// 노드의 이벤트 하나 — button 의 on.click (signal · action · ui · game), 입력 컨트롤의 on.change (signal 만 — 값은 컨트롤이)
struct UiEventSpec {
    enum class Kind : u8 { None, Signal, Action, Ui, Game };
    Kind kind = Kind::None;
    std::string target;       // signal · action id, ui 의 "<문서>.<노드>" (theme 이면 "<팩>.<테마>" · "none")
    std::string op;           // ui: show · hide · toggle · theme, game: start · restart · abort
    std::optional<i32> value; // signal 의 값 (click 만)
    bool operator==(const UiEventSpec&) const = default;
};
inline constexpr std::array<std::string_view, 5> kUiEventKinds{"없음", "signal", "action", "ui", "game"};
inline constexpr std::array<std::string_view, 4> kUiEventOps{"show", "hide", "toggle", "theme"};
inline constexpr std::array<std::string_view, 3> kUiGameOps{"start", "restart", "abort"};
// 요소의 이벤트 이름 — button = "click", 입력 컨트롤 = "change", 그 밖 = 빈 글자 (이벤트 없음)
[[nodiscard]] std::string_view uiEventName(std::string_view kind) noexcept;
// 노드 JSON 의 이벤트 (없거나 모양이 틀리면 None)
[[nodiscard]] UiEventSpec uiEventOf(const nlohmann::ordered_json& node);

// 값 칸 — 고정 수 또는 {"bind": "<식>"} 를 받는 키 (args 는 "args/<i>" — 끝 다음 칸은 더하기)
struct UiBindingSlot {
    std::string key;
    bool required = false; // 지울 수 없다 (progress value · list items · 입력 컨트롤 value)
    bool bindOnly = false; // 고정 수를 받지 않는다 (list items · 입력 컨트롤 value)
    bool varOnly = false;  // var: 만 (입력 컨트롤 value — 컨트롤이 쓴다)
    bool present = false;  // 문서에 있다
    std::string current;   // 지금 값 (JSON 한 줄 — 없으면 빈 글자)
};
[[nodiscard]] std::vector<UiBindingSlot> uiBindingSlots(const nlohmann::ordered_json& node);

enum class UiBindSource : u8 { Fixed, Var, Session, Component };
inline constexpr std::array<std::string_view, 4> kUiBindSources{"고정", "var", "session", "component"};
struct UiBindingSpec {
    UiBindSource source = UiBindSource::Fixed;
    std::string text; // 고정 = 수 (disabled 는 true · false 도), 그 밖 = 접두 ("var:" …) 뒤의 식
    bool operator==(const UiBindingSpec&) const = default;
};
// 노드 JSON 의 값 칸 (없으면 고정 · 빈 글자)
[[nodiscard]] UiBindingSpec uiBindingOf(const nlohmann::ordered_json& node, std::string_view slot);

// 스타일 칸 (styles.json — color [r,g,b,a] · border {color, width} · fontSize · padding)
inline constexpr std::array<std::string_view, 4> kUiStyleFields{"color", "border", "fontSize", "padding"};

class UiDesignService {
public:
    explicit UiDesignService(DocumentService& documents);
    UiDesignService(const UiDesignService&) = delete;
    UiDesignService& operator=(const UiDesignService&) = delete;

    // UI 문서를 연다 (이미 열린 문서면 그것 — DocumentService 가 같은 경로를 한 번만 연다). 앞에 연 것은 놓는다 (닫지
    // 않는다)
    Expected<void> open(const std::filesystem::path& file);
    void release() noexcept {
        m_doc.reset();
        m_stylesDoc.reset();
    }
    [[nodiscard]] bool isOpen() const noexcept { return m_doc.has_value(); }
    [[nodiscard]] std::optional<DocId> document() const noexcept { return m_doc; }

    // 지금 글 (DocumentService 의 것 — 되돌리기 · 다른 편집기의 편집도 본다) 의 결과
    [[nodiscard]] const std::vector<UiDesignNode>& nodes();
    [[nodiscard]] const std::vector<sbx::ui::UiIssue>& issues(); // 문서 검사 (U1 ~ U8 — 콘텐츠 표 없이)
    [[nodiscard]] const std::string& parseError();               // JSON 이 깨졌으면 이유 (아니면 빈 글자)
    [[nodiscard]] std::optional<nlohmann::ordered_json> node(const UiNodePath& path);

    Expected<void> setProperty(const UiNodePath& path, std::string_view key, nlohmann::ordered_json value);
    Expected<void> removeProperty(const UiNodePath& path, std::string_view key);
    // 노드 JSON 을 통째로 (속성 창의 JSON 칸) — kind 가 있어야 한다, children · item 을 적지 않으면 지금 것을 지킨다
    Expected<void> setNode(const UiNodePath& path, nlohmann::ordered_json node);
    // parent 의 children 끝에 kind 의 기본 노드 — 돌려준 경로가 새 노드
    Expected<UiNodePath> addChild(const UiNodePath& parent, std::string_view kind);
    Expected<void> remove(const UiNodePath& path);
    // 형제 사이에서 delta 만큼 (끝을 넘으면 끝) — 돌려준 경로가 옮긴 자리
    Expected<UiNodePath> move(const UiNodePath& path, i32 delta);
    Expected<void> setPlacement(const UiNodePath& path, std::array<f32, 2> anchorMin, std::array<f32, 2> anchorMax,
                                std::array<f32, 4> offset);
    // 이벤트 (UI-R6-04) — None 이면 on 을 뺀다. 이벤트가 없는 요소 · 모양이 틀린 것 (빈 대상 · 모르는 op · change 의 signal 아닌
    // 것) 은 거절 (InvalidArgument — 문서를 바꾸지 않는다)
    Expected<void> setEvent(const UiNodePath& path, const UiEventSpec& event);
    // 값 칸 (uiBindingSlots 의 key) — 고정 수가 아니면 식을 checkBinding 으로 보고 틀리면 거절. "args/<끝>" 은 더하기
    Expected<void> setBinding(const UiNodePath& path, std::string_view slot, const UiBindingSpec& binding);
    // 선택 칸만 (required 는 거절). "args/<i>" 는 배열에서 빼고 (뒤가 당겨진다) 비면 args 를 뺀다
    Expected<void> removeBinding(const UiNodePath& path, std::string_view slot);
    // ui 이벤트의 대상 후보 — 이 문서의 "<문서 id>.<노드 id>" (id 있는 노드, 문서 차례) · 테마 후보 (문서 옆 styles.json 의 themes
    // — 열 때 읽는다 — 와 "none")
    [[nodiscard]] std::vector<std::string> targetCandidates();
    [[nodiscard]] std::vector<std::string> themeCandidates();

    // 미리보기 배치 (문서 검사에 U1 · U3 · U7 오류가 있으면 빈 목록). 앞 순서 — list 항목은 항목마다 같은 경로
    [[nodiscard]] std::vector<UiDesignRect> layout(i32 width, i32 height, f32 scale);
    // 미리보기 그리기 (UI-R6-03, ADR-0196) — layout 과 같은 배치 (고정 폭 글자 재기) 를 게임과 같은 그리기 (ui::drawLayout ·
    // 문서 옆 styles.json 의 스타일 — 열 때 읽는다) 로 renderer 에. 바인딩 · 목록 항목은 풀지 않는다 (글자 원문 · 목록 0 개)
    void drawPreview(i32 width, i32 height, f32 scale, sbx::ui::IUiRenderer& renderer);
    // 스타일 표 — 스타일 문서의 지금 글 (되돌리기 · 다른 편집기의 편집도 본다 — 틀린 칸은 빠진다)
    [[nodiscard]] const sbx::ui::UiStyleTable& styles();

    // ---- 스타일 편집 (UI-R6-04) ----
    [[nodiscard]] std::optional<DocId> stylesDocument() const noexcept { return m_stylesDoc; }
    [[nodiscard]] const std::string& packId() const noexcept { return m_pack; } // 문서 id 의 "<팩>"
    [[nodiscard]] const std::vector<std::string>& styleNames(); // styles 의 이름 (파일 차례 — 글이 바뀔 때만 다시)
    [[nodiscard]] std::optional<nlohmann::ordered_json> style(std::string_view name);
    [[nodiscard]] const std::vector<sbx::ui::UiIssue>& styleIssues(); // styles.json 검사 (U1 · U2 · U3)
    // 새 스타일 (빈 객체) — name 은 "<이름>" (팩 접두를 붙인다) 또는 "<팩>.<이름>". styles.json 이 없으면 {"styles": {}} 로 만든다.
    // 돌려준 것 = 전체 이름. 이미 있거나 이름이 틀리면 거절
    Expected<std::string> addStyle(std::string_view name);
    // 칸 하나 (kUiStyleFields) — 값은 styles.json 검사로 본다 (틀리면 거절, 문서 그대로)
    Expected<void> setStyleField(std::string_view name, std::string_view field, nlohmann::ordered_json value);
    Expected<void> removeStyleField(std::string_view name, std::string_view field);

    // 오류가 있으면 쓰지 않는다 (ValidationFailed — 첫 오류를 메시지에)
    Expected<void> save(bool force = false);

private:
    void refresh();
    Expected<nlohmann::ordered_json> current() const;
    Expected<void> commit(const nlohmann::ordered_json& root, std::string label);
    [[nodiscard]] std::string stem() const;
    void refreshStyles();
    Expected<nlohmann::ordered_json> currentStyles() const;
    Expected<void> commitStyles(const nlohmann::ordered_json& root, std::string label);

    DocumentService& m_docs;
    std::optional<DocId> m_doc;
    std::string m_seen; // nodes · issues 를 만든 글
    bool m_fresh = false;
    std::vector<UiDesignNode> m_nodes;
    std::vector<sbx::ui::UiIssue> m_issues;
    std::string m_parseError;
    std::optional<DocId> m_stylesDoc;  // 문서 옆 styles.json (없으면 비움 — addStyle 이 만든다)
    std::string m_pack;
    std::string m_stylesSeen;          // m_styles · m_themes · m_styleIssues 를 만든 글
    bool m_stylesFresh = false;
    sbx::ui::UiStyleTable m_styles;    // 스타일 문서의 지금 글 (없거나 깨졌으면 비움)
    std::vector<std::string> m_themes; // 그 파일의 themes 이름
    std::vector<sbx::ui::UiIssue> m_styleIssues;
    std::vector<std::string> m_styleNames;
};

// 에셋 끌어 놓기 (v0.10 ST-06-3 · UI-R3-10) — ImGui 창 · GraphicsUI 패널이 같이 쓴다. file = 연 문서
// (<프로젝트>/content/<팩 폴더>/presentation/ui/<이름>.json), node = image 노드 (아니면 거절). 팩 materials.json 에
// "<팩 폴더>/<파일 이름>" = {"sprite": "asset:<id>"} (없으면 만든다) 를 두고 노드의 material 을 그 이름으로
Expected<void> dropAssetOnUiImage(UiDesignService& design, const std::filesystem::path& file, const UiNodePath& node,
                                  std::string_view assetId);

} // namespace sbx::editor::services
