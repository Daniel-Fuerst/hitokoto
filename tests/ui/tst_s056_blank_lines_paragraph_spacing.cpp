// SPDX-License-Identifier: GPL-3.0-or-later
// S056: the first blank line after a block is a gap of `paragraph.spacing` (half the line height of
// the editor font by default); further blank lines show as lines; the caret alone on a gap opens it
// and a selection leaves it closed; margins add to the gap; the file never changes; the lazy
// rendering equals the whole-document reference of the core (ADR 0006).
#include "block_layout.hpp"
#include "ui_test_support.hpp"

#include <QFontMetricsF>
#include <QScrollBar>

#include <cmath>

using namespace hitokoto;

namespace {

QRectF rectOf(ui::EditorWidget* editor, int blockNumber) {
    return editor->blockLayout()->blockBoundingRect(editor->document()->findBlockByNumber(blockNumber));
}

qreal heightOf(ui::EditorWidget* editor, int blockNumber) {
    return rectOf(editor, blockNumber).height();
}

qreal lineHeight(ui::EditorWidget* editor) {
    return QFontMetricsF(editor->document()->defaultFont()).lineSpacing();
}

/// The gap of the built-in themes: half the line height of the editor font.
qreal defaultGap(ui::EditorWidget* editor) {
    return lineHeight(editor) / 2;
}

bool near(qreal a, qreal b) {
    return std::abs(a - b) < 0.01;
}

QString heights(ui::EditorWidget* editor) {
    QStringList out;
    for (QTextBlock b = editor->document()->begin(); b.isValid(); b = b.next()) {
        out << QString::number(editor->blockLayout()->blockBoundingRect(b).height());
    }
    return out.join(u", ");
}

core::Theme themeWithSpacing(const char* spacing) {
    const auto loaded =
        core::loadTheme(std::string("[paragraph]\nspacing = ") + spacing + "\n", core::ColorScheme::Light);
    if (loaded.usedFallback) {
        qFatal("theme rejected");
    }
    return loaded.theme;
}

}  // namespace

