// SPDX-License-Identifier: GPL-3.0-or-later
// S019 / ADR 0003: the editor's document layout. One QTextLayout per block, laid out lazily, with
// geometry in pixels. A block can be hidden or reserve a fixed height for an embedded widget.
#pragma once

#include "hitokoto/core/height_index.hpp"

#include <QAbstractTextDocumentLayout>
#include <QTextBlock>

#include <optional>
#include <vector>

class QTextDocument;

namespace hitokoto::ui {

class BlockLayout : public QAbstractTextDocumentLayout {
    Q_OBJECT
    // QWidgetTextControl sets the caret width through this property (as on Qt's own layouts).
    Q_PROPERTY(int cursorWidth READ cursorWidth WRITE setCursorWidth)
public:
    explicit BlockLayout(QTextDocument* document);

    /// An embedded element that hides blocks or reserves height on them (S018 tables, S024
    /// properties). Each one asks the layout before it undoes hidden or reserved state it finds,
    /// so none undoes another's (S024 review O4); a new one registers and changes no other.
    class Claimant {
    public:
        Claimant() = default;
        Claimant(const Claimant&) = delete;
        Claimant& operator=(const Claimant&) = delete;
        virtual ~Claimant() = default;
        /// Whether `block` is hidden or reserves its height for this element now.
        [[nodiscard]] virtual bool claims(const QTextBlock& block) const = 0;
    };
    void addClaimant(const Claimant* claimant);
    void removeClaimant(const Claimant* claimant);
    /// Whether an element other than `asker` claims `block`.
    [[nodiscard]] bool claimedByOther(const QTextBlock& block, const Claimant* asker) const;

    /// Makes `block` exactly `height` pixels high (its text is not drawn), e.g. for an embedded
    /// table; 0 restores the normal layout.
    void setReservedHeight(const QTextBlock& block, qreal height);
    [[nodiscard]] qreal reservedHeight(const QTextBlock& block) const;

    /// Hides `block` (height 0, the caret skips it) or shows it again.
    void setHidden(const QTextBlock& block, bool hidden);

    /// Space above the first and below the last line of `block`, part of its height (the margin
    /// of a code block panel, S021). The lines start `above` pixels down.
    void setBlockSpacing(const QTextBlock& block, qreal above, qreal below);
    [[nodiscard]] qreal spaceAbove(const QTextBlock& block) const;
    [[nodiscard]] qreal spaceBelow(const QTextBlock& block) const;

    /// Columns in the block's first line up to which continuation lines indent (hanging indent, S003); 0 = none.
    void setWrapIndent(const QTextBlock& block, int columns);
    [[nodiscard]] int wrapIndent(const QTextBlock& block) const;
    /// Default indent applied to the start of a list line (S003; `list.indent`, S055).
    [[nodiscard]] qreal bulletIndent() const;
    /// The list indent in average character widths of the default font (theme token `list.indent`).
    void setListIndent(qreal characters);
    /// S055: whether `block` is part of a list (it starts at the list indent), and how far right of
    /// its start its window-wrapped lines hang when that is not a column of its own (a lazy line);
    /// `hangOffset` < 0 = by `wrapIndent`.
    /// S053, decision 8: `numberPad` pixels more before an ordered item's number, so that it ends in
    /// its list's number column.
    void setListPlace(const QTextBlock& block, bool listLine, qreal hangOffset, qreal numberPad = 0);
    [[nodiscard]] bool isListLine(const QTextBlock& block) const;
    [[nodiscard]] qreal hangOffset(const QTextBlock& block) const;
    [[nodiscard]] qreal numberPad(const QTextBlock& block) const;

