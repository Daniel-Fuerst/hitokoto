// SPDX-License-Identifier: GPL-3.0-or-later
// S055: list items nest by their content column (CommonMark 5.2), lines that belong to an item
// align under its text, revealed or not, and Tab, Shift+Tab and Enter follow the content column.
// Expectations checked with markdown-it-py 4.3.0 (commonmark, mdit-py-plugins 0.7.0 tasklists).
#include "hitokoto/core/list_indent.hpp"
#include "hitokoto/core/markdown.hpp"

#include "support.hpp"

#include <gtest/gtest.h>

#include <algorithm>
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

/// The caret on line `line` (0-based).
LineRange caretOn(std::int64_t line) {
    return {line, line};
}

/// The nesting depth of each line as a list item (-1: no item).
std::vector<int> depths(const Lines& lines) {
    std::vector<int> out;
    for (const auto& r : showAll(lines)) {
        out.push_back(static_cast<int>(r.itemDepth) - 1);
    }
    return out;
}

std::string joined(const Lines& lines) {
    std::string out;
    for (const auto& line : lines) {
        out += narrow(line) + " / ";
    }
    return out;
}

/// The block state entering each line of `lines`, as the UI walks it.
std::vector<BlockState> entering(const Lines& lines) {
    std::vector<BlockState> out;
    BlockState state;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        out.push_back(state);
        const std::u16string_view next = i + 1 < lines.size() ? std::u16string_view{lines[i + 1]} : u"";
        state = registry().blockStateAfter(lines[i], state, next);
    }
    return out;
}

/// Where Tab (Shift+Tab) moves the item on the last line of `lines`.
std::optional<std::uint32_t> target(const Lines& lines, bool outdent) {
    return listIndentTarget(entering(lines).back(), lines.back(), outdent);
}
}  // namespace

TEST(S055_ListIndentation, NestingByContentColumn) {
    EXPECT_EQ(depths({u"- a", u"  - b", u"    - c"}), (std::vector<int>{0, 1, 2}));
    EXPECT_EQ(depths({u"- a", u" - b"}), (std::vector<int>{0, 0}));     // 1 < 2: a sibling
    EXPECT_EQ(depths({u"- a", u"   - b"}), (std::vector<int>{0, 1}));   // 3 >= 2: a child
    EXPECT_EQ(depths({u"- a", u"    - b"}), (std::vector<int>{0, 1}));  // was depth 2 (indentation / 2)
    EXPECT_EQ(depths({u"-   a", u"  - b"}), (std::vector<int>{0, 0}));  // 2 < 4: a sibling
    EXPECT_EQ(depths({u"- a", u"   - b", u"  - c"}), (std::vector<int>{0, 1, 1}));
    EXPECT_EQ(depths({u"- a", u"  - b", u"- c"}), (std::vector<int>{0, 1, 0}));
}

TEST(S055_ListIndentation, DotsAlternateByDepth) {
    const auto r = showAll({u"- a", u"   - b", u"-   c", u"  - d"});
    ASSERT_EQ(r[1].decorations.size(), 1U);
    EXPECT_EQ(r[1].decorations[0].depth, 1U);
    ASSERT_EQ(r[3].decorations.size(), 1U);
    EXPECT_EQ(r[3].decorations[0].depth, 0U);  // a sibling of `c`, not nested
}

TEST(S055_ListIndentation, OrderedAndTaskItemsNest) {
    EXPECT_EQ(depths({u"1. a", u"   - b"}), (std::vector<int>{0, 1}));
    EXPECT_EQ(depths({u"10. a", u"    - b"}), (std::vector<int>{0, 1}));
    EXPECT_EQ(depths({u"10. a", u"   - b"}), (std::vector<int>{0, 0}));
    EXPECT_EQ(depths({u"- [ ] a", u"  - [x] b"}), (std::vector<int>{0, 1}));
    EXPECT_EQ(depths({u"1. a", u"  - b"}), (std::vector<int>{0, 0}));  // a bullet list after the ordered one
    EXPECT_EQ(depths({u"- a", u"  1. b", u"     - c"}), (std::vector<int>{0, 1, 2}));
    EXPECT_EQ(depths({u"1. a", u"   - [ ] b"}), (std::vector<int>{0, 1}));
}

TEST(S055_ListIndentation, DeepIndentationContinuesTheText) {
    const auto r = showAll({u"- a", u"      - b"});
    EXPECT_EQ(r[1].itemDepth, 0U);
    EXPECT_TRUE(r[1].decorations.empty());
    EXPECT_TRUE(r[0].flowsToNext);  // `a - b`, one paragraph
}

