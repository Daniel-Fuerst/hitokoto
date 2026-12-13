// SPDX-License-Identifier: GPL-3.0-or-later
// Applies core::LineRender to the editor's blocks, incrementally: edited lines and lines
// entering or leaving the revealed range are styled at once, everything else lazily
// (visible blocks first, the rest in short idle slices). No whole-document pass ever runs on
// the UI thread in one go.
#pragma once

#include "editor_formats.hpp"
#include "hitokoto/core/markdown.hpp"
#include "hitokoto/core/ordered_list.hpp"
#include "hitokoto/core/reveal.hpp"

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QTimer>

#include <algorithm>
#include <functional>
#include <optional>
#include <utility>
#include <vector>

class QTextDocument;
class QTextBlock;

namespace hitokoto::ui {

class BlockStyler : public QObject {
    Q_OBJECT
public:
    /// `visibleBlocks` returns the first and last block number currently on screen.
    BlockStyler(QTextDocument* document, const core::ElementRegistry& registry,
                std::function<std::pair<int, int>()> visibleBlocks, QObject* parent = nullptr);

    void setFormats(EditorFormats formats);
    [[nodiscard]] const EditorFormats& formats() const noexcept { return formats_; }
    /// The elements the lines are read with (S041: reading a pasted table, the text of cells).
    [[nodiscard]] const core::ElementRegistry& registry() const noexcept { return registry_; }

    /// Reveals the lines of `range` (caret or selection) and, for a range in a code block, the
    /// block's fences too (S021): the opening fence of the block that holds the first line and the
    /// closing fence of the block that holds the last one. A range on a line of a setext heading
    /// reveals its underline too (S023): every heading the range touches has its underline in the
    /// range or holds the range's last line.
    void setRevealed(core::LineRange range);
    [[nodiscard]] core::LineRange revealed() const noexcept { return revealed_; }
    [[nodiscard]] bool isRevealed(int blockNumber) const noexcept {
        return revealed_.contains(blockNumber) || blockNumber == revealedOpen_ || blockNumber == revealedClose_ ||
               blockNumber == revealedUnderline_;
    }
    /// S056: the revealed lines are this line alone (the caret, or a selection within the line).
    [[nodiscard]] bool revealedAlone(int blockNumber) const noexcept {
        return revealed_.first == revealed_.last && revealed_.first == blockNumber;
    }
    [[nodiscard]] bool isParagraphRevealed(int blockNumber) const noexcept {
        return isRevealed(blockNumber) || revealedParagraph_.contains(blockNumber);
    }

    /// Style the blocks on screen that are not styled yet (call after scrolling/resizing).
    void styleVisible();
    /// Forget all styling (e.g. after a theme change) and restyle lazily.
    void invalidateAll();