    /// S033: whether `block` flows into `block.next()` (soft break) or starts `block.next()` on a
    /// new line of the same flowing paragraph (hard break). S056: or is a gap, the concealed blank
    /// line after a block, as high as gapHeight() (it then neither flows nor breaks).
    void setParagraphFlow(const QTextBlock& block, bool flowsToNext, bool hardBreak, bool gap = false);
    [[nodiscard]] bool flowsToNext(const QTextBlock& block) const;
    [[nodiscard]] bool hardBreak(const QTextBlock& block) const;
    [[nodiscard]] bool isGap(const QTextBlock& block) const;
    /// S056: the height of a gap from the theme (`paragraph.spacing`); unset = half the line height
    /// of the document's default font.
    void setGapSpacing(std::optional<qreal> spacing);
    [[nodiscard]] qreal gapHeight() const;
    [[nodiscard]] bool sharesLineWithPrevious(const QTextBlock& block) const;

    /// The first block of the visual line at document y, or an invalid block below the last one.
    /// Blocks of a flowing paragraph share lines; this walks back to the first block of the shared
    /// line (for painting and hit tests, which go along the line from there).
    [[nodiscard]] QTextBlock firstBlockOfLineAt(qreal y) const;
    /// The block whose own lines cover document y (the text there, for a reading position), or an
    /// invalid block below the last one. Unlike firstBlockOfLineAt, it does not walk back to the
    /// first block of a shared line (S033).
    [[nodiscard]] QTextBlock blockOfTextAt(qreal y) const;
    /// Lays out `block` now unless it already has lines.
    void ensureBlockLayout(const QTextBlock& block) const;
    /// How far the next block starts below the top of `block`: its height, or, when the next block
    /// shares its last line (S033), the top of that line. Estimated while `block` has no lines.
    [[nodiscard]] qreal advanceOf(const QTextBlock& block) const;
    /// Takes the block's height from the lines it has now; for callers that set the lines of a
    /// block's QTextLayout themselves (table rows, S018).
    void blockLayoutChanged(const QTextBlock& block);

    /// Collects size changes while many blocks are restyled (idle slices) and reports them once
    /// at the end, instead of after every block. Nests.
    class Batch {
    public:
        explicit Batch(BlockLayout* layout);
        ~Batch();
        Batch(const Batch&) = delete;
        Batch& operator=(const Batch&) = delete;

    private:
        BlockLayout* layout_;
    };
    [[nodiscard]] bool inBatch() const noexcept { return batch_ > 0; }

    /// How many times a block's lines were laid out so far (instrumentation for tests).
    [[nodiscard]] quint64 blockLayouts() const noexcept { return blockLayouts_; }

    [[nodiscard]] int cursorWidth() const noexcept { return cursorWidth_; }
    void setCursorWidth(int width);

