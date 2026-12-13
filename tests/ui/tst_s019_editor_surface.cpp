// SPDX-License-Identifier: GPL-3.0-or-later
// S019: the editor surface is a QTextEdit with our own document layout (ADR 0003).
#include "ui_test_support.hpp"

#include <QAccessible>
#include <QInputMethodEvent>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextEdit>
#include <QTextLayout>

#include <utility>

using namespace hitokoto;

namespace {
QByteArray numberedLines(int count) {
    QByteArray text;
    for (int i = 0; i < count; ++i) {
        text += "line " + QByteArray::number(i) + '\n';
    }
    return text;
}

/// Every block's height must equal the extent of its lines (or its reserved height), tops must add
/// up, and the document size must match. Empty when consistent.
QString layoutErrors(ui::EditorWidget* editor) {
    ui::BlockLayout* layout = editor->blockLayout();
    const QTextDocument* doc = editor->document();
    qreal y = doc->documentMargin();
    QString errors;
    int bad = 0;
    for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
        const QRectF rect = layout->blockBoundingRect(b);
        qreal expected = 0;
        if (b.isVisible()) {
            for (int i = 0; i < b.layout()->lineCount(); ++i) {
                const QTextLine line = b.layout()->lineAt(i);
                expected = std::max(expected, line.y() + line.height());
            }
            if (layout->reservedHeight(b) > 0) {
                expected = layout->reservedHeight(b);
            } else if (layout->isGap(b)) {
                // S056: a gap's line is laid out, but the block is only as high as the gap.
                expected = layout->spaceAbove(b) + layout->gapHeight() + layout->spaceBelow(b);
            }
        }
        if (std::abs(rect.top() - y) > 0.01 || std::abs(rect.height() - expected) > 0.01) {
            if (bad++ < 3) {
                errors += QStringLiteral("block %1: top %2 (expected %3), height %4 (expected %5); ")
                              .arg(b.blockNumber())
                              .arg(rect.top())
                              .arg(y)
                              .arg(rect.height())
                              .arg(expected);
            }
        }
        y += expected;
    }
    if (std::abs(layout->documentSize().height() - (y + doc->documentMargin())) > 0.01) {
        errors += QStringLiteral("document height %1 (expected %2)")
                      .arg(layout->documentSize().height())
                      .arg(y + doc->documentMargin());
    }
    return errors;
}
}  // namespace

class tst_s019_editor_surface : public QObject {
    Q_OBJECT
private slots:
    void editorIsATextEditWithBlockLayout() {
        test::Fixture f;
        QVERIFY(qobject_cast<QTextEdit*>(static_cast<QObject*>(f.editor())) != nullptr);
        QVERIFY(f.editor()->blockLayout() != nullptr);
    }

