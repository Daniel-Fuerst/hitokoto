// SPDX-License-Identifier: GPL-3.0-or-later
// S057: the wrapped lines of a heading start where its text starts, after the concealed `#`; while
// the caret is on the heading, at the margin where the `#` starts.
#include "ui_test_support.hpp"

using namespace hitokoto;

namespace {
qreal xAt(ui::EditorWidget* editor, int number, int column) {
    const QTextBlock block = editor->document()->findBlockByNumber(number);
    editor->blockLayout()->ensureBlockLayout(block);
    const QTextLine line = block.layout()->lineForTextPosition(column);
    return line.isValid() ? line.cursorToX(column) : -1;
}

qreal lineX(ui::EditorWidget* editor, int number, int line) {
    const QTextBlock block = editor->document()->findBlockByNumber(number);
    editor->blockLayout()->ensureBlockLayout(block);
    return block.layout()->lineCount() > line ? block.layout()->lineAt(line).x() : -1;
}

int lineCount(ui::EditorWidget* editor, int number) {
    const QTextBlock block = editor->document()->findBlockByNumber(number);
    editor->blockLayout()->ensureBlockLayout(block);
    return block.layout()->lineCount();
}

QByteArray longHeading() {
    QByteArray text = "## Rote-Vinaigrette";
    for (int i = 0; i < 12; ++i)
        text += " mit sehr langem Titel";
    return text;
}
}  // namespace

class tst_s057_heading_wrap_indent : public QObject {
    Q_OBJECT
private slots:
    // Scenario "a concealed heading wraps under its text".
    void concealedHeadingWrapsUnderItsText() {
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("h.md"), longHeading() + "\n\npara\n")));
        f.placeCaret(2);
        f.settle();
        auto* e = f.editor();
        QVERIFY(lineCount(e, 0) > 1);
        for (int line = 1; line < lineCount(e, 0); ++line) {
            QVERIFY2(std::abs(lineX(e, 0, line) - xAt(e, 0, 3)) < 0.5,
                     qPrintable(QStringLiteral("%1 vs %2").arg(lineX(e, 0, line)).arg(xAt(e, 0, 3))));
        }
        // The heading itself stays at the margin, where a paragraph starts (not at the list indent).
        QCOMPARE(lineX(e, 0, 0), lineX(e, 2, 0));
        QVERIFY(test::differenceFromTheReference(e).isEmpty());
    }

    // Scenario "a revealed heading wraps at the margin".
    void revealedHeadingWrapsAtTheMargin() {
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("h.md"), longHeading() + "\n\npara\n")));
        f.placeCaret(0, 5);
        f.settle();
        auto* e = f.editor();
        QVERIFY(lineCount(e, 0) > 1);
        QCOMPARE(lineX(e, 0, 1), lineX(e, 0, 0));
        QVERIFY(test::differenceFromTheReference(e).isEmpty());
    }

    // S009 on the indented wrapped lines: Down from the first line reaches the second, and the
    // caret on a wrapped line stands at the line's x.
    void caretOnWrappedLines() {
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("h.md"), longHeading() + "\n\npara\n")));
        f.placeCaret(2);
        f.settle();
        auto* e = f.editor();
        const QTextBlock heading = e->document()->firstBlock();
        e->blockLayout()->ensureBlockLayout(heading);
        const int start = heading.layout()->lineAt(1).textStart();
        QTextCursor at(heading);
        at.setPosition(heading.position() + start);
        // Concealed, the caret before the wrapped line's first character stands under the text.
        QVERIFY(std::abs(e->cursorRect(at).left() - e->cursorRect(QTextCursor(heading)).left()) > 0);
        f.placeCaret(0, 5);
        f.settle();
        test::keyClick(e, Qt::Key_Down);
        QCOMPARE(e->textCursor().blockNumber(), 0);
        QVERIFY(e->textCursor().positionInBlock() >= heading.layout()->lineAt(1).textStart());
    }
};

QTEST_MAIN(tst_s057_heading_wrap_indent)
#include "tst_s057_heading_wrap_indent.moc"
