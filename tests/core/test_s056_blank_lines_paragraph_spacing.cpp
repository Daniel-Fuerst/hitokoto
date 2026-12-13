// SPDX-License-Identifier: GPL-3.0-or-later
// S056: the first blank line after a block is a gap (`LineRender::gap`): its spaces and tabs are
// hidden and the UI lays it out with the height of `paragraph.spacing`. Further blank lines of the
// run show as empty lines, blank lines inside a block are its content, and only the caret alone on
// a gap opens it, never a selection (decisions 1 to 4).
#include "hitokoto/core/markdown.hpp"
#include "hitokoto/core/theme.hpp"

#include "support.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <string>
#include <vector>

using namespace hitokoto::core;

namespace {
using hitokoto::test::narrow;
using hitokoto::test::registry;

using Lines = std::vector<std::u16string>;

std::vector<LineRender> showAll(const Lines& lines, LineRange revealed = {}) {
    return registry().renderDocument(lines, revealed);
}

std::string context(const Lines& lines) {
    std::string out;
    for (const auto& line : lines) {
        out += narrow(line) + "\\n";
    }
    return out;
}

/// The gaps of a document, one flag per line.
std::vector<bool> gaps(const Lines& lines, LineRange revealed = {}) {
    std::vector<bool> out;
    for (const LineRender& r : showAll(lines, revealed)) {
        out.push_back(r.gap);
    }
    return out;
}
}  // namespace

TEST(S056_BlankLinesParagraphSpacing, FirstBlankLineAfterAParagraphIsAGap) {
    const Lines lines = {u"a", u"", u"b"};
    const auto r = showAll(lines);
    EXPECT_FALSE(r[0].gap);
    EXPECT_TRUE(r[1].gap);
    EXPECT_FALSE(r[2].gap);
    EXPECT_TRUE(r[1].hidden.empty()) << "an empty line has nothing to hide";
    EXPECT_FALSE(r[1].empty()) << "a gap is something to show";
}

TEST(S056_BlankLinesParagraphSpacing, FurtherBlankLinesStayVisible) {
    const Lines lines = {u"a", u"", u"", u"", u"b"};
    EXPECT_EQ(gaps(lines), (std::vector<bool>{false, true, false, false, false}));
    const auto r = showAll(lines);
    EXPECT_TRUE(r[2].empty());
    EXPECT_TRUE(r[3].empty());
}

TEST(S056_BlankLinesParagraphSpacing, BlankLineWithSpacesIsAGap) {
    for (const std::u16string blank : {u"  ", u"\t", u" \t "}) {
        const Lines lines = {u"a", blank, u"b"};
        const auto r = showAll(lines);
        ASSERT_TRUE(r[1].gap) << context(lines);
        ASSERT_EQ(r[1].hidden.size(), 1U) << context(lines);
        EXPECT_EQ(r[1].hidden[0].span, (Span{0, static_cast<std::uint32_t>(blank.size())})) << context(lines);
        EXPECT_EQ(r[1].hidden[0].mode, HideMode::Collapse) << context(lines);
    }
    // A line with any other character is no blank line.
    EXPECT_FALSE(showAll({u"a", u"", u" x"})[2].gap);
}

TEST(S056_BlankLinesParagraphSpacing, GapAfterEveryKindOfBlock) {
    struct Case {
        Lines lines;
        std::size_t blank;
    };
    const std::vector<Case> cases = {
        {{u"# H", u"", u"a"}, 1},
        {{u"H", u"===", u"", u"a"}, 2},
        {{u"H", u"---", u"", u"a"}, 2},
        {{u"- a", u"", u"- b"}, 1},
        {{u"- a", u"", u"  b"}, 1},
        {{u"1. a", u"", u"2. b"}, 1},
        {{u"- [ ] a", u"", u"b"}, 1},
        {{u"```", u"x", u"```", u"", u"a"}, 3},
        {{u"$$", u"x", u"$$", u"", u"a"}, 3},
        {{u"***", u"", u"a"}, 1},
        {{u"> a", u"", u"b"}, 1},
        {{u"---", u"title: x", u"---", u"", u"a"}, 3},
        {{u"a", u"", u"| x |", u"|---|"}, 1},
    };
    for (const Case& c : cases) {
        const auto g = gaps(c.lines);
        for (std::size_t i = 0; i < c.lines.size(); ++i) {
            EXPECT_EQ(g[i], i == c.blank) << context(c.lines) << " line " << i;
        }
    }
}

TEST(S056_BlankLinesParagraphSpacing, BlankLinesInsideBlocksAreContent) {
    for (const Lines& lines : std::vector<Lines>{
             {u"```", u"x", u"", u"y", u"```"},
             {u"```", u"x", u"", u"", u"y"},
             {u"$$", u"x", u"", u"y", u"$$"},
             {u"---", u"a: 1", u"", u"b: 2", u"---", u"x"},
         }) {
        const auto r = showAll(lines);
        for (std::size_t i = 0; i < lines.size(); ++i) {
            EXPECT_FALSE(r[i].gap) << context(lines) << " line " << i;
        }
    }
}

