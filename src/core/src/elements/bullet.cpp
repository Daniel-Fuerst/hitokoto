// SPDX-License-Identifier: GPL-3.0-or-later
// S003: bullet list items ('-', '*', '+'). Indentation is treated as nesting depth; there are
// no indented code blocks in this version. Thematic breaks ("---", "* * *") are not items.
// S023: a bullet with text opens paragraph text at its content column (ADR 0006).
#include "hitokoto/core/bullet.hpp"
#include "hitokoto/core/markdown.hpp"

#include "../block_rules.hpp"

#include <algorithm>

namespace hitokoto::core {
namespace {

constexpr std::uint32_t kTabWidth = 4;
constexpr std::uint32_t kIndentPerLevel = 2;

using blocks::isBlank;

/// Content column of a bullet's paragraph text, or -1 if it has none.
std::int64_t contentColumn(std::u16string_view line, const LineMatch& match) noexcept {
    const std::uint32_t markerColumn = blocks::columnAfterBlanks(line, 0, 0);
    return blocks::paragraphColumnAfterMarker(line, match.markerChar + 1U, markerColumn + 1U);
}

class BulletElement final : public LineElement {
public:
    [[nodiscard]] std::optional<LineMatch> parse(std::u16string_view line) const override {
        std::size_t i = 0;
        std::uint32_t column = 0;
        while (i < line.size() && isBlank(line[i])) {
            column += line[i] == u'\t' ? kTabWidth - column % kTabWidth : 1;
            ++i;
        }
        if (i >= line.size() || (line[i] != u'-' && line[i] != u'*' && line[i] != u'+')) {
            return std::nullopt;
        }
        const std::size_t markerChar = i;
        ++i;
        if (i < line.size() && !isBlank(line[i])) {
            return std::nullopt;
        }
        if (blocks::isThematicBreakFrom(line, markerChar)) {
            return std::nullopt;  // at any indentation: a break inside an item is no item either
        }
        while (i < line.size() && isBlank(line[i])) {
            ++i;
        }
        LineMatch m;
        m.marker = Span{0, static_cast<std::uint32_t>(i)};
        m.markerChar = static_cast<std::uint32_t>(markerChar);
        m.level = static_cast<std::uint8_t>(std::min<std::uint32_t>(column / kIndentPerLevel, 255));
        m.listContent = blocks::listContentColumn(line, markerChar + 1U, column + 1U);
        return m;
    }

    [[nodiscard]] ParagraphRole paragraphRole(std::u16string_view line,
                                              const LineMatch& match) const noexcept override {
        // CommonMark 5.2: the content column is after the marker and one to four columns of
        // padding; with five or more the text is indented code inside the item.
        const std::int64_t column = contentColumn(line, match);
        if (column < 0) {
            return {};
        }
        return {ParagraphRole::Kind::Opens, static_cast<std::uint32_t>(column)};
    }

    [[nodiscard]] bool startsAfterParagraph(std::u16string_view line, const LineMatch& match,
                                            bool lazy) const noexcept override {
        // An empty item may not interrupt a paragraph (CommonMark 5.2); outside the paragraph's
        // container (a lazy line) it starts a list. S050 deviates: a marker followed by a blank
        // (`- `, what Enter and Tab write) starts an empty item, so that indenting a new bullet
        // under a bullet with text does not continue (or underline) that text while typing.
        const std::u16string_view rest = line.substr(match.markerChar + 1U);
        return lazy || !rest.empty();
    }

    void render(std::u16string_view /*line*/, const LineMatch& match, const LineContext& context,
                LineRender& out) const override {
        const Span markerChar{match.markerChar, 1};
        if (context.revealed) {
            out.runs.push_back({markerChar, Role::Marker, 0});
        } else {
            out.hidden.push_back({markerChar, HideMode::KeepSpace});
            out.decorations.push_back({DecorationKind::Bullet, match.markerChar, match.level});
        }
        out.wrapIndent = match.marker.end();
    }
};

}  // namespace

std::unique_ptr<LineElement> makeBulletElement() {
    return std::make_unique<BulletElement>();
}

std::optional<BulletLineInfo> parseBulletLine(std::u16string_view line) {
    BulletElement element;
    const auto match = element.parse(line);
    if (!match.has_value()) {
        return std::nullopt;
    }
    const std::size_t contentStart = match->marker.end();
    const std::u16string_view content = line.substr(contentStart);
    const bool empty = std::all_of(content.begin(), content.end(), isBlank);
    return BulletLineInfo{
        .prefixLength = match->marker.end(),
        .markerChar = match->markerChar,
        .marker = line[match->markerChar],
        .isEmpty = empty,
    };
}

std::u16string indentBulletLine(std::u16string_view line) {
    return std::u16string(u"  ") + std::u16string(line);
}

std::u16string outdentBulletLine(std::u16string_view line) {
    if (line.size() >= 2 && line.substr(0, 2) == u"  ") {
        return std::u16string(line.substr(2));
    }
    if (!line.empty() && (line.front() == u' ' || line.front() == u'\t')) {
        return std::u16string(line.substr(1));
    }
    return std::u16string(line);
}

}  // namespace hitokoto::core