TEST(S055_ListIndentation, ChildItemAlignsToTheParentsContentColumn) {
    const auto r = showAll({u"- a", u"  - b", u"    - c"});
    EXPECT_EQ(r[0].alignDepth, 0U);
    EXPECT_TRUE(r[0].listLine);
    EXPECT_EQ(r[0].contentChars, 2U);
    EXPECT_EQ(r[1].alignDepth, 1U);
    EXPECT_EQ(r[1].alignChars, 2U);
    EXPECT_FALSE(r[1].alignToText);
    EXPECT_EQ(r[1].contentChars, 4U);
    EXPECT_EQ(r[2].alignDepth, 2U);
    EXPECT_EQ(r[2].alignChars, 4U);
    // Past the content column the spaces stay spaces after the aligned part.
    const auto deep = showAll({u"- a", u"   - b"});
    EXPECT_EQ(deep[1].alignDepth, 1U);
    EXPECT_EQ(deep[1].alignChars, 2U);
    // A task item's content column is after its bullet: the box belongs to the text.
    const auto task = showAll({u"- [ ] a", u"  - b"});
    EXPECT_EQ(task[0].contentChars, 2U);
    EXPECT_EQ(task[0].wrapIndent, 6U);
    EXPECT_EQ(task[1].alignChars, 2U);
}

TEST(S055_ListIndentation, RevealedContinuationAlignsToTheItemsText) {
    for (const Lines& lines : {Lines{u"- a", u"  b"}, Lines{u"1. a", u"   b"}, Lines{u"10. a", u"    b"},
                               Lines{u"- [ ] a", u"  b"}, Lines{u"-   a", u"    b"}}) {
        const auto r = showAll(lines, caretOn(1));
        const auto chars = static_cast<std::uint32_t>(lines[1].find(u'b'));
        EXPECT_EQ(r[1].alignDepth, 1U) << joined(lines);
        EXPECT_EQ(r[1].alignChars, chars) << joined(lines);
        EXPECT_TRUE(r[1].alignToText) << joined(lines);
        EXPECT_EQ(r[1].wrapIndent, chars) << joined(lines);
        EXPECT_TRUE(r[1].listLine) << joined(lines);
        EXPECT_TRUE(r[1].hidden.empty()) << joined(lines);  // the spaces stay text
        EXPECT_FALSE(r[0].flowsToNext) << joined(lines);
    }
    // The reported bullet.
    const Lines reported{u"- (manuell, VPN), **nie durch einen", u"  Agenten**. Kontrolle", u"  bleibt."};
    const auto r = showAll(reported, caretOn(1));
    for (std::size_t i = 1; i < 3; ++i) {
        EXPECT_EQ(r[i].alignDepth, 1U) << i;
        EXPECT_EQ(r[i].alignChars, 2U) << i;
    }
}

TEST(S055_ListIndentation, ConcealedContinuationFlowsAsBefore) {
    const auto r = showAll({u"- a", u"  b"});
    EXPECT_TRUE(r[0].flowsToNext);
    EXPECT_EQ(r[1].alignDepth, 0U);  // flowing: the leading spaces are concealed (S033)
    EXPECT_EQ(r[1].hidden, (std::vector<HiddenRange>{{{0, 2}, HideMode::Collapse}}));
}

TEST(S055_ListIndentation, ContinuationPastTheContentColumn) {
    const auto r = showAll({u"- a", u"     b"}, caretOn(1));
    EXPECT_EQ(r[1].alignDepth, 1U);
    EXPECT_EQ(r[1].alignChars, 2U);
    EXPECT_EQ(r[1].wrapIndent, 2U);
}

TEST(S055_ListIndentation, LazyContinuationStartsAtTheMarker) {
    const auto r = showAll({u"* a", u"b"}, caretOn(1));
    EXPECT_EQ(r[1].alignDepth, 0U);
    EXPECT_EQ(r[1].hangDepth, 1U);
    EXPECT_TRUE(r[1].listLine);
    const auto nested = showAll({u"- a", u"  - b", u"  c"}, caretOn(2));
    EXPECT_EQ(nested[2].alignDepth, 1U);  // where `b`'s dot starts
    EXPECT_EQ(nested[2].alignChars, 2U);
    EXPECT_EQ(nested[2].hangDepth, 2U);
}

