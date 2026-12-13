// SPDX-License-Identifier: GPL-3.0-or-later
#include "list_editing.hpp"

#include "hitokoto/core/bullet.hpp"
#include "hitokoto/core/list_indent.hpp"
#include "hitokoto/core/ordered_list.hpp"
#include "hitokoto/core/task.hpp"
#include "qt_bridge.hpp"

#include <QTextBlock>
#include <QTextDocument>

#include <algorithm>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

namespace hitokoto::ui {

namespace {

/// The lines of `document` for the core's renumbering, read block by block as it walks.
core::LineAt linesOf(const QTextDocument* document) {
    return [document](std::size_t i) -> std::optional<std::u16string> {
        if (i > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
            return std::nullopt;
        }
        const QTextBlock block = document->findBlockByNumber(static_cast<int>(i));
        if (!block.isValid()) {
            return std::nullopt;
        }
        return block.text().toStdU16String();
    };
}

/// Rewrites the numbers the core asks for (S053). Each edit replaces digits within one line, so the
/// positions of the others stay valid; cursors in the document move with the text.
void applyNumberEdits(QTextDocument* document, const std::vector<core::NumberEdit>& edits) {
    for (const auto& edit : edits) {
        const QTextBlock block = document->findBlockByNumber(static_cast<int>(edit.line));
        if (!block.isValid()) {
            continue;
        }
        QTextCursor digits(block);
        digits.setPosition(block.position() + static_cast<int>(edit.digits.start));
        digits.setPosition(block.position() + static_cast<int>(edit.digits.end()), QTextCursor::KeepAnchor);
        digits.insertText(QString::fromStdU16String(edit.text));
    }
}

/// Moves the item on `block` to the column core::listIndentTarget gives for `entering` (S055),
/// replacing its leading blanks only; returns how far the text after them moved (0: it stays).
int reindent(const QTextBlock& block, bool outdent, const core::BlockState& entering) {
    const QString line = block.text();
    const auto target = core::listIndentTarget(entering, view(line), outdent);
    if (!target.has_value()) {
        return 0;
    }
    qsizetype leading = 0;
    while (leading < line.size() && (line[leading] == QLatin1Char(' ') || line[leading] == QLatin1Char('\t'))) {
        ++leading;
    }
    QTextCursor blanks(block);
    blanks.setPosition(block.position() + static_cast<int>(leading), QTextCursor::KeepAnchor);
    blanks.insertText(QString(static_cast<qsizetype>(*target), QLatin1Char(' ')));
    return static_cast<int>(*target) - static_cast<int>(leading);
}

/// Reindents `block` and, if it is an ordered item that moved, renumbers the lists it left and
/// joined (S053, decision 5).
int reindentAndRenumber(const QTextBlock& block, bool outdent, const core::BlockState& entering) {
    const auto before = core::parseOrderedLine(view(block.text()));
    const int moved = reindent(block, outdent, entering);
    if (before.has_value() && moved != 0) {
        QTextDocument* document = QTextCursor(block).document();
        applyNumberEdits(
            document, core::renumberAfterReindent(
                          linesOf(document), static_cast<std::size_t>(block.blockNumber()), before->column,
                          before->delimiter, outdent ? core::ReindentKind::Outdented : core::ReindentKind::Indented));
    }
    return moved;
}

}  // namespace

void endStepAtCaret(const QTextCursor& edit, int caret) {
    // A blank written at the caret and removed again: the last change is a removal at the caret.
    // Not the other way round: a step that ends with an insertion before the caret would take the
    // letters typed after it into its undo step (Qt merges an insertion into one that ends there).
    QTextCursor again(edit.document());
    again.setPosition(caret);
    again.insertText(QStringLiteral(" "));
    again.setPosition(caret);
    again.setPosition(caret + 1, QTextCursor::KeepAnchor);
    again.removeSelectedText();
}

ListEditing::ListEditing(std::function<bool(const QTextBlock&)> inCodeBlock,
                         std::function<core::BlockState(const QTextBlock&)> stateBefore)
    : inCodeBlock_(std::move(inCodeBlock)), stateBefore_(std::move(stateBefore)) {}

bool ListEditing::isListLine(const QTextBlock& block) const {
    // The text is held here: a view of the temporary block.text() would outlive it.
    const QString text = block.text();
    const auto line = view(text);
    return (core::parseBulletLine(line).has_value() || core::parseOrderedLine(line).has_value()) &&
           !inCodeBlock_(block);
}

ListEditing::Outcome ListEditing::enter(QTextCursor& cursor) const {
    if (core::parseOrderedLine(view(cursor.block().text())).has_value() && !inCodeBlock_(cursor.block())) {
        return enterOrdered(cursor);
    }
    QTextBlock block = cursor.block();
    const auto info = core::parseBulletLine(view(block.text()));
    if (!info.has_value() || inCodeBlock_(block)) {
        return Outcome::None;
    }

    if (cursor.hasSelection()) {
        cursor.removeSelectedText();
        block = cursor.block();
    }

    const int posInBlock = cursor.positionInBlock();
    // S052: a task item continues with an unchecked box and counts as empty without text after it.
    const auto task = core::parseTaskLine(view(block.text()));
    const bool isEmpty = task.has_value() ? task->isEmpty : info->isEmpty;
    const auto prefixLength = task.has_value() ? task->contentStart : info->prefixLength;

    if (isEmpty) {
        // S055: a nested item moves to its parent's column, as Shift+Tab moves it.
        const auto parent = core::listIndentTarget(stateBefore_(block), view(block.text()), true);
        cursor.beginEditBlock();
        cursor.movePosition(QTextCursor::StartOfBlock);
        cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        if (parent.has_value()) {
            cursor.insertText(toQString(core::withIndent(view(block.text()), *parent)));
        } else {
            cursor.removeSelectedText();
        }
        endStepAtCaret(cursor, cursor.position());
        cursor.endEditBlock();
        return Outcome::CaretPlaced;
    }

    if (posInBlock >= static_cast<int>(prefixLength)) {
        cursor.beginEditBlock();
        const QString prefix = task.has_value() ? toQString(core::continuedTaskPrefix(view(block.text())))
                                                : block.text().left(static_cast<qsizetype>(info->prefixLength));
        cursor.insertText(QLatin1Char('\n') + prefix);
        endStepAtCaret(cursor, cursor.position());
        cursor.endEditBlock();
        return Outcome::CaretPlaced;
    }

    return Outcome::None;
}

ListEditing::Outcome ListEditing::enterOrdered(QTextCursor& cursor) const {
    // The selection is removed in the same undo step as the rest, so it is opened first.
    cursor.beginEditBlock();
    if (cursor.hasSelection()) {
        cursor.removeSelectedText();
    }
    const QTextBlock block = cursor.block();
    const QString line = block.text();
    const auto info = core::parseOrderedLine(view(line));
    if (!info.has_value()) {
        cursor.endEditBlock();
        return Outcome::CaretPlaced;  // the selection reached into the marker; it is gone
    }
    QTextDocument* document = cursor.document();
    const auto index = static_cast<std::size_t>(block.blockNumber());

    if (info->isEmpty) {
        // Moves a nested item to its parent's column (S055), or removes the marker of a top-level
        // item (S003); then renumbers what that changed (S053, decision 4).
        const auto parent = core::listIndentTarget(stateBefore_(block), view(line), true);
        cursor.movePosition(QTextCursor::StartOfBlock);
        cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        const bool nested = parent.has_value();
        cursor.insertText(nested ? toQString(core::withIndent(view(line), *parent)) : QString());
        applyNumberEdits(document, core::renumberAfterReindent(
                                       linesOf(document), index, info->column, info->delimiter,
                                       nested ? core::ReindentKind::Outdented : core::ReindentKind::Removed));
        endStepAtCaret(cursor, cursor.position());
        cursor.endEditBlock();
        return Outcome::CaretPlaced;
    }

    if (cursor.positionInBlock() < static_cast<int>(info->prefixLength)) {
        cursor.endEditBlock();
        return Outcome::None;
    }
    cursor.insertText(QLatin1Char('\n') + toQString(core::nextOrderedPrefix(view(line), *info)));
    applyNumberEdits(document, core::renumberOrderedList(linesOf(document), index + 1U));
    endStepAtCaret(cursor, cursor.position());
    cursor.endEditBlock();
    return Outcome::CaretPlaced;
}

ListEditing::Outcome ListEditing::tab(QTextCursor& cursor, bool outdent) const {
    const QTextDocument* document = cursor.document();
    const int startPos = cursor.selectionStart();
    const int endPos = cursor.selectionEnd();
    QTextBlock startBlock = document->findBlock(startPos);
    QTextBlock endBlock = document->findBlock(endPos);
    if (endPos > startPos && endBlock.position() == endPos) {
        endBlock = endBlock.previous();
    }

    if (!startBlock.isValid() || !endBlock.isValid()) {
        return Outcome::None;
    }

    if (startBlock == endBlock) {
        if (!isListLine(startBlock)) {
            return Outcome::None;
        }
        const core::BlockState entering = stateBefore_(startBlock);
        cursor.beginEditBlock();
        const auto before = core::parseOrderedLine(view(startBlock.text()));
        const int oldPos = cursor.position();
        const int moved = reindent(startBlock, outdent, entering);
        if (moved != 0) {
            cursor.setPosition(std::max(startBlock.position(), oldPos + moved));
        }
        // Renumbering after the caret is placed: the caret then moves with the digits it follows.
        if (before.has_value() && moved != 0) {
            QTextDocument* doc = cursor.document();
            applyNumberEdits(
                doc, core::renumberAfterReindent(
                         linesOf(doc), static_cast<std::size_t>(startBlock.blockNumber()), before->column,
                         before->delimiter, outdent ? core::ReindentKind::Outdented : core::ReindentKind::Indented));
        }
        endStepAtCaret(cursor, cursor.position());
        cursor.endEditBlock();
        return Outcome::CaretPlaced;
    }

    bool anyItem = false;
    for (QTextBlock b = startBlock; b.isValid() && b.blockNumber() <= endBlock.blockNumber(); b = b.next()) {
        if (isListLine(b)) {
            anyItem = true;
            break;
        }
    }
    if (!anyItem) {
        return Outcome::None;
    }

    // Every line moves by the states before any of them changed: each item of a selection keeps
    // its place among the others (S055).
    std::vector<std::pair<int, core::BlockState>> items;
    for (QTextBlock b = startBlock; b.isValid() && b.blockNumber() <= endBlock.blockNumber(); b = b.next()) {
        if (isListLine(b)) {
            items.emplace_back(b.blockNumber(), stateBefore_(b));
        }
    }
    QTextDocument* doc = cursor.document();
    cursor.beginEditBlock();
    for (const auto& [number, entering] : items) {
        (void)reindentAndRenumber(doc->findBlockByNumber(number), outdent, entering);
    }
    endStepAtCaret(cursor, cursor.position());
    cursor.endEditBlock();
    return Outcome::Edited;
}

}  // namespace hitokoto::ui