    void scrollRangeIsInPixels() {
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("long.md"), numberedLines(200))));
        f.settle();
        auto* layout = f.editor()->blockLayout();
        QVERIFY(layout != nullptr);

        const int documentHeight = layout->documentSize().toSize().height();
        const int viewportHeight = f.editor()->viewport()->height();
        QVERIFY(documentHeight > 2 * viewportHeight);
        QCOMPARE(f.editor()->verticalScrollBar()->maximum(), documentHeight - viewportHeight);

        // At the end of the range the last line is on screen.
        f.editor()->verticalScrollBar()->setValue(f.editor()->verticalScrollBar()->maximum());
        f.settle();
        QTextCursor last(f.editor()->document()->lastBlock().previous());
        const QRect caret = f.editor()->cursorRect(last);
        QVERIFY2(caret.top() >= 0 && caret.bottom() <= viewportHeight,
                 qPrintable(QStringLiteral("last line at %1..%2, viewport %3")
                                .arg(caret.top())
                                .arg(caret.bottom())
                                .arg(viewportHeight)));
    }

    void blocksCanReserveHeightOrBeHidden() {
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("reserve.md"), numberedLines(20))));
        f.settle();
        auto* layout = f.editor()->blockLayout();
        QVERIFY(layout != nullptr);
        const auto* doc = f.editor()->document();
        const auto block = [doc](int n) { return doc->findBlockByNumber(n); };

        const qreal heightBefore = layout->documentSize().height();
        const qreal lineHeight = layout->blockBoundingRect(block(6)).height();
        QVERIFY(lineHeight > 0);

        layout->setReservedHeight(block(5), 150);
        for (int n = 6; n <= 8; ++n) {
            layout->setHidden(block(n), true);
        }
        f.settle();

        QCOMPARE(layout->reservedHeight(block(5)), 150.0);
        QCOMPARE(layout->blockBoundingRect(block(5)).height(), 150.0);
        QCOMPARE(layout->blockBoundingRect(block(7)).height(), 0.0);
        QCOMPARE(layout->blockBoundingRect(block(9)).top(), layout->blockBoundingRect(block(5)).bottom());
        // Blocks 5..8 were one line each; now 150 px and three times 0.
        QCOMPARE(layout->documentSize().height(), heightBefore - 4 * lineHeight + 150);

        // The caret moves over hidden blocks.
        f.placeCaret(4, 0);
        test::keyClick(f.editor(), Qt::Key_Down);
        QCOMPARE(f.editor()->textCursor().blockNumber(), 5);
        test::keyClick(f.editor(), Qt::Key_Down);
        QCOMPARE(f.editor()->textCursor().blockNumber(), 9);
        test::keyClick(f.editor(), Qt::Key_Up);
        QCOMPARE(f.editor()->textCursor().blockNumber(), 5);

        // Showing the blocks and releasing the height restores the layout.
        layout->setReservedHeight(block(5), 0);
        for (int n = 6; n <= 8; ++n) {
            layout->setHidden(block(n), false);
        }
        f.settle();
        QCOMPARE(layout->documentSize().height(), heightBefore);
    }

    // Found with S024: geometry queries do not lay out the text of hidden blocks. Walking over the
    // screen (visibleBlockRange, painting) passed every hidden line and laid it out: 5,000 hidden
    // lines of front matter cost 60 ms on the key that hid them.
    void hiddenBlocksAreNotLaidOut() {
        struct Hider final : ui::BlockLayout::Claimant {  // so that the tables leave the lines hidden
            [[nodiscard]] bool claims(const QTextBlock& block) const override {
                return block.blockNumber() >= 1 && block.blockNumber() < 2999;
            }
        };
        Hider hider;
        test::Fixture f;
        // 3,000 blocks: lines with a blank line after each, so that every line is a paragraph of its
        // own. Consecutive lines would flow as one paragraph (S033), whose layout reaches far below
        // the screen (block 364 with 34 blocks on screen and DejaVu Sans, past block 500 with the
        // fonts of Windows); this test is about hidden blocks, not about paragraphs.
        QByteArray markdown;
        for (int i = 0; i < 1500; ++i) {
            markdown += "line " + QByteArray::number(i) + "\n\n";
        }
        QVERIFY(f.open(f.writeFile(QStringLiteral("hidden.md"), markdown)));
        QCOMPARE(f.editor()->document()->blockCount(), 3001);
        f.settle();
        auto* editor = f.editor();
        auto* layout = editor->blockLayout();
        const auto* doc = editor->document();
        QVERIFY(doc->findBlockByNumber(500).layout()->lineCount() == 0);  // never on screen
        layout->addClaimant(&hider);
        {
            const ui::BlockLayout::Batch batch(layout);
            for (QTextBlock b = doc->findBlockByNumber(1); b.isValid() && b.blockNumber() < 2999; b = b.next()) {
                layout->setHidden(b, true);
            }
        }
        f.settle();
        editor->verticalScrollBar()->setValue(editor->verticalScrollBar()->maximum());
        f.settle();
        (void)editor->visibleBlockRange();
        for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
            (void)layout->blockBoundingRect(b);
        }
        int laidOut = 0;
        for (QTextBlock b = doc->findBlockByNumber(100); b.isValid() && b.blockNumber() < 2999; b = b.next()) {
            laidOut += b.layout()->lineCount() > 0 ? 1 : 0;
        }
        QCOMPARE(laidOut, 0);
        QVERIFY(!doc->findBlockByNumber(500).isVisible());
        QCOMPARE(layoutErrors(editor), QString());
        layout->removeClaimant(&hider);
    }

    // Found with S024: painting passes hidden blocks without rendering them. The panels of code
    // blocks and the decorations rendered every block between the first and the last on screen,
    // hidden ones too: 5,000 hidden lines of front matter cost about 35 ms on every repaint.
    void paintingSkipsHiddenBlocks() {
        struct Hider final : ui::BlockLayout::Claimant {  // so that the tables leave the lines hidden
            [[nodiscard]] bool claims(const QTextBlock& block) const override {
                return block.blockNumber() >= 1 && block.blockNumber() < 2999;
            }
        };
        Hider hider;
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("hidden.md"), numberedLines(3000))));
        f.settle();
        auto* editor = f.editor();
        auto* layout = editor->blockLayout();
        const auto* doc = editor->document();
        layout->addClaimant(&hider);
        {
            const ui::BlockLayout::Batch batch(layout);
            for (QTextBlock b = doc->findBlockByNumber(1); b.isValid() && b.blockNumber() < 2999; b = b.next()) {
                layout->setHidden(b, true);
            }
        }
        f.placeCaret(0);
        f.settle();
        const quint64 before = editor->styler().renderCount();
        editor->viewport()->repaint();
        QVERIFY2(editor->styler().renderCount() - before < 100,
                 qPrintable(QString::number(editor->styler().renderCount() - before)));
        layout->removeClaimant(&hider);
    }

    // Qt emits contentsChange before it tells the layout; the styler lays out visible blocks in
    // between (review of d11f16d, finding 1).
    void heightsStayConsistentWhenManyLinesAreInsertedInView() {
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("insert.md"), numberedLines(1000))));
        f.settle();
        QString wrapped;
        for (int i = 0; i < 600; ++i) {
            wrapped += QStringLiteral("inserted %1 ").arg(i) +
                       QString(300, QLatin1Char('w')).replace(QStringLiteral("wwww"), QStringLiteral("ww w")) +
                       QLatin1Char('\n');
        }
        f.placeCaret(5, 0);
        f.editor()->insertPlainText(wrapped);
        f.settle();
        QCOMPARE(layoutErrors(f.editor()), QString());
        f.editor()->document()->undo();
        f.settle();
        QCOMPARE(layoutErrors(f.editor()), QString());
    }

    // A new width re-estimates every block; the first line on screen must stay (finding 2).
    void resizingKeepsTheReadingPosition() {
        QByteArray markdown;
        for (int i = 0; i < 1500; ++i) {
            markdown += i % 10 == 0 ? "## Heading " + QByteArray::number(i) + '\n'
                                    : "line " + QByteArray::number(i) + ' ' +
                                          QByteArray(i % 3 == 0 ? 180 : 10, 'a').replace("aaaa", "aa a") + '\n';
        }
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("resize.md"), markdown)));
        f.settle();
        auto* bar = f.editor()->verticalScrollBar();
        for (int page = 0; page < 60 && bar->value() < bar->maximum(); ++page) {
            bar->triggerAction(QAbstractSlider::SliderPageStepAdd);
            f.settle();
        }
        // The reading position is the line at the top edge of the view, found by the text that starts
        // it. A line is at the top when it reaches the top edge, to half a pixel (the rounding of the
        // scroll value).
        const auto lineOf = [&](int position) {
            const QTextBlock block = f.editor()->document()->findBlock(position);
            return std::pair{block, block.layout()->lineForTextPosition(position - block.position())};
        };
        const auto atTop = [&](int position) {
            const auto [block, line] = lineOf(position);
            const qreal top = f.editor()->blockLayout()->blockBoundingRect(block).top() + line.y() - bar->value();
            return top <= 0.5 && top + line.height() >= -0.5;
        };
        const auto startsLine = [&](int position) {
            const auto [block, line] = lineOf(position);
            return block.position() + line.textStart() == position;
        };
        const QTextCursor before = f.editor()->cursorForPosition(QPoint(0, 0));
        QVERIFY(before.blockNumber() > 100);
        QVERIFY(atTop(before.position()) && startsLine(before.position()));

        // Narrower, the lines wrap anew (S033: blocks of a paragraph share lines), and the text that
        // started the top line may go on in a line that starts earlier; it is still in the top line.
        // Back at the old width, the same line is at the top again.
        f.window->resize(f.window->width() - 40, f.window->height());
        f.settle();
        QVERIFY(atTop(before.position()));
        f.window->resize(f.window->width() + 40, f.window->height());
        f.settle();
        QVERIFY(atTop(before.position()) && startsLine(before.position()));
    }

    void inputMethodComposesAtTheCaret() {
        constexpr auto markdown = "# Heading\n- item two\n";
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("ime.md"), markdown)));
        f.settle();

        for (const auto& [blockNumber, column] : {std::pair{0, 9}, std::pair{1, 6}}) {
            f.placeCaret(blockNumber, column);
            f.settle();
            const QRect caretBefore = f.editor()->cursorRect();

            QInputMethodEvent preedit(QStringLiteral("かな"), {});
            QCoreApplication::sendEvent(f.editor(), &preedit);
            const QRect imeRect = f.editor()->inputMethodQuery(Qt::ImCursorRectangle).toRect();
            QVERIFY2(std::abs(imeRect.center().y() - caretBefore.center().y()) <= caretBefore.height(),
                     qPrintable(QStringLiteral("pre-edit at y %1, caret at y %2")
                                    .arg(imeRect.center().y())
                                    .arg(caretBefore.center().y())));
            QVERIFY(imeRect.left() >= caretBefore.left());

            QInputMethodEvent commit;
            commit.setCommitString(QStringLiteral("仮名"));
            QCoreApplication::sendEvent(f.editor(), &commit);
            f.settle();
        }
        QCOMPARE(f.editor()->toPlainText(), QStringLiteral("# Heading仮名\n- item仮名 two\n"));
    }

    void exposesTextThroughAccessibility() {
        constexpr auto markdown = "# Heading\nBody text\n";
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("a11y.md"), markdown)));
        f.settle();
        QAccessibleInterface* iface = QAccessible::queryAccessibleInterface(f.editor());
        QVERIFY(iface != nullptr);
        QAccessibleTextInterface* text = iface->textInterface();
        QVERIFY(text != nullptr);
        const QString all = text->text(0, text->characterCount());
        QVERIFY2(all.contains(QStringLiteral("Heading")) && all.contains(QStringLiteral("Body text")), qPrintable(all));
    }
};

QTEST_MAIN(tst_s019_editor_surface)
#include "tst_s019_editor_surface.moc"
