#include "ide/services/IdeGit.hpp"

#include <algorithm>
#include <charconv>
#include <optional>

namespace sbx::ide::services {

namespace fs = std::filesystem;

namespace {

std::string utf8(const fs::path& p) {
    const std::u8string s = p.generic_u8string();
    return {s.begin(), s.end()};
}

// 공백으로 나눈 n 번째 칸 뒤의 나머지 (경로 — 공백이 있어도 그대로)
std::string_view afterFields(std::string_view record, usize fields) {
    usize at = 0;
    for (usize i = 0; i < fields; ++i) {
        const usize sp = record.find(' ', at);
        if (sp == std::string_view::npos) {
            return {};
        }
        at = sp + 1;
    }
    return record.substr(at);
}

IdeGitChange classify(char x, char y) noexcept {
    for (const char c : {x, y}) {
        switch (c) {
        case 'A':
            return IdeGitChange::Added;
        case 'D':
            return IdeGitChange::Deleted;
        case 'R':
            return IdeGitChange::Renamed;
        case 'C':
            return IdeGitChange::Copied;
        case 'T':
            return IdeGitChange::TypeChanged;
        default:
            break;
        }
    }
    return IdeGitChange::Modified;
}

i32 toInt(std::string_view s) {
    i32 v = 0;
    if (!s.empty() && (s.front() == '+' || s.front() == '-')) {
        s.remove_prefix(1);
    }
    (void)std::from_chars(s.data(), s.data() + s.size(), v);
    return v;
}

} // namespace

std::vector<std::string> ideGitPrefixArgs(const fs::path& project) {
    return {"git", "-C", utf8(project), "rev-parse", "--show-prefix"};
}

std::vector<std::string> ideGitStatusArgs(const fs::path& project) {
    return {"git", "-C", utf8(project), "status", "--porcelain=v2", "--branch", "-z", "--untracked-files=all", "--", "."};
}

std::vector<std::string> ideGitAddArgs(const fs::path& project, const std::vector<std::string>& paths) {
    std::vector<std::string> a{"git", "-C", utf8(project), "add", "--"};
    a.insert(a.end(), paths.begin(), paths.end());
    return a;
}

std::vector<std::string> ideGitUnstageArgs(const fs::path& project, const std::vector<std::string>& paths) {
    std::vector<std::string> a{"git", "-C", utf8(project), "restore", "--staged", "--"};
    a.insert(a.end(), paths.begin(), paths.end());
    return a;
}

std::vector<std::string> ideGitCommitArgs(const fs::path& project, std::string_view message) {
    return {"git", "-C", utf8(project), "commit", "-m", std::string(message)};
}

IdeGitStatus parseIdeGitStatus(std::string_view porcelain, std::string_view prefix) {
    IdeGitStatus st;
    st.repo = true;
    // 저장소 뿌리 기준 → 프로젝트 기준 (밖이면 nullopt)
    const auto local = [prefix](std::string_view p) -> std::optional<std::string> {
        if (!p.starts_with(prefix)) {
            return std::nullopt;
        }
        p.remove_prefix(prefix.size());
        if (p.empty()) {
            return std::nullopt;
        }
        return std::string(p);
    };
    std::vector<std::string_view> records;
    for (usize at = 0; at < porcelain.size();) {
        const usize nul = std::min(porcelain.find('\0', at), porcelain.size());
        records.push_back(porcelain.substr(at, nul - at));
        at = nul + 1;
    }
    for (usize i = 0; i < records.size(); ++i) {
        std::string_view r = records[i];
        // 합쳐 온 stderr 경고 줄 ("warning: …\n") 이 앞에 붙을 수 있다 — 마지막 줄바꿈 뒤만 본다
        if (const usize nl = r.rfind('\n'); nl != std::string_view::npos) {
            r = r.substr(nl + 1);
        }
        if (r.size() < 2) {
            continue;
        }
        if (r.starts_with("# branch.head ")) {
            st.branch = std::string(r.substr(14));
        } else if (r.starts_with("# branch.upstream ")) {
            st.upstream = std::string(r.substr(18));
        } else if (r.starts_with("# branch.ab ")) {
            const std::string_view ab = r.substr(12);
            const usize sp = ab.find(' ');
            st.ahead = toInt(ab.substr(0, sp));
            st.behind = sp == std::string_view::npos ? 0 : toInt(ab.substr(sp + 1));
        } else if ((r[0] == '1' || r[0] == '2' || r[0] == 'u') && r[1] == ' ' && r.size() >= 4) {
            IdeGitEntry e;
            e.index = r[2];
            e.worktree = r[3];
            // 1 = 칸 8 개 뒤 경로, 2 = 칸 9 개 뒤 경로 (+ 다음 기록 = 앞 이름), u = 칸 10 개 뒤
            const usize fields = r[0] == '1' ? 8 : r[0] == '2' ? 9 : 10;
            const std::optional<std::string> path = local(afterFields(r, fields));
            e.change = r[0] == 'u' ? IdeGitChange::Conflict : classify(e.index, e.worktree);
            if (r[0] == '2' && i + 1 < records.size()) {
                const std::string_view orig = records[++i];
                e.origPath = local(orig).value_or(std::string(orig));
            }
            if (path) {
                e.path = *path;
                st.entries.push_back(std::move(e));
            }
        } else if (r[0] == '?' && r[1] == ' ') {
            if (const std::optional<std::string> path = local(r.substr(2))) {
                IdeGitEntry e;
                e.path = *path;
                e.index = '?';
                e.worktree = '?';
                e.change = IdeGitChange::Untracked;
                st.entries.push_back(std::move(e));
            }
        }
        // '!' (무시한 파일) · '# branch.oid' · 모르는 기록은 건너뛴다
    }
    std::ranges::sort(st.entries, [](const IdeGitEntry& a, const IdeGitEntry& b) { return a.path < b.path; });
    return st;
}

IdeGitStatus readIdeGitStatus(const fs::path& project, const IdeGitRun& run) {
    IdeGitStatus none;
    if (!run) {
        none.error = "Git 을 부를 수 없다";
        return none;
    }
    auto prefix = run(ideGitPrefixArgs(project));
    if (!prefix) {
        none.error = prefix.error().code == ErrorCode::NotFound ? std::string("git 을 찾을 수 없다 (PATH)") : prefix.error().describe();
        return none;
    }
    if (prefix->exitCode != 0) {
        return none; // 저장소가 아니다 (fatal: not a git repository)
    }
    std::string p = prefix->output;
    // 마지막 줄 (합쳐 온 경고 줄 뒤) · 끝 줄바꿈 빼기
    while (!p.empty() && (p.back() == '\n' || p.back() == '\r')) {
        p.pop_back();
    }
    if (const usize nl = p.rfind('\n'); nl != std::string::npos) {
        p = p.substr(nl + 1);
    }
    auto status = run(ideGitStatusArgs(project));
    if (!status) {
        none.error = status.error().describe();
        return none;
    }
    if (status->exitCode != 0) {
        none.error = "git status 실패 (종료 코드 " + std::to_string(status->exitCode) + ")";
        return none;
    }
    return parseIdeGitStatus(status->output, p);
}

char ideGitLetter(IdeGitChange change) noexcept {
    switch (change) {
    case IdeGitChange::Modified:
        return 'M';
    case IdeGitChange::Added:
        return 'A';
    case IdeGitChange::Deleted:
        return 'D';
    case IdeGitChange::Renamed:
        return 'R';
    case IdeGitChange::Copied:
        return 'C';
    case IdeGitChange::TypeChanged:
        return 'T';
    case IdeGitChange::Untracked:
        return '?';
    case IdeGitChange::Conflict:
        return 'U';
    }
    return 'M';
}

std::string_view ideGitChangeName(IdeGitChange change) noexcept {
    switch (change) {
    case IdeGitChange::Modified:
        return "고침";
    case IdeGitChange::Added:
        return "더함";
    case IdeGitChange::Deleted:
        return "지움";
    case IdeGitChange::Renamed:
        return "이름 바꿈";
    case IdeGitChange::Copied:
        return "베낌";
    case IdeGitChange::TypeChanged:
        return "종류 바뀜";
    case IdeGitChange::Untracked:
        return "추적 안 함";
    case IdeGitChange::Conflict:
        return "충돌";
    }
    return "고침";
}

} // namespace sbx::ide::services