TEST(S055_ListIndentation, NestedContinuationLines) {
    const auto revealed = showAll({u"- a", u"  - b", u"    c"}, caretOn(2));
    EXPECT_EQ(revealed[2].alignDepth, 2U);
    EXPECT_EQ(revealed[2].alignChars, 4U);
    EXPECT_EQ(revealed[2].hangDepth, 0U);
    const auto concealed = showAll({u"- a", u"  - b", u"  c"});
    EXPECT_TRUE(concealed[1].flowsToNext);  // `c` continues `b` lazily
}

TEST(S055_ListIndentation, ParagraphsInsideAnItem) {
    {
        const auto r = showAll({u"- a", u"", u"  b"});
        EXPECT_EQ(r[2].alignDepth, 1U);
        EXPECT_EQ(r[2].alignChars, 2U);
        EXPECT_TRUE(r[2].alignToText);
        EXPECT_EQ(r[2].wrapIndent, 2U);
        EXPECT_TRUE(r[2].listLine);
        EXPECT_TRUE(r[2].hidden.empty());
    }
    {
        const auto concealed = showAll({u"- a", u"", u"   b"});
        EXPECT_EQ(concealed[2].alignChars, 2U);
        EXPECT_EQ(concealed[2].hidden, (std::vector<HiddenRange>{{{2, 1}, HideMode::Collapse}}));
        const auto revealed = showAll({u"- a", u"", u"   b"}, caretOn(2));
        EXPECT_TRUE(revealed[2].hidden.empty());
    }
    {
        const auto r = showAll({u"- a", u"", u"  b", u"  c"});
        EXPECT_TRUE(r[2].flowsToNext);
        EXPECT_EQ(r[2].alignChars, 2U);
        EXPECT_EQ(r[2].hidden, std::vector<HiddenRange>{});
    }
    {
        // Four spaces under `- ` are two past its content column: still a paragraph of the item.
        const auto r = showAll({u"- a", u"", u"    b"});
        EXPECT_EQ(r[2].alignDepth, 1U);
        EXPECT_TRUE(r[2].blockState.inParagraph());
    }
    EXPECT_EQ(showAll({u"- a", u"  - b", u"", u"  c"})[3].alignDepth, 1U);
    EXPECT_EQ(showAll({u"- a", u"  - b", u"", u"    c"})[3].alignDepth, 2U);
    for (const Lines& lines : {Lines{u"- a", u"", u"b"}, Lines{u"- a", u"", u" b"}}) {
        const auto r = showAll(lines);
        EXPECT_EQ(r[2].alignDepth, 0U) << joined(lines);
        EXPECT_FALSE(r[2].listLine) << joined(lines);
    }
    EXPECT_EQ(depths({u"- a", u"", u"  b", u"", u"- c"}), (std::vector<int>{0, -1, -1, -1, 0}));
    EXPECT_EQ(depths({u"- a", u"", u"  b", u"", u"  - c"}), (std::vector<int>{0, -1, -1, -1, 1}));
}

TEST(S055_ListIndentation, ItemParagraphUnderlinedAtTheContentColumn) {
    const auto r = showAll({u"- a", u"", u"  b", u"  ---"});
    EXPECT_EQ(r[2].headingLevel, 2U);
    EXPECT_EQ(r[3].setextUnderline, 2U);
}

TEST(S055_ListIndentation, ThingsThatEndAnItem) {
    for (const Lines& lines : {Lines{u"- a", u"# h"}, Lines{u"- a", u"```"}, Lines{u"- a", u"---"}}) {
        const auto r = showAll(lines);
        EXPECT_FALSE(r[1].listLine) << joined(lines);
        EXPECT_EQ(r[1].alignDepth, 0U) << joined(lines);
    }
    EXPECT_EQ(depths({u"- a", u"# h", u"  - b"}), (std::vector<int>{0, -1, 0}));
    EXPECT_EQ(showAll({u"- a", u"  ---"})[0].headingLevel, 2U);  // as today (S023, S053)
}

// An item whose content column lies past ListStack::kMaxColumn opens no level: what is indented
// under it counts to the items around it, so the state stays a byte per column.
TEST(S055_ListIndentation, ItemPastTheLastKeptColumnOpensNoLevel) {
    const std::u16string far(ListStack::kMaxColumn, u' ');
    // Blank lines between, so that the far lines start items (after text they would continue it).
    EXPECT_EQ(depths({u"- a", u"", u"  " + far + u"- b", u"", u"  " + far + u"  - c", u"", u"  - d"}),
              (std::vector<int>{0, -1, 1, -1, 1, -1, 1}));
    EXPECT_EQ(entering({u"- a", u"", u"  " + far + u"- b", u""}).back().list.depth, 1U);
}

