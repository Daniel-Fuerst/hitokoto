// SPDX-License-Identifier: GPL-3.0-or-later
// S053: the number of an ordered item is drawn in its own tokens; Enter, Tab and Shift+Tab keep the
// numbers of a list in order, each key one undo step.
#include "ui_test_support.hpp"

using namespace hitokoto;

namespace {
QColor themeColor(const core::Color& color) {
    return QColor(QString::fromStdString(color.toHex()));
}

QTextBlock blockAt(ui::EditorWidget* editor, int number) {
    return editor->document()->findBlockByNumber(number);
}

/// The x where the character at `column` of block `number` is drawn.
qreal xAt(ui::EditorWidget* editor, int number, int column) {
    const QTextBlock block = blockAt(editor, number);
    editor->blockLayout()->ensureBlockLayout(block);
    const QTextLine line = block.layout()->lineForTextPosition(column);
    return line.isValid() ? line.cursorToX(column) : -1;
}

/// Opens `text` with the caret on line `caret` and lets the styler finish.
void openWithCaret(test::Fixture& f, const QByteArray& text, int caret) {
    QVERIFY(f.open(f.writeFile(QStringLiteral("c.md"), text)));
    f.placeCaret(caret);
    f.settle();
}

/// Whether the text of the items on `lines` (at `columns`) starts at one x, within half a pixel.
QString textsInOneColumn(ui::EditorWidget* editor, const std::vector<std::pair<int, int>>& items) {
    const qreal want = xAt(editor, items.front().first, items.front().second);
    for (const auto& [line, column] : items) {
        const qreal got = xAt(editor, line, column);
        if (std::abs(got - want) >= 0.5) {
            return QStringLiteral("line %1: text at %2, not %3").arg(line).arg(got).arg(want);
        }
    }
    return {};
}

const core::OrderedListStyle& lightStyle() {
    static const core::OrderedListStyle style = core::orderedListStyle(core::builtinTheme(core::ColorScheme::Light));
    return style;
}
}  // namespace