    /// True while this class changes formats (document signals caused by it can be ignored).
    [[nodiscard]] bool isBusy() const noexcept { return busy_; }
    /// True when every block is styled for the current reveal state, and no embedded element
    /// (registered with addPendingWork) has work left.
    [[nodiscard]] bool isComplete() const {
        return !idle_.isActive() && !fenceSearch_.isActive() && !paragraphSearch_.isActive() &&
               !frontMatterSearch_.isActive() && !underlineSearchTimer_.isActive() &&
               std::none_of(pendingWork_.begin(), pendingWork_.end(), [](const auto& work) { return work.second(); });
    }
    /// Work an embedded element does in idle slices after styling (S024: reading and building the
    /// properties block); isComplete() is false while `pending` returns true. `owner` removes it
    /// again before it goes away.
    void addPendingWork(const void* owner, std::function<bool()> pending) {
        pendingWork_.emplace_back(owner, std::move(pending));
    }
    void removePendingWork(const void* owner) {
        std::erase_if(pendingWork_, [owner](const auto& work) { return work.first == owner; });
    }
    /// S023/S024: the closing line of the front matter confirmed last (-1 = none), and whether a
    /// confirmation is still going on in idle slices (then the lines show as S023 shows them).
    [[nodiscard]] int frontMatterClose() const noexcept { return frontMatterClose_; }
    [[nodiscard]] bool frontMatterPending() const noexcept {
        return frontMatterSearch_.isActive() || frontMatter_.next >= 0;
    }
    /// Number of blocks styled so far (instrumentation for tests and benchmarks).
    [[nodiscard]] quint64 styledCount() const noexcept { return styledCount_; }
    /// Number of lines rendered so far (instrumentation for tests, S021).
    [[nodiscard]] quint64 renderCount() const noexcept { return renderCount_; }
    /// Number of lines whose setext level was passed up a paragraph so far (instrumentation for
    /// tests, S023 review O2).
    [[nodiscard]] quint64 levelSteps() const noexcept { return levelSteps_; }
    /// Number of lines the search for the extent of a paragraph walked so far (instrumentation for
    /// tests, S033).
    [[nodiscard]] quint64 extentSteps() const noexcept { return extentSteps_; }
    /// Number of lines whose block state was worked out on its own, outside the styling of the
    /// line, so far (instrumentation for tests, S033).
    [[nodiscard]] quint64 stateSteps() const noexcept { return stateSteps_; }
    /// Ends each idle slice, and every walk that otherwise ends after a time (setext walks, level
    /// jobs, the searches for a paragraph's extent, fences and front matter), after `blocks` blocks
    /// or lines, so that tests see the same slices on every machine (0 = by time, the default;
    /// instrumentation for tests, S033, review O3).
    void setSliceBlocksForTests(int blocks) noexcept { sliceBlocks_ = blocks; }

