// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "hitokoto/core/markdown.hpp"
#include "hitokoto/core/text_codec.hpp"

#include <QTextBlockUserData>

#include <cstdint>
#include <optional>

namespace hitokoto::ui {

/// Per-block metadata that a block's text and user state cannot hold. A block carries it only
/// while there is something to keep: a line ending that differs from the file's majority
/// (ADR 0002), an open multi-line block after the line (BlockStyler), a height the block
/// reserves for an embedded widget (BlockLayout, S019), or space above or below its lines (the
/// margin of a code block panel, S021). Most blocks carry none.
class BlockData final : public QTextBlockUserData {
public:
    std::optional<core::LineEnding> ending;
    core::BlockState blockState;  ///< state after this line; only meaningful while `holdsState`
    bool holdsState = false;      ///< the state is kept here: a block or list items are open after the line
    double reservedHeight = 0;    ///< > 0: the block is this many pixels high, its text not drawn
    double spaceAbove = 0;        ///< pixels above the first line, part of the block's height
    double spaceBelow = 0;        ///< pixels below the last line, part of the block's height
    int wrapIndent = 0;           ///< columns to indent continuation lines (hanging indent, S003)
    // S055: where the line stands in a list, as the styler last rendered it.
    std::uint8_t itemDepth = 0;      ///< 1 + nesting depth of a list item line; 0 = none
    std::uint32_t contentChars = 0;  ///< list item: characters up to its content column
    bool listLine = false;           ///< the line starts at the list indent (BlockLayout)
    double hangOffset = -1;          ///< >= 0: window-wrapped lines start this far right of the line start
    /// List item: its content column and its text measured for the lines that align to them, none
    /// while no line did. A restyle that changes them restyles those lines (defect D2 of the S050-S055
    /// audit: a child did not follow a prefix that changed its width but not the block state).
    std::optional<double> contentOffset;
    std::optional<double> textOffset;
    // S053, decision 8: an ordered item's number column, as the styler last rendered it, and how
    // far its number moves right so that it ends in that column.
    std::uint8_t numberColumn = 0;
    double numberPad = 0;

    [[nodiscard]] bool empty() const noexcept {
        return !ending && !holdsState && reservedHeight <= 0 && spaceAbove <= 0 && spaceBelow <= 0 && wrapIndent <= 0 &&
               itemDepth == 0 && !listLine && hangOffset < 0 && numberPad <= 0;
    }
};

}  // namespace hitokoto::ui
