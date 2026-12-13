// SPDX-License-Identifier: GPL-3.0-or-later
// S009 (standing quality gate): the caret never stands in concealed text, except source lines
// represented by the always-visible valid front-matter properties block. Extended for code block
// fences (S021): a caret anywhere in a block reveals both fences, and no line of it moves.
// Extended for inline links (S022).
// Extended for thematic breaks and setext headings (S023): breaks revealed under the caret, underlines
// while the caret is on their heading; no line moves. Extended for front matter shown as properties
// (S024/S025): valid YAML stays concealed and does not change height as the caret moves.
// Extended for find highlights (S028): highlights change no geometry and never show a concealed
// marker; after Escape into a table the caret stays on shown lines.
// Extended for typeset formulas (S046/S047): the caret's line shows every formula's source, a `$$`
// block holding the caret shows all its lines, an input method commits into a formula's source,
// and the accessible text of a line with a typeset formula is its LaTeX source.
#include "block_layout.hpp"
#include "find_bar.hpp"
#include "find_controller.hpp"
#include "ui_test_support.hpp"

#include <QLineEdit>
#include <QToolButton>

#include <QAccessible>
#include <QAccessibleTableInterface>
#include <QInputMethodEvent>
#include <QMap>
#include <QRandomGenerator>
#include <QTableView>

#include <algorithm>
#include <array>

using namespace hitokoto;

namespace {

constexpr auto kDocument =
    "# Heading one\n"
    "Text with *emphasis*, **bold** and `code`.\n"
    "- a bullet\n"
    "  - a nested bullet\n"
    "```python title=\"x\"\n"
    "def f(x):\n"
    "\n"
    "    return x * 2\n"
    "```\n"
    "## Heading two\n"
    "~~~\n"
    "plain code\n"
    "~~~\n"
    "```c\n"
    "int main() {}\n"
    "```\n"
    "Lines with links: a standard [link](https://example.com) and a [titled link](https://example.com \"Title\").\n"
    "Badge link: [![CI](https://x/badge.svg)](https://github.com/x) and [nested **bold** link](https://nested.org).\n"
    "```\n"
    "unterminated block\n";

/// Fences of the code block holding `line` per the core, or {-1, -1}; close -1 if unterminated.
std::pair<int, int> fencesOf(const QTextDocument* doc, int line) {
    const auto& registry = test::registry();
    core::BlockState state;
    int open = -1;
    for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
        const std::u16string text = b.text().toStdU16String();
        const auto render = registry.render(text, {false, state});
        if (render.codeBlock && render.fenceLine && !state.active()) {
            open = b.blockNumber();
        }
        const bool closes = render.codeBlock && render.fenceLine && state.active();
        if (b.blockNumber() >= line && open >= 0 && render.codeBlock) {
            if (closes || !b.next().isValid()) {
                return {open, closes ? b.blockNumber() : -1};
            }
        } else if (b.blockNumber() >= line) {
            return {-1, -1};
        }
        if (closes) {
            open = -1;
        }
        state = render.blockState;
    }
    return {-1, -1};
}

}  // namespace

