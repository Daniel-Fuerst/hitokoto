// SPDX-License-Identifier: GPL-3.0-or-later
// S055: lines that belong to a list item stand under its text, revealed or not; nested items stand
// under their parent's content column; the list indent comes from the theme; Tab and Shift+Tab
// move an item by the content column.
#include "find_bar.hpp"
#include "find_controller.hpp"
#include "ui_test_support.hpp"

#include <QLineEdit>

#include <QAccessible>
#include <QAccessibleTextInterface>
#include <QFontDatabase>

using namespace hitokoto;

namespace {
QTextBlock blockAt(ui::EditorWidget* editor, int number) {
    return editor->document()->findBlockByNumber(number);
}

/// The x where the character at `column` of block `number` is drawn.
qreal xAt(ui::EditorWidget* editor, int number, int column) {
    const QTextBlock block = blockAt(editor, number);
    editor->blockLayout()->ensureBlockLayout(block);
    const QTextLayout* layout = block.layout();
    const QTextLine line = layout->lineForTextPosition(column);
    return line.isValid() ? line.cursorToX(column) : -1;
}

/// The x where visual line `line` of block `number` starts.
qreal lineX(ui::EditorWidget* editor, int number, int line) {
    const QTextBlock block = blockAt(editor, number);
    editor->blockLayout()->ensureBlockLayout(block);
    return block.layout()->lineCount() > line ? block.layout()->lineAt(line).x() : -1;
}

/// Opens `text` with the caret on line `caret` and lets the styler finish.
void openWithCaret(test::Fixture& f, const QByteArray& text, int caret) {
    QVERIFY(f.open(f.writeFile(QStringLiteral("l.md"), text)));
    f.placeCaret(caret);
    f.settle();
}

constexpr qreal kPixel = 1.0;
}  // namespace

class tst_s055_list_indentation : public QObject {
    Q_OBJECT
private slots:
    // Scenario "The reported bullet, revealed".
    void revealedContinuationLinesStandUnderTheItemsText() {
        test::Fixture f;
        openWithCaret(f, "- (manuell, VPN), **nie durch einen\n  Agenten**. Kontrolle\n  bleibt.\nother\n\nend\n", 1);
        auto* e = f.editor();
        const qreal text = xAt(e, 0, 2);
        QVERIFY(std::abs(xAt(e, 1, 2) - text) <= kPixel);
        QVERIFY(std::abs(xAt(e, 2, 2) - text) <= kPixel);
        QVERIFY2(xAt(e, 1, 0) < xAt(e, 1, 1) && xAt(e, 1, 1) < xAt(e, 1, 2), "the spaces stay, one caret step each");
        QVERIFY(test::formatAt(blockAt(e, 1), 0).foreground().color().alpha() != 0);
        QVERIFY(test::differenceFromTheReference(e).isEmpty());
    }

    // The same in a fixed-width font, where every space is as wide as every marker character.
    void revealedContinuationLinesAlignInAFixedWidthFont() {
        test::Fixture f;
        auto theme = core::builtinTheme(core::ColorScheme::Light);
        theme.editorFontFamily = QFontDatabase::systemFont(QFontDatabase::FixedFont).family().toStdString();
        f.window->applyTheme(theme);
        openWithCaret(f, "- a\n  b\n10. c\n    d\n", 1);
        auto* e = f.editor();
        QVERIFY(std::abs(xAt(e, 1, 2) - xAt(e, 0, 2)) <= kPixel);
        f.placeCaret(3);
        f.settle();
        QVERIFY(std::abs(xAt(e, 3, 4) - xAt(e, 2, 4)) <= kPixel);
    }

