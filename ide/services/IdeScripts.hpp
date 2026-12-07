#pragma once
// GenesyraIDE 의 스크립트 작업 공간 (IDE-P1-05 · P7-01, ADR-0218) — 게임 월드 · 콘텐츠 로더 없이 프로젝트 파일에서 GenesyraScript 검사기의 입력을
// 만든다. Studio 콘텐츠 패널의 진단 (editor::scriptWorkspace — 읽은 ContentDatabase 가 필요하다) 과 같은 입력 모양:
//
//   팩          프로젝트 안의 pack.json 마다 (id · requires) — 그 폴더가 팩 폴더
//   파일        팩의 scripts/ 아래 .ts — 이름 "scripts/a.ts", 의존 팩 (requires — 이어지는 의존까지) 은 "@<팩>/scripts/b.ts"
//   글          디스크의 글, 열린 문서의 저장 안 한 글이 있으면 그것, 편집 중인 파일은 편집기 글
//   진단        editor::analyzeScript (같은 Checker · 같은 밑줄 범위 · 같은 고치는 법 줄)
//
//   설치 패키지 프로젝트의 .sandbox/packages/<팩>/ (sbx add · 잠금 — 콘텐츠 로더의 둘째 루트와 같다). 탐색기에는 숨김이고 IDE 는 읽기만
//
// 프로젝트 밖 팩 (엔진 content/ 의 팩을 requires 로 부르는 경우) 은 아직 찾지 않는다 — 그 import 는 검사기가 "모르는 팩" 으로 알린다 ([계획]
// 엔진 콘텐츠 루트를 IDE 설정으로). 디스크 글은 분석할 때마다 읽는다 (팩의 스크립트는 작다 — 측정은 IDE-P12).

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "editor/services/ScriptAssist.hpp"
#include "ide/services/IdeProject.hpp"

namespace sbx::ide::services {

struct IdePack {
    std::string id;
    std::string folder; // 프로젝트 기준 팩 폴더 ("content/ecosystem")
    std::vector<std::string> dependencies; // pack.json "requires"
    bool installed = false;                // .sandbox/packages (설치 패키지 — 읽기만)
};

// 설치 패키지 (.sandbox/packages/…) 의 파일 — IDE 는 읽기만 (열면 읽기 전용, 이름 바꾸기가 고치지 않는다)
[[nodiscard]] bool ideInstalledPath(std::string_view rel) noexcept;

// 프로젝트 기준 경로 → 저장 안 한 글 (열린 다른 문서)
using IdeUnsaved = std::map<std::string, std::string, std::less<>>;

class IdeScriptIndex {
public:
    // 프로젝트의 pack.json 을 다시 읽는다 (프로젝트 열기 · 새로 고침). 읽지 못한 pack.json 은 problems 에
    void rebuild(const IdeProject& project);
    [[nodiscard]] const std::vector<IdePack>& packs() const noexcept { return m_packs; }
    [[nodiscard]] const std::vector<std::string>& problems() const noexcept { return m_problems; }

    // 그 파일이 팩의 스크립트면 (팩, 팩 안 경로 "scripts/a.ts")
    [[nodiscard]] std::optional<std::pair<const IdePack*, std::string>> scriptOf(std::string_view rel) const;

    // 검사기 입력 — rel 이 팩 스크립트가 아니면 nullopt
    [[nodiscard]] std::optional<editor::ScriptWorkspace> workspace(const IdeProject& project, std::string_view rel,
                                                                  std::string_view text, const IdeUnsaved& unsaved) const;
    // 작업 공간 경로 → 프로젝트 기준 경로 (IDE-P7-02 — 정의로 · 참조 · 이름 바꾸기). "scripts/a.ts" = ownRel 의 팩, "@팩/scripts/b.ts" =
    // 그 팩 (설치 패키지면 ".sandbox/packages/…"). 모르는 팩 · 스크립트가 아닌 경로면 nullopt
    [[nodiscard]] std::optional<std::string> relOf(std::string_view ownRel, std::string_view workspacePath) const;

private:
    [[nodiscard]] const IdePack* pack(std::string_view id) const;
    void addPack(const IdeProject& project, const std::string& packJsonRel, bool installed);
    void addScripts(const IdeProject& project, const IdePack& pack, std::string_view prefix, const IdeUnsaved& unsaved,
                    std::map<std::string, std::string>& out) const;

    std::vector<IdePack> m_packs;
    std::vector<std::string> m_problems;
};

} // namespace sbx::ide::services
