# ADR 0006: Context beyond one line (paragraphs, setext headings, front matter)

- **Status:** Accepted (Armin, 2026-10-30; from review objection O3 of S023)
- **Date:** 2026-10-30
- **Deciders:** project owner (Armin, Daniel)

## Context

Until now a line looked the way the line itself and an open multi-line block decided (ADR 0003,
`docs/architecture.md`): `LineElement` is "decided by one line", `BlockState` is "opaque state
from one line to the next while a multi-line element is open", and "nothing else connects two
elements". The brief (section 5) requires that a new element is added without editing existing
elements or the editor's core loop.

S023 (thematic breaks and setext headings, CommonMark 0.31.2, 4.1 and 4.3) needs more:

1. **From above:** `---` is a thematic break, unless the line above is paragraph text, then it
   underlines a level-2 heading. Inside a list item the underline must be indented to the item's
   content column. Which lines are paragraph text depends on every block element.
2. **From below:** every line of a paragraph that ends in a setext underline is a heading line.
   A paragraph can be arbitrarily long (hard-wrapped text), so this is an unbounded lookahead.
3. **Document start:** front matter (`---` on the first line up to the next `---`, Obsidian) is
   recognised only at the start of the document and only when it is closed.

The UI renders lazily (S007, S019): visible lines first, the rest in idle slices of at most 6 ms,
and the walk over block states must stay cheap (S021).

## Decision

1. **A whole-document reference.** `ElementRegistry::renderDocument(lines, revealed)` renders a
   whole document and defines how every line looks, given the lines that hold the caret or
   selection. Core tests specify S023 against it. The UI keeps rendering lazily, but must produce
   the same `LineRender` for every line as the reference (except `blockState`, which is internal);
   `tst_s023_thematic_breaks` compares both. Until S023 it chains `render()` line by line.
2. **Paragraph context from above travels in `BlockState`**, as a field of its own next to
   `element` and `value` (0 = the line is no paragraph text, else 1 + the content column of the
   paragraph). `active()` keeps meaning "a multi-line block is open", so existing users of it
   (`nextLineFor`, fence search, code-block margins) do not change. A changed value restyles the
   next line through the existing chain in `BlockStyler`. The styler caches the value in the
   block's user state bits, never in a `BlockData`: plain lines stay without allocation
   (`tst_s004_save`, `tst_s014_fenced_code_blocks`).
3. **Elements declare their paragraph role.** `LineElement` gets a virtual function with a default:
   a matched line ends a paragraph (headings). The bullet element overrides it: a bullet with text
   opens paragraph text at its content column; an empty bullet opens none. Lines no element
   matches are paragraph text, except lines that start a block hitokoto does not render yet
   (ordered list item, block quote, indented code, HTML block, link reference definition); one
   shared core function decides that (today `startsOtherBlock` in `table.cpp`). A new element
   therefore declares its own role and does not edit the rule; brief section 5 holds.
4. **Setext headings from below** are found by the UI with a forward walk over the paragraph,
   starting at the line, ending at the first line that is no paragraph text; the walk runs within
   the synchronous budget and continues in idle slices (like the S021 fence search). The result
   reaches the core as a context field (`LineContext`, the level the paragraph ends in), so the
   core still decides how the line looks. When an underline appears or disappears, the UI
   restyles the paragraph above it.
5. **Front matter at document start**: the UI renders the first line with a document-start state
   and confirms the closing line with a forward search bounded by the front matter's own length.
   Front matter is a `MultiLineElement` whose lines render as plain text (S024 will show it as
   properties).
6. **One thematic-break recogniser** in the core (CommonMark 4.1); bullet, table and S023 use it.
   Each caller decides indentation.

## Consequences

- `blockStateAfter()` runs the line elements' paragraph role as well as the multi-line elements;
  the walk gets somewhat slower. The benchmark gate gets a document with breaks, setext headings
  and long hard-wrapped and lazily continued paragraphs (S023, O9).
