#pragma once
// 새 Prefab id 의 규칙 (Object → Prefab — ADR-0167, GraphicsUI 인스펙터와 같이 쓰려고 서비스로 — ADR-0201).
// 원천 (콘텐츠 DB · 패널의 보기) 은 부르는 쪽이 묻는 함수로 준다 — 이 파일은 DB 를 모른다.

#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace sbx::editor {

// 새 Prefab id 로 쓸 수 있나 — "<읽은 팩 id>.<마디>" (소문자 · 숫자 · '_' · '.'), 이미 있는 id 는 아니다. 없으면 nullopt, 있으면 이유
[[nodiscard]] std::optional<std::string> checkNewPrefabId(std::string_view id,
                                                          const std::function<bool(std::string_view)>& packLoaded,
                                                          const std::function<bool(std::string_view)>& prefabExists);

} // namespace sbx::editor
