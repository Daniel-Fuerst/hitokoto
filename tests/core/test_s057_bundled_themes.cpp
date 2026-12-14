// SPDX-License-Identifier: GPL-3.0-or-later
// S057: the themes of themes/ are written into the config folder when they are missing.
#include "hitokoto/core/bundled_themes.hpp"
#include "hitokoto/core/file_io.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <vector>

using namespace hitokoto::core;
namespace fs = std::filesystem;

namespace {

class TempDir {
public:
    TempDir() {
        std::random_device rd;
        path_ = fs::temp_directory_path() / ("hitokoto-s057-test-" + std::to_string(rd()) + std::to_string(rd()));
        fs::create_directories(path_);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(path_, ec);
    }
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;
    [[nodiscard]] const fs::path& path() const { return path_; }

private:
    fs::path path_;
};

std::string contentsOf(const fs::path& path) {
    const auto r = readFile(path);
    return r.bytes.value_or("<unreadable>");
}

void writeText(const fs::path& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary);
    out << text;
}

BundledTheme theme(std::string name, std::string text) {
    return BundledTheme{std::move(name), [text = std::move(text)] { return text; }};
}

}  // namespace

TEST(S057_BundledThemes, WritesMissingThemesAndCreatesTheFolder) {
    TempDir dir;
    const fs::path themes = dir.path() / "hitokoto" / "themes";
    const auto result = installBundledThemes(themes, {theme("a.toml", "name = \"A\"\n"), theme("b.toml", "x\r\n")});
    EXPECT_TRUE(result.failed.empty());
    EXPECT_EQ(result.written, (std::vector<std::string>{"a.toml", "b.toml"}));
    EXPECT_EQ(contentsOf(themes / "a.toml"), "name = \"A\"\n");
    EXPECT_EQ(contentsOf(themes / "b.toml"), "x\r\n");
}

TEST(S057_BundledThemes, KeepsExistingFilesWithoutReadingTheirContents) {
    TempDir dir;
    writeText(dir.path() / "a.toml", "edited by the user");
    fs::create_directory(dir.path() / "c.toml");
    bool contentsAsked = false;
    const std::vector<BundledTheme> bundled{
        BundledTheme{"a.toml",
                     [&contentsAsked] {
                         contentsAsked = true;
                         return std::string("bundled");
                     }},
        theme("b.toml", "bundled b"),
        theme("c.toml", "bundled c"),
    };
    const auto result = installBundledThemes(dir.path(), bundled);
    EXPECT_FALSE(contentsAsked);
    EXPECT_TRUE(result.failed.empty());
    EXPECT_EQ(result.written, (std::vector<std::string>{"b.toml"}));
    EXPECT_EQ(contentsOf(dir.path() / "a.toml"), "edited by the user");
    EXPECT_TRUE(fs::is_directory(dir.path() / "c.toml"));
}

TEST(S057_BundledThemes, ASecondRunWritesNothing) {
    TempDir dir;
    const std::vector<BundledTheme> bundled{theme("a.toml", "a")};
    EXPECT_EQ(installBundledThemes(dir.path(), bundled).written.size(), 1U);
    const auto again = installBundledThemes(dir.path(), bundled);
    EXPECT_TRUE(again.written.empty());
    EXPECT_TRUE(again.failed.empty());
}

TEST(S057_BundledThemes, ReportsWhatItCouldNotWrite) {
    TempDir dir;
    // A file where the folder should be: neither the folder nor a theme inside it can be made.
    writeText(dir.path() / "themes", "not a folder");
    const auto result = installBundledThemes(dir.path() / "themes", {theme("a.toml", "a"), theme("b.toml", "b")});
    EXPECT_TRUE(result.written.empty());
    ASSERT_EQ(result.failed.size(), 2U);
    EXPECT_EQ(result.failed[0].fileName, "a.toml");
    EXPECT_EQ(result.failed[1].fileName, "b.toml");
    EXPECT_FALSE(result.failed[0].error.message.empty());
}

TEST(S057_BundledThemes, RefusesNamesThatAreNotAPlainFileName) {
    TempDir dir;
    const fs::path themes = dir.path() / "themes";
    const auto result =
        installBundledThemes(themes, {theme("../escape.toml", "x"), theme("sub/a.toml", "x"), theme("", "x"),
                                      theme("..", "x"), theme("sub\\a.toml", "x"), theme("ok.toml", "ok")});
    EXPECT_EQ(result.written, (std::vector<std::string>{"ok.toml"}));
    EXPECT_EQ(result.failed.size(), 5U);
    EXPECT_FALSE(fs::exists(dir.path() / "escape.toml"));
    EXPECT_FALSE(fs::exists(themes / "sub"));
}