    /// How a block is shown right now (used for drawing decorations and hit testing).
    [[nodiscard]] core::LineRender renderFor(const QTextBlock& block);
    [[nodiscard]] core::BlockState blockStateBefore(const QTextBlock& block);
    /// The format ranges `block` gets for `render`: the formats of its pieces, and since S055 the
    /// leading spaces that align it under a list item's text widened to that item's prefix.
    [[nodiscard]] QList<QTextLayout::FormatRange> formatRanges(const QTextBlock& block, const core::LineRender& render,
                                                               const QString& text);

signals:
    void completed();
    /// The front matter was confirmed again (it may be the same); emitted possibly in the middle
    /// of a document change, so receivers only schedule work.
    void frontMatterConfirmed();

private:
    void onContentsChange(int position, int charsRemoved, int charsAdded);
    /// `renderFor`, and the line's link to the paragraph above when `link` is given (S023). Only
    /// styling walks a paragraph to find its setext level; other callers (painting, tables) get the
    /// level the line is shown with. Writes the source line to `sourceText` when requested.
    [[nodiscard]] core::LineRender renderLine(const QTextBlock& block, core::ParagraphLink* link, bool walk,
                                              QString* sourceText = nullptr);
    void styleRange(int first, int last);
    void restyleRevealRange(int first, int last);
    void styleBlock(const QTextBlock& block);
    /// Space above and below a block (ADR 0003): a code block panel's margin (S021), a thematic
    /// break's margin (S023), the same concealed and revealed.
    void applyBlockSpacing(const QTextBlock& block, const core::LineRender& render);
    void applyWrapIndent(const QTextBlock& block, const core::LineRender& render);
    void applyParagraphFlow(const QTextBlock& block, const core::LineRender& render);
    /// S055: makes the aligning spaces of `block` as wide as the prefix of the item they reach
    /// under (in `ranges`).
    void alignListLine(const QTextBlock& block, const core::LineRender& render,
                       QList<QTextLayout::FormatRange>& ranges);
    /// S055: keeps where the line stands in its list and gives the layout its list indent, hang and
    /// (S053) the pad before its number.
    void applyListPlace(const QTextBlock& block, const core::LineRender& render, qreal numberPad);
    /// The nearest list item line above `block` at `depth` (1 + nesting depth): the open item at
    /// that depth. Invalid if a shallower item or `kListLookback` lines come first.
    [[nodiscard]] QTextBlock listItemAbove(const QTextBlock& block, std::uint8_t depth);
    /// How far right of its line start the text (`toText`) or the content column of the item on
    /// `item` stands, measured on its laid-out first line.
    [[nodiscard]] std::optional<qreal> listItemOffset(const QTextBlock& item, bool toText);
    /// S053, decision 8: the digits of the widest number of the ordered list `block` is an item of
    /// (0: none), from the lists found last or by walking the list.
    [[nodiscard]] std::uint8_t numberColumnOf(const QTextBlock& block);
    /// Keeps `extent` among the lists found last.
    void rememberNumberList(const core::OrderedListExtent& extent);
    /// How far right of its line start the number of an ordered item rendered as `render` (with
    /// `ranges`, of `text`) moves so that it ends in its list's number column.
    [[nodiscard]] qreal numberPadFor(const core::LineRender& render, const QList<QTextLayout::FormatRange>& ranges,
                                     const QString& text) const;
    /// After an edit of lines `first` to `last` that may change lists: restyles the items of the
    /// lists around it whose number column changed.
    void recheckNumberColumns(int first, int last);
    /// After `block` was styled: if lines align to it as a list item and its prefix is no longer
    /// as wide as they were aligned to, restyles the lines inside the item.
    void recheckItemOffsets(const QTextBlock& block);
    /// The line after `block` when the table element needs it as lookahead, else empty.
    [[nodiscard]] static QString nextLineFor(const QTextBlock& block, core::BlockState state, const QString& text);
    [[nodiscard]] int expectedStyle(int blockNumber) const noexcept;
    [[nodiscard]] bool isStyled(const QTextBlock& block) const;
    [[nodiscard]] core::BlockState blockStateAfter(const QTextBlock& block);
    /// Opening and closing fence of the code block that holds `block` (S021); open -1 if `block` is
    /// not in a code block, close -1 if the block runs to the end of the document.
    struct CodeExtent {
        int open = -1;
        int close = -1;
    };
    [[nodiscard]] CodeExtent codeExtentOf(const QTextBlock& block);
    /// Walks on towards the fences of the block being searched for, at most `nanoseconds`; true
    /// when both are found.
    bool continueFenceSearch(qint64 nanoseconds);
    void fenceSearchSlice();
    void forgetExtent();
    /// Keeps the cached extent across an edit inside the block, else forgets it.
    void updateExtentAfterEdit(int position, int charsAdded);
    void scheduleFrom(int blockNumber);
    void idleSlice();
    /// Whether a walk has used up its budget after `steps` steps: more than `nanoseconds` since
    /// `timer`, looked at every `every` steps; with slices for tests, `sliceBlocks_` steps.
    [[nodiscard]] bool spent(int steps, const QElapsedTimer& timer, qint64 nanoseconds, int every) const;
    /// Whether a slice that started at `timer` has time left; always with slices for tests.
    [[nodiscard]] bool timeLeft(const QElapsedTimer& timer) const;

