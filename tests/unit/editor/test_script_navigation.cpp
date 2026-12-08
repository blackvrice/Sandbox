// 스크립트 편집기의 색인 (v0.9 ST-06-8 조각 2 — ScriptAssist · LanguageService 스니펫, ADR-0136): 작업 공간이 고친 글
// (drafts) 을 쓴다, 스니펫 (문장 처음 · 들여쓰기). 정의로 · 참조 · 이름 바꾸기 · 빠른 수정의 화면 쪽은 GraphicsUI 코드 편집기
// (test_gui_code_editor) — 예전 ImGui 콘텐츠 창 · 위젯 시험은 지웠다 (UI-R10-01, ADR-0287)
#include "FakeEditorHost.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>

#include "core/content/ContentLoader.hpp"
#include "editor/services/ScriptAssist.hpp"

using namespace sbx;
using namespace sbx::editor;
using namespace sbx::test;
namespace fs = std::filesystem;

namespace {

constexpr std::string_view kMana = R"(import { defineComponent, field } from "sandbox"
export const Mana = defineComponent({ id: "t.mana", fields: { current: field.f32(1) } })
export function refill(current: number): number {
  return current + 1
}
)";

constexpr std::string_view kRegen = R"(import { defineSystem } from "sandbox"
import { Mana, refill } from "./mana"
export default defineSystem({
  id: "t.regen",
  onTick(ctx) {
    for (const e of ctx.query(Mana)) {
      const m = ctx.read(e, Mana)
      if (m !== null) {
        m.current = refill(m.current)
        ctx.write(e, Mana, m)
      }
    }
  },
})
)";

content::ContentDatabase loadPack(const ecs::ComponentCatalog& cat) {
    const fs::path root = fs::temp_directory_path() / "sbx-tests" / "script-navigation";
    std::error_code ec;
    fs::remove_all(root, ec);
    const auto put = [&](const std::string& rel, std::string_view text) {
        fs::create_directories((root / rel).parent_path());
        std::ofstream(root / rel, std::ios::binary) << text;
    };
    put("t/pack.json", R"({"id": "t", "version": "1"})");
    put("t/scripts/mana.ts", kMana);
    put("t/scripts/regen.ts", kRegen);
    content::ContentLoadResult r = content::ContentLoader::load(root, std::vector<std::string>{"t"}, cat);
    REQUIRE(r.ok());
    return std::move(r.db);
}

} // namespace

TEST_SUITE("editor") {
    TEST_CASE("script navigation (v0.9 ST-06-8): 작업 공간은 고친 글 (drafts) 을 쓴다") {
        FakeHost host;
        const content::ContentDatabase db = loadPack(host.cat);
        // 작업 공간은 drafts 를 쓴다 — mana 의 refill 을 다른 이름으로 고쳐 두면 regen 의 진단이 그것을 본다
        ScriptDrafts drafts{{"t.mana", std::string(kMana).replace(std::string(kMana).find("refill"), 6, "other")}};
        const auto ws = scriptWorkspace(db, "t.regen", kRegen, &drafts);
        REQUIRE(ws);
        CHECK_FALSE(analyzeScript(*ws).empty());
        const auto clean = scriptWorkspace(db, "t.regen", kRegen);
        REQUIRE(clean);
        CHECK(analyzeScript(*clean).empty());
    }

    TEST_CASE("script navigation (v0.9 ST-06-8): 스니펫 — 문장 처음에서만 · 넣으면 줄의 들여쓰기") {
        const std::string head = "import { defineSystem } from \"sandbox\"\nexport function f(): void {\n  for";
        const std::string text = head + "\n}\n";
        const std::vector<script::SourceFile> files{{"scripts/a.ts", text}};
        const usize cursor = head.size();
        const auto items = script::complete(script::LanguageQuery{files, 0, cursor, {}});
        const auto it = std::find_if(items.begin(), items.end(), [](const script::CompletionItem& c) {
            return c.kind == script::CompletionKind::Snippet && c.label == "forquery";
        });
        REQUIRE(it != items.end());
        CHECK_FALSE(it->insertText.empty());
        // 식 안 (문장 처음이 아님) 에는 없다
        const std::string expr = "export function f(): number {\n  return 1 + sys\n}\n";
        const std::vector<script::SourceFile> files2{{"scripts/a.ts", expr}};
        const auto items2 = script::complete(script::LanguageQuery{files2, 0, expr.find("sys") + 3, {}});
        CHECK(std::none_of(items2.begin(), items2.end(),
                           [](const script::CompletionItem& c) { return c.kind == script::CompletionKind::Snippet; }));

        // 넣기 — 둘째 줄부터 "  " 들여쓰기
        ScriptWorkspace ws;
        ws.files = files;
        ScriptAssist a;
        a.openCompletion(ws, cursor);
        REQUIRE(a.completionOpen());
        while (a.completionItems()[a.selected()].label != "forquery") {
            a.moveSelection(1);
        }
        const auto r = a.acceptCompletion(text, cursor);
        REQUIRE(r.has_value());
        CHECK(r->text.starts_with("for (const e of ctx.query(Thing)) {\n    const c = ctx.read(e, Thing)\n"));
        CHECK(r->text.ends_with("\n  }"));
    }
}