TEST(S056_BlankLinesParagraphSpacing, LeadingBlankLinesAreNoGap) {
    EXPECT_EQ(gaps({u"", u"", u"a"}), (std::vector<bool>{false, false, false}));
    EXPECT_EQ(gaps({u"  "}), (std::vector<bool>{false}));
}

TEST(S056_BlankLinesParagraphSpacing, GapAtTheEndOfTheDocument) {
    EXPECT_EQ(gaps({u"a", u""}), (std::vector<bool>{false, true}));
    EXPECT_EQ(gaps({u"a", u"", u""}), (std::vector<bool>{false, true, false}));
}

// S018 hides the line below a table and gives it the add-row bar's space in the UI; for the core it
// is the table's gap line like any other.
TEST(S056_BlankLinesParagraphSpacing, LineBelowATableIsItsGap) {
    EXPECT_EQ(gaps({u"| x |", u"|---|", u"| 1 |", u"", u"a"}), (std::vector<bool>{false, false, false, true, false}));
}

TEST(S056_BlankLinesParagraphSpacing, CaretAloneOpensTheGap) {
    const Lines lines = {u"a", u"  ", u"b"};
    const auto r = showAll(lines, {1, 1});
    EXPECT_FALSE(r[1].gap);
    EXPECT_TRUE(r[1].empty()) << "an opened gap is an empty line, its spaces visible";
    EXPECT_TRUE(showAll(lines, {0, 0})[1].gap) << "the caret on the line above leaves it closed";
    EXPECT_TRUE(showAll(lines, {2, 2})[1].gap) << "the caret on the line below leaves it closed";
}

TEST(S056_BlankLinesParagraphSpacing, SelectionLeavesTheGapClosed) {
    const Lines lines = {u"a", u"  ", u"b"};
    for (const LineRange range : {LineRange{0, 2}, LineRange{0, 1}, LineRange{1, 2}}) {
        const auto r = showAll(lines, range);
        EXPECT_TRUE(r[1].gap) << range.first << ".." << range.last;
        EXPECT_EQ(r[1].hidden.size(), 1U) << range.first << ".." << range.last;
    }
}

TEST(S056_BlankLinesParagraphSpacing, EditsChangeWhichLineIsAGap) {
    // `a` deleted: no block above the run any more.
    EXPECT_EQ(gaps({u"", u"", u"", u"b"}), (std::vector<bool>{false, false, false, false}));
    // `c` typed on the second blank line: the first stays the gap, `c` / `b` is one paragraph.
    const Lines typed = {u"a", u"", u"c", u"b"};
    EXPECT_EQ(gaps(typed), (std::vector<bool>{false, true, false, false}));
    EXPECT_TRUE(showAll(typed)[2].flowsToNext);
}

// The UI renders one line at a time with what it knows of the lines around it (ADR 0006): the
// line above is a block's line, and the revealed lines are this one alone.
TEST(S056_BlankLinesParagraphSpacing, LineContextDecidesTheGap) {
    LineContext afterBlock{false};
    afterBlock.afterBlock = true;
    EXPECT_TRUE(registry().render(u"", afterBlock).gap);
    EXPECT_FALSE(registry().render(u"", LineContext{false}).gap) << "no block above";

    LineContext selected{true};
    selected.afterBlock = true;
    EXPECT_TRUE(registry().render(u" ", selected).gap) << "revealed by a selection over other lines";

    LineContext caret{true};
    caret.afterBlock = true;
    caret.revealedAlone = true;
    EXPECT_FALSE(registry().render(u" ", caret).gap);

    EXPECT_FALSE(registry().render(u"x", afterBlock).gap) << "no blank line";
}

TEST(S056_BlankLinesParagraphSpacing, ThemeTokenAndFallback) {
    EXPECT_FALSE(paragraphStyle(builtinTheme(ColorScheme::Light)).spacing.has_value())
        << "unset: half the line height of the editor font, resolved by the UI";
    EXPECT_FALSE(paragraphStyle(builtinTheme(ColorScheme::Dark)).spacing.has_value());

    const auto set = loadTheme("[paragraph]\nspacing = 12\n", ColorScheme::Light);
    ASSERT_FALSE(set.usedFallback);
    EXPECT_EQ(paragraphStyle(set.theme).spacing, 12.0);

    const auto zero = loadTheme("[paragraph]\nspacing = 0\n", ColorScheme::Light);
    ASSERT_FALSE(zero.usedFallback);
    EXPECT_EQ(paragraphStyle(zero.theme).spacing, 0.0);

    const auto tooLarge = loadTheme("[paragraph]\nspacing = 65\n", ColorScheme::Light);
    EXPECT_TRUE(tooLarge.usedFallback);
    ASSERT_FALSE(tooLarge.diagnostics.empty());
    EXPECT_NE(tooLarge.diagnostics[0].message.find("out of range"), std::string::npos);
}
