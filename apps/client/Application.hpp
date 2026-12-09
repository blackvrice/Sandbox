#pragma once
// 옮긴 자리: apps/client/studio/StudioApplication.hpp (GenesyraStudioApp — APP-B-02 조각 8, ADR-0260). 게임 프레임은 GameApp (게임 층 —
// ADR-0259), Studio 는 그 위의 StudioApplication. 클라이언트 main · 시험은 예전 이름 (Application) 그대로 — 이 헤더가 이름만 넘긴다.

#include "apps/client/studio/StudioApplication.hpp"

namespace sbx::client {

using Application = StudioApplication;

} // namespace sbx::client