    // S009 on a line whose leading spaces are widened: the caret steps through each space, Home
    // and End reach the ends of the source line, a click at the item's text lands before the text,
    // the input method writes at the caret, and screen readers read the source.
    void caretClicksInputMethodAndScreenReadersOnWidenedSpaces() {
        test::Fixture f;
        openWithCaret(f, "10. a\n    bcd\n\nend\n", 1);
        auto* e = f.editor();
        const QTextBlock line = blockAt(e, 1);
        f.placeCaret(1, 0);
        for (int column = 1; column <= 4; ++column) {
            test::keyClick(e, Qt::Key_Right);
            f.settle();
            QCOMPARE(e->textCursor().positionInBlock(), column);
        }
        test::keyClick(e, Qt::Key_End);
        QCOMPARE(e->textCursor().positionInBlock(), 7);
        test::keyClick(e, Qt::Key_Home);
        QCOMPARE(e->textCursor().positionInBlock(), 0);
        // Just right of where the item's text starts, on the continuation line.
        QTextCursor itemText(blockAt(e, 0));
        itemText.setPosition(itemText.position() + 4);
        QTest::mouseClick(e->viewport(), Qt::LeftButton, {},
                          QPoint(e->cursorRect(itemText).left() + 1, e->cursorRect(QTextCursor(line)).center().y()));
        QCOMPARE(e->textCursor().block().blockNumber(), 1);
        QCOMPARE(e->textCursor().positionInBlock(), 4);
        // The input method's pre-edit shows at the caret, and its commit lands in the source.
        f.placeCaret(1, 4);
        f.settle();
        const QRect caret = e->cursorRect();
        QInputMethodEvent preedit(QStringLiteral("あ"), {});
        QCoreApplication::sendEvent(e, &preedit);
        f.settle();
        const QRect imeRect = e->inputMethodQuery(Qt::ImCursorRectangle).toRect();
        // Qt reports the rectangle after the pre-edit text, as in tst_s009_concealment.
        QVERIFY(std::abs(imeRect.center().y() - caret.center().y()) <= caret.height());
        QVERIFY(imeRect.left() >= caret.left());
        QInputMethodEvent commit;
        commit.setCommitString(QStringLiteral("\u03b1"));
        QCoreApplication::sendEvent(e, &commit);
        f.settle();
        QCOMPARE(blockAt(e, 1).text(), QStringLiteral("    \u03b1bcd"));
        QVERIFY(std::abs(xAt(e, 1, 4) - xAt(e, 0, 4)) <= kPixel);
        QAccessibleInterface* iface = QAccessible::queryAccessibleInterface(e);
        QVERIFY(iface != nullptr && iface->textInterface() != nullptr);
        int start = -1;
        int end = -1;
        QVERIFY(iface->textInterface()
                    ->textAtOffset(8, QAccessible::LineBoundary, &start, &end)
                    .startsWith(QStringLiteral("    \u03b1bcd")));
    }

    // Scenario "Every kind of item, revealed".
    void everyKindOfItemAlignsItsContinuationLines() {
        for (const auto& [text, textColumn, lineColumn] :
             {std::tuple{"1. a\n   b\n", 3, 3}, std::tuple{"10. a\n    b\n", 4, 4}, std::tuple{"- [ ] a\n  b\n", 6, 2},
              std::tuple{"-   a\n    b\n", 4, 4}, std::tuple{"- x\n  - a\n    b\n", 4, 4}}) {
            test::Fixture f;
            const QByteArray bytes(text);
            const int last = static_cast<int>(bytes.count('\n')) - 1;
            openWithCaret(f, bytes, last);
            const qreal want = xAt(f.editor(), last - 1, textColumn);
            const qreal got = xAt(f.editor(), last, lineColumn);
            QVERIFY2(std::abs(got - want) <= kPixel,
                     qPrintable(QStringLiteral("%1: %2 vs %3").arg(text).arg(got).arg(want)));
        }
    }

    void lazyLineStartsAtTheMarkerAndHangsAtTheText() {
        test::Fixture f;
        QByteArray lazy = "* a\n";
        for (int i = 0; i < 60; ++i)
            lazy += "word ";
        lazy += "\n";
        openWithCaret(f, lazy, 1);
        auto* e = f.editor();
        QVERIFY(std::abs(lineX(e, 1, 0) - lineX(e, 0, 0)) <= kPixel);
        QVERIFY(blockAt(e, 1).layout()->lineCount() > 1);
        QVERIFY(std::abs(lineX(e, 1, 1) - xAt(e, 0, 2)) <= kPixel);
    }

