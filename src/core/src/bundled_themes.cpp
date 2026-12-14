// SPDX-License-Identifier: GPL-3.0-or-later
#include "hitokoto/core/bundled_themes.hpp"

#include <optional>
#include <string_view>
#include <system_error>

namespace hitokoto::core {

namespace {

/// Whether `name` names a file directly inside the folder: a name with a separator of any platform,
/// or "." and "..", could write outside it.
bool isPlainFileName(std::string_view name) {
    return !name.empty() && name != "." && name != ".." && name.find_first_of("/\\") == std::string_view::npos;
}

}  // namespace

BundledThemesResult installBundledThemes(const std::filesystem::path& themesDir,
                                         const std::vector<BundledTheme>& themes) {
    BundledThemesResult result;
    bool dirReady = false;
    std::optional<IoError> dirError;
    for (const auto& theme : themes) {
        if (!isPlainFileName(theme.fileName)) {
            result.failed.push_back({theme.fileName, IoError{"not a plain file name"}});
            continue;
        }
        const std::filesystem::path target = themesDir / theme.fileName;
        std::error_code ec;
        // symlink_status, so that a link, even a broken one, counts as there and is not followed.
        const auto type = std::filesystem::symlink_status(target, ec).type();
        if (type != std::filesystem::file_type::not_found) {
            if (ec) {
                result.failed.push_back({theme.fileName, IoError{"cannot check the file: " + ec.message()}});
            }
            continue;
        }
        if (!dirReady && !dirError) {
            std::filesystem::create_directories(themesDir, ec);
            if (ec) {
                dirError = IoError{"cannot create the folder: " + ec.message()};
            } else {
                dirReady = true;
            }
        }
        if (dirError) {
            result.failed.push_back({theme.fileName, *dirError});
            continue;
        }
        if (auto error = writeFileAtomically(target, theme.contents ? theme.contents() : std::string{})) {
            result.failed.push_back({theme.fileName, std::move(*error)});
            continue;
        }
        result.written.push_back(theme.fileName);
    }
    return result;
}

}  // namespace hitokoto::core