TEST(S055_ListIndentation, BoundedNestingStack) {
    Lines lines;
    for (std::size_t i = 0; i < 40; ++i) {
        lines.push_back(std::u16string(2 * i, u' ') + u"- x");
    }
    lines.push_back(u"- top");
    const auto d = depths(lines);
    for (std::size_t i = 0; i < 40; ++i) {
        EXPECT_EQ(d[i], static_cast<int>(std::min<std::size_t>(i, ListStack::kMaxDepth - 1))) << i;
    }
    EXPECT_EQ(d.back(), 0);
    // The reference and a walk line by line agree on every state.
    const auto states = entering(lines);
    const auto r = showAll(lines);
    for (std::size_t i = 0; i + 1 < lines.size(); ++i) {
        EXPECT_EQ(r[i].blockState, states[i + 1]) << i;
    }
}

TEST(S055_ListIndentation, TabIndentsToThePreviousSiblingsContentColumn) {
    EXPECT_EQ(target({u"- a", u"- b"}, false), 2U);
    EXPECT_EQ(target({u"-   a", u"- b"}, false), 4U);
    EXPECT_EQ(target({u"10. a", u"11. b"}, false), 4U);
    EXPECT_EQ(target({u"- a", u"1. b"}, false), 2U);
    EXPECT_EQ(target({u"- [ ] a", u"- [ ] b"}, false), 2U);
    EXPECT_EQ(target({u"- a", u"  - b", u"  - c"}, false), 4U);
    EXPECT_EQ(target({u"- a", u"  - b", u"    c", u"  - d"}, false), 4U);
    EXPECT_EQ(target({u"- a"}, false), std::nullopt);  // no previous sibling
    EXPECT_EQ(target({u"- a", u"  - b"}, false), std::nullopt);
    EXPECT_EQ(target({u"text"}, false), std::nullopt);  // no item
}

TEST(S055_ListIndentation, ShiftTabOutdentsToTheParent) {
    EXPECT_EQ(target({u"- a", u"  - b"}, true), 0U);
    EXPECT_EQ(target({u"- a", u"  - b", u"    - c"}, true), 2U);
    EXPECT_EQ(target({u" - a", u"   - b"}, true), 1U);
    EXPECT_EQ(target({u"1. a", u"   - b"}, true), 0U);
    EXPECT_EQ(target({u"- a"}, true), std::nullopt);  // top level
    EXPECT_EQ(target({u"- a", u" - b"}, true), std::nullopt);
}

TEST(S055_ListIndentation, WithIndentReplacesTheLeadingBlanks) {
    EXPECT_EQ(withIndent(u"- b", 2), u"  - b");
    EXPECT_EQ(withIndent(u"    - b", 2), u"  - b");
    EXPECT_EQ(withIndent(u"\t- b", 0), u"- b");
    EXPECT_EQ(withIndent(u"  1. b", 4), u"    1. b");
}

TEST(S055_ListIndentation, EnterOnAnEmptyChildOutdentsToTheParent) {
    // Enter on an empty nested item moves it as Shift+Tab does (S003, S053).
    EXPECT_EQ(target({u"1. a", u"   - "}, true), 0U);
    EXPECT_EQ(target({u"- a", u"  - b", u"    - "}, true), 2U);
}

// Defect D3 of the audit of S050-S055: wrapped lines of an item hang at its first visible text
// character. While the markers at the start of the text are concealed (`**`), that lies after them;
// revealed, at the content column.
TEST(S055_ListIndentation, WrappedLinesHangAtTheFirstVisibleCharacter) {
    using hitokoto::test::show;
    EXPECT_EQ(show(u"- **bold** text").wrapIndent, 4U);
    EXPECT_EQ(show(u"- **bold** text", true).wrapIndent, 2U);
    EXPECT_EQ(show(u"9. **Legieren:** Butter").wrapIndent, 5U);
    EXPECT_EQ(show(u"9. **Legieren:** Butter", true).wrapIndent, 3U);
    EXPECT_EQ(show(u"- [ ] **milk** now").wrapIndent, 8U);
    EXPECT_EQ(show(u"- [ ] **milk** now", true).wrapIndent, 6U);  // after the box, which is never shown (S052)
    EXPECT_EQ(show(u"- *a* b").wrapIndent, 3U);
    EXPECT_EQ(show(u"- plain").wrapIndent, 2U);
    // A paragraph inside an item likewise.
    const auto r = registry().renderDocument(Lines{u"- a", u"", u"  **b** c"});
    EXPECT_EQ(r[2].wrapIndent, 4U);
}
