// SPDX-License-Identifier: GPL-3.0-or-later
// S056: the wrapped lines of a heading start where its visible text starts: after the concealed
// `#` markers (and markers concealed right after them), at the margin while the line is revealed.
#include "hitokoto/core/markdown.hpp"

#include "support.hpp"

#include <gtest/gtest.h>

using namespace hitokoto::core;

namespace {
using hitokoto::test::show;
}  // namespace

TEST(S056_HeadingWrapIndent, ConcealedHeadingWrapsUnderItsText) {
    EXPECT_EQ(show(u"## Rote-Vinaigrette").wrapIndent, 3U);
    EXPECT_EQ(show(u"# A").wrapIndent, 2U);
    EXPECT_EQ(show(u"###   spaced").wrapIndent, 6U);
    EXPECT_EQ(show(u"## **bold** title").wrapIndent, 5U);
}

TEST(S056_HeadingWrapIndent, RevealedHeadingWrapsAtTheMargin) {
    EXPECT_EQ(show(u"## Rote-Vinaigrette", true).wrapIndent, 0U);
    EXPECT_EQ(show(u"## **bold** title", true).wrapIndent, 0U);
}

TEST(S056_HeadingWrapIndent, HeadingsAreNoListLines) {
    // The wrap indent does not put a heading at the list indent.
    EXPECT_FALSE(show(u"## Title").listLine);
    EXPECT_EQ(show(u"##").wrapIndent, 0U);  // nothing to wrap under
}
