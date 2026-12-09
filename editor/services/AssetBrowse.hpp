#pragma once
// 에셋 창의 보기 규칙 (v0.10 ST-06-3 · UI-R3-04, ADR-0146 · ADR-0283) — ImGui "에셋" 창 (editor/ui/AssetBrowserPanel) 과 GraphicsUI 에셋
// 패널 (editor/gui/AssetBrowserPanel) 이 같은 함수로 거르고 센다. 파일을 쓰는 일은 core/asset (AssetDatabase · AssetRefs).

#include <string_view>
#include <vector>

#include "core/asset/AssetRefs.hpp"

namespace sbx::editor::services {

// 걸러 보기 — 경로 · id 에 filter 가 들어 있는 것 (대소문자 무시 — ASCII), 경로 순
[[nodiscard]] std::vector<const asset::AssetEntry*> filterAssets(const asset::AssetScan& scan, std::string_view filter);
// 그 경로를 부르는 참조 수
[[nodiscard]] usize countReferences(const std::vector<asset::AssetRef>& refs, std::string_view path);

} // namespace sbx::editor::services