- An edit that changes the paragraph context (typing `- ` before a long hard-wrapped paragraph)
  restyles the rest of that paragraph in idle slices.
- Adding a block element now includes declaring its paragraph role; `docs/architecture.md`
  ("Adding a Markdown element", `BlockState`) is updated with the implementation of S023, when the
  interfaces exist.

## Implementation (S023, 2026-10-30)

- `BlockState::paragraph` is 0, 1 + the content column, or `kLazyParagraph` for text after an
  ordered list item or block quote (not rendered yet), which lines below continue lazily but never
  underline; `underlinable()` tells the two apart. The UI caches it in bits 4-19 of the block's user
  state.
- The paragraph role is `LineElement::paragraphRole()`: a matched line ends paragraph text (the
  default), opens it at a content column, or has text that lines below continue lazily but never
  underline. `LineElement::startsAfterParagraph(line, match, lazy)` says whether a matched line may
  start the element directly after paragraph text (CommonMark 5.2: an empty list item may not; an
  ordered item only if numbered 1), `lazy` meaning the line is outside the paragraph's container; if
  not, the line continues the paragraph. With both, an element brings its paragraph rules by
  registration alone (code review O1; test `ParagraphRulesOfAnElementComeByRegistrationOnly`). The
  registry adds one rule of its own: nothing starts four or more columns past the paragraph's
  content column (indented code cannot interrupt a paragraph). Blocks hitokoto does not render yet
  (ordered items, block quotes, indented code, HTML, link reference definitions) follow the same
  rules in `src/core/src/block_rules.hpp`, with the thematic-break and setext recognisers the
  registry, the bullet and the table element share; an element for one of them moves its rules
  into the element.
- `ElementRegistry::paragraphLink()` tells the UI's walk whether a line continues the paragraph
  above or underlines it. The UI caches each line's link and the level of its paragraph in its user
  state; a level is reused from the line below, so typing in a paragraph walks nothing, and passed
  up the paragraph when an underline appears or goes, at most 2,048 lines on a key; further up the
  lines forget their level in idle slices and find it again when restyled (code review O2). The walk
  runs at most 2 ms on a key, then in idle slices; only styling starts it (painting and tables use
  the level a line is shown with).
- Front matter: `MultiLineElement::documentStartState()` and `ElementRegistry::documentStart()`; the
  caller confirms the closing line by walking `blockStateAfter()`, the UI within the synchronous
  budget and then in idle slices, again when an edit touches the first line, the lines up to the
  closing one or, while it is open, a line that could close it.
- `renderDocument()` also reveals the fences of the code block the range is in (S021).
- **Flowing paragraphs and hard line breaks (S033, 2026-11-09):** A paragraph is a maximal run of
  lines whose `BlockState` has `underlinable() == true` connected by `BlockLink::continues` (plus
  any setext underline on the line immediately after the run). While `revealed` does not overlap
  that run (or its underline), the paragraph flows:
  - Leading spaces/tabs on paragraph lines (and continuation lines of bullet list items) are
    concealed with `HideMode::Collapse`, and bullet continuation lines inherit `wrapIndent` from the
    bullet item's first line.
  - Each line before the last line of the paragraph either ends with a CommonMark 6.7 hard line
    break (`2+` trailing spaces or an unescaped trailing `\` outside `opaqueSpans`, setting
    `LineRender::hardBreak = true` and concealing the trailing spaces or `\`) or a CommonMark 6.8
    soft line break (`LineRender::flowsToNext = true`, concealing any trailing spaces or tabs). An
    unescaped trailing `\` before a continuation line always receives `Role::EscapeMarker`, whether
    flowing or revealed.
  - When `revealed` overlaps any line of the paragraph (or its setext underline), all lines of the
    paragraph reveal their raw source lines (`flowsToNext = false`, `hardBreak = false`, leading
    and trailing spaces and trailing `\` un-concealed), while inline markers (`**`, `` ` ``, links,
    inline escapes) on each line still reveal only when `revealed.contains(i)`.
  - In the UI (`BlockStyler`), entering or leaving a paragraph restyles the lines of that paragraph
    within the 4 ms synchronous budget and continues in idle slices for long paragraphs (20,000
    lines), just as for setext headings above.

