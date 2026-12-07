#include <graphics-ui/core/native_file_dialog.hpp>

#include <graphics-ui/core/text.hpp>

#include <algorithm>
#include <utility>

namespace graphics_ui::core {
namespace {

bool hasControlOrNul(std::string_view value) noexcept {
    for (const unsigned char ch : value) {
        if (ch < 0x20u || ch == 0x7Fu) {
            return true;
        }
    }
    return false;
}

bool isValidUtf8Field(std::string_view value) noexcept {
    if (hasControlOrNul(value)) {
        return false;
    }
    return static_cast<bool>(textBoundaries(value));
}

bool isValidPattern(std::string_view pattern) noexcept {
    if (pattern.empty() || hasControlOrNul(pattern)) {
        return false;
    }
    if (pattern.find(';') != std::string_view::npos || pattern.find('/') != std::string_view::npos ||
        pattern.find('\\') != std::string_view::npos) {
        return false;
    }
    return true;
}

bool hasExtension(std::string_view path) noexcept {
    const std::size_t slash = path.find_last_of("/\\");
    const std::size_t dot = path.find_last_of('.');
    return dot != std::string_view::npos && (slash == std::string_view::npos || dot > slash + 1);
}

} // namespace

Result<void> validateFileDialogSpec(const NativeFileDialogSpec& spec) noexcept {
    if (!isValidUtf8Field(spec.title) ||
        !isValidUtf8Field(spec.initial_directory) ||
        !isValidUtf8Field(spec.default_file_name) ||
        !isValidUtf8Field(spec.default_extension)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!spec.default_extension.empty()) {
        if (spec.default_extension.find('.') != std::string::npos ||
            spec.default_extension.find('/') != std::string::npos ||
            spec.default_extension.find('\\') != std::string::npos ||
            spec.default_extension.find('*') != std::string::npos) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
    }
    if (spec.kind == FileDialogKind::select_folder && !spec.filters.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!spec.filters.empty() && spec.default_filter_index >= spec.filters.size()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    for (const auto& filter : spec.filters) {
        if (filter.label.empty() || !isValidUtf8Field(filter.label) || filter.patterns.empty()) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        for (const auto& pat : filter.patterns) {
            if (!isValidPattern(pat)) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
        }
    }
    return {};
}

NativeFileDialogService::NativeFileDialogService(std::shared_ptr<NativeFileDialogHost> host) noexcept
    : host_(std::move(host)) {}

Result<NativeFileDialogResult> NativeFileDialogService::show(const NativeFileDialogSpec& spec) {
    if (!host_) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    auto valid = validateFileDialogSpec(spec);
    if (!valid) {
        return std::unexpected(valid.error());
    }
    auto res = host_->showDialog(spec);
    if (!res) {
        return res;
    }
    auto out = std::move(res.value());
    if (out.status == NativeFileDialogStatus::cancelled) {
        out.paths.clear();
        return std::move(out);
    }
    if (out.paths.empty()) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    if (spec.kind != FileDialogKind::open_multiple_files && out.paths.size() > 1) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    for (auto& path : out.paths) {
        if (path.empty() || !isValidUtf8Field(path)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (spec.kind == FileDialogKind::save_file && !spec.default_extension.empty() && !hasExtension(path)) {
            path.push_back('.');
            path.append(spec.default_extension);
        }
    }
    return std::move(out);
}

Result<NativeFileDialogResult> NativeFileDialogService::openFile(
    std::string title,
    std::vector<FileDialogFilter> filters,
    std::string initial_directory) {
    NativeFileDialogSpec spec{};
    spec.kind = FileDialogKind::open_file;
    spec.title = std::move(title);
    spec.filters = std::move(filters);
    spec.initial_directory = std::move(initial_directory);
    return show(spec);
}

Result<NativeFileDialogResult> NativeFileDialogService::saveFile(
    std::string title,
    std::string default_file_name,
    std::string default_extension,
    std::vector<FileDialogFilter> filters,
    std::string initial_directory) {
    NativeFileDialogSpec spec{};
    spec.kind = FileDialogKind::save_file;
    spec.title = std::move(title);
    spec.default_file_name = std::move(default_file_name);
    spec.default_extension = std::move(default_extension);
    spec.filters = std::move(filters);
    spec.initial_directory = std::move(initial_directory);
    spec.confirm_overwrite = true;
    return show(spec);
}

Result<NativeFileDialogResult> NativeFileDialogService::selectFolder(
    std::string title,
    std::string initial_directory) {
    NativeFileDialogSpec spec{};
    spec.kind = FileDialogKind::select_folder;
    spec.title = std::move(title);
    spec.initial_directory = std::move(initial_directory);
    return show(spec);
}

void MockNativeFileDialogHost::enqueueResult(Result<NativeFileDialogResult> result) {
    queue_.push_back(std::move(result));
}

const std::vector<NativeFileDialogSpec>& MockNativeFileDialogHost::recordedSpecs() const noexcept {
    return recorded_;
}

Result<NativeFileDialogResult> MockNativeFileDialogHost::showDialog(const NativeFileDialogSpec& spec) {
    recorded_.push_back(spec);
    if (queue_.empty()) {
        NativeFileDialogResult cancelled{};
        cancelled.status = NativeFileDialogStatus::cancelled;
        return std::move(cancelled);
    }
    auto next = std::move(queue_.front());
    queue_.erase(queue_.begin());
    return next;
}

} // namespace graphics_ui::core
