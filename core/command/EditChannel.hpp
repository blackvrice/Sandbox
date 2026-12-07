#pragma once
// 편집 통로의 값 (APP-B-01, ADR-0247): 월드 세션 (런타임 — NetworkSession) 과 에디터 (editor::IEditorHost) 가 같이 쓰는 모양.
// 런타임은 에디터를 모르고, 에디터는 네트워크를 모른다 — 둘 다 Core 만 안다. Studio 의 편집 통로 (apps/client/studio/EditChannel)
// 가 세션을 IEditorHost 로 잇는다. 에디터 쪽 이름은 editor::CommandOutcome 등 (editor/EditorHost.hpp 의 별칭).
//
// 모양 · 뜻은 Phase 12A ~ 12C 그대로 (docs/10-EDITOR.md, ADR-0028 · 0029 · 0030). 시뮬레이션 상태가 아니다 — 클라이언트 표시 · 요청.

#include <string>
#include <string_view>
#include <vector>

#include "core/components/core/Identity.hpp"
#include "core/content/TagSet.hpp"
#include "core/ecs/Component.hpp"
#include "core/serialization/JsonVisitor.hpp"
#include "foundation/math/Vec2.hpp"

namespace sbx::edit {

// 보낸 편집 명령의 결과 (서버 CommandResult)
struct CommandOutcome {
    u32 sequence = 0;
    bool accepted = false;
    u64 appliedTick = 0;
    std::vector<NetEntityId> created; // CreateEntity 가 만든 개체
    std::string message;              // 거절 사유 (accepted 면 빈 문자열)
};

// EditPreview (10-EDITOR 6.1): 이 개체를 offset 만큼 옮겨 그린다 (클라이언트 전용 — 복제 · 저장되지 않는다)
struct PreviewOffset {
    NetEntityId id = kInvalidNetEntityId;
    Vec2 offset{};
};

// 개체 하나의 컴포넌트 값 (Inspector · Undo — 12B)
struct ComponentState {
    ecs::StableId stableId = 0;
    std::string_view name;  // 카탈로그 이름 (정적 수명)
    ecs::Json value;        // 리플렉션 JSON
    bool replicated = true; // false = 서버가 선택 상세(Inspect)로 준 값 — 선택한 개체만, 한 스냅숏 늦을 수 있다
};

// 지금 역할로 할 수 있는 편집 (10-EDITOR 7장 표의 열 — 12C). 서버가 판단하고, 에디터는 툴 · 단추를 숨긴다
struct EditPermissions {
    bool entities = true;   // 개체 · 컴포넌트 편집 (이동 · 배치 · 지우기 · Inspector)
    bool terrain = true;    // 지형 칠하기
    bool content = true;    // Rule · Behavior · Prefab (월드 오버레이)
    bool simulation = true; // 일시정지 · 한 틱 · 속도
    [[nodiscard]] bool anyEdit() const noexcept { return entities || terrain || content; }
    friend bool operator==(const EditPermissions&, const EditPermissions&) = default;
};

// Hierarchy 한 줄
struct EntityRow {
    NetEntityId id = kInvalidNetEntityId;
    std::string_view prefab;        // core.prefab (없으면 빈 문자열) — 다음 update 까지 유효
    SaveId saveId = kInvalidSaveId; // persist.persistence (v0.12 ST-06-6 — 복제), 모르면 무효
    content::TagSet tags;           // core.tags (검색 tag:)
};

} // namespace sbx::edit
