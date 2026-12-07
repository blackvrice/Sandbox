#include <graphics-ui/core/unified_dialog.hpp>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <filesystem>
#include <system_error>
#include <utility>

namespace graphics_ui::core {
namespace {

std::string toLowerCopy(std::string_view s) {
    std::string out(s);
    for (char& ch : out) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return out;
}

bool endsWithInsensitive(std::string_view value, std::string_view suffix) {
    if (suffix.size() > value.size()) return false;
    const std::string tail = toLowerCopy(value.substr(value.size() - suffix.size()));
    return tail == toLowerCopy(suffix);
}

bool isFileDialogKind(UnifiedDialogKind kind) noexcept {
    return kind == UnifiedDialogKind::open_file ||
           kind == UnifiedDialogKind::open_multiple_files ||
           kind == UnifiedDialogKind::save_file ||
           kind == UnifiedDialogKind::select_folder;
}

FileDialogKind toFileDialogKind(UnifiedDialogKind kind) noexcept {
    switch (kind) {
    case UnifiedDialogKind::open_multiple_files: return FileDialogKind::open_multiple_files;
    case UnifiedDialogKind::save_file: return FileDialogKind::save_file;
    case UnifiedDialogKind::select_folder: return FileDialogKind::select_folder;
    default: return FileDialogKind::open_file;
    }
}

} // namespace

void CustomFileBrowserModel::setCurrentDirectory(std::string directory) {
    if (!directory.empty()) {
        recordRecentPath(directory);
    }
    current_dir_ = std::move(directory);
    selected_paths_.clear();
}

void CustomFileBrowserModel::setEntries(std::vector<CustomFileBrowserEntry> entries) {
    entries_ = std::move(entries);
    selected_paths_.clear();
}

void CustomFileBrowserModel::setSearchQuery(std::string query) {
    search_query_ = std::move(query);
}

void CustomFileBrowserModel::setExtensionFilter(std::vector<std::string> extensions) {
    extension_filter_ = std::move(extensions);
}

void CustomFileBrowserModel::addFavorite(std::string path) {
    if (path.empty()) return;
    if (std::find(favorites_.begin(), favorites_.end(), path) == favorites_.end()) {
        favorites_.push_back(std::move(path));
    }
}

void CustomFileBrowserModel::recordRecentPath(std::string path, std::size_t max_recent) {
    if (path.empty() || max_recent == 0) return;
    recent_paths_.erase(std::remove(recent_paths_.begin(), recent_paths_.end(), path), recent_paths_.end());
    recent_paths_.insert(recent_paths_.begin(), std::move(path));
    if (recent_paths_.size() > max_recent) {
        recent_paths_.resize(max_recent);
    }
}

std::vector<CustomFileBrowserEntry> CustomFileBrowserModel::visibleEntries() const {
    const std::string query_lower = toLowerCopy(search_query_);
    std::vector<CustomFileBrowserEntry> out;
    out.reserve(entries_.size());
    for (const auto& entry : entries_) {
        if (!show_hidden_ && entry.is_hidden) {
            continue;
        }
        if (!query_lower.empty() && toLowerCopy(entry.name).find(query_lower) == std::string::npos) {
            continue;
        }
        if (!entry.is_directory && !extension_filter_.empty()) {
            const bool matched = std::any_of(
                extension_filter_.begin(), extension_filter_.end(),
                [&](const std::string& ext) { return endsWithInsensitive(entry.name, ext); });
            if (!matched) {
                continue;
            }
        }
        out.push_back(entry);
    }

    std::sort(out.begin(), out.end(), [&](const CustomFileBrowserEntry& a, const CustomFileBrowserEntry& b) {
        if (a.is_directory != b.is_directory) {
            return a.is_directory > b.is_directory;
        }
        switch (sort_key_) {
        case FileBrowserSortKey::name_desc:
            return toLowerCopy(a.name) > toLowerCopy(b.name);
        case FileBrowserSortKey::size_desc:
            return a.size_bytes > b.size_bytes;
        case FileBrowserSortKey::modified_desc:
            return a.modified_epoch_sec > b.modified_epoch_sec;
        case FileBrowserSortKey::name_asc:
        default:
            return toLowerCopy(a.name) < toLowerCopy(b.name);
        }
    });
    return out;
}

Result<void> CustomFileBrowserModel::selectIndex(std::size_t visible_index, bool additive) {
    const auto visible = visibleEntries();
    if (visible_index >= visible.size()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const auto& item = visible[visible_index];
    if (!item.accessible) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    if (!additive) {
        selected_paths_.clear();
    }
    if (std::find(selected_paths_.begin(), selected_paths_.end(), item.full_path) == selected_paths_.end()) {
        selected_paths_.push_back(item.full_path);
    }
    return {};
}

namespace {

Result<std::vector<CustomFileBrowserEntry>> enumerateDirectoryImpl(std::string_view directory_path) {
    namespace fs = std::filesystem;
    if (directory_path.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    std::error_code ec;
    const fs::path root(directory_path);
    const fs::file_status st = fs::status(root, ec);
    if (ec) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    if (!fs::exists(st) || !fs::is_directory(st)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    std::vector<CustomFileBrowserEntry> out;
    fs::directory_iterator it(root, fs::directory_options::skip_permission_denied, ec);
    if (ec) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    const fs::directory_iterator end;
    for (; it != end; it.increment(ec)) {
        if (ec) {
            ec.clear();
            continue;
        }
        const auto& de = *it;
        CustomFileBrowserEntry entry{};
        const auto fname = de.path().filename().u8string();
        entry.name.assign(reinterpret_cast<const char*>(fname.data()), fname.size());
        const auto fpath = de.path().u8string();
        entry.full_path.assign(reinterpret_cast<const char*>(fpath.data()), fpath.size());
        entry.is_hidden = (!entry.name.empty() && entry.name.front() == '.');

        std::error_code item_ec;
        entry.is_directory = de.is_directory(item_ec);
        if (item_ec) {
            entry.accessible = false;
            item_ec.clear();
        }
        if (!entry.is_directory && entry.accessible) {
            const auto sz = de.file_size(item_ec);
            if (!item_ec) entry.size_bytes = static_cast<std::uint64_t>(sz);
            item_ec.clear();
        }
        const auto wt = de.last_write_time(item_ec);
        if (!item_ec) {
            const auto secs = std::chrono::duration_cast<std::chrono::seconds>(wt.time_since_epoch()).count();
            entry.modified_epoch_sec = secs > 0 ? static_cast<std::uint64_t>(secs) : 0u;
        }
        out.push_back(std::move(entry));
    }
    return out;
}

} // namespace

Result<std::size_t> CustomFileBrowserModel::loadDirectoryFromFilesystem(std::string_view directory_path) {
    auto listed = enumerateDirectoryImpl(directory_path);
    if (!listed) {
        return std::unexpected(listed.error());
    }
    setCurrentDirectory(std::string(directory_path));
    const std::size_t count = listed->size();
    setEntries(std::move(*listed));
    return count;
}

std::future<Result<std::vector<CustomFileBrowserEntry>>> CustomFileBrowserModel::enumerateDirectoryAsync(
    std::string directory_path) {
    return std::async(std::launch::async, [dir = std::move(directory_path)]() {
        return enumerateDirectoryImpl(dir);
    });
}

CustomDialogExecutor makeExplicitHeadlessTestDialogExecutor(UnifiedDialogResponse scripted_response) {
    return [resp = std::move(scripted_response)](
               const UnifiedDialogRequest& req,
               std::string_view theme_id,
               std::uint64_t theme_revision) -> Result<UnifiedDialogResponse> {
        UnifiedDialogResponse out = resp;
        out.resolved_mode = DialogMode::custom_only;
        out.is_headless_test_executor = true;
        if (out.accepted && !out.cancelled) {
            out.outcome = DialogOutcome::accepted;
        } else {
            out.accepted = false;
            out.cancelled = true;
            out.outcome = DialogOutcome::cancelled;
        }
        if (out.text_value.empty()) out.text_value = req.initial_text;
        out.inherited_theme_id = std::string(theme_id);
        out.inherited_theme_revision = theme_revision;
        return out;
    };
}

UnifiedDialogService::UnifiedDialogService(
    DialogCapabilities native_capabilities,
    std::shared_ptr<NativeFileDialogHost> native_file_host,
    CustomDialogExecutor custom_executor)
    : capabilities_(native_capabilities),
      native_file_host_(std::move(native_file_host)),
      custom_executor_(std::move(custom_executor)) {}

bool UnifiedDialogService::supportsNative(UnifiedDialogKind kind) const noexcept {
    switch (kind) {
    case UnifiedDialogKind::open_file:
    case UnifiedDialogKind::open_multiple_files:
        return capabilities_.native_open_file && static_cast<bool>(native_file_host_);
    case UnifiedDialogKind::save_file:
        return capabilities_.native_save_file && static_cast<bool>(native_file_host_);
    case UnifiedDialogKind::select_folder:
        return capabilities_.native_select_folder && static_cast<bool>(native_file_host_);
    case UnifiedDialogKind::message:
    case UnifiedDialogKind::confirmation:
    case UnifiedDialogKind::error:
        return capabilities_.native_message_box;
    case UnifiedDialogKind::color_picker:
        return capabilities_.native_color_picker;
    case UnifiedDialogKind::font_picker:
        return capabilities_.native_font_picker;
    default:
        return false;
    }
}

Result<DialogMode> UnifiedDialogService::resolveMode(
    UnifiedDialogKind kind,
    DialogMode requested_mode,
    DialogFallbackPolicy fallback_policy) const noexcept {
    if (requested_mode == DialogMode::custom_only) {
        return DialogMode::custom_only;
    }
    const bool native_ok = supportsNative(kind);
    if (native_ok) {
        return DialogMode::native_only;
    }
    if (requested_mode == DialogMode::native_only &&
        fallback_policy == DialogFallbackPolicy::fail_on_unsupported) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    return DialogMode::custom_only;
}

void UnifiedDialogService::syncThemeContext(std::string theme_id, std::uint64_t theme_revision) {
    if (!theme_id.empty()) {
        theme_id_ = std::move(theme_id);
    }
    theme_revision_ = theme_revision;
}

Result<UnifiedDialogResponse> UnifiedDialogService::execute(const UnifiedDialogRequest& request) {
    auto mode_res = resolveMode(request.kind, request.mode, request.fallback_policy);
    if (!mode_res) {
        return std::unexpected(mode_res.error());
    }
    const DialogMode resolved = mode_res.value();

    if (resolved == DialogMode::native_only && isFileDialogKind(request.kind)) {
        NativeFileDialogSpec spec = request.file_spec;
        spec.kind = toFileDialogKind(request.kind);
        if (spec.title.empty()) {
            spec.title = request.title;
        }
        if (spec.owner_window_token == 0) {
            spec.owner_window_token = request.owner_window_token;
        }
        NativeFileDialogService file_service(native_file_host_);
        auto file_res = file_service.show(spec);
        if (!file_res) {
            return std::unexpected(file_res.error());
        }
        UnifiedDialogResponse resp{};
        resp.resolved_mode = DialogMode::native_only;
        resp.cancelled = (file_res.value().status == NativeFileDialogStatus::cancelled);
        resp.accepted = !resp.cancelled;
        resp.outcome = resp.cancelled ? DialogOutcome::cancelled : DialogOutcome::accepted;
        resp.paths = std::move(file_res.value().paths);
        return resp;
    }

    if (resolved == DialogMode::native_only) {
        // 파일 다이얼로그 외 Native 실행기가 연결되지 않은 경우 자동 승인 없이 명시적 오류를 반환한다.
        return std::unexpected(ErrorCode::evaluation_failed);
    }

    if (custom_executor_) {
        auto custom_res = custom_executor_(request, theme_id_, theme_revision_);
        if (!custom_res) {
            return std::unexpected(custom_res.error());
        }
        auto out = std::move(custom_res.value());
        out.resolved_mode = DialogMode::custom_only;
        out.outcome = (out.accepted && !out.cancelled) ? DialogOutcome::accepted : DialogOutcome::cancelled;
        if (out.outcome != DialogOutcome::accepted) {
            out.accepted = false;
        }
        out.inherited_theme_id = theme_id_;
        out.inherited_theme_revision = theme_revision_;
        return out;
    }

    // P27-05: Custom 실행기가 주입되지 않은 상태에서 절대 자동 승인(accepted=true)을 반환하지 않는다.
    return std::unexpected(ErrorCode::evaluation_failed);
}

} // namespace graphics_ui::core