    // Scenario "Wrapped parts hang at the item's text".
    void wrappedPartsOfARevealedContinuationLineHangAtTheText() {
        test::Fixture f;
        QByteArray text = "- a\n  ";
        for (int i = 0; i < 60; ++i)
            text += "word ";
        text += "\n";
        openWithCaret(f, text, 1);
        auto* e = f.editor();
        QVERIFY(blockAt(e, 1).layout()->lineCount() > 1);
        QVERIFY(std::abs(lineX(e, 1, 1) - xAt(e, 0, 2)) <= kPixel);
    }

    // Scenario "Nesting by content column": the dot of a child under its parent's text.
    void childItemsStandUnderTheParentsText() {
        test::Fixture f;
        openWithCaret(f, "- a\n  - b\n    - c\n1. d\n   - e\n\nend\n", 6);
        auto* e = f.editor();
        QVERIFY(std::abs(xAt(e, 1, 2) - xAt(e, 0, 2)) <= kPixel);
        QVERIFY(std::abs(xAt(e, 2, 4) - xAt(e, 1, 4)) <= kPixel);
        QVERIFY(std::abs(xAt(e, 4, 3) - xAt(e, 3, 3)) <= kPixel);
        // The same with the caret on the child (revealed: `- ` instead of the dot).
        f.placeCaret(1);
        f.settle();
        QVERIFY(std::abs(xAt(e, 1, 2) - xAt(e, 0, 2)) <= kPixel);
        QVERIFY(test::differenceFromTheReference(e).isEmpty());
    }

    // Scenario "Paragraphs inside an item".
    void paragraphsInsideAnItemStandUnderItsText() {
        test::Fixture f;
        openWithCaret(f, "- a\n\n   b\n\nend\n", 4);
        auto* e = f.editor();
        QVERIFY(std::abs(xAt(e, 2, 3) - xAt(e, 0, 2)) <= kPixel);  // the third space is concealed
        f.placeCaret(2);
        f.settle();
        QVERIFY(std::abs(xAt(e, 2, 2) - xAt(e, 0, 2)) <= kPixel);
        QVERIFY(test::differenceFromTheReference(e).isEmpty());
    }

    // Scenario "Default indent from the theme".
    void listIndentComesFromTheTheme() {
        test::Fixture f;
        openWithCaret(f, "- a\n  - b\n\npara\n", 3);
        auto* e = f.editor();
        auto theme = core::builtinTheme(core::ColorScheme::Light);
        theme.list.indent = 0;
        f.window->applyTheme(theme);
        f.settle();
        QVERIFY(std::abs(lineX(e, 0, 0) - lineX(e, 3, 0)) <= kPixel);
        QVERIFY(std::abs(xAt(e, 1, 2) - xAt(e, 0, 2)) <= kPixel);
        theme.list.indent = 4;
        f.window->applyTheme(theme);
        f.settle();
        QVERIFY(lineX(e, 0, 0) > lineX(e, 3, 0) + 2);
        QVERIFY(std::abs(xAt(e, 1, 2) - xAt(e, 0, 2)) <= kPixel);
    }