class TestS056BlankLinesParagraphSpacing : public QObject {
    Q_OBJECT

private slots:
    void gapIsHalfALineByDefault() {
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("doc.md"), "a\n\nb\n")));
        f.placeCaret(0);
        f.settle();
        auto* editor = f.editor();
        QVERIFY2(near(heightOf(editor, 1), defaultGap(editor)), qPrintable(heights(editor)));
        QVERIFY(near(rectOf(editor, 2).top(), rectOf(editor, 0).bottom() + defaultGap(editor)));
        QVERIFY2(test::differenceFromTheReference(editor).isEmpty(),
                 qPrintable(test::differenceFromTheReference(editor)));
    }

    void themeTokenSetsTheGap() {
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("doc.md"), "a\n\nb\n")));
        f.placeCaret(0);
        f.window->applyTheme(themeWithSpacing("12"));
        f.settle();
        auto* editor = f.editor();
        QVERIFY2(near(heightOf(editor, 1), 12), qPrintable(heights(editor)));

        f.window->applyTheme(themeWithSpacing("0"));
        f.settle();
        QVERIFY2(near(heightOf(editor, 1), 0), qPrintable(heights(editor)));
        QVERIFY(near(rectOf(editor, 2).top(), rectOf(editor, 0).bottom()));

        f.window->applyTheme(core::builtinTheme(core::ColorScheme::Light));
        f.settle();
        QVERIFY2(near(heightOf(editor, 1), defaultGap(editor)), qPrintable(heights(editor)));
    }

    void furtherBlankLinesShowAsLines() {
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("doc.md"), "a\n\n\n  \nb\n")));
        f.placeCaret(0);
        f.settle();
        auto* editor = f.editor();
        const qreal line = heightOf(editor, 0);
        QVERIFY2(near(heightOf(editor, 1), defaultGap(editor)), qPrintable(heights(editor)));
        QVERIFY2(near(heightOf(editor, 2), line), qPrintable(heights(editor)));
        QVERIFY2(near(heightOf(editor, 3), line), qPrintable(heights(editor)));
    }

    void leadingBlankLinesShowAsLines() {
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("doc.md"), "\n\na\n")));
        f.placeCaret(2);
        f.settle();
        auto* editor = f.editor();
        QVERIFY2(near(heightOf(editor, 0), heightOf(editor, 2)), qPrintable(heights(editor)));
        QVERIFY2(near(heightOf(editor, 1), heightOf(editor, 2)), qPrintable(heights(editor)));
    }

    void marginsAddToTheGap() {
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("doc.md"), "```\nx\n```\n\na\n")));
        f.placeCaret(4);
        f.settle();
        auto* editor = f.editor();
        const qreal margin = f.editor()->styler().formats().codeBlock().margin;
        QVERIFY(margin > 0);
        QCOMPARE(editor->blockLayout()->spaceBelow(editor->document()->findBlockByNumber(2)), margin);
        QVERIFY2(near(heightOf(editor, 3), defaultGap(editor)), qPrintable(heights(editor)));
    }

    // S018: the line below a table stays hidden; the gap does not show it.
    void lineBelowATableKeepsItsBehaviour() {
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("doc.md"), "| x |\n|---|\n| 1 |\n\na\n")));
        f.placeCaret(4);
        f.settle();
        const QTextBlock below = f.editor()->document()->findBlockByNumber(3);
        QVERIFY(!below.isVisible());
        QCOMPARE(heightOf(f.editor(), 3), 0.0);
    }

    void caretOpensTheGapAndClosesItOnLeaving() {
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("doc.md"), "a\n\nb\n")));
        auto* editor = f.editor();
        f.placeCaret(2);
        f.settle();
        const qreal line = heightOf(editor, 0);
        const qreal top = rectOf(editor, 1).top();

        test::keyClick(editor, Qt::Key_Up);
        QCOMPARE(editor->textCursor().blockNumber(), 1);
        QVERIFY2(near(heightOf(editor, 1), line), qPrintable(heights(editor)));
        QVERIFY2(near(rectOf(editor, 1).top(), top), "the line above stays where it was");

        test::keyClick(editor, Qt::Key_Up);
        QCOMPARE(editor->textCursor().blockNumber(), 0);
        QVERIFY2(near(heightOf(editor, 1), defaultGap(editor)), qPrintable(heights(editor)));

        test::keyClick(editor, Qt::Key_Down);
        QCOMPARE(editor->textCursor().blockNumber(), 1);
        test::keyClick(editor, Qt::Key_Down);
        QCOMPARE(editor->textCursor().blockNumber(), 2);

        test::keyClick(editor, Qt::Key_Left);  // at the start of `b`
        QCOMPARE(editor->textCursor().blockNumber(), 1);
        test::keyClick(editor, Qt::Key_Left);
        QCOMPARE(editor->textCursor().blockNumber(), 0);
        test::keyClick(editor, Qt::Key_Right);  // at the end of `a`
        QCOMPARE(editor->textCursor().blockNumber(), 1);
        QVERIFY(test::differenceFromTheReference(editor).isEmpty());
    }

    void clickIntoTheGapPutsTheCaretThere() {
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("doc.md"), "a\n\nb\n")));
        auto* editor = f.editor();
        f.placeCaret(0);
        f.settle();
        const QRectF gap = rectOf(editor, 1).translated(0, -editor->verticalScrollBar()->value());
        QVERIFY(gap.height() > 2);
        QTest::mouseClick(editor->viewport(), Qt::LeftButton, {}, QPoint(20, static_cast<int>(gap.center().y())));
        QCOMPARE(editor->textCursor().blockNumber(), 1);
        f.settle();
        QVERIFY2(near(heightOf(editor, 1), heightOf(editor, 0)), qPrintable(heights(editor)));
    }

    void selectionLeavesTheGapClosed() {
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("doc.md"), "aa\n\nbb\n")));
        auto* editor = f.editor();
        f.placeCaret(0, 1);
        f.settle();
        test::keyClick(editor, Qt::Key_Down, Qt::ShiftModifier);
        QCOMPARE(editor->textCursor().blockNumber(), 1);
        QVERIFY2(near(heightOf(editor, 1), defaultGap(editor)), qPrintable(heights(editor)));
        test::keyClick(editor, Qt::Key_Down, Qt::ShiftModifier);
        QCOMPARE(editor->textCursor().blockNumber(), 2);
        QVERIFY2(near(heightOf(editor, 1), defaultGap(editor)), qPrintable(heights(editor)));
        QVERIFY(test::differenceFromTheReference(editor).isEmpty());

        test::keyClick(editor, Qt::Key_Backspace);
        QCOMPARE(editor->toPlainText(), QStringLiteral("ab\n"));
    }

    // The selection collapses onto the gap line: the revealed lines stay the same line, but now it
    // is the caret alone, so the gap opens.
    void collapsingASelectionOntoTheGapOpensIt() {
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("doc.md"), "a\n\nb\n")));
        auto* editor = f.editor();
        QTextCursor c(editor->document()->findBlockByNumber(1));
        c.setPosition(editor->document()->findBlockByNumber(2).position() + 1, QTextCursor::KeepAnchor);
        editor->setTextCursor(c);
        f.settle();
        QVERIFY2(near(heightOf(editor, 1), defaultGap(editor)), qPrintable(heights(editor)));
        c.setPosition(editor->document()->findBlockByNumber(1).position());
        editor->setTextCursor(c);
        QVERIFY2(near(heightOf(editor, 1), heightOf(editor, 0)), qPrintable(heights(editor)));
        QVERIFY(test::differenceFromTheReference(editor).isEmpty());
    }

    void writingBetweenParagraphs() {
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("doc.md"), "a\n\nb\n")));
        auto* editor = f.editor();
        f.placeCaret(0, 1);
        f.settle();
        test::keyClick(editor, Qt::Key_Return);
        test::keyClick(editor, Qt::Key_Return);
        test::keyClicks(editor, QStringLiteral("c"));
        QCOMPARE(editor->toPlainText(), QStringLiteral("a\n\nc\n\nb\n"));
        f.settle();
        QVERIFY2(near(heightOf(editor, 1), defaultGap(editor)), qPrintable(heights(editor)));
        QVERIFY2(near(heightOf(editor, 3), defaultGap(editor)), qPrintable(heights(editor)));
        QVERIFY(test::differenceFromTheReference(editor).isEmpty());

        f.placeCaret(4);
        test::keyClick(editor, Qt::Key_Backspace);
        QCOMPARE(editor->toPlainText(), QStringLiteral("a\n\nc\nb\n"));
        f.settle();
        QVERIFY(test::differenceFromTheReference(editor).isEmpty());
    }

    // Deleting `a` leaves no block above the run: its first line is a line again, in the same key.
    void editsRestyleTheLineBelowAtOnce() {
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("doc.md"), "a\n\n\nb\n")));
        auto* editor = f.editor();
        f.placeCaret(0, 1);
        f.settle();
        const qreal line = heightOf(editor, 0);
        QVERIFY(near(heightOf(editor, 1), defaultGap(editor)));
        test::keyClick(editor, Qt::Key_Backspace);
        QCOMPARE(editor->toPlainText(), QStringLiteral("\n\n\nb\n"));
        QVERIFY2(near(heightOf(editor, 1), line), qPrintable(heights(editor)));
        test::keyClicks(editor, QStringLiteral("x"));
        QVERIFY2(near(heightOf(editor, 1), defaultGap(editor)), qPrintable(heights(editor)));
        f.settle();
        QVERIFY(test::differenceFromTheReference(editor).isEmpty());
    }

    void theFileStaysAsItWas() {
        test::Fixture f;
        const QByteArray bytes("# T\n\n\npara\n  \n\t\n- item\n\n```\ncode\n\n```\n\nend\n");
        const QString path = f.writeFile(QStringLiteral("doc.md"), bytes);
        QVERIFY(f.open(path));
        auto* editor = f.editor();
        for (int b = 0; b < editor->document()->blockCount(); ++b) {
            f.placeCaret(b);
            QVERIFY2(test::differenceFromTheReference(editor).isEmpty(),
                     qPrintable(test::differenceFromTheReference(editor)));
        }
        f.settle();
        QVERIFY(f.saveAndWait(path));
        QCOMPARE(test::Fixture::readFile(path), bytes);
    }

    // S009: input method text on an opened gap shows and commits as on any empty line; the
    // accessible text is the source with the blank line.
    void inputMethodOnAnOpenedGap() {
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("doc.md"), "a\n\nb\n")));
        auto* editor = f.editor();
        f.placeCaret(1);
        f.settle();
        QInputMethodEvent preedit(QStringLiteral("あ"), {});
        QCoreApplication::sendEvent(editor, &preedit);
        f.settle();
        QVERIFY2(heightOf(editor, 1) >= heightOf(editor, 0) - 0.01, qPrintable(heights(editor)));
        QInputMethodEvent commit;
        commit.setCommitString(QStringLiteral("あ"));
        QCoreApplication::sendEvent(editor, &commit);
        f.settle();
        QCOMPARE(editor->toPlainText(), QStringLiteral("a\nあ\nb\n"));
        f.editor()->undo();
        f.placeCaret(0);
        f.settle();
        QCOMPARE(editor->toPlainText(), QStringLiteral("a\n\nb\n"));
        QCOMPARE(editor->inputMethodQuery(Qt::ImSurroundingText).toString(), QStringLiteral("a"));
    }
};

QTEST_MAIN(TestS056BlankLinesParagraphSpacing)
#include "tst_s056_blank_lines_paragraph_spacing.moc"