    // ---- S023 (ADR 0006): setext headings from below, front matter at the document start -------
    /// The setext level of the paragraph `block` belongs to, given the state after it; not
    /// resolved while the walk over the paragraph goes on in idle slices (then the last known one).
    struct Level {
        std::uint8_t level = 0;
        bool resolved = true;
    };
    [[nodiscard]] Level setextLevel(const QTextBlock& block, core::BlockState after, bool walk = true);
    /// A forward walk over a paragraph, from the line whose level is wanted to the first line that
    /// does not continue the paragraph.
    struct ParagraphSearch {
        core::BlockState inside;       ///< the state after every line of the paragraph
        int from = -1;                 ///< the line the walk started from
        int next = -1;                 ///< the next line to look at
        bool previousChanged = false;  ///< the walk changed the cached state of the line before `next`
        int lastAnswered = -1;         ///< the last line shown with the level it had while the walk went on
        int end = -1;                  ///< once found: the first line after the paragraph
        std::uint8_t level = 0;        ///< once found: the paragraph's level
        int applyNext = -1;            ///< next line to give the level to
        int restyle = -1;              ///< first line to restyle once the level is given
        /// A line at or below `from` with the paragraph's state waits for this walk; one past the
        /// paragraph's end is restyled when the walk ends.
        [[nodiscard]] bool covers(int number, core::BlockState after) const noexcept {
            return number >= from && after == inside;
        }
    };
    /// Walks on for at most `nanoseconds`; true when the paragraph's level is found and applied.
    bool continueParagraphSearch(ParagraphSearch& search, qint64 nanoseconds);
    /// One line of a walk, entered with the paragraph's state: its level if the walk ends there.
    std::optional<std::uint8_t> paragraphStep(QTextBlock& block, ParagraphSearch& search);
    /// Marks a styled block for restyling in idle slices.
    void restyleLater(QTextBlock& block);
    /// `level` for the lines from `first` to before `end` (invalid: the end of the document), and
    /// up the paragraph above.
    void giveLevel(const QTextBlock& first, const QTextBlock& end, std::uint8_t level);
    void paragraphSearchSlice();
    /// Gives the level found to the lines from `search.from` to before `search.end`, at most
    /// `nanoseconds`; restyles those that showed another one and passes it up to the lines above
    /// that continue into them. True when done.
    bool applyParagraphLevel(ParagraphSearch& search, const QElapsedTimer& timer, qint64 nanoseconds);
    /// `block` and the lines above it that continue into it get `level`; changed lines are restyled.
    void propagateLevelUp(const QTextBlock& block, std::uint8_t level);
    /// Work left over from a key (review O2): forgetting the level of the lines further up a
    /// paragraph (`end` < 0, from `line` upwards), or restyling the lines `line` to before `end`.
    struct LevelJob {
        int line = 0;
        int end = -1;
    };
    /// Goes on with `job` for at most `nanoseconds`; true when done.
    bool continueLevelJob(LevelJob& job, qint64 nanoseconds);
    /// After styling `block`: how it relates to the paragraph above, and the level that follows for
    /// the line above.
    void updateParagraphAbove(const QTextBlock& block, const core::LineRender& render, core::ParagraphLink link);
    /// S023/S033: the extent of the paragraph (and any setext underline) that holds `block`; walked
    /// within the synchronous budget and continued in idle slices when longer.
    struct ParagraphExtent {
        core::BlockState inside;
        int from = -1;       ///< a line known to be inside the paragraph
        int first = -1;      ///< first line of the paragraph, once known
        int last = -1;       ///< last line of the paragraph, once known
        int underline = -1;  ///< setext underline at last + 1, or -1
        int back = -1;       ///< next line to check in backward walk; -1 = first is known
        int forward = -1;    ///< next line to check in forward walk; -1 = last and underline are known
        bool valid = false;

        [[nodiscard]] int knownFirst() const noexcept { return back >= 0 ? back : first; }
        [[nodiscard]] int knownLast() const noexcept { return forward >= 0 ? std::max(forward - 1, from) : last; }
        [[nodiscard]] bool contains(int number) const noexcept {
            return valid &&
                   ((number >= knownFirst() && number <= knownLast()) || (underline >= 0 && number == underline));
        }
    };
    [[nodiscard]] ParagraphExtent paragraphExtentOf(const QTextBlock& block);
    [[nodiscard]] int paragraphStartOf(const QTextBlock& block);
    [[nodiscard]] core::ParagraphLink paragraphLinkOf(const QTextBlock& block, core::BlockState inside);
    [[nodiscard]] bool paragraphContinues(const QTextBlock& block, core::BlockState inside);
    /// Walks on towards the paragraph's ends and underline, at most `nanoseconds` and, given a
    /// `screen` (first and last block on screen), no further than past it; true when done.
    bool continueUnderlineSearch(qint64 nanoseconds, std::pair<int, int> screen = {-1, -1});
    void underlineSearchSlice();
    /// After an edit of lines `first` to `last`: keeps the paragraph extent found last if the edit
    /// leaves its lines continuing the paragraph.
    void updateUnderlineAfterEdit(int first, int last, int delta);
    /// After an edit: searches that walked over the edited lines start again.
    void restartParagraphSearchesAfterEdit(int firstEdited, int delta);