class tst_s053_numbered_lists : public QObject {
    Q_OBJECT
private slots:
    void numberInItsColourWhenConcealedAndInTheMarkerColourWhenRevealed() {
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("n.md"), "3. milk\nother\n")));
        f.placeCaret(1);
        const QTextBlock item = f.editor()->document()->firstBlock();
        QCOMPARE(test::formatAt(item, 0).foreground().color(), themeColor(lightStyle().text));
        QCOMPARE(test::formatAt(item, 1).foreground().color(), themeColor(lightStyle().text));
        QCOMPARE(test::formatAt(item, 0).fontWeight(), lightStyle().weight);
        QVERIFY(!test::isCollapsed(item, 0));
        f.placeCaret(0, 5);
        QCOMPARE(test::formatAt(item, 0).foreground().color(), themeColor(lightStyle().marker));
    }

    void textDoesNotMoveWhenRevealed() {
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("n.md"), "12. milk\nother\n")));
        f.placeCaret(1);
        QTextCursor c(f.editor()->document()->firstBlock());
        c.setPosition(4);
        const int concealedX = f.editor()->cursorRect(c).left();
        f.placeCaret(0, 7);
        QCOMPARE(f.editor()->cursorRect(c).left(), concealedX);
    }

    void enterContinuesAndRenumbersInOneUndoStep() {
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("e.md"), "1. a\n2. b\n3. c\n")));
        f.placeCaret(0, 4);
        test::keyClick(f.editor(), Qt::Key_Return);
        f.settle();
        QCOMPARE(f.editor()->toPlainText(), QStringLiteral("1. a\n2. \n3. b\n4. c\n"));
        const QTextCursor c = f.editor()->textCursor();
        QCOMPARE(c.blockNumber(), 1);
        QCOMPARE(c.positionInBlock(), 3);
        f.editor()->document()->undo();
        f.settle();
        QCOMPARE(f.editor()->toPlainText(), QStringLiteral("1. a\n2. b\n3. c\n"));
    }

    void enterKeepsStartAndDelimiter() {
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("e.md"), "7) a\n")));
        f.placeCaret(0, 4);
        test::keyClick(f.editor(), Qt::Key_Return);
        f.settle();
        QCOMPARE(f.editor()->toPlainText(), QStringLiteral("7) a\n8) \n"));
    }

    void enterOnEmptyItemRemovesTheMarkerAndRenumbers() {
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("e.md"), "1. a\n2. \n3. b\n")));
        f.placeCaret(1, 3);
        test::keyClick(f.editor(), Qt::Key_Return);
        f.settle();
        QCOMPARE(f.editor()->toPlainText(), QStringLiteral("1. a\n\n2. b\n"));
        QCOMPARE(f.editor()->textCursor().blockNumber(), 1);
    }

    void tabNestsAndShiftTabGivesItBack() {
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("t.md"), "1. a\n2. b\n3. c\n")));
        f.placeCaret(1, 4);
        test::keyClick(f.editor(), Qt::Key_Tab);
        f.settle();
        QCOMPARE(f.editor()->toPlainText(), QStringLiteral("1. a\n   1. b\n2. c\n"));
        QCOMPARE(f.editor()->textCursor().positionInBlock(), 7);
        test::keyClick(f.editor(), Qt::Key_Backtab);
        f.settle();
        QCOMPARE(f.editor()->toPlainText(), QStringLiteral("1. a\n2. b\n3. c\n"));
    }

    // Scenario "wrapped lines have a hanging indent", concealed and revealed (audit of S050-S055:
    // not measured for ordered items before).
    void wrappedLinesHangAtTheText() {
        QByteArray words;
        for (int i = 0; i < 60; ++i)
            words += "word ";
        test::Fixture f;
        openWithCaret(f, "12. " + words + "\n\nend\n", 2);
        auto* e = f.editor();
        for (const bool revealed : {false, true}) {
            if (revealed) {
                f.placeCaret(0, 6);
                f.settle();
            }
            const QTextBlock item = blockAt(e, 0);
            QVERIFY(item.layout()->lineCount() > 1);
            QVERIFY2(std::abs(item.layout()->lineAt(1).x() - xAt(e, 0, 4)) < 0.5, revealed ? "revealed" : "concealed");
        }
    }

    // Decision 8, scenario "numbers end in one column".
    void numbersEndInOneColumn() {
        test::Fixture f;
        openWithCaret(f, "8. eight\n9. nine\n10. ten\n\n99. a\n100. b\n\nend\n", 7);
        auto* e = f.editor();
        QString difference = textsInOneColumn(e, {{0, 3}, {1, 3}, {2, 4}});
        QVERIFY2(difference.isEmpty(), qPrintable(difference));
        difference = textsInOneColumn(e, {{4, 4}, {5, 5}});
        QVERIFY2(difference.isEmpty(), qPrintable(difference));
        // The delimiters stand in one column too: the numbers are right-aligned.
        QVERIFY(std::abs(xAt(e, 1, 1) - xAt(e, 2, 2)) < 0.5);
        // Revealed, the number keeps its place.
        const qreal concealed = xAt(e, 1, 3);
        f.placeCaret(1, 5);
        f.settle();
        QCOMPARE(xAt(e, 1, 3), concealed);
        QVERIFY(test::differenceFromTheReference(e).isEmpty());
    }

    // Decision 8: each nesting level has its own column, and children stand under the aligned text.
    void nestedListsAndChildrenFollowTheColumn() {
        test::Fixture f;
        QByteArray words;
        for (int i = 0; i < 40; ++i)
            words += "word ";
        openWithCaret(f, "1. a\n\n   9. x\n      - child\n   10. y\n2. " + words + "\n\nend\n", 7);
        auto* e = f.editor();
        QString difference = textsInOneColumn(e, {{2, 6}, {4, 7}});
        QVERIFY2(difference.isEmpty(), qPrintable(difference));
        difference = textsInOneColumn(e, {{0, 3}, {5, 3}});
        QVERIFY2(difference.isEmpty(), qPrintable(difference));
        // The child's dot stands under the padded text of `9. x`.
        QVERIFY2(std::abs(xAt(e, 3, 6) - xAt(e, 2, 6)) <= 1.0,
                 qPrintable(QStringLiteral("%1 vs %2").arg(xAt(e, 3, 6)).arg(xAt(e, 2, 6))));
        // Window-wrapped lines hang at the text.
        const QTextBlock wrapped = blockAt(e, 5);
        QVERIFY(wrapped.layout()->lineCount() > 1);
        QVERIFY(std::abs(wrapped.layout()->lineAt(1).x() - xAt(e, 5, 3)) < 0.5);
        QVERIFY(test::differenceFromTheReference(e).isEmpty());
    }

    // Decision 8: the column follows the list's widest number as it changes.
    void theColumnFollowsEdits() {
        test::Fixture f;
        openWithCaret(f, "8. a\n9. b\n\nend\n", 3);
        auto* e = f.editor();
        const qreal before = xAt(e, 0, 3);
        f.placeCaret(1, 4);
        test::keyClick(e, Qt::Key_Return);  // writes `10. `
        f.settle();
        QCOMPARE(e->toPlainText(), QStringLiteral("8. a\n9. b\n10. \n\nend\n"));
        QVERIFY(xAt(e, 0, 3) > before + 1);
        QString difference = textsInOneColumn(e, {{0, 3}, {1, 3}, {2, 4}});
        QVERIFY2(difference.isEmpty(), qPrintable(difference));
        QVERIFY(test::differenceFromTheReference(e).isEmpty());
        e->undo();
        f.settle();
        QVERIFY(std::abs(xAt(e, 0, 3) - before) < 0.5);
        QVERIFY(test::differenceFromTheReference(e).isEmpty());
        // A line that ends the list splits the column.
        f.placeCaret(0, 4);
        test::keyClick(e, Qt::Key_Return);
        test::keyClick(e, Qt::Key_Return);  // ends the list: an empty line
        test::keyClicks(e, QStringLiteral("text"));
        f.settle();
        QVERIFY(test::differenceFromTheReference(e).isEmpty());
    }

    // Decision 8: `ordered-list.right-align = 0` starts every number at the left, as before.
    void rightAlignFromTheTheme() {
        test::Fixture f;
        openWithCaret(f, "9. a\n10. b\n\nend\n", 3);
        auto* e = f.editor();
        auto theme = core::builtinTheme(core::ColorScheme::Light);
        theme.orderedList.rightAlign = 0;
        f.window->applyTheme(theme);
        f.settle();
        QVERIFY(std::abs(xAt(e, 0, 0) - xAt(e, 1, 0)) < 0.5);
        QVERIFY(xAt(e, 1, 4) > xAt(e, 0, 3) + 1);
    }

    // S009 on a padded number: a click on the text puts the caret there; Home goes to the line start.
    void caretAndClicksOnAPaddedItem() {
        test::Fixture f;
        openWithCaret(f, "9. abc\n10. b\n\nend\n", 3);
        auto* e = f.editor();
        QTextCursor at(blockAt(e, 0));
        at.setPosition(blockAt(e, 0).position() + 4);
        const QRect rect = e->cursorRect(at);
        QTest::mouseClick(e->viewport(), Qt::LeftButton, {}, QPoint(rect.left() + 1, rect.center().y()));
        QCOMPARE(e->textCursor().blockNumber(), 0);
        QCOMPARE(e->textCursor().positionInBlock(), 4);
        test::keyClick(e, Qt::Key_Home);
        QCOMPARE(e->textCursor().positionInBlock(), 0);
    }

    // Enter, Tab and Shift+Tab renumber other lines in the same step; a redo still puts the caret
    // where the key put it (audit defect D1).
    void redoKeepsTheCaretWhereTheKeyPutIt() {
        for (const auto& [text, line, column, key] : {std::tuple{"1. a\n2. b\n3. c\n", 0, 4, Qt::Key_Return},
                                                      std::tuple{"1. a\n2. b\n3. c\n", 1, 4, Qt::Key_Tab},
                                                      std::tuple{"1. a\n   1. b\n2. c\n", 1, 7, Qt::Key_Backtab},
                                                      std::tuple{"1. a\n2. \n3. b\n", 1, 3, Qt::Key_Return},
                                                      std::tuple{"1. a\n   1. \n2. b\n", 1, 6, Qt::Key_Return}}) {
            test::Fixture f;
            QVERIFY(f.open(f.writeFile(QStringLiteral("r.md"), text)));
            f.placeCaret(line, column);
            f.settle();
            const Qt::Key k = key;
            const QString difference = test::redoRestoresTheCaret(f, [&f, k] { test::keyClick(f.editor(), k); });
            QVERIFY2(difference.isEmpty(), qPrintable(QString::fromLatin1(text) + QStringLiteral(": ") + difference));
        }
    }

    void renumberingStaysInsideItsList() {
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("r.md"), "1. a\n   1. x\n   1. y\n2. b\n- c\n1. d\n")));
        f.placeCaret(0, 4);
        test::keyClick(f.editor(), Qt::Key_Return);
        f.settle();
        QCOMPARE(f.editor()->toPlainText(), QStringLiteral("1. a\n2. \n   1. x\n   1. y\n3. b\n- c\n1. d\n"));
    }
};

QTEST_MAIN(tst_s053_numbered_lists)
#include "tst_s053_numbered_lists.moc"
