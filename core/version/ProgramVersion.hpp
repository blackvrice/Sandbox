#pragma once
// 기계가 읽는 프로그램 판 (APP-F-02, ADR-0265) — 모든 실행 파일의 `--version-json` 한 줄. 사람이 읽는 `--version` 은 그대로 둔다.
// 판 (SemVer · 커밋 · 툴체인) 과 이 빌드가 읽고 쓰는 형식의 판 (시뮬레이션 · 바이트코드 · 패키지 · 매니페스트 · 세이브 · 리플레이 ·
// Host API · 잠금 + 프로그램이 더 아는 것 — 네트워크 프로토콜) 을 싣는다. 판이 섞인 설치의 검사 (apps::checkCompatibility) 와
// 배포 묶음의 components/<종류>.json (make_release) 이 읽는다.
//
//   {"schema":1,"program":"GenesyraServer","version":"0.7.0","commit":"…","system":"Windows","compiler":"MSVC …","toolchain":"…",
//    "formats":{"sim":4,"bytecode":16,"package":{"min":1,"max":3},…,"protocol":22}}

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "foundation/types/Types.hpp"

namespace sbx::version {

inline constexpr u32 kProgramVersionSchema = 1;

// 형식 하나의 판 — 읽는 범위 [min, max] (하나뿐이면 같다 — JSON 은 수 하나)
struct FormatVersion {
    std::string_view key;
    u32 min = 0;
    u32 max = 0;
};

// Core (+ Script) 가 아는 형식: sim · bytecode · hostApi · package · manifest · world · worldSchema · replay · lock
[[nodiscard]] std::vector<FormatVersion> coreFormatVersions();

// --version-json 의 한 줄 (끝의 줄바꿈 없음). extra = 그 프로그램이 더 아는 형식 (같은 키면 extra 가 이긴다)
[[nodiscard]] std::string programVersionJson(std::string_view program, std::span<const FormatVersion> extra = {});

} // namespace sbx::version
