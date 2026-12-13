// SPDX-License-Identifier: GPL-3.0-or-later
// S003: bullets render as dots through the same element mechanism as headings.
#include "hitokoto/core/bullet.hpp"
#include "hitokoto/core/markdown.hpp"

#include "support.hpp"

#include <gtest/gtest.h>

#include <string>
#include <string_view>
#include <vector>

using namespace hitokoto::core;

namespace {
using hitokoto::test::registry;
using hitokoto::test::show;

// A test-only element: proves that a new element is added without touching existing ones.
class ShoutElement final : public LineElement {
public:
    [[nodiscard]] std::optional<LineMatch> parse(std::u16string_view line) const override {
        if (line.size() >= 2 && line.substr(0, 2) == u"! ") {
            return LineMatch{{0, 2}, 0, 0};
        }
        return std::nullopt;
    }
    void render(std::u16string_view, const LineMatch& m, const LineContext&, LineRender& out) const override {
        out.hidden.push_back({m.marker, HideMode::Collapse});
    }
};

using hitokoto::test::narrow;
}  // namespace

TEST(S003_Bullets, DotReplacesMarkerWhenCursorElsewhere) {
    const auto r = show(u"- milk");
    EXPECT_EQ(r.headingLevel, 0);
    EXPECT_EQ(r.hidden, (std::vector<HiddenRange>{{{0, 1}, HideMode::KeepSpace}}));
    EXPECT_EQ(r.decorations, (std::vector<Decoration>{{DecorationKind::Bullet, 0, 0}}));
    EXPECT_TRUE(r.runs.empty());
}

TEST(S003_Bullets, RawMarkerOnCursorLine) {
    const auto r = show(u"- milk", true);
    EXPECT_TRUE(r.hidden.empty());
    EXPECT_TRUE(r.decorations.empty());
    EXPECT_EQ(r.runs, (std::vector<StyleRun>{{{0, 1}, Role::Marker, 0}}));
}

TEST(S003_Bullets, AllThreeMarkers) {
    for (std::u16string_view line : {u"- a", u"* a", u"+ a", u"-", u"-\ta"}) {
        EXPECT_EQ(show(line).decorations.size(), 1u) << narrow(line);
    }
}

// Changed by S055: the depth follows the content columns of the items above, not the indentation
// divided by 2; an indented item without a parent is at the top level.
TEST(S003_Bullets, IndentationIsNestingDepth) {
    EXPECT_EQ(show(u"  - a").decorations.at(0), (Decoration{DecorationKind::Bullet, 2, 0}));
    EXPECT_EQ(show(u"\t+ a").decorations.at(0), (Decoration{DecorationKind::Bullet, 1, 0}));
    const std::vector<std::u16string> lines{u"- a", u"  - b", u"    * c", u"\t\t+ d"};
    const auto r = registry().renderDocument(lines);
    EXPECT_EQ(r[1].decorations.at(0), (Decoration{DecorationKind::Bullet, 2, 1}));
    EXPECT_EQ(r[2].decorations.at(0), (Decoration{DecorationKind::Bullet, 4, 2}));
    EXPECT_EQ(r[3].decorations.at(0), (Decoration{DecorationKind::Bullet, 2, 3}));
}

TEST(S003_Bullets, WrapIndentPointsToContentStart) {
    EXPECT_EQ(show(u"- milk").wrapIndent, 2u);
    EXPECT_EQ(show(u"- milk", true).wrapIndent, 2u);
    EXPECT_EQ(show(u"  - milk").wrapIndent, 4u);
    EXPECT_EQ(show(u"    * item").wrapIndent, 6u);
    EXPECT_EQ(show(u"-   three spaces").wrapIndent, 4u);
    EXPECT_EQ(show(u"plain text").wrapIndent, 0u);
    // S056: a concealed heading wraps under its text; a revealed one at the margin.
    EXPECT_EQ(show(u"# Heading", true).wrapIndent, 0u);
}

TEST(S003_Bullets, ParseBulletLineIdentifiesPrefixAndEmptyState) {
    EXPECT_EQ(parseBulletLine(u"- milk"), (BulletLineInfo{2, 0, u'-', false}));
    EXPECT_EQ(parseBulletLine(u"  * foo bar"), (BulletLineInfo{4, 2, u'*', false}));
    EXPECT_EQ(parseBulletLine(u"- "), (BulletLineInfo{2, 0, u'-', true}));

    const auto empty2 = parseBulletLine(u"    +   ");
    // Explicit branch for bugprone-unchecked-optional-access (it ignores ASSERT_TRUE and flags value()).
    if (!empty2) {
        FAIL() << "expected a bullet line";
    }
    EXPECT_EQ(empty2->markerChar, 4u);
    EXPECT_EQ(empty2->marker, u'+');
    EXPECT_TRUE(empty2->isEmpty);

    EXPECT_FALSE(parseBulletLine(u"plain text").has_value());
    EXPECT_FALSE(parseBulletLine(u"# Heading").has_value());
    EXPECT_FALSE(parseBulletLine(u"---").has_value());
}

TEST(S003_Bullets, IndentAndOutdentBulletLine) {
    EXPECT_EQ(indentBulletLine(u"- milk"), u"  - milk");
    EXPECT_EQ(indentBulletLine(u"  * milk"), u"    * milk");

    EXPECT_EQ(outdentBulletLine(u"    * milk"), u"  * milk");
    EXPECT_EQ(outdentBulletLine(u"  - milk"), u"- milk");
    EXPECT_EQ(outdentBulletLine(u"- milk"), u"- milk");
    EXPECT_EQ(outdentBulletLine(u"\t+ milk"), u"+ milk");
    EXPECT_EQ(outdentBulletLine(u" + milk"), u"+ milk");
}

TEST(S003_Bullets, NonItemsArePlainText) {
    for (std::u16string_view line : {u"-x", u"--", u"a - b", u"+1"}) {
        EXPECT_TRUE(show(line).empty()) << narrow(line);
    }
    // Thematic breaks are no items; since S023 they render as a horizontal line.
    for (std::u16string_view line : {u"---", u"- - -", u"* * *", u"***", u"___"}) {
        EXPECT_TRUE(show(line).decorations.empty()) << narrow(line);
        EXPECT_EQ(show(line).headingLevel, 0) << narrow(line);
    }
}

TEST(S003_Bullets, HeadingAndBulletShareTheRegistry) {
    EXPECT_EQ(ElementRegistry::withBuiltins().size(), 4u)
        << "heading, task item (S052), bullet, ordered list item (S053)";
    EXPECT_EQ(show(u"# - not a bullet").headingLevel, 1);
    EXPECT_TRUE(show(u"# - not a bullet").decorations.empty());
}

TEST(S003_Bullets, NewElementIsAddedByRegistrationOnly) {
    ElementRegistry r = ElementRegistry::withBuiltins();
    r.add(std::make_unique<ShoutElement>());
    EXPECT_EQ(r.render(u"! hey", {false}).hidden.at(0).span, (Span{0, 2}));
    EXPECT_EQ(r.render(u"- milk", {false}).decorations.size(), 1u) << "existing elements unaffected";
}
