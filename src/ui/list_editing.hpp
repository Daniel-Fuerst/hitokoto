// SPDX-License-Identifier: GPL-3.0-or-later
// S003: Enter, Tab and Shift+Tab in bullet items, as edits through a cursor of the document. The
// core says what a bullet line is and how it is indented (bullet.hpp); this applies that to the
// lines at a cursor, each key one undo step. S053: the same for ordered items (ordered_list.hpp),
// which also renumber the lists they change, in the same undo step. S055: Tab, Shift+Tab and Enter
// on an empty nested item move an item to the content column of its previous sibling or to the
// marker column of its parent (list_indent.hpp), read from the block state above the line.
#pragma once

#include "hitokoto/core/markdown.hpp"

#include <QTextCursor>

#include <functional>

class QTextBlock;

namespace hitokoto::ui {

/// Ends the open edit step of the document of `edit` with a change at `caret` that leaves the text
/// as it is. Qt puts the caret after a redo where the step's last change happened, which for a list
/// edit can be the indentation or another line's number; this puts it where the key put it (defect
/// D1 of the S050-S055 audit).
void endStepAtCaret(const QTextCursor& edit, int caret);

class ListEditing {
public:
    /// What a key did.
    enum class Outcome {
        None,         ///< not a key for the list: the editor handles it as usual
        Edited,       ///< the lines changed; the caret moved with the text
        CaretPlaced,  ///< the lines changed; `cursor` holds the caret to set
    };

    /// `inCodeBlock` tells whether a block is a line of a fenced code block, where a bullet line
    /// is code and these keys are not list keys; `stateBefore` gives the block state entering a
    /// block (the list items open above it, S055).
    ListEditing(std::function<bool(const QTextBlock&)> inCodeBlock,
                std::function<core::BlockState(const QTextBlock&)> stateBefore);

    /// Enter in a bullet or ordered item: continues the list with the item's prefix (an ordered
    /// item with the next number), or ends it on an empty item (outdents a nested item to its
    /// parent's column, or removes the marker of a top-level item). Ordered lists are renumbered
    /// after it. `cursor` is the caret.
    [[nodiscard]] Outcome enter(QTextCursor& cursor) const;
    /// Tab (`outdent` false) or Shift+Tab on the list lines of `cursor`'s selection: each moves to
    /// the column core::listIndentTarget says, from the states before any of them changed (an
    /// ordered item is then renumbered). An item that has no previous sibling (Tab) or no parent
    /// (Shift+Tab) stays.
    [[nodiscard]] Outcome tab(QTextCursor& cursor, bool outdent) const;

private:
    [[nodiscard]] bool isListLine(const QTextBlock& block) const;
    [[nodiscard]] Outcome enterOrdered(QTextCursor& cursor) const;

    std::function<bool(const QTextBlock&)> inCodeBlock_;
    std::function<core::BlockState(const QTextBlock&)> stateBefore_;
};

}  // namespace hitokoto::ui
