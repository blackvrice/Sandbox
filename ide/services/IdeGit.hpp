#pragma once
// SandboxIDE Git 상태 (IDE-P11-01, ADR-0237) — 읽기만. `git status --porcelain=v2 --branch -z` 를 읽어 가지 · 앞뒤 · 바뀐 파일을 프로젝트
// 기준 '/' 경로로. 프로세스를 띄우는 것은 앱이 넘긴 함수 (IdeGitRun — SandboxProcess 의 runProcess) — 이 서비스는 플랫폼을 모른다.
//
//   두 번 부른다  git -C <프로젝트> rev-parse --show-prefix    (저장소 뿌리에서 프로젝트까지 — 저장소가 아니면 실패 = repo false)
//                 git -C <프로젝트> status --porcelain=v2 --branch -z --untracked-files=all -- .
//   경로          porcelain 의 경로는 저장소 뿌리 기준 — 앞의 prefix 를 떼어 프로젝트 기준으로 (밖이면 버린다)
//   출력          runProcess 는 stdout · stderr 를 합친다 — 알아보지 못하는 기록 (경고 줄) 은 건너뛴다
//   하지 않는 것  stage · commit · 되돌리기 · diff · 가지 바꾸기 ([계획] — 글을 바꾸는 명령은 확인 화면과 함께)

#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "foundation/types/Error.hpp"
#include "foundation/types/Types.hpp"

namespace sbx::ide::services {

enum class IdeGitChange : u8 { Modified, Added, Deleted, Renamed, Copied, TypeChanged, Untracked, Conflict };

struct IdeGitEntry {
    std::string path;     // 프로젝트 기준 '/'
    std::string origPath; // 이름 바꾸기 · 베끼기의 앞 이름 (프로젝트 기준 — 밖이면 저장소 기준 그대로)
    char index = '.';     // porcelain XY 의 X (stage)
    char worktree = '.';  // Y (작업 폴더)
    IdeGitChange change = IdeGitChange::Modified;
    bool operator==(const IdeGitEntry&) const = default;
};

struct IdeGitStatus {
    bool repo = false;     // 프로젝트가 Git 저장소 안에 있다
    std::string branch;    // "main" · "(detached)" · 첫 커밋 전이면 그 가지 이름
    std::string upstream;  // "origin/main" (없으면 빈)
    i32 ahead = 0;
    i32 behind = 0;
    std::vector<IdeGitEntry> entries; // 경로 차례
    std::string error;     // git 을 찾지 못함 · 읽지 못함 (repo false 와 함께)
    bool operator==(const IdeGitStatus&) const = default;
};

struct IdeProcessOutput {
    int exitCode = 0;
    std::string output; // stdout + stderr
};
// argv (argv[0] = "git") 를 띄워 끝날 때까지 — 앱이 넘긴다 (다른 스레드에서 부른다 — 상태를 갖지 않게)
using IdeGitRun = std::function<Expected<IdeProcessOutput>(const std::vector<std::string>& argv)>;

[[nodiscard]] std::vector<std::string> ideGitPrefixArgs(const std::filesystem::path& project);
[[nodiscard]] std::vector<std::string> ideGitStatusArgs(const std::filesystem::path& project);
// porcelain v2 -z 를 읽는다 — prefix 는 rev-parse --show-prefix 의 줄 ("samples/x/" · 뿌리면 빈)
[[nodiscard]] IdeGitStatus parseIdeGitStatus(std::string_view porcelain, std::string_view prefix);
// 두 명령을 불러 읽는다 (저장소가 아니면 repo false · error 빈, git 이 없으면 error)
[[nodiscard]] IdeGitStatus readIdeGitStatus(const std::filesystem::path& project, const IdeGitRun& run);

[[nodiscard]] char ideGitLetter(IdeGitChange change) noexcept;          // 'M' 'A' 'D' 'R' 'C' 'T' '?' 'U'
[[nodiscard]] std::string_view ideGitChangeName(IdeGitChange change) noexcept; // "고침" "더함" …

} // namespace sbx::ide::services
