#pragma once
// Studio 의 편집 통로 (APP-B-01, ADR-0247): 게임 세션 (NetworkSession — 런타임) 을 에디터의 editor::IEditorHost 로 잇는다.
// 세션은 에디터를 모른다 — 편집 명령 · 결과 · EditPreview · 컴포넌트 값 · 개체 목록 · 권한을 Core 의 값 (core/command/EditChannel)
// 으로 내놓고, 이 통로가 그대로 넘긴다 (상태 없음 — 편집 상태는 세션의 복제 월드 쪽에 있다).

#include <memory>

#include "editor/EditorHost.hpp"

namespace sbx::client {

class IWorldSession;

// 세션이 편집 통로를 가지면 (NetworkSession) 그것을 감싼 IEditorHost, 아니면 null (가짜 세션 — Application 은 선택만 한다).
// 세션보다 짧게 산다
[[nodiscard]] std::unique_ptr<editor::IEditorHost> attachEditChannel(IWorldSession& session);

} // namespace sbx::client
