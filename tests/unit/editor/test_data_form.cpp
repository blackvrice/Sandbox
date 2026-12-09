// 데이터 폼 (v0.12 ST-06-10, ADR-0163): 스키마 → 폼 왕복 — 카탈로그의 모든 컴포넌트 (빈 값 =
// 모두 기본 · 편집 가능 필드를 바꾸면 검증 통과 · set 필드만으로 원본이 다시 된다), 팩 Prefab 왕복 (생태계 팩의 모든
// Prefab), 범위 자르기 · 정수 반올림 · 종류 거절 · 읽기만 거절 · 기본값으로 · 컴포넌트 더하기 · 빼기 (엔진 관리 거절).
// 트리거 그래프 캔버스 (예전 ImGui editor/ui/TriggerCanvas) 는 지웠다 — 시험도 (UI-R10-01, ADR-0287).
#include <doctest/doctest.h>

#include <string>
#include <vector>

#include "core/components/RegisterCoreComponents.hpp"
#include "core/content/ContentLoader.hpp"
#include "core/content/PrefabDiff.hpp"
#include "editor/services/DataForm.hpp"

using namespace sbx;
using namespace sbx::editor;

namespace {

const ecs::ComponentCatalog& catalog() {
    static const ecs::ComponentCatalog cat = [] {
        ecs::ComponentCatalog c;
        (void)comp::registerCoreComponents(c);
        return c;
    }();
    return cat;
}

} // namespace

TEST_SUITE("editor") {
    TEST_CASE("data form (v0.12 ST-06-10): 스키마 → 폼 왕복 — 카탈로그의 모든 컴포넌트") {
        usize edited = 0;
        for (const ecs::ComponentInfo& info : catalog().all()) {
            CAPTURE(info.name);
            auto empty = componentForm(info, ecs::Json::object());
            REQUIRE(empty.has_value());
            CHECK(empty->fields.size() == info.fields.size());
            for (const FormField& f : empty->fields) {
                CHECK_FALSE(f.set);
            }
            CHECK(partialFromForm(*empty) == ecs::Json::object());
            // 편집 가능 필드마다 값을 바꿔 쓴다 — 검증을 통과하고, 폼 → 원본이 같다
            ecs::Json partial = ecs::Json::object();
            for (const FormField& f : empty->fields) {
                if (!f.editable()) {
                    continue;
                }
                ecs::Json v = f.value;
                if (f.kind == FormFieldKind::Bool) {
                    v = !f.value.get<bool>();
                } else if (f.kind == FormFieldKind::Int || f.kind == FormFieldKind::Number) {
                    const f64 base = f.value.get<f64>();
                    v = f.meta.hasRange ? (f.meta.min + f.meta.max) / 2.0 : base + 1.0;
                }
                if (setFormField(info, partial, f.name, v)) {
                    ++edited;
                }
            }
            auto again = componentForm(info, partial);
            REQUIRE(again.has_value());
            CHECK(partialFromForm(*again) == partial);
            CHECK(info.validateJson(partial, info.name).has_value());
        }
        CHECK(edited > 20);
    }

    TEST_CASE("data form (v0.12 ST-06-10): 팩 Prefab 왕복 · 자르기 · 거절 · 기본값으로 · 컴포넌트 더하기 · 빼기") {
        content::ContentLoadResult r =
            content::ContentLoader::load(SBX_CONTENT_DIR, std::vector<std::string>{"eco"}, catalog());
        REQUIRE_MESSAGE(r.ok(), (r.issues.empty() ? std::string() : r.issues.front().describe()));
        usize prefabs = 0;
        for (const content::Prefab& p : r.db.prefabs()) {
            CAPTURE(p.id);
            std::vector<std::string> warnings;
            const std::vector<FormSection> sections = prefabForm(p.raw, catalog(), &warnings);
            CHECK(warnings.empty());
            for (const FormSection& s : sections) {
                // 정규 값 비교 — 원본 2 와 폼의 2.0 은 같다
                const ecs::Json src = p.raw["components"][s.component];
                const ecs::Json back = partialFromForm(s);
                if (s.stableId == 0) {
                    CHECK(back == src);
                    continue;
                }
                const ecs::ComponentInfo* info = catalog().find(s.stableId);
                REQUIRE(info != nullptr);
                CHECK(content::canonicalComponentJson(*info, back).value() ==
                      content::canonicalComponentJson(*info, src).value());
                for (const auto& [k, v] : src.items()) {
                    CHECK(back.contains(k));
                }
            }
            ++prefabs;
        }
        CHECK(prefabs >= 3);

        const ecs::ComponentInfo* movement = catalog().find(std::string_view("core.movement"));
        REQUIRE(movement != nullptr);
        ecs::Json partial = ecs::Json::object();
        REQUIRE(setFormField(*movement, partial, "maxSpeed", 2.5).has_value());
        CHECK(partial["maxSpeed"] == 2.5);
        CHECK_FALSE(setFormField(*movement, partial, "maxSpeed", "fast").has_value()); // 종류
        CHECK_FALSE(setFormField(*movement, partial, "nope", 1).has_value());          // 없는 필드
        CHECK(partial["maxSpeed"] == 2.5);                                             // 그대로
        // 범위가 있는 필드는 자른다 (폼은 변수에 — 임시 값의 ->fields 를 범위 for 로 돌면 C++20 에서 매달린다)
        const auto movementForm = componentForm(*movement, partial);
        REQUIRE(movementForm.has_value());
        for (const FormField& f : movementForm->fields) {
            if (f.meta.hasRange && f.kind == FormFieldKind::Number) {
                ecs::Json p2 = ecs::Json::object();
                REQUIRE(setFormField(*movement, p2, f.name, f.meta.max + 100.0).has_value());
                CHECK(p2[f.name].get<f64>() == doctest::Approx(f.meta.max));
            }
        }
        CHECK(resetFormField(partial, "maxSpeed"));
        CHECK_FALSE(resetFormField(partial, "maxSpeed"));
        CHECK(partial.empty());

        ecs::Json prefab{{"id", "t.p"}, {"components", ecs::Json::object()}};
        CHECK(addPrefabComponent(prefab, "core.movement", catalog()));
        CHECK_FALSE(addPrefabComponent(prefab, "core.movement", catalog())); // 이미
        CHECK_FALSE(addPrefabComponent(prefab, "core.prefab", catalog()));   // 엔진 관리
        CHECK_FALSE(addPrefabComponent(prefab, "no.such", catalog()));
        CHECK(prefab["components"]["core.movement"] == ecs::Json::object());
        CHECK(removePrefabComponent(prefab, "core.movement"));
        CHECK_FALSE(removePrefabComponent(prefab, "core.movement"));
    }
}
