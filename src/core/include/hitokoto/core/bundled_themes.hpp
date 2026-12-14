// SPDX-License-Identifier: GPL-3.0-or-later
// S057: the themes that ship inside the program are written into the config folder when missing.
#pragma once

#include "hitokoto/core/file_io.hpp"

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace hitokoto::core {

struct BundledTheme {
    /// A plain file name such as "gruvbox.toml": no folder, no "." or "..".
    std::string fileName;
    /// The bytes of the theme. Called only for a theme that is missing, so that a start with every
    /// theme in place reads none of them.
    std::function<std::string()> contents;
};

struct BundledThemeFailure {
    std::string fileName;
    IoError error;
};

struct BundledThemesResult {
    std::vector<std::string> written;
    std::vector<BundledThemeFailure> failed;
};

/// Writes each theme whose file is missing from `themesDir` (creating the folder), atomically.
/// Anything already there under that name, a file the user edited, a link or a folder, stays as it
/// is (S057, decision 2). Failures are returned per theme; nothing is thrown.
BundledThemesResult installBundledThemes(const std::filesystem::path& themesDir,
                                         const std::vector<BundledTheme>& themes);

}  // namespace hitokoto::core
