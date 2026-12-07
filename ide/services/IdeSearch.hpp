#pragma once
// GenesyraIDE 프로젝트 안 검색 · 바꾸기 (IDE-P4-07, ADR-0226) — UI 를 모른다.
//
//   찾기    프로젝트 트리의 글 파일 (이진 · 16 MB 넘는 파일 · 숨김 폴더 빼기 — 탐색기와 같은 트리) 을 줄마다. 글은 열린 문서의 저장 안 한 글이
//           있으면 그것, 아니면 디스크. 대소문자 무시는 ASCII (편집기 찾기 · Studio 여러 파일 찾기와 같다), 낱말 단위 = 앞뒤가 이름 글자가 아니다.
//           한 줄을 넘는 말 (줄바꿈) 은 찾지 않는다. 처음 limit 곳에서 멈춘다 (capped)
//   바꾸기  찾기와 같은 일치를 바꾼 글 (파일 → 새 글). 쓰지는 않는다 — IDE 가 그 문서들을 고친 채 연다 (저장은 사용자가, 되돌리기 가능)

#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "ide/services/IdeProject.hpp"
#include "ide/services/IdeScripts.hpp"

namespace sbx::ide::services {

struct IdeSearchOptions {
    std::string query;
    bool caseSensitive = false;
    bool wholeWord = false;
    usize limit = 2000;
};

struct IdeSearchHit {
    std::string rel;     // 프로젝트 기준 경로
    usize offset = 0;    // 그 파일 글의 바이트
    usize length = 0;    // 일치 바이트
    u32 line = 0;        // 1 부터
    std::string preview; // 그 줄 (앞 빈칸 없이)
};

struct IdeSearchResult {
    std::vector<IdeSearchHit> hits;
    usize files = 0;    // 일치가 있는 파일 수
    usize searched = 0; // 본 파일 수
    bool capped = false;
};

[[nodiscard]] IdeSearchResult searchProject(const IdeProject& project, const IdeSearchOptions& options, const IdeUnsaved& unsaved);

struct IdeReplacePlan {
    std::map<std::string, std::string, std::less<>> texts; // rel → 바꾼 글
    usize count = 0;                                        // 바꾼 곳
};

// 찾기와 같은 일치 (limit 없이 — 바꾸기는 전부) 를 replacement 로
[[nodiscard]] IdeReplacePlan planReplace(const IdeProject& project, const IdeSearchOptions& options, std::string_view replacement,
                                         const IdeUnsaved& unsaved);

// 한 글 안의 일치 자리 (바이트) — 검색 · 바꾸기 · 시험이 같이
[[nodiscard]] std::vector<usize> findMatches(std::string_view text, const IdeSearchOptions& options);

} // namespace sbx::ide::services