    /// Confirms whether the document starts with closed front matter (the state the first line is
    /// entered with), within the synchronous budget and then in idle slices.
    void checkFrontMatter();
    bool continueFrontMatterSearch(qint64 nanoseconds);
    void frontMatterSlice();
    /// After an edit of lines `first` to `last`: whether the front matter must be confirmed again.
    void frontMatterAfterEdit(int first, int last);

    QTextDocument* document_;
    const core::ElementRegistry& registry_;
    std::function<std::pair<int, int>()> visibleBlocks_;
    EditorFormats formats_;
    core::LineRange revealed_{0, 0};
    core::LineRange revealedParagraph_;  ///< paragraph lines revealed for revealed_ (S033)
    int revealedOpen_ = -1;              ///< fence revealed besides revealed_ (S021), -1 = none
    int revealedClose_ = -1;             ///< likewise
    int revealedUnderline_ = -1;         ///< setext underline revealed besides revealed_ (S023), -1 = none
    // The extent of the code block last looked up. A caret step inside a block, and typing in it,
    // reuse it, so their cost does not depend on the size of the block (review O2).
    // The code block searched last, and while a search runs, how far it got. A caret step inside
    // that block, and typing in it, reuse it, so their cost does not depend on the size of the
    // block (review O2). A search that does not finish at once (a large block, or one whose states
    // are not cached yet) goes on in idle slices; the fences it finds are revealed then.
    struct FenceSearch {
        core::BlockState inside;  ///< the state every line of the block carries
        int from = -1;            ///< a line known to be inside (where the search started)
        int open = -1;            ///< opening fence, once known
        int close = -1;           ///< closing fence once known; -1 after the search: runs to the end
        int back = -1;            ///< next line to look at above; -1 = the opening fence is known
        int forward = -1;         ///< next line to look at below; -1 = the end is known
        bool valid = false;
        [[nodiscard]] bool contains(int number) const noexcept;
        [[nodiscard]] CodeExtent known() const noexcept;
    };
    FenceSearch search_;
    QTimer fenceSearch_;
    std::vector<ParagraphSearch> paragraphSearches_;  ///< walks going on in idle slices, oldest first
    std::vector<LevelJob> levelJobs_;                 ///< done before the walks, oldest first
    QTimer paragraphSearch_;
    ParagraphExtent underline_;
    QTimer underlineSearchTimer_;
    core::BlockState startState_;  ///< the state the first line is entered with (front matter)
    int frontMatterClose_ = -1;    ///< closing line of the front matter confirmed last, -1 = none
    struct FrontMatterSearch {
        core::BlockState state;  ///< state after the line before `next`
        int next = -1;           ///< the next line to look at, -1 = no search
    };
    FrontMatterSearch frontMatter_;
    QTimer frontMatterSearch_;
    std::vector<std::pair<const void*, std::function<bool()>>> pendingWork_;
    /// S053, decision 8: ordered lists found last (their first and last item, column, delimiter and
    /// widest number), so that styling the items of a list walks it once. Forgotten on an edit that
    /// can change a list.
    struct NumberList {
        int first = 0;
        int last = 0;
        std::uint32_t column = 0;
        char16_t delimiter = 0;
        std::uint8_t digits = 0;
        std::vector<std::size_t> items;
    };
    std::vector<NumberList> numberLists_;
    int blockCount_ = 1;  ///< block count after the last change seen
    QTimer idle_;
    int idleNext_ = 0;
    int sliceBlocks_ = 0;  ///< blocks or lines per slice and walk for tests; 0 = by time
    bool busy_ = false;
    quint64 styledCount_ = 0;
    quint64 renderCount_ = 0;
    /// S056: the block rendered last and whether its line was blank, so that a blank line below it
    /// need not look up the line above in the document; forgotten on every change of the text.
    int lastRenderedBlock_ = -1;
    bool lastRenderedBlank_ = false;
    quint64 levelSteps_ = 0;
    quint64 extentSteps_ = 0;
    quint64 stateSteps_ = 0;
};

}  // namespace hitokoto::ui
