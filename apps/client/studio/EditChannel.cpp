#include "apps/client/studio/EditChannel.hpp"

#include <utility>

#include "apps/client/NetworkSession.hpp"

namespace sbx::client {

namespace {

class NetworkEditChannel final : public editor::IEditorHost {
public:
    explicit NetworkEditChannel(NetworkSession& session) : m_s(session) {}

    u32 submit(cmd::CommandPayload payload) override { return m_s.submit(std::move(payload)); }
    [[nodiscard]] std::vector<editor::CommandOutcome> takeOutcomes() override { return m_s.takeOutcomes(); }
    [[nodiscard]] const content::ContentDatabase* content() const override { return m_s.content(); }
    [[nodiscard]] u64 contentRevision() const override { return m_s.contentRevision(); }
    [[nodiscard]] const world::WorldGrid* grid() const override { return m_s.grid(); }
    [[nodiscard]] std::optional<NetEntityId> pickAt(Vec2 world) const override { return m_s.pickAt(world); }
    [[nodiscard]] std::vector<NetEntityId> pickBox(render::WorldRect area) const override { return m_s.pickBox(area); }
    [[nodiscard]] std::span<const NetEntityId> selection() const override { return m_s.selection(); }
    void setSelection(std::vector<NetEntityId> ids) override { m_s.setSelection(std::move(ids)); }
    void setPreview(std::span<const editor::PreviewOffset> offsets) override { m_s.setPreview(offsets); }
    [[nodiscard]] u64 snapshotsApplied() const override { return m_s.snapshotsApplied(); }
    [[nodiscard]] u64 serverTick() const override { return m_s.serverTick(); }
    [[nodiscard]] f64 renderTick() const override { return m_s.renderTick(); }
    [[nodiscard]] const ecs::ComponentCatalog* catalog() const override { return m_s.catalog(); }
    [[nodiscard]] std::vector<editor::ComponentState> components(NetEntityId id) const override {
        return m_s.components(id);
    }
    void listEntities(std::vector<editor::EntityRow>& out) const override { m_s.listEntities(out); }
    [[nodiscard]] std::optional<std::filesystem::path> savedWorldFolder(std::string_view name) const override {
        return m_s.savedWorldFolder(name);
    }
    [[nodiscard]] std::optional<Vec2> positionOf(NetEntityId id) const override { return m_s.positionOf(id); }
    [[nodiscard]] editor::EditPermissions permissions() const override { return m_s.permissions(); }
    [[nodiscard]] u32 worldGeneration() const override { return m_s.worldGeneration(); }

private:
    NetworkSession& m_s;
};

} // namespace

std::unique_ptr<editor::IEditorHost> attachEditChannel(IWorldSession& session) {
    // 편집 통로가 있는 세션은 NetworkSession 하나 (로컬 · 원격 모두). 다른 세션 (시험의 가짜) 은 편집하지 않는다
    if (auto* ns = dynamic_cast<NetworkSession*>(&session)) {
        return std::make_unique<NetworkEditChannel>(*ns);
    }
    return nullptr;
}

} // namespace sbx::client
