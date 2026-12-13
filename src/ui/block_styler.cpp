// SPDX-License-Identifier: GPL-3.0-or-later
#include "block_styler.hpp"

#include "block_data.hpp"
#include "block_layout.hpp"
#include "block_user_state.hpp"
#include "hitokoto/core/ordered_list.hpp"
#include "qt_bridge.hpp"

#include <QElapsedTimer>
#include <QFontMetricsF>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextLayout>

#include <algorithm>
#include <limits>
#include <optional>
#include <vector>

namespace hitokoto::ui {
namespace {

/// A line that is empty or holds only spaces and tabs (CommonMark 4.9; S056).
bool isBlankLine(const QString& text) {
    return std::all_of(text.begin(), text.end(), [](QChar c) { return c == u' ' || c == u'\t'; });
}

/// isBlankLine() for a block, copying its text only when it starts with a space or a tab (S056).
bool isBlankBlock(const QTextBlock& block) {
    if (block.length() <= 1) {
        return true;
    }
    const QChar first = block.document()->characterAt(block.position());
    if (first != u' ' && first != u'\t') {
        return false;
    }
    return isBlankLine(block.text());
}

// The walk over a paragraph (S023) runs synchronously for this long, then in idle slices.
constexpr qint64 kParagraphSearchNanoseconds = 2'000'000;
// A changed setext level is passed up this many lines of a paragraph on a key; the lines above
// forget their level and are restyled in idle slices (review O2).
constexpr int kSynchronousLevelLines = 2048;
// Ranges up to this size are styled synchronously; larger ones on screen + in idle slices.
constexpr int kSynchronousLimit = 400;
/// An item's lines are near it; past this many lines a line keeps its natural widths (S055), and a
/// changed item restyles no further (recheckItemOffsets).
constexpr int kListLookback = 512;
constexpr qint64 kSliceNanoseconds = 6'000'000;
// Searching the fences of a code block (S021) runs synchronously for this long, then in slices.
constexpr qint64 kFenceSearchNanoseconds = 4'000'000;

int stateBits(const QTextBlock& block) {
    const int bits = block.userState();
    return bits < 0 ? 0 : bits;
}

void setStyled(QTextBlock& block, int style) {
    block.setUserState((stateBits(block) & ~kStyleMask) | style);
}

/// The cached block state after `block`, if known. Joining lines can pair the user state of one
/// line with the BlockData of another; such a mix counts as unknown.
std::optional<core::BlockState> cachedBlockState(const QTextBlock& block) {
    const int bits = stateBits(block);
    if ((bits & kStateKnown) == 0) {
        return std::nullopt;
    }
    if ((bits & kStateActive) == 0) {
        return core::BlockState{0, 0, static_cast<std::uint16_t>((bits & kParagraphMask) >> kParagraphShift), {}};
    }
    const auto* data = dynamic_cast<const BlockData*>(block.userData());
    if (data != nullptr && data->holdsState) {
        return data->blockState;
    }
    return std::nullopt;
}

/// Caches the state after `block`. A changed state makes the line's setext level unknown.
void cacheBlockState(QTextBlock& block, core::BlockState state) {
    auto* data = dynamic_cast<BlockData*>(block.userData());
    const auto previous = cachedBlockState(block);
    int keep = stateBits(block) & ~kCachedStateBits;
    if (previous && *previous != state) {
        keep &= ~kLevelKnown;  // found for another state
        if (QTextBlock next = block.next(); next.isValid()) {
            next.setUserState(stateBits(next) & ~kLinkKnown);
        }
    }
    if (state.active() || state.list.depth > 0) {
        if (data == nullptr) {
            data = new BlockData;
            block.setUserData(data);
        }
        data->blockState = state;
        data->holdsState = true;
        block.setUserState(keep | kStateKnown | kStateActive);
        return;
    }
    if (data != nullptr) {
        data->blockState = {};
        data->holdsState = false;
        if (data->empty()) {
            block.setUserData(nullptr);  // deletes it
        }
    }
    block.setUserState(keep | kStateKnown | (static_cast<int>(state.paragraph) << kParagraphShift));
}

bool levelKnown(const QTextBlock& block) {
    return (stateBits(block) & kLevelKnown) != 0;
}

/// The setext level the line was last computed or shown with.
std::uint8_t levelOf(const QTextBlock& block) {
    return static_cast<std::uint8_t>((stateBits(block) & kLevelMask) >> kLevelShift);
}

void setLevel(QTextBlock& block, std::uint8_t level, bool known) {
    const int bits = stateBits(block) & ~(kLevelKnown | kLevelMask);
    block.setUserState(bits | (known ? kLevelKnown : 0) | (static_cast<int>(level) << kLevelShift));
}

void forgetLevel(QTextBlock& block) {
    block.setUserState(stateBits(block) & ~kLevelKnown);
}

void forgetLink(QTextBlock& block) {
    block.setUserState(stateBits(block) & ~kLinkKnown);
}

int linkCode(core::ParagraphLink link) {
    return link.underline != 0 ? 1 + link.underline : link.continues ? kLinkContinues : 0;
}

void storeLink(QTextBlock& block, core::ParagraphLink link) {
    const int bits = stateBits(block) & ~kLinkMask;
    block.setUserState(bits | kLinkKnown | (linkCode(link) << kLinkShift));
}

/// The stored link of `block` to the paragraph above, if known.
std::optional<int> storedLink(const QTextBlock& block) {
    const int bits = stateBits(block);
    if ((bits & kLinkKnown) == 0) {
        return std::nullopt;
    }
    return (bits & kLinkMask) >> kLinkShift;
}

std::u16string_view viewOrEmpty(const QString& text) {
    return text.isEmpty() ? std::u16string_view{} : view(text);
}

/// The lines of `document` for a walk of the core. A walk reads neighbouring lines, so the block
/// read last is the start for the next one: a step costs no search through the document.
core::LineAt linesOf(const QTextDocument* document) {
    // The block's number is kept beside it: QTextBlock::blockNumber() searches the document.
    return [document, last = QTextBlock{}, lastNumber = -1](std::size_t i) mutable -> std::optional<std::u16string> {
        if (i > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
            return std::nullopt;
        }
        const int number = static_cast<int>(i);
        constexpr int kNear = 8;
        if (last.isValid() && std::abs(lastNumber - number) <= kNear) {
            for (; last.isValid() && lastNumber < number; ++lastNumber) {
                last = last.next();
            }
            for (; last.isValid() && lastNumber > number; --lastNumber) {
                last = last.previous();
            }
        } else {
            last = document->findBlockByNumber(number);
            lastNumber = number;
        }
        return last.isValid() ? std::optional<std::u16string>{last.text().toStdU16String()} : std::nullopt;
    };
}

/// Whether an edit at `position` that stays in one line leaves that line's place in a list as it
/// is: the first word of the line and a blank after it lie before the edit, so its indentation,
/// its being a list item, its number and delimiter, and its being blank do not change (S053,
/// decision 8: typing in an item's text walks no list).
bool keepsListShape(const QTextBlock& block, int position) {
    const QString text = block.text();
    const int column = position - block.position();
    int i = 0;
    while (i < text.size() && (text[i] == QLatin1Char(' ') || text[i] == QLatin1Char('\t'))) {
        ++i;
    }
    if (i >= column) {
        return false;
    }
    while (i < text.size() && text[i] != QLatin1Char(' ') && text[i] != QLatin1Char('\t')) {
        ++i;
    }
    return i < column;
}

/// Lists kept by the styler; the oldest goes when a new one comes.
constexpr std::size_t kNumberListsKept = 16;
/// Lines walked away from an edit to find the lists around it (S053, decision 8).
constexpr std::size_t kNumberListReach = 2048;
}  // namespace

BlockStyler::BlockStyler(QTextDocument* document, const core::ElementRegistry& registry,
                         std::function<std::pair<int, int>()> visibleBlocks, QObject* parent)
    : QObject(parent), document_(document), registry_(registry), visibleBlocks_(std::move(visibleBlocks)) {
    idle_.setInterval(0);
    connect(&idle_, &QTimer::timeout, this, &BlockStyler::idleSlice);
    fenceSearch_.setInterval(0);
    connect(&fenceSearch_, &QTimer::timeout, this, &BlockStyler::fenceSearchSlice);
    paragraphSearch_.setInterval(0);
    connect(&paragraphSearch_, &QTimer::timeout, this, &BlockStyler::paragraphSearchSlice);
    underlineSearchTimer_.setInterval(0);
    connect(&underlineSearchTimer_, &QTimer::timeout, this, &BlockStyler::underlineSearchSlice);
    frontMatterSearch_.setInterval(0);
    connect(&frontMatterSearch_, &QTimer::timeout, this, &BlockStyler::frontMatterSlice);
    connect(document_, &QTextDocument::contentsChange, this, &BlockStyler::onContentsChange);
}

void BlockStyler::setFormats(EditorFormats formats) {
    formats_ = std::move(formats);
    invalidateAll();
}

void BlockStyler::invalidateAll() {
    for (QTextBlock b = document_->begin(); b.isValid(); b = b.next()) {
        setStyled(b, kUnstyled);
    }
    styleVisible();
    scheduleFrom(0);
}

core::BlockState BlockStyler::blockStateBefore(const QTextBlock& block) {
    std::vector<QTextBlock> uncached;
    core::BlockState state = startState_;
    for (QTextBlock previous = block.previous(); previous.isValid(); previous = previous.previous()) {
        if (const auto cached = cachedBlockState(previous)) {
            state = *cached;
            break;
        }
        uncached.push_back(previous);
    }
    for (auto it = uncached.rbegin(); it != uncached.rend(); ++it) {
        const QString text = it->text();
        const QString next = nextLineFor(*it, state, text);
        state = registry_.blockStateAfter(view(text), state, next.isEmpty() ? std::u16string_view{} : view(next));
        cacheBlockState(*it, state);
        ++stateSteps_;
    }
    return state;
}

QString BlockStyler::nextLineFor(const QTextBlock& block, core::BlockState state, const QString& text) {
    // A table header is recognised by the delimiter row below it (S018): only a line that could
    // be one, outside an open block, needs the next line.
    if (state.active() || !text.contains(QLatin1Char('|'))) {
        return {};
    }
    const QTextBlock next = block.next();
    return next.isValid() ? next.text() : QString();
}

core::LineRender BlockStyler::renderFor(const QTextBlock& block) {
    return renderLine(block, nullptr, false);
}

core::LineRender BlockStyler::renderLine(const QTextBlock& block, core::ParagraphLink* link, bool walk,
                                         QString* sourceText) {
    ++renderCount_;
    const QString text = block.text();
    if (sourceText != nullptr) {
        *sourceText = text;
    }
    const core::BlockState state = blockStateBefore(block);
    const QTextBlock nextBlock = block.next();
    QString next;
    QString nextNext;
    if (!state.active() && nextBlock.isValid() && nextBlock.length() > 1) {
        next = nextBlock.text();
        if (next.contains(QLatin1Char('|'))) {
            const QTextBlock nn = nextBlock.next();
            if (nn.isValid()) {
                nextNext = nn.text();
            }
        }
    }
    const int number = block.blockNumber();
    core::LineContext context{isRevealed(number),   state, viewOrEmpty(next), 0, isParagraphRevealed(number),
                              viewOrEmpty(nextNext)};
    const bool blank = isBlankLine(text);
    if (!state.active() && blank) {
        // S056: a blank line after a block is a gap, unless the caret alone is on it. Styling goes
        // down the lines in order, so the line above was mostly rendered just before; looking it up
        // in the document for every blank line made styling the 10 MB benchmark document about a
        // seventh slower.
        if (number > 0 && lastRenderedBlock_ == number - 1) {
            context.afterBlock = !lastRenderedBlank_;
        } else {
            const QTextBlock previous = block.previous();
            context.afterBlock = previous.isValid() && !isBlankBlock(previous);
        }
        context.revealedAlone = revealedAlone(number);
    }
    lastRenderedBlock_ = number;
    lastRenderedBlank_ = blank;
    core::ParagraphLink ignored;
    auto render = registry_.render(view(text), context, link != nullptr ? *link : ignored);
    if (render.numberDigits != 0) {
        // S053, decision 8: an ordered item is shown in the number column of its list.
        context.numberDigits = numberColumnOf(block);
        if (context.numberDigits > render.numberDigits) {
            render = registry_.render(view(text), context);
        }
    }
    if (render.blockState.underlinable()) {
        // S023: a line of paragraph text is a setext heading line if its paragraph ends in an
        // underline below (ADR 0006); most paragraphs do not, and the level is cached.
        context.setextLevel = setextLevel(block, render.blockState, walk).level;
        if (context.setextLevel != 0) {
            render = registry_.render(view(text), context);
        }
    }
    return render;
}

int BlockStyler::expectedStyle(int blockNumber) const noexcept {
    return isRevealed(blockNumber)            ? kStyledRevealed
           : isParagraphRevealed(blockNumber) ? kStyledParagraphRevealed
                                              : kStyledConcealed;
}

bool BlockStyler::isStyled(const QTextBlock& block) const {
    return (stateBits(block) & kStyleMask) == expectedStyle(block.blockNumber());
}

void BlockStyler::styleBlock(const QTextBlock& block) {
    QTextLayout* layout = block.layout();
    if (!layout) {
        return;
    }
    core::ParagraphLink link;
    QString text;
    const auto render = renderLine(block, &link, true, &text);
    QTextBlock mutableBlock = block;
    const auto previousState = cachedBlockState(block);
    const bool blockStateChanged = previousState && *previousState != render.blockState;
    const bool levelWasKnown = levelKnown(block);
    cacheBlockState(mutableBlock, render.blockState);
    if (levelWasKnown && render.blockState.underlinable()) {
        // The level was found for this very state while rendering.
        setLevel(mutableBlock, levelOf(block), true);
    }
    updateParagraphAbove(block, render, link);
    const auto ranges = formatRanges(block, render, text);
    applyListPlace(block, render, numberPadFor(render, ranges, text));
    // Skip the relayout if nothing was and nothing is formatted (most body lines).
    const bool changed = !(ranges.isEmpty() && layout->formats().isEmpty());
    setStyled(mutableBlock, expectedStyle(block.blockNumber()));
    ++styledCount_;
    if (blockStateChanged) {
        forgetExtent();  // a fence appeared or went away
        // The next line's block membership may change too. Restyle onward lazily; each restyled
        // line continues the chain only while its own block state changes. This must not depend on
        // the edit changing the text length (e.g. one backtick replaced by a letter).
        QTextBlock next = block.next();
        if (next.isValid()) {
            setStyled(next, kUnstyled);
            scheduleFrom(next.blockNumber());
        }
    }
    busy_ = true;
    if (changed) {
        layout->setFormats(ranges);
    }
    applyBlockSpacing(block, render);
    applyWrapIndent(block, render);
    applyParagraphFlow(block, render);
    if (changed) {
        document_->markContentsDirty(block.position(), block.length());
    }
    busy_ = false;
    recheckItemOffsets(block);
}

void BlockStyler::applyBlockSpacing(const QTextBlock& block, const core::LineRender& render) {
    // S021: the panel's margin is part of the geometry of its first and last line (ADR 0003),
    // never applied while painting (review O3). S023: a thematic break's margin likewise.
    if (!render.thematicBreak && !render.codeBlock && block.userData() == nullptr) {
        return;
    }
    auto* layout = qobject_cast<BlockLayout*>(document_->documentLayout());
    if (layout == nullptr) {
        return;
    }
    qreal above = 0;
    qreal below = 0;
    if (render.thematicBreak) {
        above = formats_.thematicBreak().margin;
        below = above;
    } else if (render.codeBlock) {
        const qreal margin = formats_.codeBlock().margin;
        // An opening fence leaves the block open, a closing one closes it; the line before an
        // opening fence may belong to another block (a table).
        const bool opening = render.fenceLine && render.blockState.active();
        above = opening ? margin : 0;
        below = (render.fenceLine && !opening) || !block.next().isValid() ? margin : 0;
    }
    layout->setBlockSpacing(block, above, below);
}

void BlockStyler::applyWrapIndent(const QTextBlock& block, const core::LineRender& render) {
    const int columns = static_cast<int>(render.wrapIndent);
    const int state = stateBits(block);
    const int bits = (state & kWrapIndentMask) >> kWrapIndentShift;
    if (columns == bits && bits < kWrapIndentMax) {
        return;
    }
    if (columns < kWrapIndentMax && bits < kWrapIndentMax && block.layout()->lineCount() <= 0) {
        const_cast<QTextBlock&>(block).setUserState((state & ~kWrapIndentMask) |
                                                    ((columns & kWrapIndentMax) << kWrapIndentShift));
        return;
    }
    auto* layout = qobject_cast<BlockLayout*>(document_->documentLayout());
    if (layout == nullptr) {
        return;
    }
    layout->setWrapIndent(block, columns);
}

void BlockStyler::applyParagraphFlow(const QTextBlock& block, const core::LineRender& render) {
    // How the line ends: flows, breaks, is a gap (S056) or none of these (block_user_state.hpp).
    const int ends = stateBits(block) & kGapBits;
    const int wanted = render.gap           ? kGapBits
                       : render.flowsToNext ? kFlowsToNextBit
                       : render.hardBreak   ? kHardBreakBit
                                            : 0;
    if (ends == wanted) {
        return;
    }
    auto* layout = qobject_cast<BlockLayout*>(document_->documentLayout());
    if (layout == nullptr) {
        return;
    }
    layout->setParagraphFlow(block, render.flowsToNext, render.hardBreak, render.gap);
}

QTextBlock BlockStyler::listItemAbove(const QTextBlock& block, std::uint8_t depth) {
    int steps = 0;
    for (QTextBlock b = block.previous(); b.isValid() && steps < kListLookback; b = b.previous(), ++steps) {
        std::uint8_t found = 0;
        if ((stateBits(b) & kStyleMask) != kUnstyled) {
            const auto* data = dynamic_cast<const BlockData*>(b.userData());
            found = data != nullptr ? data->itemDepth : 0;
        } else {
            found = renderFor(b).itemDepth;
        }
        if (found == depth) {
            return b;
        }
        if (found != 0 && found < depth) {
            return {};
        }
    }
    return {};
}

std::optional<qreal> BlockStyler::listItemOffset(const QTextBlock& item, bool toText) {
    auto* layout = qobject_cast<BlockLayout*>(document_->documentLayout());
    if (layout == nullptr) {
        return std::nullopt;
    }
    if (!isStyled(item)) {
        styleBlock(item);  // the item's own spaces may align to its parent first
    }
    layout->ensureBlockLayout(item);
    const QTextLayout* itemLayout = item.layout();
    const auto* data = dynamic_cast<const BlockData*>(item.userData());
    if (itemLayout == nullptr || itemLayout->lineCount() == 0 || data == nullptr) {
        return std::nullopt;
    }
    const QTextLine line0 = itemLayout->lineAt(0);
    const int chars = toText ? layout->wrapIndent(item) : static_cast<int>(data->contentChars);
    const int length = item.length() - 1;
    qreal x = line0.cursorToX(std::min(chars, length));
    if (chars > length) {
        // The content column of an empty item lies past its end, one space on.
        const QFontMetricsF metrics(document_->defaultFont());
        x += (chars - length) * metrics.horizontalAdvance(QLatin1Char(' '));
    }
    // From where the item's line starts before a padded number (S053): the lines that align to it
    // start there too.
    const qreal offset = x - line0.x() + layout->numberPad(item);
    // Remembered for the lines that align to it (recheckItemOffsets).
    (toText ? const_cast<BlockData*>(data)->textOffset : const_cast<BlockData*>(data)->contentOffset) = offset;
    return offset;
}

void BlockStyler::recheckItemOffsets(const QTextBlock& block) {
    const auto* data = dynamic_cast<const BlockData*>(block.userData());
    if (data == nullptr || data->itemDepth == 0 || (!data->contentOffset && !data->textOffset)) {
        return;
    }
    const auto content = data->contentOffset;
    const auto text = data->textOffset;
    const std::uint8_t depth = data->itemDepth;
    bool changed = false;
    if (content) {
        changed = listItemOffset(block, false) != content;
    }
    if (text) {
        changed = listItemOffset(block, true) != text || changed;
    }
    if (!changed) {
        return;
    }
    // The lines inside the item follow it: up to the next item at its depth or above it, within
    // the lines listItemAbove looks back over.
    int steps = 0;
    for (QTextBlock b = block.next(); b.isValid() && steps < kListLookback; b = b.next(), ++steps) {
        const auto* below = dynamic_cast<const BlockData*>(b.userData());
        if (below != nullptr && below->itemDepth != 0 && below->itemDepth <= depth) {
            break;
        }
        const auto entering = cachedBlockState(b.previous());
        if (entering && entering->list.depth < depth) {
            break;
        }
        restyleLater(b);
    }
}

std::uint8_t BlockStyler::numberColumnOf(const QTextBlock& block) {
    const QString text = block.text();
    const auto info = core::parseOrderedLine(view(text));
    if (!info) {
        return 0;
    }
    const int number = block.blockNumber();
    for (const NumberList& list : numberLists_) {
        if (number >= list.first && number <= list.last && list.column == info->column &&
            list.delimiter == info->delimiter) {
            return list.digits;
        }
    }
    const auto extent = core::orderedListExtent(linesOf(document_), static_cast<std::size_t>(number));
    if (!extent || extent->items.empty()) {
        return 0;
    }
    rememberNumberList(*extent);
    return extent->digits;
}

void BlockStyler::rememberNumberList(const core::OrderedListExtent& extent) {
    if (numberLists_.size() >= kNumberListsKept) {
        numberLists_.erase(numberLists_.begin());
    }
    numberLists_.push_back({static_cast<int>(extent.items.front()), static_cast<int>(extent.items.back()),
                            extent.column, extent.delimiter, extent.digits, extent.items});
}

qreal BlockStyler::numberPadFor(const core::LineRender& render, const QList<QTextLayout::FormatRange>& ranges,
                                const QString& text) const {
    if (render.numberDigits == 0 || !formats_.orderedList().rightAlign) {
        return 0;
    }
    const auto run = std::find_if(render.runs.begin(), render.runs.end(), [](const core::StyleRun& r) {
        return r.role == core::Role::ListNumber || r.role == core::Role::ListNumberMarker;
    });
    if (run == render.runs.end()) {
        return 0;
    }
    const int start = static_cast<int>(run->span.start);
    QTextCharFormat format;
    for (const auto& range : ranges) {
        if (range.start <= start && start < range.start + range.length) {
            format = range.format;
            break;
        }
    }
    // The column is as wide as the widest digit times the column's digits: the delimiters of all
    // items then end at one x, whatever digits a font draws narrower.
    const QFontMetricsF metrics(format.font().resolve(document_->defaultFont()));
    qreal widest = 0;
    for (char16_t digit = u'0'; digit <= u'9'; ++digit) {
        widest = std::max(widest, metrics.horizontalAdvance(QChar(digit)));
    }
    const qreal own = metrics.horizontalAdvance(text.mid(start, render.numberDigits));
    return std::max<qreal>(0, widest * render.numberColumn - own);
}

void BlockStyler::recheckNumberColumns(int first, int last) {
    const auto lines = linesOf(document_);
    const auto anchors = core::orderedListsAround(lines, static_cast<std::size_t>(std::max(first, 0)),
                                                  static_cast<std::size_t>(std::max(last, 0)), kNumberListReach);
    std::vector<std::pair<int, int>> checked;  // first and last item of the lists looked at
    for (const std::size_t anchor : anchors) {
        const auto number = static_cast<int>(anchor);
        const auto info = core::parseOrderedLine(view(document_->findBlockByNumber(number).text()));
        if (!info) {
            continue;
        }
        // Styling the edited lines may have found the list already (the lists are forgotten before).
        const auto holds = [&](const NumberList& list) {
            return number >= list.first && number <= list.last && list.column == info->column &&
                   list.delimiter == info->delimiter;
        };
        if (std::any_of(checked.begin(), checked.end(), [&](const std::pair<int, int>& list) {
                return number >= list.first && number <= list.second;
            })) {
            continue;  // an item of a list looked at (the anchors of one list share its range)
        }
        auto found = std::find_if(numberLists_.begin(), numberLists_.end(), holds);
        if (found == numberLists_.end()) {
            const auto extent = core::orderedListExtent(lines, anchor);
            if (!extent || extent->items.empty()) {
                continue;
            }
            rememberNumberList(*extent);
            found = std::prev(numberLists_.end());
        }
        checked.emplace_back(found->first, found->last);
        const NumberList list = *found;  // restyleLater leaves numberLists_ alone, but a copy is plain
        QTextBlock b = document_->findBlockByNumber(list.first);
        int at = list.first;
        for (const std::size_t item : list.items) {
            for (; b.isValid() && at < static_cast<int>(item); ++at) {
                b = b.next();
            }
            const auto* data = dynamic_cast<const BlockData*>(b.userData());
            if (data == nullptr || data->numberColumn != list.digits) {
                restyleLater(b);
            }
        }
    }
}

QList<QTextLayout::FormatRange> BlockStyler::formatRanges(const QTextBlock& block, const core::LineRender& render,
                                                          const QString& text) {
    auto ranges = formats_.ranges(render, text);
    alignListLine(block, render, ranges);
    return ranges;
}

void BlockStyler::alignListLine(const QTextBlock& block, const core::LineRender& render,
                                QList<QTextLayout::FormatRange>& ranges) {
    if (render.alignDepth != 0 && render.alignChars != 0) {
        const QTextBlock item = listItemAbove(block, render.alignDepth);
        if (const auto offset = item.isValid() ? listItemOffset(item, render.alignToText) : std::nullopt) {
            const int chars = static_cast<int>(render.alignChars);
            // The spaces keep the format of the text they start (a heading's size, say) and get the
            // letter spacing that makes them, together, as wide as the item's prefix.
            QTextCharFormat format;
            for (const auto& range : ranges) {
                if (range.start <= 0 && range.start + range.length > 0) {
                    format = range.format;
                    break;
                }
            }
            const QFont font = format.font().resolve(document_->defaultFont());
            const qreal space = QFontMetricsF(font).horizontalAdvance(QLatin1Char(' '));
            format.setFontLetterSpacingType(QFont::AbsoluteSpacing);
            format.setFontLetterSpacing(*offset / chars - space);
            QList<QTextLayout::FormatRange> aligned;
            aligned.reserve(ranges.size() + 1);
            aligned.append({0, chars, format});
            for (auto range : ranges) {
                const int end = range.start + range.length;
                if (end <= chars) {
                    continue;
                }
                if (range.start < chars) {
                    range.length = end - chars;
                    range.start = chars;
                }
                aligned.append(range);
            }
            ranges = std::move(aligned);
        }
    }
}

void BlockStyler::applyListPlace(const QTextBlock& block, const core::LineRender& render, qreal numberPad) {
    qreal hang = -1;
    if (render.hangDepth != 0) {
        const QTextBlock item = listItemAbove(block, render.hangDepth);
        if (const auto offset = item.isValid() ? listItemOffset(item, true) : std::nullopt) {
            hang = *offset;
        }
    }
    // Kept after the walks above, which may style other blocks; read by the lines below this one.
    auto* data = dynamic_cast<BlockData*>(block.userData());
    if (render.itemDepth != 0 && data == nullptr) {
        data = new BlockData;
        const_cast<QTextBlock&>(block).setUserData(data);
    }
    if (data != nullptr) {
        data->itemDepth = render.itemDepth;
        data->contentChars = render.contentChars;
        data->numberColumn = render.numberColumn;
        if (data->empty()) {
            const_cast<QTextBlock&>(block).setUserData(nullptr);
        }
    }
    if (auto* layout = qobject_cast<BlockLayout*>(document_->documentLayout())) {
        layout->setListPlace(block, render.listLine, hang, numberPad);
    }
}

void BlockStyler::restyleRevealRange(int first, int last) {
    first = std::max(first, 0);
    last = std::min(last, document_->blockCount() - 1);
    if (first > last) {
        return;
    }
    if (last - first + 1 <= kSynchronousLimit) {
        const BlockLayout::Batch batch(qobject_cast<BlockLayout*>(document_->documentLayout()));
        for (QTextBlock b = document_->findBlockByNumber(first); b.isValid() && b.blockNumber() <= last; b = b.next()) {
            if (!isStyled(b)) {
                styleBlock(b);
            }
        }
        return;
    }
    styleVisible();
    scheduleFrom(first);
}

void BlockStyler::styleRange(int first, int last) {
    first = std::max(first, 0);
    last = std::min(last, document_->blockCount() - 1);
    if (first > last) {
        return;
    }
    if (last - first + 1 <= kSynchronousLimit) {
        const BlockLayout::Batch batch(qobject_cast<BlockLayout*>(document_->documentLayout()));
        for (QTextBlock b = document_->findBlockByNumber(first); b.isValid() && b.blockNumber() <= last; b = b.next()) {
            styleBlock(b);
        }
        return;
    }
    styleVisible();
    scheduleFrom(first);
}

void BlockStyler::styleVisible() {
    const BlockLayout::Batch batch(qobject_cast<BlockLayout*>(document_->documentLayout()));
    // Styling can change line heights and therefore what is visible; settle in a few rounds.
    for (int round = 0; round < 3; ++round) {
        const auto [first, last] = visibleBlocks_();
        bool any = false;
        for (QTextBlock b = document_->findBlockByNumber(first); b.isValid() && b.blockNumber() <= last; b = b.next()) {
            if (!isStyled(b)) {
                styleBlock(b);
                any = true;
            }
        }
        if (!any) {
            break;
        }
    }
}

core::BlockState BlockStyler::blockStateAfter(const QTextBlock& block) {
    if (const auto cached = cachedBlockState(block)) {
        return *cached;
    }
    const QTextBlock next = block.next();
    if (next.isValid()) {
        return blockStateBefore(next);  // computes and caches the states up to `block`
    }
    const QString text = block.text();
    const core::BlockState before = blockStateBefore(block);
    const QString lookahead = nextLineFor(block, before, text);
    return registry_.blockStateAfter(view(text), before, lookahead.isEmpty() ? std::u16string_view{} : view(lookahead));
}

bool BlockStyler::FenceSearch::contains(int number) const noexcept {
    const int low = back >= 0 ? back + 1 : open;
    const int high = forward >= 0 ? std::max(forward - 1, from) : close;
    return valid && number >= low && (high < 0 || number <= high);
}

BlockStyler::CodeExtent BlockStyler::FenceSearch::known() const noexcept {
    return {back < 0 ? open : -1, forward < 0 ? close : -1};
}

BlockStyler::CodeExtent BlockStyler::codeExtentOf(const QTextBlock& block) {
    const int number = block.blockNumber();
    if (search_.contains(number)) {
        return search_.known();  // the block searched last: a caret step inside costs nothing
    }
    const auto render = renderFor(block);
    if (!render.codeBlock && !render.mathBlock) {
        return {};  // a search still running goes on, for when the caret comes back
    }
    // Every line of one code block carries the same block state; the line before the opening
    // fence and the closing fence carry another one. The search reads cached states and renders
    // nothing; it runs once per block, not once per caret step (review O2).
    const core::BlockState before = blockStateBefore(block);
    // S047: the `$$` lines of a display math block are its fences.
    const bool fence = render.fenceLine || render.mathDelimiter;
    const bool opening = fence && render.blockState.active();
    const bool closing = fence && !render.blockState.active();
    fenceSearch_.stop();
    search_ = {.inside = opening ? render.blockState : before,
               .from = number,
               .open = opening ? number : -1,
               .close = closing ? number : -1,
               .back = opening ? -1 : number - 1,
               .forward = closing ? -1 : number,
               .valid = true};
    if (!continueFenceSearch(kFenceSearchNanoseconds)) {
        // A large block (a warm walk takes about 150 ns per line) or one whose states are not
        // cached yet (just opened): find the rest in idle slices.
        fenceSearch_.start();
    }
    return search_.known();
}

bool BlockStyler::continueFenceSearch(qint64 nanoseconds) {
    QElapsedTimer timer;
    timer.start();
    int steps = 0;
    const auto overBudget = [&] { return spent(++steps, timer, nanoseconds, 256); };
    if (search_.back >= 0) {
        // The states above the line the search started from are cached: rendering it computed them.
        QTextBlock b = document_->findBlockByNumber(search_.back);
        while (b.isValid() && blockStateAfter(b) == search_.inside) {
            b = b.previous();
            if (b.isValid() && overBudget()) {
                search_.back = b.blockNumber();
                return false;
            }
        }
        search_.open = b.isValid() ? b.blockNumber() + 1 : 0;
        search_.back = -1;
    }
    if (search_.forward >= 0) {
        QTextBlock b = document_->findBlockByNumber(search_.forward);
        while (b.isValid() && blockStateAfter(b) == search_.inside) {
            b = b.next();
            if (b.isValid() && overBudget()) {
                search_.forward = b.blockNumber();
                return false;
            }
        }
        search_.close = b.isValid() ? b.blockNumber() : -1;  // -1: the block runs to the end
        search_.forward = -1;
    }
    return true;
}

void BlockStyler::fenceSearchSlice() {
    if (!continueFenceSearch(kSliceNanoseconds)) {
        return;
    }
    fenceSearch_.stop();
    setRevealed(revealed_);  // reveals the fences just found
}

void BlockStyler::forgetExtent() {
    search_.valid = false;
    fenceSearch_.stop();
}

void BlockStyler::updateExtentAfterEdit(int position, int charsAdded) {
    const int delta = document_->blockCount() - blockCount_;
    blockCount_ = document_->blockCount();
    if (!search_.valid) {
        return;
    }
    const QTextBlock first = document_->findBlock(position);
    QTextBlock last = document_->findBlock(position + charsAdded);
    if (!last.isValid()) {
        last = document_->lastBlock();
    }
    const int f = first.isValid() ? first.blockNumber() : 0;
    const int l = last.blockNumber();
    // Lines up to `top` are not known to be inside the block: an edit there changes what is known.
    const int top = search_.back >= 0 ? search_.back : search_.open;
    if (f <= top) {
        forgetExtent();
        return;
    }
    // Below the closing fence, or below the part a running search has looked at: nothing known
    // changes.
    if ((search_.forward < 0 && search_.close >= 0 && f > search_.close) ||
        (search_.forward >= 0 && f >= search_.forward)) {
        return;
    }
    // An edit between the fences that adds no fence keeps what is known; the closing fence moves
    // by the number of lines added or removed (typing in a block never searches again).
    const int close = search_.close >= 0 ? search_.close + delta : -1;
    bool keep = l - f <= kSynchronousLimit && (close < 0 || l < close);
    for (QTextBlock b = first; keep && b.isValid() && b.blockNumber() <= l; b = b.next()) {
        const auto edited = renderFor(b);
        keep = !edited.fenceLine && !edited.mathDelimiter;
    }
    if (keep && close >= 0) {
        const auto render = renderFor(document_->findBlockByNumber(close));
        keep = (render.codeBlock && render.fenceLine) || (render.mathBlock && render.mathDelimiter);
    }
    if (!keep) {
        forgetExtent();
        return;
    }
    if (revealedClose_ >= 0 && revealedClose_ == search_.close) {
        revealedClose_ = close;
    }
    search_.close = close;
    if (search_.forward >= 0) {
        search_.forward = std::min(search_.forward + delta, f);  // looks at the edited lines again
    }
    search_.from = std::min(search_.from, f);
}

void BlockStyler::setRevealed(core::LineRange range) {
    int open = -1;
    int close = -1;
    int underline = -1;
    core::LineRange paraRange;
    if (!range.empty()) {
        const QTextBlock first = document_->findBlockByNumber(static_cast<int>(range.first));
        const QTextBlock last = document_->findBlockByNumber(static_cast<int>(range.last));
        if (first.isValid()) {
            open = codeExtentOf(first).open;
        }
        if (last.isValid()) {
            close = codeExtentOf(last).close;
            const auto lastExtent = paragraphExtentOf(last);
            if (lastExtent.valid) {
                underline = lastExtent.underline;
                const int firstStart =
                    first.isValid()
                        ? (lastExtent.contains(first.blockNumber()) ? lastExtent.knownFirst() : paragraphStartOf(first))
                        : lastExtent.knownFirst();
                paraRange = {std::min(firstStart, lastExtent.knownFirst()), lastExtent.knownLast()};
            } else if (first.isValid()) {
                const auto firstExtent = paragraphExtentOf(first);
                if (firstExtent.valid) {
                    paraRange = {firstExtent.knownFirst(), firstExtent.knownLast()};
                }
            }
        }
    }
    if (range == revealed_ && paraRange == revealedParagraph_ && open == revealedOpen_ && close == revealedClose_ &&
        underline == revealedUnderline_) {
        return;
    }
    // S056: a line revealed before and after can change between being revealed alone (the caret)
    // and with other lines (a selection); a gap on it opens or closes then, although its style bits
    // say "revealed" both times.
    std::vector<int> aloneChanges;
    const auto alone = [](core::LineRange r, std::int64_t line) { return r.first == r.last && r.first == line; };
    for (const core::LineRange& r : {revealed_, range}) {
        if (r.first == r.last && revealed_.contains(r.first) && range.contains(r.first) &&
            alone(revealed_, r.first) != alone(range, r.first)) {
            aloneChanges.push_back(static_cast<int>(r.first));
        }
    }
    const auto lineChanges = core::revealChanges(revealed_, range);
    const auto paraChanges = core::revealChanges(revealedParagraph_, paraRange);
    const int fences[] = {revealedOpen_, revealedClose_, revealedUnderline_, open, close, underline};
    revealed_ = range;
    revealedParagraph_ = paraRange;
    revealedOpen_ = open;
    revealedClose_ = close;
    revealedUnderline_ = underline;
    const BlockLayout::Batch batch(qobject_cast<BlockLayout*>(document_->documentLayout()));
    for (const auto& c : lineChanges) {
        restyleRevealRange(static_cast<int>(c.first), static_cast<int>(c.last));
    }
    for (const auto& c : paraChanges) {
        restyleRevealRange(static_cast<int>(c.first), static_cast<int>(c.last));
    }
    for (const int fence : fences) {
        if (fence >= 0) {
            restyleRevealRange(fence, fence);
        }
    }
    for (const int line : aloneChanges) {
        const QTextBlock block = document_->findBlockByNumber(line);
        if (block.isValid() && isBlankLine(block.text())) {
            styleBlock(block);  // the style bits say "revealed" both before and after
        }
    }
}

void BlockStyler::onContentsChange(int position, int charsRemoved, int charsAdded) {
    if (busy_) {
        return;
    }
    lastRenderedBlock_ = -1;  // the line above may be another one now, or read differently
    const int countBefore = blockCount_;
    const int delta = document_->blockCount() - countBefore;
    updateExtentAfterEdit(position, charsAdded);
    // S053, decision 8: an edit that can change a list forgets the lists found (their lines may
    // have moved too) and checks the number columns around it once the edited lines are styled.
    const QTextBlock editStart = document_->findBlock(position);
    const bool listsKept = delta == 0 && editStart == document_->findBlock(position + charsAdded) &&
                           editStart.isValid() && keepsListShape(editStart, position);
    if (!listsKept) {
        numberLists_.clear();
    }
    QTextBlock first = document_->findBlock(position);
    // A table header depends on the line below it (S018): restyle the line above the change too.
    if (first.isValid() && first.previous().isValid() && first.previous().text().contains(QLatin1Char('|'))) {
        first = first.previous();
    }
    QTextBlock last = document_->findBlock(position + charsAdded);
    if (!last.isValid()) {
        last = document_->lastBlock();
    }
    const int firstNumber = first.isValid() ? first.blockNumber() : 0;
    const int lastNumber = last.blockNumber();
    const auto firstOldLink = first.isValid() ? storedLink(first) : std::nullopt;
    // Edited blocks keep their user state but their formats are stale: force a restyle. Their
    // setext level is computed again from the line below (S023).
    for (QTextBlock b = first;
         b.isValid() && b.blockNumber() <= std::min(lastNumber + 1, firstNumber + kSynchronousLimit); b = b.next()) {
        forgetLink(b);
        if (b.blockNumber() <= lastNumber) {
            setStyled(b, kUnstyled);
            forgetLevel(b);
        }
    }
    if (delta != 0) {
        if (QTextBlock after = last.next(); after.isValid()) {
            forgetLink(after);
        }
    }
    restartParagraphSearchesAfterEdit(firstNumber, delta);
    updateUnderlineAfterEdit(firstNumber, lastNumber, delta);
    frontMatterAfterEdit(firstNumber, lastNumber);
    styleRange(firstNumber, std::min(lastNumber + 1, document_->blockCount() - 1));
    if (!listsKept) {
        recheckNumberColumns(firstNumber, lastNumber);
    }
    if (first.isValid() && first.previous().isValid()) {
        if (!isStyled(first.previous())) {
            // Not styled yet, as while a file is opened in chunks: the idle styler styles it with
            // the lines above it. Styling it now worked out the state of every line back to the
            // last one styled, and styling those lines worked it out again.
            scheduleFrom(firstNumber - 1);
        } else if (firstOldLink && (*firstOldLink == kLinkContinues) != (storedLink(first) == kLinkContinues)) {
            styleRange(firstNumber - 1, firstNumber - 1);
        }
    }
    if (charsRemoved != charsAdded || lastNumber - firstNumber > kSynchronousLimit) {
        // Line numbers below may have shifted relative to the revealed range: re-check lazily.
        scheduleFrom(firstNumber);
    }
    if (!idle_.isActive()) {
        setRevealed(revealed_);
    }
}

void BlockStyler::scheduleFrom(int blockNumber) {
    idleNext_ = idle_.isActive() ? std::min(idleNext_, blockNumber) : blockNumber;
    if (!idle_.isActive()) {
        idle_.start();
    }
}

bool BlockStyler::spent(int steps, const QElapsedTimer& timer, qint64 nanoseconds, int every) const {
    return sliceBlocks_ > 0 ? steps % sliceBlocks_ == 0 : steps % every == 0 && timer.nsecsElapsed() > nanoseconds;
}

bool BlockStyler::timeLeft(const QElapsedTimer& timer) const {
    return sliceBlocks_ > 0 || timer.nsecsElapsed() < kSliceNanoseconds;
}

void BlockStyler::idleSlice() {
    const BlockLayout::Batch batch(qobject_cast<BlockLayout*>(document_->documentLayout()));
    QElapsedTimer timer;
    timer.start();
    QTextBlock b = document_->findBlockByNumber(idleNext_);
    // Styling a line can schedule lines above it (a setext level passed up a paragraph, S023):
    // scheduleFrom() lowers this while the slice runs.
    idleNext_ = std::numeric_limits<int>::max();
    int checked = 0;
    while (b.isValid()) {
        if (!isStyled(b)) {
            styleBlock(b);
        }
        b = b.next();
        ++checked;
        if (spent(checked, timer, kSliceNanoseconds, 64)) {
            break;
        }
    }
    idleNext_ = std::min(idleNext_, b.isValid() ? b.blockNumber() : document_->blockCount());
    if (idleNext_ < document_->blockCount()) {
        return;
    }
    idle_.stop();
    // Block states below an edit settle lazily; the fences and the underline to reveal for the
    // caret may have changed with them (S021, S023).
    setRevealed(revealed_);
    if (!idle_.isActive()) {
        emit completed();
    }
}

// ---- S023 (ADR 0006): setext headings from below ---------------------------------------------

BlockStyler::Level BlockStyler::setextLevel(const QTextBlock& block, core::BlockState after, bool walk) {
    if (!after.underlinable()) {
        return {0, true};
    }
    if (levelKnown(block)) {
        return {levelOf(block), true};
    }
    if (!paragraphSearches_.empty()) {
        const int number = block.blockNumber();
        for (auto& search : paragraphSearches_) {
            if (search.covers(number, after)) {
                // A walk over this paragraph goes on in idle slices: show the level the line had.
                search.lastAnswered = std::max(search.lastAnswered, number);
                return {levelOf(block), false};
            }
        }
    }
    if (!walk) {
        return {levelOf(block), false};  // painting or tables: the level the line is shown with
    }
    // Most paragraphs are short: walk down from the line without numbering lines.
    ParagraphSearch search{.inside = after};
    QElapsedTimer timer;
    int steps = 0;
    QTextBlock b = block.next();
    for (; b.isValid(); b = b.next()) {
        if (const auto level = paragraphStep(b, search)) {
            giveLevel(block, b, *level);
            return {*level, true};
        }
        ++steps;
        if (steps == 64) {
            timer.start();
        }
        if ((steps > 64 || sliceBlocks_ > 0) && spent(steps, timer, kParagraphSearchNanoseconds, 64)) {
            // A long paragraph (a cold walk takes about 0.3 us per line): walk on in idle slices
            // and show the level the line had until then.
            search.from = block.blockNumber();
            search.next = b.next().isValid() ? b.next().blockNumber() : document_->blockCount();
            search.lastAnswered = search.from;
            paragraphSearches_.push_back(search);
            paragraphSearch_.start();
            return {levelOf(block), false};
        }
    }
    giveLevel(block, b, 0);  // the paragraph ends the document
    return {0, true};
}

std::optional<std::uint8_t> BlockStyler::paragraphStep(QTextBlock& block, ParagraphSearch& search) {
    if (block.length() <= 1) {
        storeLink(block, {});
        if (search.previousChanged) {
            restyleLater(block);
        }
        return std::uint8_t{0};
    }
    const QString text = block.text();
    const QString next = nextLineFor(block, search.inside, text);
    const core::ParagraphLink link = registry_.paragraphLink(view(text), search.inside, viewOrEmpty(next));
    storeLink(block, link);
    if (!link.continues) {
        if (search.previousChanged) {
            restyleLater(block);  // entered with a new state
        }
        return link.underline;
    }
    // The line continues the paragraph, so the state after it is the paragraph's. A line whose
    // cached state differs (typing "- " before a long paragraph changes its content column) is
    // cached anew and restyled lazily; the next one is entered with a new state and restyled too.
    const auto cached = cachedBlockState(block);
    const bool changed = !cached || *cached != search.inside;
    if (changed) {
        cacheBlockState(block, search.inside);
    }
    if (changed || search.previousChanged) {
        restyleLater(block);
    } else if (levelKnown(block)) {
        return levelOf(block);  // the rest of the paragraph is known
    }
    search.previousChanged = changed;
    return std::nullopt;
}

void BlockStyler::restyleLater(QTextBlock& block) {
    if ((stateBits(block) & kStyleMask) != kUnstyled) {
        setStyled(block, kUnstyled);
        scheduleFrom(block.blockNumber());
    }
}

void BlockStyler::giveLevel(const QTextBlock& first, const QTextBlock& end, std::uint8_t level) {
    for (QTextBlock b = first; b.isValid() && b != end; b = b.next()) {
        if (levelOf(b) != level) {
            restyleLater(b);  // shown with another level
        }
        setLevel(b, level, true);
    }
    // The lines above that continue into the paragraph's first walked line share its level.
    if (storedLink(first) == kLinkContinues && first.previous().isValid()) {
        propagateLevelUp(first.previous(), level);
    }
}

bool BlockStyler::continueParagraphSearch(ParagraphSearch& search, qint64 nanoseconds) {
    QElapsedTimer timer;
    timer.start();
    if (search.end >= 0) {
        return applyParagraphLevel(search, timer, nanoseconds);
    }
    int steps = 0;
    const auto found = [&](int end, std::uint8_t level) {
        search.end = end;
        search.level = level;
        search.applyNext = search.from;
        return applyParagraphLevel(search, timer, nanoseconds);
    };
    for (QTextBlock b = document_->findBlockByNumber(search.next); b.isValid(); b = b.next()) {
        if (const auto level = paragraphStep(b, search)) {
            return found(b.blockNumber(), *level);
        }
        if (spent(++steps, timer, nanoseconds, 64)) {
            search.next = b.next().isValid() ? b.next().blockNumber() : document_->blockCount();
            return false;
        }
    }
    return found(document_->blockCount(), 0);  // the paragraph ends the document
}

bool BlockStyler::applyParagraphLevel(ParagraphSearch& search, const QElapsedTimer& timer, qint64 nanoseconds) {
    int steps = 0;
    const int last = std::max(search.end - 1, search.lastAnswered);
    QTextBlock b = document_->findBlockByNumber(search.applyNext);
    for (int number = search.applyNext; b.isValid() && number <= last; b = b.next(), ++number) {
        // Past the paragraph, a line that waited for the walk starts a walk of its own; inside it,
        // a line shown with another level is restyled.
        const bool past = number >= search.end;
        if (past || levelOf(b) != search.level) {
            setStyled(b, kUnstyled);
            search.restyle = search.restyle < 0 ? number : search.restyle;
        }
        if (!past) {
            setLevel(b, search.level, true);
        }
        if (spent(++steps, timer, nanoseconds, 256)) {
            search.applyNext = number + 1;
            return false;
        }
    }
    if (search.restyle >= 0) {
        scheduleFrom(search.restyle);
    }
    // The lines above that continue into the paragraph's first walked line share its level.
    const QTextBlock from = document_->findBlockByNumber(search.from);
    if (from.isValid() && storedLink(from) == kLinkContinues && from.previous().isValid()) {
        propagateLevelUp(from.previous(), search.level);
    }
    return true;
}

void BlockStyler::propagateLevelUp(const QTextBlock& block, std::uint8_t level) {
    int steps = 0;
    for (QTextBlock b = block; b.isValid(); b = b.previous()) {
        const auto state = cachedBlockState(b);
        if (!state || !state->underlinable() || (levelKnown(b) && levelOf(b) == level)) {
            break;
        }
        if (levelOf(b) != level) {
            restyleLater(b);
        }
        setLevel(b, level, true);
        ++levelSteps_;
        if (storedLink(b) != kLinkContinues) {
            break;  // the first line of the paragraph
        }
        if (++steps >= kSynchronousLevelLines && b.previous().isValid()) {
            // A long paragraph: the lines above forget their level in idle slices and find it again
            // from the lines below when they are restyled.
            levelJobs_.push_back({b.previous().blockNumber(), -1});
            paragraphSearch_.start();
            break;
        }
    }
}

bool BlockStyler::continueLevelJob(LevelJob& job, qint64 nanoseconds) {
    QElapsedTimer timer;
    timer.start();
    int steps = 0;
    QTextBlock b = document_->findBlockByNumber(job.line);
    if (job.end < 0) {
        // Upwards through a paragraph: forget the level, restyle.
        for (; b.isValid(); b = b.previous()) {
            forgetLevel(b);
            restyleLater(b);
            ++levelSteps_;
            if (storedLink(b) != kLinkContinues) {
                return true;
            }
            if (spent(++steps, timer, nanoseconds, 256)) {
                job.line = b.previous().isValid() ? b.blockNumber() - 1 : 0;
                return false;
            }
        }
        return true;
    }
    // A range of lines to restyle: what a dropped walk had answered.
    for (int number = job.line; b.isValid() && number < job.end; b = b.next(), ++number) {
        if ((stateBits(b) & kStyleMask) != kUnstyled) {
            setStyled(b, kUnstyled);
        }
        if (spent(++steps, timer, nanoseconds, 256)) {
            scheduleFrom(job.line);
            job.line = number + 1;
            return false;
        }
    }
    scheduleFrom(job.line);
    return true;
}

void BlockStyler::updateParagraphAbove(const QTextBlock& block, const core::LineRender& render,
                                       core::ParagraphLink link) {
    // An underline typed or removed below a paragraph, or a line that joins or leaves it, changes
    // the level of the lines above; they are restyled (ADR 0006).
    const auto previousLink = storedLink(block);
    QTextBlock mutableBlock = block;
    storeLink(mutableBlock, link);
    QTextBlock above = block.previous();
    const auto aboveState = above.isValid() ? cachedBlockState(above) : std::nullopt;
    if (!aboveState || !aboveState->inParagraph()) {
        return;  // the line above is no paragraph text
    }
    if (previousLink && (*previousLink == kLinkContinues) != link.continues) {
        restyleLater(above);  // S033: whether `above` flows into `block` changed
    }
    if (!aboveState->underlinable()) {
        return;  // the line above is no paragraph text that could be underlined
    }
    std::uint8_t level = link.underline;
    if (link.continues) {
        const Level own = setextLevel(block, render.blockState);
        if (!own.resolved) {
            return;  // the walk passes the level up when it ends
        }
        level = own.level;
    }
    propagateLevelUp(above, level);
}

void BlockStyler::paragraphSearchSlice() {
    QElapsedTimer timer;
    timer.start();
    while (!levelJobs_.empty() && timeLeft(timer)) {
        if (!continueLevelJob(levelJobs_.front(), kSliceNanoseconds - timer.nsecsElapsed())) {
            return;
        }
        levelJobs_.erase(levelJobs_.begin());
    }
    while (!paragraphSearches_.empty() && timeLeft(timer)) {
        if (!continueParagraphSearch(paragraphSearches_.front(), kSliceNanoseconds - timer.nsecsElapsed())) {
            return;
        }
        paragraphSearches_.erase(paragraphSearches_.begin());
    }
    if (paragraphSearches_.empty() && levelJobs_.empty()) {
        paragraphSearch_.stop();
        setRevealed(revealed_);  // an underline found now may need revealing
    }
}

void BlockStyler::restartParagraphSearchesAfterEdit(int firstEdited, int delta) {
    // Pending jobs below the edit move with the lines added or removed (they may touch a few lines
    // too many; restyling a line again is harmless).
    for (auto& job : levelJobs_) {
        if (job.line >= firstEdited) {
            job.line = std::max(firstEdited, job.line + delta);
        }
        if (job.end >= firstEdited) {
            job.end = std::max(job.end, job.end + delta);
        }
    }
    // Lines a walk has passed may have changed: drop the walks and restyle, in idle slices, the
    // lines they covered, which start new ones. Only long paragraphs have walks in progress.
    for (const auto& search : paragraphSearches_) {
        if (firstEdited > std::max(search.next, search.lastAnswered)) {
            continue;  // below what the walk has seen and what waits for it
        }
        const int seen = std::max(search.next, search.lastAnswered + 1);
        levelJobs_.push_back({std::min(search.from, firstEdited), std::max(seen, seen + delta)});
    }
    paragraphSearches_.erase(
        std::remove_if(paragraphSearches_.begin(), paragraphSearches_.end(),
                       [&](const ParagraphSearch& s) { return firstEdited <= std::max(s.next, s.lastAnswered); }),
        paragraphSearches_.end());
    if (!levelJobs_.empty()) {
        paragraphSearch_.start();
    } else if (paragraphSearches_.empty()) {
        paragraphSearch_.stop();
    }
}

core::ParagraphLink BlockStyler::paragraphLinkOf(const QTextBlock& block, core::BlockState inside) {
    if (!block.isValid() || block.length() <= 1) {
        return {};
    }
    if (cachedBlockState(block.previous()) == inside) {
        if (const auto code = storedLink(block)) {
            if (*code == kLinkContinues) {
                return {.continues = true};
            }
            if (*code > kLinkContinues) {
                return {.underline = static_cast<std::uint8_t>(*code - 1)};
            }
            return {};
        }
    }
    const QString text = block.text();
    const QString next = nextLineFor(block, inside, text);
    const core::ParagraphLink link = registry_.paragraphLink(view(text), inside, viewOrEmpty(next));
    if (cachedBlockState(block.previous()) == inside) {
        QTextBlock mutableBlock = block;
        storeLink(mutableBlock, link);
    }
    return link;
}

bool BlockStyler::paragraphContinues(const QTextBlock& block, core::BlockState inside) {
    return paragraphLinkOf(block, inside).continues;
}

BlockStyler::ParagraphExtent BlockStyler::paragraphExtentOf(const QTextBlock& block) {
    const int number = block.blockNumber();
    if (underline_.contains(number)) {
        return underline_;  // a caret step inside the paragraph found last costs nothing
    }
    core::BlockState inside = blockStateAfter(block);
    int from = number;
    int underline = -1;
    if (!inside.inParagraph()) {
        const QTextBlock above = block.previous();
        if (!above.isValid()) {
            return {};
        }
        const core::BlockState aboveAfter = blockStateAfter(above);
        if (!aboveAfter.underlinable() || paragraphLinkOf(block, aboveAfter).underline == 0) {
            return {};
        }
        inside = aboveAfter;
        from = above.blockNumber();
        underline = number;
    }
    underlineSearchTimer_.stop();
    underline_ = {.inside = inside,
                  .from = from,
                  .first = from,
                  .last = from,
                  .underline = underline,
                  .back = from,
                  .forward = underline >= 0 ? -1 : from + 1,
                  .valid = true};
    if (!continueUnderlineSearch(kParagraphSearchNanoseconds, visibleBlocks_())) {
        underlineSearchTimer_.start();
    }
    return underline_;
}

int BlockStyler::paragraphStartOf(const QTextBlock& block) {
    int number = block.blockNumber();
    if (underline_.contains(number)) {
        return underline_.knownFirst();
    }
    core::BlockState inside = blockStateAfter(block);
    QTextBlock cur = block;
    if (!inside.inParagraph()) {
        const QTextBlock above = block.previous();
        if (!above.isValid()) {
            return number;
        }
        const core::BlockState aboveAfter = blockStateAfter(above);
        if (!aboveAfter.underlinable() || paragraphLinkOf(block, aboveAfter).underline == 0) {
            return number;
        }
        inside = aboveAfter;
        cur = above;
        number = cur.blockNumber();
    }
    QElapsedTimer timer;
    int steps = 0;
    while (cur.previous().isValid() && blockStateAfter(cur.previous()) == inside && paragraphContinues(cur, inside)) {
        cur = cur.previous();
        number = cur.blockNumber();
        ++steps;
        if (steps == 64) {
            timer.start();
        }
        if ((steps > 64 || sliceBlocks_ > 0) && spent(steps, timer, kParagraphSearchNanoseconds, 64)) {
            break;
        }
    }
    return number;
}

bool BlockStyler::continueUnderlineSearch(qint64 nanoseconds, std::pair<int, int> screen) {
    QElapsedTimer timer;
    timer.start();
    int steps = 0;
    const auto overBudget = [&] {
        ++extentSteps_;
        return spent(++steps, timer, nanoseconds, 64);
    };
    // With a screen (first and last block on it), a long walk stops once it is past the screen in
    // both directions; idle slices walk on to the paragraph's ends (S033). Paragraphs of up to a few
    // hundred lines are walked at once, as before: at least kWalkedAtOnce lines, so that a paragraph
    // across the edge of the screen is revealed in one step (without it, tst_s002
    // onlyAffectedLinesAreRestyled restyled 22 lines instead of at most 18: a paragraph of 9 lines
    // was revealed in two). A longer paragraph is revealed beyond the screen in idle slices; what is
    // on screen is right at once. At about 0.3 us per line, 512 lines take about 0.15 ms (review O7).
    constexpr int kWalkedAtOnce = 512;
    const bool toScreen = screen.first >= 0;
    bool backLeft = false;
    if (underline_.back >= 0) {
        QTextBlock b = document_->findBlockByNumber(underline_.back);
        while (b.isValid() && b.previous().isValid() && blockStateAfter(b.previous()) == underline_.inside &&
               paragraphContinues(b, underline_.inside)) {
            b = b.previous();
            if (overBudget()) {
                underline_.back = b.blockNumber();
                return false;
            }
            if (toScreen && steps >= kWalkedAtOnce && b.blockNumber() < screen.first) {
                underline_.back = b.blockNumber();
                backLeft = true;
                break;
            }
        }
        if (!backLeft) {
            underline_.first = b.isValid() ? b.blockNumber() : 0;
            underline_.back = -1;
        }
    }
    if (underline_.forward >= 0) {
        int number = underline_.forward;
        for (QTextBlock b = document_->findBlockByNumber(number); b.isValid(); b = b.next(), ++number) {
            const core::ParagraphLink link = paragraphLinkOf(b, underline_.inside);
            if (link.underline != 0) {
                underline_.last = number - 1;
                underline_.underline = number;
                underline_.forward = -1;
                return !backLeft;
            }
            if (!link.continues) {
                underline_.last = number - 1;
                underline_.underline = -1;
                underline_.forward = -1;
                return !backLeft;
            }
            if (overBudget() || (toScreen && steps >= kWalkedAtOnce && number > screen.second + 1)) {
                underline_.forward = number + 1;
                return false;
            }
        }
        underline_.last = document_->blockCount() - 1;
        underline_.underline = -1;
        underline_.forward = -1;
    }
    return !backLeft;
}

void BlockStyler::underlineSearchSlice() {
    if (continueUnderlineSearch(kSliceNanoseconds)) {
        underlineSearchTimer_.stop();
        setRevealed(revealed_);  // reveals the paragraph extent and underline just found
    }
}

void BlockStyler::updateUnderlineAfterEdit(int first, int last, int delta) {
    if (!underline_.valid) {
        return;
    }
    const int top = underline_.knownFirst();
    const int bottom = underline_.underline >= 0 ? underline_.underline : underline_.knownLast();
    if (underline_.forward < 0 && first > bottom) {
        return;  // edited below the known paragraph and its underline
    }
    if (underline_.back >= 0 || underline_.forward >= 0 || first <= top || last >= bottom + delta ||
        last - first > kSynchronousLimit) {
        underlineSearchTimer_.stop();
        underline_ = {};
        return;
    }
    // An edit strictly inside the paragraph (`top < first && last < bottom + delta`) that leaves
    // every edited line continuing the paragraph keeps the cached extent; `last` and `underline`
    // move by `delta` (typing inside a paragraph never walks the whole paragraph again).
    bool keep = true;
    for (QTextBlock b = document_->findBlockByNumber(first); keep && b.isValid() && b.blockNumber() <= last + 1;
         b = b.next()) {
        if (b.blockNumber() <= underline_.last + delta) {
            keep = paragraphContinues(b, underline_.inside);
        } else if (underline_.underline >= 0 && b.blockNumber() == underline_.underline + delta) {
            keep = paragraphLinkOf(b, underline_.inside).underline != 0;
        }
    }
    if (!keep) {
        underlineSearchTimer_.stop();
        underline_ = {};
        return;
    }
    underline_.last += delta;
    if (underline_.underline >= 0) {
        if (revealedUnderline_ == underline_.underline) {
            revealedUnderline_ += delta;
        }
        underline_.underline += delta;
    }
    if (!revealedParagraph_.empty() && revealedParagraph_.first == underline_.first) {
        revealedParagraph_.last = underline_.last;
    }
}

// ---- S023: front matter at the start of the document -----------------------------------------

void BlockStyler::checkFrontMatter() {
    frontMatterSearch_.stop();
    const core::BlockState candidate = registry_.documentStart();
    if (!candidate.active()) {
        frontMatter_ = {};
        return;
    }
    frontMatter_ = {candidate, 0};
    frontMatterClose_ = -1;  // unknown until confirmed again
    if (!continueFrontMatterSearch(kFenceSearchNanoseconds)) {
        frontMatterSearch_.start();  // a long or unclosed front matter: confirm in idle slices
    }
}

bool BlockStyler::continueFrontMatterSearch(qint64 nanoseconds) {
    const core::BlockState candidate = registry_.documentStart();
    QElapsedTimer timer;
    timer.start();
    int steps = 0;
    int close = -1;
    QTextBlock b = document_->findBlockByNumber(frontMatter_.next);
    for (; b.isValid(); b = b.next()) {
        const QString text = b.text();
        frontMatter_.state = registry_.blockStateAfter(view(text), frontMatter_.state);
        if (frontMatter_.state.element != candidate.element) {
            close = b.blockNumber() > 0 ? b.blockNumber() : -1;  // closed, or no front matter at all
            break;
        }
        if (spent(++steps, timer, nanoseconds, 256)) {
            frontMatter_.next = b.blockNumber() + 1;
            return false;
        }
    }
    frontMatter_ = {};
    const core::BlockState start = close >= 0 ? candidate : core::BlockState{};
    frontMatterClose_ = close;
    if (start != startState_) {
        // The first line is entered with another state: restyle it; the chain of changed block
        // states restyles the lines below as far as they change.
        startState_ = start;
        QTextBlock first = document_->firstBlock();
        setStyled(first, kUnstyled);
        styleRange(0, 0);
    }
    emit frontMatterConfirmed();
    return true;
}

void BlockStyler::frontMatterSlice() {
    if (continueFrontMatterSearch(kSliceNanoseconds)) {
        frontMatterSearch_.stop();
    }
}

void BlockStyler::frontMatterAfterEdit(int first, int last) {
    // Front matter depends on its first line and its closing line: an edit of the first line, at
    // or above the closing line, or of a line that could close it while it is not closed, confirms
    // it again. An edit on the line below the closing line cannot change it (S024 review O1).
    const core::BlockState candidate = registry_.documentStart();
    if (!candidate.active()) {
        return;
    }
    if (first == 0 || frontMatter_.next >= 0 || (frontMatterClose_ >= 0 && first <= frontMatterClose_)) {
        checkFrontMatter();
        return;
    }
    if (frontMatterClose_ >= 0) {
        return;  // edited below the front matter
    }
    const QString firstLine = document_->firstBlock().text();
    const core::BlockState inside = registry_.blockStateAfter(view(firstLine), candidate);
    if (inside.element != candidate.element) {
        return;  // the first line opens no front matter
    }
    if (last - first > kSynchronousLimit) {
        checkFrontMatter();  // more lines than a key may look at (a file loaded in slices): in idle slices
        return;
    }
    for (QTextBlock b = document_->findBlockByNumber(first);
         b.isValid() && b.blockNumber() <= std::min(last, first + kSynchronousLimit); b = b.next()) {
        const QString text = b.text();
        if (registry_.blockStateAfter(view(text), inside).element != candidate.element) {
            checkFrontMatter();  // this line could close it
            return;
        }
    }
}

}  // namespace hitokoto::ui