class tst_s009_concealment : public QObject {
    Q_OBJECT
private slots:
    void caretNeverInConcealedTextWhileWalking() {
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("gate.md"), kDocument)));
        f.settle();
        auto* editor = f.editor();
        auto& styler = editor->styler();
        const auto* doc = editor->document();
        std::vector<QRectF> concealedGeometry;
        f.placeCaret(doc->blockCount() - 1);
        f.placeCaret(9);  // a heading between the blocks: every block concealed
        f.settle();
        for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
            concealedGeometry.push_back(editor->blockLayout()->blockBoundingRect(b));
        }

        constexpr std::array kKeys = {Qt::Key_Up,   Qt::Key_Down, Qt::Key_Left,   Qt::Key_Right,
                                      Qt::Key_Home, Qt::Key_End,  Qt::Key_PageUp, Qt::Key_PageDown};
        QRandomGenerator rng(20261028);
        for (int step = 0; step < 600; ++step) {
            const auto key = kKeys.at(rng.bounded(static_cast<quint32>(kKeys.size())));
            test::keyClick(editor, key);
            f.settle();
            const QTextCursor c = editor->textCursor();
            const QTextBlock block = c.block();
            const auto column = static_cast<std::uint32_t>(c.positionInBlock());
            for (const auto& h : styler.renderFor(block).hidden) {
                QVERIFY2(column < h.span.start || column >= h.span.end() || h.span.length == 0,
                         qPrintable(QStringLiteral("step %1: caret in hidden text, line %2 column %3")
                                        .arg(step)
                                        .arg(block.blockNumber())
                                        .arg(column)));
            }
            // S021: a caret in a code block reveals both fences; no line of the block moves.
            const auto [open, close] = fencesOf(doc, block.blockNumber());
            if (open >= 0) {
                for (const int fence : {open, close}) {
                    if (fence >= 0) {
                        QVERIFY2(styler.renderFor(doc->findBlockByNumber(fence)).hidden.empty(),
                                 qPrintable(QStringLiteral("step %1: fence %2 concealed with the caret on line %3")
                                                .arg(step)
                                                .arg(fence)
                                                .arg(block.blockNumber())));
                    }
                }
                const int last = close >= 0 ? close : doc->blockCount() - 1;
                for (int n = open; n <= last; ++n) {
                    QCOMPARE(editor->blockLayout()->blockBoundingRect(doc->findBlockByNumber(n)),
                             concealedGeometry.at(static_cast<std::size_t>(n)));
                }
            }
        }
    }

    // S023: the break under the caret is revealed, every other break concealed; an underline is
    // revealed exactly while the caret is on a line of its heading; no line moves. (Front matter
    // walks in frontMatterWhileWalking since S024: entering it changes its height.)
    void thematicBreaksAndSetextHeadingsWhileWalking() {
        constexpr auto document =
            "Intro\n"               // 0 plain
            "\n"                    // 1
            "text\n"                // 2
            "# Heading\n"           // 3
            "---\n"                 // 4 break
            "Text above a break\n"  // 5
            "***\n"                 // 6 break
            "- item\n"              // 7
            "---\n"                 // 8 break
            "Setext line one\n"     // 9 heading 9-10
            "line two\n"            // 10
            "---\n"                 // 11 underline
            "\n"                    // 12
            "   _ _ _   \n"         // 13 break
            "* * *\n"               // 14 break
            "Title\n"               // 15 heading
            "===\n"                 // 16 underline
            "last line\n";          // 17
        const QList<int> breaks = {4, 6, 8, 13, 14};
        const QMap<int, std::pair<int, int>> underlines = {{11, {9, 10}}, {16, {15, 15}}};
        const QList<int> plain = {0, 2};
        // S056: the blank lines 1 and 12 and the empty last line 18 are gaps, open while the caret
        // is on them.
        const QList<int> gaps = {1, 12, 18};
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("breaks.md"), document)));
        auto* editor = f.editor();
        auto& styler = editor->styler();
        const auto* doc = editor->document();
        const auto geometryWithCaretOn = [&](int line) {
            f.placeCaret(line);
            f.settle();
            std::vector<QRectF> geometry;
            for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
                geometry.push_back(editor->blockLayout()->blockBoundingRect(b));
            }
            return geometry;
        };
        const std::vector<QRectF> concealedGeometry = geometryWithCaretOn(0);
        // S033: the two-line setext heading at 9-10 flows while the caret is outside 9..11 and
        // expands to its two source lines while the caret is on 9..11.
        const std::vector<QRectF> revealedHeadingGeometry = geometryWithCaretOn(9);
        QMap<int, std::vector<QRectF>> openGapGeometry;
        for (const int gap : gaps) {
            openGapGeometry.insert(gap, geometryWithCaretOn(gap));
        }
        f.placeCaret(12);
        f.settle();

        constexpr std::array kKeys = {Qt::Key_Up,   Qt::Key_Down, Qt::Key_Left,   Qt::Key_Right,
                                      Qt::Key_Home, Qt::Key_End,  Qt::Key_PageUp, Qt::Key_PageDown};
        QRandomGenerator rng(20261030);
        for (int step = 0; step < 300; ++step) {
            test::keyClick(editor, kKeys.at(rng.bounded(static_cast<quint32>(kKeys.size()))));
            f.settle();
            const int caretLine = editor->textCursor().blockNumber();
            const auto& expectedGeometry = (caretLine >= 9 && caretLine <= 11) ? revealedHeadingGeometry
                                           : gaps.contains(caretLine)          ? openGapGeometry[caretLine]
                                                                               : concealedGeometry;
            for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
                const int n = b.blockNumber();
                const auto render = styler.renderFor(b);
                const QString where = QStringLiteral("step %1, caret on %2, line %3").arg(step).arg(caretLine).arg(n);
                QVERIFY2(render.thematicBreak == breaks.contains(n), qPrintable(where));
                QVERIFY2((render.setextUnderline != 0) == underlines.contains(n), qPrintable(where));
                if (render.thematicBreak) {
                    QVERIFY2(render.hidden.empty() == (n == caretLine), qPrintable(where));
                }
                if (underlines.contains(n)) {
                    const auto [first, last] = underlines.value(n);
                    const bool onHeading = caretLine >= first && caretLine <= n;
                    QVERIFY2(render.hidden.empty() == onHeading, qPrintable(where + QStringLiteral(": underline")));
                }
                if (plain.contains(n)) {
                    QVERIFY2(render.empty(), qPrintable(where + QStringLiteral(": plain")));
                }
                if (gaps.contains(n)) {
                    QVERIFY2(render.gap == (n != caretLine), qPrintable(where + QStringLiteral(": gap")));
                }
                QVERIFY2(
                    editor->blockLayout()->blockBoundingRect(b) == expectedGeometry.at(static_cast<std::size_t>(n)),
                    qPrintable(where + QStringLiteral(": moved")));
            }
        }
    }

    // S025: valid front matter stays graphical while the caret walks; it is never on a concealed
    // source line, and no other line changes height.
    void frontMatterWhileWalking() {
        constexpr auto document =
            "---\n"                    // 0 front matter
            "title: A note\n"          // 1
            "date: 2026-10-30\n"       // 2
            "tags: [a, b]\n"           // 3
            "nested:\n"                // 4
            "  key: value\n"           // 5
            "---\n"                    // 6
            "# Heading\n"              // 7
            "Text with *emphasis*.\n"  // 8
            "```c\n"                   // 9
            "int x;\n"                 // 10
            "```\n"                    // 11
            "last line\n";             // 12
        constexpr int kClose = 6;
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("front-matter.md"), document)));
        f.placeCaret(12);
        f.settle();
        auto* editor = f.editor();
        const auto* doc = editor->document();
        QWidget* view = editor->propertiesView();
        QVERIFY2(view != nullptr, "the properties block with the caret below it");
        // Accessibility: a title and one element per row.
        QAccessibleInterface* a = QAccessible::queryAccessibleInterface(view);
        QVERIFY(a != nullptr);
        QCOMPARE(a->childCount(), 5);
        QCOMPARE(a->child(0)->text(QAccessible::Name), QStringLiteral("Properties"));
        QCOMPARE(a->child(1)->text(QAccessible::Name), QStringLiteral("title: A note"));

        const auto rectOf = [&](int n) { return editor->blockLayout()->blockBoundingRect(doc->findBlockByNumber(n)); };
        std::vector<QRectF> concealed;
        concealed.reserve(static_cast<std::size_t>(doc->blockCount()));
        for (int n = 0; n < doc->blockCount(); ++n) {
            concealed.push_back(rectOf(n));
        }
        constexpr std::array kKeys = {Qt::Key_Up,   Qt::Key_Down, Qt::Key_Left,   Qt::Key_Right,
                                      Qt::Key_Home, Qt::Key_End,  Qt::Key_PageUp, Qt::Key_PageDown};
        QRandomGenerator rng(20261031);
        for (int step = 0; step < 300; ++step) {
            test::keyClick(editor, kKeys.at(rng.bounded(static_cast<quint32>(kKeys.size()))));
            f.settle();
            const int caretLine = editor->textCursor().blockNumber();
            const QString where = QStringLiteral("step %1, caret on %2").arg(step).arg(caretLine);
            QVERIFY2(editor->propertiesView() != nullptr, qPrintable(where));
            if (caretLine > kClose) {
                QVERIFY2(rectOf(caretLine).height() > 0,
                         qPrintable(where + QStringLiteral(": caret on a concealed line")));
            }
            for (int n = kClose + 1; n < doc->blockCount(); ++n) {
                if (n == caretLine && doc->findBlockByNumber(n).text().isEmpty()) {
                    continue;  // S056: the empty last line is a gap, open while the caret is on it
                }
                const QRectF r = rectOf(n);
                const QRectF c = concealed.at(static_cast<std::size_t>(n));
                QVERIFY2(r.height() == c.height(),
                         qPrintable(where + QStringLiteral(": line %1 changed height").arg(n)));
                QVERIFY2(r.top() == c.top(), qPrintable(where + QStringLiteral(": line %1 moved").arg(n)));
            }
        }
    }

    void findHighlightsWhileWalking() {
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("find.md"), kDocument)));
        f.placeCaret(9);
        f.settle();
        auto* editor = f.editor();
        const auto* doc = editor->document();
        const auto rectOf = [&](int n) { return editor->blockLayout()->blockBoundingRect(doc->findBlockByNumber(n)); };
        std::vector<QRectF> before;
        before.reserve(static_cast<std::size_t>(doc->blockCount()));
        for (int n = 0; n < doc->blockCount(); ++n) {
            before.push_back(rectOf(n));
        }
        ui::FindController* find = f.window->findController();
        ui::FindBar* bar = f.window->findBar();
        find->open();
        test::keyClicks(bar->searchField(), QStringLiteral("link"));
        QVERIFY(QTest::qWaitFor([&] { return find->isComplete(); }, 30000));
        QVERIFY(find->matchCount() >= 4);
        QTest::mouseClick(bar->highlightAllToggle(), Qt::LeftButton);
        QVERIFY(find->highlightAll());
        f.settle();
        for (int n = 0; n < doc->blockCount(); ++n) {
            QVERIFY2(rectOf(n) == before.at(static_cast<std::size_t>(n)),
                     qPrintable(QStringLiteral("line %1 moved or changed height under the highlights").arg(n)));
        }
        const auto noMarkerUnderAHighlight = [&](const QString& where) {
            for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
                for (const auto& r : find->highlightFormats(b.blockNumber())) {
                    if (!r.format.hasProperty(QTextFormat::ForegroundBrush)) {
                        continue;
                    }
                    // Code review O11: no hidden range at all (collapsed or keeping its space).
                    const auto hidden = editor->styler().renderFor(b).hidden;
                    for (int col = r.start; col < r.start + r.length; ++col) {
                        const bool inHidden = std::any_of(hidden.begin(), hidden.end(), [col](const auto& h) {
                            return col >= static_cast<int>(h.span.start) && col < static_cast<int>(h.span.end());
                        });
                        QVERIFY2(
                            !test::isCollapsed(b, col) && !inHidden,
                            qPrintable(
                                where +
                                QStringLiteral(": marker on line %1, column %2 shows").arg(b.blockNumber()).arg(col)));
                    }
                }
            }
        };
        noMarkerUnderAHighlight(QStringLiteral("start"));
        editor->setFocus();
        constexpr std::array kKeys = {Qt::Key_Up,   Qt::Key_Down, Qt::Key_Left,   Qt::Key_Right,
                                      Qt::Key_Home, Qt::Key_End,  Qt::Key_PageUp, Qt::Key_PageDown};
        QRandomGenerator rng(20261107);
        for (int step = 0; step < 150; ++step) {
            test::keyClick(editor, kKeys.at(rng.bounded(static_cast<quint32>(kKeys.size()))));
            const bool stepped = step % 10 == 0;
            if (stepped) {
                test::keyClick(editor, Qt::Key_F3);  // the current match moves
            }
            f.settle();
            noMarkerUnderAHighlight(QStringLiteral("step %1").arg(step));
            if (stepped) {
                // Code review O11: no line moves when the current match moves (no table here).
                for (int n = 0; n < doc->blockCount(); ++n) {
                    QVERIFY2(rectOf(n) == before.at(static_cast<std::size_t>(n)),
                             qPrintable(QStringLiteral("step %1: line %2 moved").arg(step).arg(n)));
                }
            }
        }
    }

    void caretOnShownLinesAfterEscapeIntoATable() {
        constexpr auto document =
            "Above\n"
            "\n"
            "| Colour | Text |\n"
            "| --- | --- |\n"
            "| **red** and green | blue |\n"
            "\n"
            "Below\n";
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("table.md"), document)));
        f.placeCaret(0);
        f.settle();
        auto* editor = f.editor();
        const auto* doc = editor->document();
        ui::FindController* find = f.window->findController();
        find->open();
        test::keyClicks(f.window->findBar()->searchField(), QStringLiteral("red and"));
        QVERIFY(QTest::qWaitFor([&] { return find->isComplete(); }, 30000));
        test::keyClick(f.window->findBar()->searchField(), Qt::Key_Escape);
        QVERIFY(editor->textCursor().hasSelection());
        const auto rectOf = [&](int n) { return editor->blockLayout()->blockBoundingRect(doc->findBlockByNumber(n)); };
        constexpr std::array kKeys = {Qt::Key_Up, Qt::Key_Down, Qt::Key_Left, Qt::Key_Right, Qt::Key_Home, Qt::Key_End};
        QRandomGenerator rng(2811);
        for (int step = 0; step < 100; ++step) {
            f.settle();
            if (QApplication::focusWidget() == editor) {
                const int caret = editor->textCursor().blockNumber();
                const int anchor = doc->findBlock(editor->textCursor().anchor()).blockNumber();
                const QString where = QStringLiteral("step %1, caret on %2").arg(step).arg(caret);
                QVERIFY2(rectOf(caret).height() > 0, qPrintable(where + QStringLiteral(": caret on a hidden line")));
                QVERIFY2(rectOf(anchor).height() > 0, qPrintable(where + QStringLiteral(": anchor on a hidden line")));
            }
            QWidget* target = QApplication::focusWidget() != nullptr ? QApplication::focusWidget() : editor;
            test::keyClick(target, kKeys.at(rng.bounded(static_cast<quint32>(kKeys.size()))));
        }
    }

    // S046/S047: inline formulas are typeset off the caret's line and a `$$` block off the caret is
    // one panel. Walking, the caret never stands in collapsed or hidden source: its line shows every
    // formula's source, and a block holding the caret shows all its lines, none reserved or hidden.
    void typesetFormulasWhileWalking() {
        constexpr auto document =
            "# Formulas\n"                                  // 0
            "Inline $x^2$ and $\\frac{a}{b}$ in *text*.\n"  // 1 two inline formulas
            "above\n"                                       // 2
            "$$\n"                                          // 3 display block 3-5
            "\\sum_{k=1}^n k\n"                             // 4
            "$$\n"                                          // 5
            "below with $\\alpha$\n"                        // 6
            "last line\n";                                  // 7
        constexpr int kOpen = 3;
        constexpr int kClose = 5;
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("math.md"), document)));
        auto* editor = f.editor();
        auto& styler = editor->styler();
        const auto* doc = editor->document();
        auto* layout = qobject_cast<ui::BlockLayout*>(doc->documentLayout());
        QVERIFY(layout != nullptr);
        // The embedder refreshes on a queued call after the styler is done.
        const auto settleAll = [&] {
            f.settle();
            QCoreApplication::processEvents();
            f.settle();
        };
        const auto blockTypeset = [&] {
            if (layout->reservedHeight(doc->findBlockByNumber(kOpen)) <= 0) {
                return false;
            }
            for (int n = kOpen + 1; n <= kClose; ++n) {
                if (doc->findBlockByNumber(n).isVisible()) {
                    return false;
                }
            }
            return true;
        };
        const auto typesetOn = [&](const QTextBlock& b) {
            const auto render = styler.renderFor(b);
            return std::count_if(render.math.begin(), render.math.end(),
                                 [&](const auto& m) { return ui::EditorFormats::typeset(render, m); });
        };
        f.placeCaret(doc->blockCount() - 1);
        settleAll();
        QVERIFY2(blockTypeset(), "the block is typeset with the caret below it");
        QCOMPARE(typesetOn(doc->findBlockByNumber(1)), 2);
        QCOMPARE(typesetOn(doc->findBlockByNumber(6)), 1);

        // The whole document fits one page, so PageUp and PageDown (once each) jump to its ends;
        // arrows twice as often keep the walk in the middle, on the formulas.
        constexpr std::array kKeys = {Qt::Key_Up,   Qt::Key_Down, Qt::Key_Left,   Qt::Key_Right,
                                      Qt::Key_Up,   Qt::Key_Down, Qt::Key_Left,   Qt::Key_Right,
                                      Qt::Key_Home, Qt::Key_End,  Qt::Key_PageUp, Qt::Key_PageDown};
        QRandomGenerator rng(20261124);
        int stepsInBlock = 0;
        int stepsOnInlineLines = 0;
        for (int step = 0; step < 400; ++step) {
            const auto key = kKeys.at(rng.bounded(static_cast<quint32>(kKeys.size())));
            test::keyClick(editor, key);
            settleAll();
            const QTextCursor c = editor->textCursor();
            const QTextBlock block = c.block();
            const int caretLine = block.blockNumber();
            const int column = c.positionInBlock();
            const QString where = QStringLiteral("step %1, caret on %2 column %3").arg(step).arg(caretLine).arg(column);
            QVERIFY2(block.isVisible(), qPrintable(where + QStringLiteral(": caret on a hidden line")));
            QVERIFY2(layout->blockBoundingRect(block).height() > 0,
                     qPrintable(where + QStringLiteral(": caret on a line without height")));
            QCOMPARE(typesetOn(block), 0);
            for (int col = 0; col < block.length() - 1; ++col) {
                QVERIFY2(test::formatAt(block, col).fontLetterSpacing() == 0.0,
                         qPrintable(where + QStringLiteral(": column %1 reserves a formula").arg(col)));
            }
            if (column > 0) {
                QVERIFY2(!test::isCollapsed(block, column - 1) || !test::isCollapsed(block, column),
                         qPrintable(where + QStringLiteral(": caret in collapsed text")));
            }
            for (const auto& h : styler.renderFor(block).hidden) {
                const auto col = static_cast<std::uint32_t>(column);
                QVERIFY2(col <= h.span.start || col >= h.span.end() || h.span.length == 0,
                         qPrintable(where + QStringLiteral(": caret in hidden text")));
            }
            if (caretLine >= kOpen && caretLine <= kClose) {
                ++stepsInBlock;
                for (int n = kOpen; n <= kClose; ++n) {
                    const QTextBlock b = doc->findBlockByNumber(n);
                    QVERIFY2(b.isVisible() && layout->reservedHeight(b) <= 0,
                             qPrintable(where + QStringLiteral(": block line %1 not shown as source").arg(n)));
                    QVERIFY2(styler.renderFor(b).hidden.empty(),
                             qPrintable(where + QStringLiteral(": block line %1 conceals").arg(n)));
                }
            } else {
                QVERIFY2(blockTypeset(), qPrintable(where + QStringLiteral(": block not typeset")));
            }
            if (caretLine == 1 || caretLine == 6) {
                ++stepsOnInlineLines;
            }
            for (const int n : {1, 6}) {
                if (n != caretLine) {
                    QVERIFY2(typesetOn(doc->findBlockByNumber(n)) > 0,
                             qPrintable(where + QStringLiteral(": line %1 not typeset").arg(n)));
                }
            }
        }
        QVERIFY2(stepsInBlock > 10 && stepsOnInlineLines > 10, "the walk visits the block and the inline lines");
    }

    // S047: Down and Right from above and Up from below enter a typeset block on its opening line,
    // never on a hidden line; Left from the line below moves one character back, onto the end of
    // the closing `$$` (it used to land at the start of the formula line). The block shows its source.
    void caretEntersADisplayBlockOnItsLines() {
        constexpr auto document = "above\n$$\n\\frac{a}{b}\n$$\nbelow\n";
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("block.md"), document)));
        auto* editor = f.editor();
        const auto* doc = editor->document();
        auto* layout = qobject_cast<ui::BlockLayout*>(doc->documentLayout());
        QVERIFY(layout != nullptr);
        const auto settleAll = [&] {
            f.settle();
            QCoreApplication::processEvents();
            f.settle();
        };
        const auto shownAsSource = [&] {
            for (int n = 1; n <= 3; ++n) {
                const QTextBlock b = doc->findBlockByNumber(n);
                if (!b.isVisible() || layout->reservedHeight(b) > 0) {
                    return false;
                }
            }
            return true;
        };
        struct Entry {
            int line;
            int column;
            Qt::Key key;
            Qt::KeyboardModifiers modifiers;
            int toLine;
            int toColumn;
        };
        const std::array entries = {
            Entry{0, 0, Qt::Key_Down, Qt::NoModifier, 1, 0}, Entry{0, 5, Qt::Key_Right, Qt::NoModifier, 1, 0},
            Entry{4, 0, Qt::Key_Up, Qt::NoModifier, 1, 0}, Entry{4, 0, Qt::Key_Left, Qt::NoModifier, 3, 2},
            Entry{4, 0, Qt::Key_Left, Qt::ShiftModifier, 3, 2}};
        for (const auto& e : entries) {
            f.placeCaret(e.line, e.column);
            settleAll();
            QVERIFY(layout->reservedHeight(doc->findBlockByNumber(1)) > 0);
            test::keyClick(editor, e.key, e.modifiers);
            settleAll();
            const QTextCursor c = editor->textCursor();
            const QString where = QStringLiteral("from line %1 with key %2 (modifiers %3): caret on %4 column %5")
                                      .arg(e.line)
                                      .arg(e.key)
                                      .arg(e.modifiers.toInt())
                                      .arg(c.blockNumber())
                                      .arg(c.positionInBlock());
            QVERIFY2(c.blockNumber() == e.toLine && c.positionInBlock() == e.toColumn, qPrintable(where));
            QCOMPARE(c.hasSelection(), e.modifiers == Qt::ShiftModifier);
            QVERIFY2(shownAsSource(), qPrintable(where));
        }
    }

    // S046: an input method composes and commits inside a formula's source on the caret's line;
    // the committed text lands at the caret, and the formula is typeset again once the caret leaves.
    void inputMethodCommitsInsideAFormula() {
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("ime.md"), "a $x^2$ b\nsecond\n")));
        auto* editor = f.editor();
        const auto settleAll = [&] {
            f.settle();
            QCoreApplication::processEvents();
            f.settle();
        };
        f.placeCaret(0, 4);  // between "x" and "^"
        settleAll();
        const QRect caretBefore = editor->cursorRect();
        QInputMethodEvent preedit(QStringLiteral("あ"), {});
        QCoreApplication::sendEvent(editor, &preedit);
        settleAll();
        const QRect imeRect = editor->inputMethodQuery(Qt::ImCursorRectangle).toRect();
        QVERIFY2(std::abs(imeRect.center().y() - caretBefore.center().y()) <= caretBefore.height(),
                 qPrintable(QStringLiteral("pre-edit at y %1, caret at y %2")
                                .arg(imeRect.center().y())
                                .arg(caretBefore.center().y())));
        QVERIFY(imeRect.left() >= caretBefore.left());
        QInputMethodEvent commit;
        commit.setCommitString(QStringLiteral("\u03b1"));
        QCoreApplication::sendEvent(editor, &commit);
        settleAll();
        QCOMPARE(editor->toPlainText(), QStringLiteral("a $x\u03b1^2$ b\nsecond\n"));
        QCOMPARE(editor->textCursor().positionInBlock(), 5);
        const QTextBlock line = editor->document()->firstBlock();
        QVERIFY2(!test::isCollapsed(line, 4), "the source shows on the caret's line");
        f.placeCaret(1);
        settleAll();
        QVERIFY2(test::isCollapsed(line, 4) && test::formatAt(line, 3).fontLetterSpacing() > 0,
                 "the formula is typeset again off the caret's line");
    }

    // S046 decision 8, S047: the accessible text of lines with typeset formulas is their source,
    // LaTeX and dollars included, with the caret elsewhere and on them.
    void screenReaderReadsTheSourceOfTypesetFormulas() {
        constexpr auto document = "a $x^2$ b\n$$\n\\frac{a}{b}\n$$\nlast\n";
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("a11y.md"), document)));
        auto* editor = f.editor();
        const auto settleAll = [&] {
            f.settle();
            QCoreApplication::processEvents();
            f.settle();
        };
        QAccessibleInterface* iface = QAccessible::queryAccessibleInterface(editor);
        QVERIFY(iface != nullptr);
        QAccessibleTextInterface* text = iface->textInterface();
        QVERIFY(text != nullptr);
        for (const int caretLine : {4, 0, 2}) {
            f.placeCaret(caretLine);
            settleAll();
            const QString where = QStringLiteral("caret on %1").arg(caretLine);
            QCOMPARE(text->text(0, text->characterCount()), QString::fromUtf8(document));
            int start = -1;
            int end = -1;
            QCOMPARE(text->textAtOffset(4, QAccessible::LineBoundary, &start, &end).trimmed(),
                     QStringLiteral("a $x^2$ b"));
            const int fraction = static_cast<int>(QString::fromUtf8(document).indexOf(QStringLiteral("\\frac")));
            QVERIFY2(text->textAtOffset(fraction, QAccessible::LineBoundary, &start, &end)
                         .contains(QStringLiteral("\\frac{a}{b}")),
                     qPrintable(where));
        }
    }

    // S033: soft and hard line breaks in flowing paragraphs and bullet continuations; the caret is
    // never in a concealed range (leading continuation spaces, trailing hard-break markers, inline
    // markers), and the paragraph holding the caret reveals all its source lines onto separate lines.
    void flowingParagraphsWhileWalking() {
        constexpr auto document =
            "# Title\n"                                     // 0
            "   First line with *emphasis*  \n"             // 1
            "   second line with \\*escape\\*\n"            // 2
            "   third line\\\n"                             // 3
            "   fourth line [link](https://example.com)\n"  // 4
            "\n"                                            // 5
            "- bullet item one\n"                           // 6
            "  continued with **bold** text\n"              // 7
            "\n"                                            // 8
            "End line\n";                                   // 9
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("flow.md"), document)));
        f.placeCaret(0);
        f.settle();
        auto* editor = f.editor();
        auto& styler = editor->styler();
        const auto* doc = editor->document();
        std::vector<QRectF> concealedGeometry;
        for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
            concealedGeometry.push_back(editor->blockLayout()->blockBoundingRect(b));
        }

        constexpr std::array kKeys = {Qt::Key_Up,   Qt::Key_Down, Qt::Key_Left,   Qt::Key_Right,
                                      Qt::Key_Home, Qt::Key_End,  Qt::Key_PageUp, Qt::Key_PageDown};
        QRandomGenerator rng(20261109);
        for (int step = 0; step < 250; ++step) {
            test::keyClick(editor, kKeys.at(rng.bounded(static_cast<quint32>(kKeys.size()))));
            f.settle();
            const QTextCursor c = editor->textCursor();
            const QTextBlock block = c.block();
            const int caretLine = block.blockNumber();
            const auto column = static_cast<std::uint32_t>(c.positionInBlock());
            for (const auto& h : styler.renderFor(block).hidden) {
                QVERIFY2(column < h.span.start || column >= h.span.end() || h.span.length == 0,
                         qPrintable(QStringLiteral("step %1: caret in hidden text, line %2 column %3")
                                        .arg(step)
                                        .arg(caretLine)
                                        .arg(column)));
            }
            if (caretLine >= 1 && caretLine <= 4) {
                for (int n = 1; n <= 4; ++n) {
                    const QTextBlock b = doc->findBlockByNumber(n);
                    const auto r = styler.renderFor(b);
                    QVERIFY(!r.flowsToNext);
                    QVERIFY(!r.hardBreak);
                    QVERIFY(!editor->blockLayout()->sharesLineWithPrevious(b));
                }
            } else if (caretLine >= 6 && caretLine <= 7) {
                for (int n = 6; n <= 7; ++n) {
                    const QTextBlock b = doc->findBlockByNumber(n);
                    const auto r = styler.renderFor(b);
                    QVERIFY(!r.flowsToNext);
                    QVERIFY(!editor->blockLayout()->sharesLineWithPrevious(b));
                }
            } else if (!block.text().isEmpty()) {
                // S056: on the blank lines 5 and 8 and the empty last line, a gap opens.
                for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
                    QCOMPARE(editor->blockLayout()->blockBoundingRect(b),
                             concealedGeometry.at(static_cast<std::size_t>(b.blockNumber())));
                }
            }
        }
    }

    // S040, decision 13: a selection of cells, rows or columns reaches screen readers through the
    // table view's selection model.
    void aSelectionOfCellsIsReportedToScreenReaders() {
        test::Fixture f;
        QVERIFY(f.open(f.writeFile(QStringLiteral("cells.md"),
                                   "| A | B | C |\n| --- | --- | --- |\n| a | b | c |\n"
                                   "| d | e | f |\n")));
        f.settle();
        QTableView* view = f.editor()->tableViewAt(0);
        QVERIFY(view != nullptr);
        QTest::mouseClick(view->viewport(), Qt::LeftButton, {}, view->visualRect(view->model()->index(1, 1)).center());
        QCoreApplication::processEvents();
        QAccessibleInterface* table = QAccessible::queryAccessibleInterface(view);
        QVERIFY(table != nullptr && table->tableInterface() != nullptr);
        QCOMPARE(table->tableInterface()->selectedCellCount(), 0);  // the caret in a cell selects nothing
        // Two cells.
        test::keyClick(QApplication::focusWidget(), Qt::Key_Right, Qt::ShiftModifier);
        test::keyClick(QApplication::focusWidget(), Qt::Key_Right, Qt::ShiftModifier);
        test::keyClick(QApplication::focusWidget(), Qt::Key_Right, Qt::ShiftModifier);
        QCOMPARE(table->tableInterface()->selectedCellCount(), 2);
        // A row.
        test::keyClick(QApplication::focusWidget(), Qt::Key_Space, Qt::ShiftModifier);
        QCOMPARE(table->tableInterface()->selectedRows(), QList<int>{1});
        // A column.
        test::keyClick(QApplication::focusWidget(), Qt::Key_Escape);
#ifdef Q_OS_MACOS
        test::keyClick(QApplication::focusWidget(), Qt::Key_Space, Qt::MetaModifier);
#else
        test::keyClick(QApplication::focusWidget(), Qt::Key_Space, Qt::ControlModifier);
#endif
        QCOMPARE(table->tableInterface()->selectedColumns(), QList<int>{1});
        QCOMPARE(table->tableInterface()->selectedCellCount(), 3);
    }
};

QTEST_MAIN(tst_s009_concealment)
#include "tst_s009_concealment.moc"
