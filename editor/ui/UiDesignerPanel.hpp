#pragma once
// "UI 디자이너" 창 (v0.10 ST-06-4 조각 2 — docs/25-STUDIO-ARCHITECTURE.md 8장, ADR-0145). 왼쪽 문서 계층 · 요소
// 라이브러리, 가운데 미리보기 (해상도 · 배율 — ui/ 배치 엔진, 누르면 고르기 · 끌면 오프셋), 오른쪽 속성 (자주 쓰는 키 ·
// JSON 그대로), 아래 검사 결과 · 저장. 편집은 모두 UiDesignService (문서 = DocumentService — 되돌리기 한 줄) 로 — 이
// 창은 파일을 쓰지 않는다.

#include <array>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "editor/services/UiDesignService.hpp"

namespace sbx::editor {

// UI 와 무관한 도우미는 Editor Services 로 옮겼다 (UI-R6-03 — GraphicsUI 패널과 같이 쓴다, ADR-0196)
using services::dragOffset;
using services::fitPreview;
using services::kUiPreviewSizes;
using services::pickNode;
using services::uiDocumentFiles;
using services::UiPreviewFit;
using services::UiPreviewSize;

struct UiDesignerPanelState {
    std::filesystem::path file; // 연 문서 (비면 고르기)
    int size = 0;               // kUiPreviewSizes
    f32 scale = 1;
    services::UiNodePath selected;
    // 끌기 — 누른 자리 (해상도 좌표) 와 그때의 오프셋
    bool dragging = false;
    f32 dragX = 0;
    f32 dragY = 0;
    std::array<f32, 4> dragStart{};
    std::string jsonText; // 고른 노드의 JSON (오른쪽 편집 칸)
    std::string jsonFor;  // jsonText 를 만든 경로 · 글 (바뀌면 다시)
    std::string status;   // 마지막 결과 한 줄
};

// 에셋 (id) 을 고른 image 노드에 — 문서의 팩 materials.json 에 "<팩 폴더>/<파일 이름>" = {"sprite": "asset:<id>"}
// (없으면 만든다) 를 두고 노드의 material 을 그 이름으로 (끌어다 놓기 — v0.10 ST-06-3)
Expected<void> dropAssetOnImage(UiDesignerPanelState& state, services::UiDesignService& design, std::string_view id);

// 창을 그린다. files = uiDocumentFiles(프로젝트). 문서를 고르면 design.open, 편집 · 저장은 design 으로
void drawUiDesignerPanel(UiDesignerPanelState& state, services::UiDesignService& design,
                         const std::vector<std::filesystem::path>& files, bool* open = nullptr);

} // namespace sbx::editor
