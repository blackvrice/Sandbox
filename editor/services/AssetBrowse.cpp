#include "editor/services/AssetBrowse.hpp"

#include <algorithm>
#include <string>

namespace sbx::editor::services {

std::vector<const asset::AssetEntry*> filterAssets(const asset::AssetScan& scan, std::string_view filter) {
    const auto lower = [](std::string s) {
        std::ranges::transform(s, s.begin(), [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; });
        return s;
    };
    const std::string f = lower(std::string(filter));
    std::vector<const asset::AssetEntry*> out;
    for (const asset::AssetEntry& e : scan.assets) {
        if (f.empty() || lower(e.path).find(f) != std::string::npos || e.id.find(f) != std::string::npos) {
            out.push_back(&e);
        }
    }
    std::ranges::sort(out, [](const asset::AssetEntry* a, const asset::AssetEntry* b) { return a->path < b->path; });
    return out;
}

usize countReferences(const std::vector<asset::AssetRef>& refs, std::string_view path) {
    return static_cast<usize>(std::ranges::count_if(refs, [&](const asset::AssetRef& r) { return r.path == path; }));
}

} // namespace sbx::editor::services