    // QAbstractTextDocumentLayout
    void draw(QPainter* painter, const PaintContext& context) override;
    [[nodiscard]] int hitTest(const QPointF& point, Qt::HitTestAccuracy accuracy) const override;
    [[nodiscard]] int pageCount() const override;
    [[nodiscard]] QSizeF documentSize() const override;
    [[nodiscard]] QRectF frameBoundingRect(QTextFrame* frame) const override;
    [[nodiscard]] QRectF blockBoundingRect(const QTextBlock& block) const override;

signals:
    /// A block at document y `top` changed from `oldHeight` to `newHeight`. Lets the view keep its
    /// content still when blocks above the viewport change height.
    void blockHeightChanged(qreal top, qreal oldHeight, qreal newHeight);
    /// A batch ended; emitted before the document size of the batch is reported, so that the view
    /// keeps its content still before the scroll range changes.
    void batchFinished();
    /// Blocks are gone although the change reports nothing removed: Qt lays out a cleared document
    /// (documentChanged 0, 0, 1) before it reports the removal through contentsChange. Emitted
    /// before anything else of the change, so that nothing keeps using the old blocks (S018).
    void blocksGoneUnreported();

protected:
    void documentChanged(int position, int charsRemoved, int charsAdded) override;

private:
    [[nodiscard]] qreal availableWidth() const;
    [[nodiscard]] qreal margin() const;
    void refreshMetrics();
    [[nodiscard]] bool inSync() const;
    /// While the layout is not in sync, remembers `block` for storeDeferredHeights and returns true.
    bool deferWhileOutOfSync(const QTextBlock& block);
    void applyChange(int position, int charsRemoved, int charsAdded);
    void storeDeferredHeights();
    [[nodiscard]] qreal estimatedHeight(const QTextBlock& block) const;
    /// Whether `block` is estimated to go on in the last line of the block before it (S033, review
    /// O2): as the styler set it once the block before is styled; before that, when both blocks have
    /// text, as most consecutive lines of Markdown are lines of one paragraph.
    [[nodiscard]] bool estimatedGap(const QTextBlock& block) const;
    /// S056: setParagraphFlow() for a line that only becomes a gap or stops being one; false if
    /// the change is more than that.
    bool changeGapOnly(const QTextBlock& block, int oldEnd, int newEnd);
    [[nodiscard]] bool estimatedToFlowOn(const QTextBlock& block) const;
    /// Lays out the lines of `block` (wrapping at the available width) and returns its height.
    qreal layoutBlock(const QTextBlock& block) const;
    qreal layoutSingleBlock(const QTextBlock& block, qreal& subLeft, qreal& subWidth) const;
    void layoutContinuationBlock(const QTextBlock& prev, const QTextBlock& cur, qreal subLeft, qreal subWidth) const;
    /// How far a chain is laid out: `Extend` lays out what `target` needs to be drawn (up to
    /// kMaxLookback blocks before it, and blocks after it that share its last line); `LaidOutOnly`
    /// lays out again only blocks that have lines (and `target`), for changes to blocks laid out
    /// before, so that laying them out again does not grow the laid-out part of a long paragraph.
    enum class ChainScope { Extend, LaidOutOnly };
    int layoutParagraphChain(const QTextBlock& target, bool emitNow, ChainScope scope = ChainScope::Extend) const;
    void flushDirtyChains(bool emitNow) const;
    [[nodiscard]] bool continuesFlowFrom(const QTextBlock& prev, const QTextBlock& cur) const;
    [[nodiscard]] qreal heightOf(const QTextBlock& block) const;
    /// Stores `height` for block `number`; emits the size and height signals when it changed.
    void setHeight(int number, qreal height, bool emitNow) const;
    /// Estimated heights for every block (loading, a new width).
    void estimateAll();
    void scheduleSizeChange() const;

    // Heights per block number with their prefix sums: block <-> y in O(log n), new lines too.
    // Mutable: blocks are laid out lazily from const queries (blockBoundingRect, hitTest), like
    // Qt's layouts.
    std::vector<const Claimant*> claimants_;
    mutable core::HeightIndex heights_;
    mutable bool sizeChangePending_ = false;
    mutable std::vector<QTextBlock> deferred_;  ///< laid out while heights_ was stale
    bool deferredRepaint_ = false;              ///< a deferred block was shown, hidden or resized
    mutable std::vector<int> dirtyBlocks_;      ///< flowing chains to relayout at batch end
    mutable bool flushingDirty_ = false;
    mutable quint64 blockLayouts_ = 0;
    qreal laidOutWidth_ = -1;
    qreal lineSpacing_ = 0;       ///< of the default font, for estimates
    qreal averageCharWidth_ = 0;  ///< of the default font (the bullet indent)
    qreal listIndentChars_ = 2;   ///< the list indent in average character widths (S055)
    qreal textCharWidth_ = 0;     ///< per character of running text in the default font, for estimates
    qreal spaceWidth_ = 0;        ///< width of a space in the default font (S033)
    /// `paragraph.spacing` (S056); unset = half a line of the default font.
    std::optional<qreal> gapSpacing_;
    int cursorWidth_ = 1;
    int batch_ = 0;
    mutable bool batchChanged_ = false;
    bool batchNeedsRepaint_ = false;
};

}  // namespace hitokoto::ui