    // Scenario "Tab and Shift+Tab".
    void tabAndShiftTabFollowTheContentColumn() {
        for (const auto& [text, line, column, backtab, want] :
             {std::tuple{"-   a\n- b\n", 1, 2, false, "-   a\n    - b\n"},
              std::tuple{"10. a\n11. b\n", 1, 4, false, "10. a\n    1. b\n"},
              std::tuple{"- a\n1. b\n", 1, 3, false, "- a\n  1. b\n"},
              std::tuple{"- [ ] a\n- [ ] b\n", 1, 6, false, "- [ ] a\n  - [ ] b\n"},
              std::tuple{"- a\n", 0, 2, false, "- a\n"},
              std::tuple{"- a\n  - b\n    - c\n", 2, 6, true, "- a\n  - b\n  - c\n"}}) {
            test::Fixture f;
            QVERIFY(f.open(f.writeFile(QStringLiteral("t.md"), text)));
            f.placeCaret(line, column);
            f.settle();
            const QString word = f.editor()->document()->findBlockByNumber(line).text().mid(column);
            test::keyClick(f.editor(), backtab ? Qt::Key_Backtab : Qt::Key_Tab);
            f.settle();
            QCOMPARE(f.editor()->toPlainText(), QString::fromLatin1(want));
            // The caret stays at the same character of the item's text.
            const QTextCursor c = f.editor()->textCursor();
            QCOMPARE(c.block().text().mid(c.positionInBlock()), word);
            // One undo step.
            f.editor()->undo();
            QCOMPARE(f.editor()->toPlainText(), QString::fromLatin1(text));
        }
    }

    // Scenario "Tab and Shift+Tab", "the caret stays at the same character", also after undo and
    // redo (audit defect D1).
    void redoOfTabAndShiftTabKeepsTheCaret() {
        for (const auto& [text, line, column, backtab] :
             {std::tuple{"- a\n- b\n", 1, 3, false}, std::tuple{"- a\n- \n", 1, 2, false},
              std::tuple{"- a\n  - b\n", 1, 5, true}, std::tuple{"- [ ] a\n- [ ] b\n", 1, 7, false}}) {
            test::Fixture f;
            QVERIFY(f.open(f.writeFile(QStringLiteral("t.md"), text)));
            f.placeCaret(line, column);
            f.settle();
            const QString difference = test::redoRestoresTheCaret(
                f, [&f, backtab] { test::keyClick(f.editor(), backtab ? Qt::Key_Backtab : Qt::Key_Tab); });
            QVERIFY2(difference.isEmpty(), qPrintable(QString::fromLatin1(text) + QStringLiteral(": ") + difference));
        }
    }