## Implementation (S055, 2026-12-12)

- `BlockState::list` (a `ListStack`) holds the marker and content columns of the open list items,
  at most 8, one byte each; it is carried from line to line like `paragraph`, through lines inside a
  block too. A line that starts a block of its own keeps the items whose content column it reaches
  and closes the others (CommonMark 5.2); blank lines, setext underlines and continuation lines keep
  them all. An item's depth is the number of items it lies in, so `renderDocument()` and the lazy UI
  agree by the state alone. When 8 items are open, a deeper item replaces the deepest one; an item
  whose content column lies past column 255 opens no level. The bounds keep `BlockState` at 28
  bytes (12 before S055): the first version (12 levels of two-byte columns, 60 bytes) made the find
  bar's per-line array five times larger and its next match twice as slow (benchmark gate,
  `s028_step_median_ms`). The find bar now keeps the line states apart from its match counts.
- `LineRender` names a line's list place: the item it opens (`itemDepth`, `contentChars`), the item
  whose prefix its leading spaces stand for (`alignDepth`, `alignChars`, `alignToText` for the text
  after a box), and the item whose text a lazy line's wrapped parts hang at (`hangDepth`).
- The UI keeps the state in the line's `BlockData` while items are open (bit 3 of the user state),
  not only inside blocks; lines in a list therefore carry a `BlockData`. The leading spaces get
  absolute letter spacing so that together they are as wide as the item's prefix, measured with
  `cursorToX` on the item's first line (the item is laid out for it); the item is the nearest line
  above at that depth, at most 512 lines up. A line whose state changes restyles the lines below,
  as for blocks, so a changed parent moves its children.
- `listIndentTarget()` (core) gives the column Tab and Shift+Tab move an item to: the previous
  sibling's content column, or the parent's marker column.

## Implementation (S053 decision 8, S055 decisions 9 and 10, S056; 2026-12-13)

- **The number column of an ordered list** comes from below as well as from above: `9.` needs to
  know that `10.` follows. Like the setext level it reaches the core as a context field,
  `LineContext::numberDigits` (the digits of the widest number of the line's list), and the core
  decides how the line looks (`LineRender::numberDigits`, `numberColumn`). The registry asks the
  element that matched the line (`LineElement::widestNumberInList`, `ElementRegistry::numberColumn`),
  so the reference stays generic; the ordered element walks S053's list (`orderedListExtent`).
- **The UI** keeps the lists it walked (first and last item, column, delimiter, widest number,
  items; at most 16), so styling a list walks it once. An edit that cannot change a list (in one
  line, after its first word and a blank: typing in an item's text) keeps them; any other edit
  forgets them and, once the edited lines are styled, checks the lists around the edit
  (`orderedListsAround`: the edited items and, above and below, the nearest item at each column
  whose list the lines between do not end, at most 2,048 lines away) and restyles their items whose
  column changed. The pad before a number is a line offset in `BlockLayout`, counted in the offsets
  the lines inside the item align to.
- **Items restyle the lines inside them when their offsets change** (S055 decision 10): an item
  remembers the offsets lines aligned to and restyles those lines, within 512 lines, when a restyle
  of the item changes them. A child follows a parent whose prefix changed width without a change of
  the block state.
- **Wrap indents** (S055 decision 9, S056) are moved past markers concealed at the start of the text
  by the registry, for every element; continuing lines wrap where their paragraph's first line does.

## Alternatives considered

- **`LineContext::previousLine`**: the line above as text. Rejected: an edit above would not
  restyle the line below through the existing chain, and "paragraph text" depends on more than one
  line (lazy continuation, list content column).
- **Parse the whole document on every change**: simplest and exact, but against the budgets for
  10 MB files (S007, S017).
- **Leave `Foo` / `---` as plain text**: rejected by the owner (review O1); setext headings are part
  of S023.
