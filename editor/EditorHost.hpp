#pragma once
// 에디터 ↔ 클라이언트 경계 (Phase 12A, docs/10-EDITOR.md 1 · 2장, ADR-0028).
//
//   ICommandSink  편집 결과를 명령(SimCommand payload)으로 내보내는 곳 (E1 · E2 — 에디터는 Network 를 모른다).
//                 SandboxClient 의 NetworkSession 이 ClientSession 으로 서버에 보낸다 (싱글플레이도 같은 길).
//   IEditorHost   에디터가 보는 월드: 복제 월드의 콘텐츠 · 지형, 그린 개체 고르기, 선택(클라이언트 로컬 — E3),
//                 EditPreview(서버가 확정할 때까지 옮겨 그리기), 보낸 명령의 결과.
//                 12B: 컴포넌트 값(Inspector · Undo 의 이전 값 — 복제 값 + 선택한 개체의 서버 전용 값), 개체
//                 목록(Hierarchy), 그린 위치(카메라 맞추기).
//                 12C: 지금 역할로 할 수 있는 것 (EditPermissions — 툴 · 패널을 숨긴다. 판단은 서버), content() 는
//                 서버의 월드 오버레이까지 적용한 콘텐츠 (overlay() 가 그 오버레이).
//                 12D: 서버 월드가 바뀐 횟수 (worldGeneration — 불러오기 · 리플레이 재생. 바뀌면 에디터가 되돌리기
//                 기록을 비운다: 옛 월드의 netId 다).
//
// 에디터는 월드를 직접 바꾸지 않는다. 한 스레드(Main)에서 쓴다.

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/command/SimCommand.hpp"
#include "core/components/core/Identity.hpp"
#include "core/content/TagSet.hpp"
#include "core/ecs/Component.hpp"
#include "core/serialization/JsonVisitor.hpp"
#include "render/renderer/Camera2D.hpp"

namespace sbx::content {
class ContentDatabase;
}
namespace sbx::ecs {
class ComponentCatalog;
}
namespace sbx::world {
class WorldGrid;
}

namespace sbx::editor {

class ICommandSink {
public:
    virtual ~ICommandSink() = default;
    // 보낸 명령의 sequence. 0 = 보내지 못했다 (접속 전 · 다시 접속 중)
    virtual u32 submit(cmd::CommandPayload payload) = 0;
};

// submit 으로 보낸 명령의 결과 (서버 CommandResult)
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

class IEditorHost : public ICommandSink {
public:
    // submit 으로 보낸 명령의 결과 (도착 순서). 가져가면 비운다
    [[nodiscard]] virtual std::vector<CommandOutcome> takeOutcomes() = 0;
    // 접속 전이면 null
    [[nodiscard]] virtual const content::ContentDatabase* content() const = 0;
    // content() 의 판 번호 — 오버레이 · 세션이 바뀌어 content() 가 다른 것이 될 때마다 오른다 (UI-R9-03, ADR-0200). 0 = 모름 (쓰는
    // 쪽이 매번 다시 만든다). 같은 판이면 content() 와 그 안의 값이 같다 — 포인터 · worldGeneration 과 함께 본다
    [[nodiscard]] virtual u64 contentRevision() const { return 0; }
    [[nodiscard]] virtual const world::WorldGrid* grid() const = 0;
    // 그린 개체 고르기 (그린 위치 · 크기 — preview 포함). pickBox 는 netId 오름차순
    [[nodiscard]] virtual std::optional<NetEntityId> pickAt(Vec2 world) const = 0;
    [[nodiscard]] virtual std::vector<NetEntityId> pickBox(render::WorldRect area) const = 0;
    // 선택 (netId 오름차순)
    [[nodiscard]] virtual std::span<const NetEntityId> selection() const = 0;
    virtual void setSelection(std::vector<NetEntityId> ids) = 0;
    // 이번 프레임부터 그릴 때 더할 위치 (빈 목록 = 없음). 에디터가 프레임마다 부른다
    virtual void setPreview(std::span<const PreviewOffset> offsets) = 0;
    // 적용한 스냅숏 수 · 마지막 스냅숏의 서버 틱 · 그린 틱 — preview 를 언제 걷을지 (ADR-0028 결정 4)
    [[nodiscard]] virtual u64 snapshotsApplied() const = 0;
    [[nodiscard]] virtual u64 serverTick() const = 0;
    [[nodiscard]] virtual f64 renderTick() const = 0;

    // ---- 12B ----
    [[nodiscard]] virtual const ecs::ComponentCatalog* catalog() const = 0;
    // EditorVisible 컴포넌트 (stableId 오름차순). 모르는 개체면 빈 목록
    [[nodiscard]] virtual std::vector<ComponentState> components(NetEntityId id) const = 0;
    // 복제 월드의 개체 (관심 영역 안), netId 오름차순
    virtual void listEntities(std::vector<EntityRow>& out) const = 0;
    // 로컬 서버의 세이브 폴더 (그 이름의 월드 — editor.json 자리, v0.12 ST-06-6). 원격 · 세이브 폴더 없음이면 없다
    [[nodiscard]] virtual std::optional<std::filesystem::path> savedWorldFolder(std::string_view /*name*/) const {
        return std::nullopt;
    }
    // 그린 위치 (없으면 nullopt)
    [[nodiscard]] virtual std::optional<Vec2> positionOf(NetEntityId id) const = 0;

    // ---- 12C ----
    [[nodiscard]] virtual EditPermissions permissions() const = 0;

    // ---- 12D ----
    // 서버 월드가 바뀐 횟수 (불러오기 · 리플레이 재생 — WorldChanged.generation)
    [[nodiscard]] virtual u32 worldGeneration() const { return 0; }
};

} // namespace sbx::editor