    // Scenario "Enter".
    void enterOnAnEmptyChildOutdentsToTheParent() {
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("e.md"), "1. a\n   - \n")));
        f.placeCaret(1, 5);
        test::keyClick(f.editor(), Qt::Key_Return);
        f.settle();
        QCOMPARE(f.editor()->toPlainText(), QStringLiteral("1. a\n- \n"));
    }

    // An edit of the parent's prefix moves the lines that align to it.
    void editingTheParentRestylesItsLines() {
        test::Fixture f;
        openWithCaret(f, "- a\n  b\n  c\n\nend\n", 1);
        auto* e = f.editor();
        f.placeCaret(0, 1);
        test::keyClicks(e, QStringLiteral("  "));  // "-   a": the content column moves to 4
        f.placeCaret(2);
        f.settle();
        QVERIFY(test::differenceFromTheReference(e).isEmpty());
        // `  c` is now lazy: it starts where the marker starts.
        QVERIFY(std::abs(lineX(e, 2, 0) - lineX(e, 0, 0)) <= kPixel);
    }

    // Known limit of the first version (fixed after the audit, defect D2): a child did not move when
    // only the pixel width of its parent's prefix changed, without a change of the block state.
    void childrenFollowAParentWhosePrefixChangesWidth() {
        {
            // Ticking a box restyles its item; the grandchild below follows.
            test::Fixture f;
            openWithCaret(f, "- [ ] a\n  - [x] b\n    1) c\n\nend\n", 4);
            auto* e = f.editor();
            QTest::mouseClick(e->viewport(), Qt::LeftButton, {}, e->checkboxRect(0).center().toPoint());
            f.settle();
            const QString difference = test::differenceFromTheReference(e);
            QVERIFY2(difference.isEmpty(), qPrintable(difference));
        }
        {
            // A revealed number drawn in another font is wider; the child moves with the text.
            test::Fixture f;
            auto theme = core::builtinTheme(core::ColorScheme::Light);
            theme.orderedList.weight = 900;
            theme.orderedList.fontFamily = QFontDatabase::systemFont(QFontDatabase::FixedFont).family().toStdString();
            f.window->applyTheme(theme);
            openWithCaret(f, "1. a\n   - b\n     - c\n\nend\n", 4);
            auto* e = f.editor();
            for (const int caret : {0, 4, 1, 4}) {
                f.placeCaret(caret);
                f.settle();
                QVERIFY2(std::abs(xAt(e, 1, 3) - xAt(e, 0, 3)) <= kPixel, qPrintable(QString::number(caret)));
                QVERIFY2(std::abs(xAt(e, 2, 5) - xAt(e, 1, 5)) <= kPixel, qPrintable(QString::number(caret)));
                QVERIFY(test::differenceFromTheReference(e).isEmpty());
            }
        }
    }

    // Defect D3 of the audit of S050-S055: wrapped lines of an item whose text starts with
    // concealed markers start under its first visible character, not about a pixel before it.
    void wrappedLinesStartUnderTheFirstVisibleCharacter() {
        QByteArray words;
        for (int i = 0; i < 40; ++i)
            words += "word ";
        test::Fixture f;
        openWithCaret(f,
                      "9. **Legieren:** " + words + "\n- **bold** " + words + "\n- **bold** start\n  " + words +
                          "\n- [ ] **task** " + words + "\n\nend\n",
                      6);
        auto* e = f.editor();
        for (const auto& [line, visible] : {std::pair{0, 5}, std::pair{1, 4}, std::pair{4, 8}}) {
            QVERIFY(blockAt(e, line).layout()->lineCount() > 1);
            QVERIFY2(
                std::abs(lineX(e, line, 1) - xAt(e, line, visible)) < 0.5,
                qPrintable(
                    QStringLiteral("line %1: %2 vs %3").arg(line).arg(lineX(e, line, 1)).arg(xAt(e, line, visible))));
        }
        // A hard-wrapped continuation that flows with the item wraps there too, also when it is laid
        // out again after an edit of its own.
        for (const bool edited : {false, true}) {
            if (edited) {
                QTextCursor c(blockAt(e, 3));
                c.movePosition(QTextCursor::EndOfBlock);
                c.insertText(QStringLiteral("x"));
                f.settle();
            }
            const int last = blockAt(e, 3).layout()->lineCount() - 1;
            QVERIFY(last >= 1);
            QVERIFY2(std::abs(lineX(e, 3, last) - xAt(e, 2, 4)) < 0.5,
                     qPrintable(QStringLiteral("%1 vs %2").arg(lineX(e, 3, last)).arg(xAt(e, 2, 4))));
        }
        QVERIFY(test::differenceFromTheReference(e).isEmpty());
    }

    // Scenario "Continuation lines past the content column", and "Wrapped parts hang at the item's
    // text" while concealed (audit of S050-S055: not measured before).
    void continuationPastTheContentColumnAndConcealedWrappedParts() {
        QByteArray words;
        for (int i = 0; i < 60; ++i)
            words += "word ";
        test::Fixture f;
        openWithCaret(f, "- a\n     " + words + "\n\nend\n", 1);
        auto* e = f.editor();
        // Revealed: the two columns up to the content column are as wide as `- `, the three spaces
        // after them are shown, and the wrapped parts hang at `a`.
        QVERIFY(std::abs(xAt(e, 1, 2) - xAt(e, 0, 2)) <= kPixel);
        QVERIFY(xAt(e, 1, 5) > xAt(e, 1, 2) + 3);
        QVERIFY(blockAt(e, 1).layout()->lineCount() > 1);
        QVERIFY(std::abs(lineX(e, 1, 1) - xAt(e, 0, 2)) <= kPixel);
        // Concealed: the line flows with `a`, and its wrapped parts hang at `a` too.
        f.placeCaret(3);
        f.settle();
        const int last = blockAt(e, 1).layout()->lineCount() - 1;
        QVERIFY(last >= 1);
        QVERIFY(std::abs(lineX(e, 1, last) - xAt(e, 0, 2)) <= kPixel);
        QVERIFY(test::differenceFromTheReference(e).isEmpty());
    }

    // Scenario "Ordered and task items as parents and children": a child's box under its parent's.
    void childBoxStandsUnderTheParentsBox() {
        test::Fixture f;
        openWithCaret(f, "- [ ] a\n  - [x] b\n\nend\n", 3);
        auto* e = f.editor();
        QVERIFY(!e->checkboxRect(0).isEmpty() && !e->checkboxRect(1).isEmpty());
        QVERIFY(std::abs(e->checkboxRect(1).left() - e->checkboxRect(0).left()) <= kPixel);
        f.placeCaret(1, 8);
        f.settle();
        QVERIFY(std::abs(e->checkboxRect(1).left() - e->checkboxRect(0).left()) <= kPixel);
    }

    // Scenario "Enter", the parts not measured before: a second Enter removes the marker, and Enter
    // at the end of a child with text continues it at its indentation.
    void enterTwiceAndEnterAfterAChild() {
        {
            test::Fixture f;
            QVERIFY(f.open(f.writeFile(QStringLiteral("e.md"), "1. a\n   - \n")));
            f.placeCaret(1, 5);
            test::keyClick(f.editor(), Qt::Key_Return);
            test::keyClick(f.editor(), Qt::Key_Return);
            f.settle();
            QCOMPARE(f.editor()->toPlainText(), QStringLiteral("1. a\n\n"));
        }
        {
            test::Fixture f;
            QVERIFY(f.open(f.writeFile(QStringLiteral("e.md"), "1. a\n   - b\n")));
            f.placeCaret(1, 6);
            test::keyClick(f.editor(), Qt::Key_Return);
            f.settle();
            QCOMPARE(f.editor()->toPlainText(), QStringLiteral("1. a\n   - b\n   - \n"));
        }
    }

    // Scenario "Concealment quality": find in file matches the source of a line whose leading
    // spaces are widened.
    void findMatchesTheSourceOfAWidenedLine() {
        test::Fixture f;
        openWithCaret(f, "- a\n  bold word\n\nend\n", 1);
        const QKeyCombination find = QKeySequence(QKeySequence::Find)[0];
        test::keyClick(f.editor(), find.key(), find.keyboardModifiers());
        test::typeText(f.window->findBar()->searchField(), QStringLiteral("bold word"));
        QVERIFY(QTest::qWaitFor([&] { return f.window->findController()->isComplete(); }, 10000 * test::kTimeScale));
        const auto match = f.window->findController()->currentMatch();
        QVERIFY(match.has_value());
        QCOMPARE(match->start.line, std::size_t{1});
        QCOMPARE(match->start.column, std::size_t{2});
        QCOMPARE(match->end.column, std::size_t{11});
    }

    // Scenario "The whole-document reference", over edits in nested lists.
    void editsInNestedListsEqualTheReference() {
        test::Fixture f;
        openWithCaret(f, "- a\n  - b\n    c\n  - d\n\n  e\n1. f\n   - [ ] g\n     h\n\nend\n", 10);
        auto* e = f.editor();
        const std::vector<std::tuple<int, int, QString>> edits{
            {1, 0, QStringLiteral(" ")},  {3, 2, QStringLiteral("x")},  {5, 0, QStringLiteral("  ")},
            {0, 1, QStringLiteral("  ")}, {7, 0, QStringLiteral("\n")}, {2, 0, QStringLiteral("- ")}};
        for (const auto& [line, column, text] : edits) {
            QTextCursor c(blockAt(e, line));
            c.setPosition(c.block().position() + std::min(column, c.block().length() - 1));
            c.insertText(text);
            for (const int caret : {line, 0, e->document()->blockCount() - 1}) {
                f.placeCaret(caret);
                f.settle();
                const QString difference = test::differenceFromTheReference(e);
                QVERIFY2(difference.isEmpty(), qPrintable(difference + QStringLiteral("\n") + e->toPlainText()));
            }
        }
    }
};

QTEST_MAIN(tst_s055_list_indentation)
#include "tst_s055_list_indentation.moc"
