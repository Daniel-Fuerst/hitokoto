# S055 — List items nest and align by their content column

- **Status:** In progress (refined with the user and confirmed for implementation on 2026-12-12;
  audit fixes confirmed on 2026-12-13) ·
  **Order:** 60 · **Size:** L · **Depends on:** S003, S009, S023, S033, S050, S052, S053 ·
  **Decision:** ADR 0006
- **Basis:** `docs/stories/unrefined.md` ("Indentation of bullet lists"). Armin, 2026-10-28
  (Windows release on main e1d011e) and 2026-11-04 (main 6c67e67, confirmed as a bug by Daniel):
  hard-wrapped continuation lines of a bullet (`  Agenten**.`, `  erfassen.`) do not stand under
  the item's text; Obsidian indents them like the item's text. Since S033 this holds while the
  caret is outside the item (the lines flow at the item's hanging indent). While the caret is in
  the item, its source lines start at the left margin with their spaces visible
  (`ElementRegistry::render` sets `wrapIndent` only while the paragraph is not revealed). The
  nesting depth is still the indentation divided by 2 (`bullet.cpp`, S003; the same for ordered
  items, S053, decision 1).
- **CommonMark 0.31.2** (section 5.2, list items; 5.3, lists): an item's content column is the
  column after its marker and one to four columns of padding. A line belongs to the item when it is
  indented at least to that column (a child block, or the continuation of its paragraph), or when it
  is a lazy continuation of the item's paragraph. A list item marker indented less than the
  content column of the item above is not its child; one indented 0 to 3 columns past its
  container's content column is an item of a list in that container. Nesting therefore depends on
  the parent's content column, not on a fixed indentation per level. GFM task items (S052) have the
  content column of their bullet; the box belongs to the text.
- **Changes accepted behaviour of S003** (nesting as plain indentation, two spaces per level; Tab
  and Shift+Tab by two spaces; Enter on an empty nested item outdents by one level), **of S053**
  (decision 1: the indentation is the nesting depth; decision 5: Tab by the marker width) **and of
  S052** (Tab and Shift+Tab as for bullets).

## Story

As a writer of hard-wrapped and nested Markdown lists, I want every line that belongs to a list item
to stand under that item's text, whether the caret is in the item or not, and items to nest the way
CommonMark and other editors read them, so that a list looks the same in hitokoto as wherever else
the file is read.

## Decisions (the user, 2026-12-12)

1. **Items of every kind.** Bullets (S003), ordered items (S053) and task items (S052) follow the
   same rules, as parents and as children, also mixed (`1. a` / `   - [ ] b`). Their content column
   is CommonMark's: after the marker and one to four columns of padding (`- `: 2, `1. `: 3, `10. `:
   4, `-   a`: 4, `- [ ] a`: 2).
2. **Nesting by content column.** An item is a child of the nearest item above it (in the same
   list context, not separated by a line that ends the list) whose content column its marker
   reaches; otherwise it is an item of the list its indentation falls into, or a top-level item.
   The depth that S003 shows as filled and hollow dots is the number of items it is nested in. An
   item that does not reach its predecessor's content column ends that item (`-   a` / `  - b`:
   `b` is a sibling of `a`, 2 < 4).
3. **Indentation past four columns stays text (corrected 2026-12-12).** Directly after an item's
   paragraph text, a marker indented four or more columns past that text's content column
   continues the text (`- a` / `      - b` is the paragraph `a - b`): indented code cannot interrupt
   a paragraph (CommonMark 4.4, 5.2). hitokoto does this already (S003, S023 review O3) and keeps
   it. (Asked first as "indented code"; markdown-it-py showed the line continues the paragraph,
   and the user chose to keep the CommonMark reading.)
4. **Revealed continuation lines align, their spaces stay.** While the caret or a selection is in
   an item's paragraph (S033, decision 1), each continuation line is still its own line and its
   leading spaces stay visible text (the caret and selection go through them). The line is placed
   so that the first character at or after the item's content column stands exactly under the
   item's first text character: the columns up to the content column take the width the item's own
   prefix (indentation, marker or dot, padding) takes on its line, also with a proportional font
   (for a task item: the text after the box, where its window-wrapped lines hang, S052). A
   lazy continuation line (indented less than the content column) starts where the item's marker
   starts. Lines that the window wraps, of the item line and of every continuation line, hang at
   the item's text (S003 hanging indent). While the caret is outside, the paragraph flows as in
   S033, decision 3.
5. **Children stand under the parent's text.** The same rule places a child item: the columns of its
   indentation up to the parent's content column take the width of the parent's prefix, so the
   child's marker (or dot, or box) starts under the parent's content column, whether either line
   is revealed or not: under the first text character of a bullet or ordered item, under the box of
   a task item (the box is the start of its text, decision 1). Indentation past the parent's
   content column is shown as spaces after that point.
6. **Paragraphs inside an item.** After a blank line, a non-blank line indented at least to an
   item's content column (and not a list marker) is a further paragraph of that item (CommonMark
   5.2, rule 1): it stands under the item's text by the rule of decision 4 (its spaces up to the
   content column take the width of the item's prefix, revealed or not; spaces past the content
   column are concealed while the caret is outside its paragraph), and it flows as a paragraph of the item
   (S033, decision 3, with the item's hanging indent). A line indented less than every open item's
   content column ends the list and is a top-level paragraph, as today. This applies at every depth
   (`- a` / `  - b` / (blank) / `  c`: `c` is a paragraph of `a`).
7. **Tab and Shift+Tab follow the content column.** Tab makes the item a child of the item above it
   at the same depth (its previous sibling): the item's indentation becomes that sibling's content
   column (`- a` / `- b` → `- a` / `  - b`; `-   a` / `- b` → `    - b`; `10. a` / `11. b` →
   `    1. b`; `- a` / `1. b` → `  1. b`). Without a previous sibling the line is not changed (a
   child without a parent does not exist in CommonMark). Shift+Tab gives the item its parent's
   indentation, so it becomes the parent's next sibling; a top-level item is not changed. Enter on
   an empty nested item outdents it as Shift+Tab does (S003, S052, S053); Enter on an item with text
   continues it at the same indentation, as today. Ordered items renumber as in S053, decision 5.
   As today, Tab and Shift+Tab move only the caret's line (moving an item with its children is not
   in this story).
8. **Theming baseline.** Alignment and nesting add no new visible element; they take the widths of
   the item prefixes already drawn. The default indent of list items (S003, "default slight
   indent", today two average character widths in `BlockLayout::bulletIndent`) is a visible
   property this story changes the use of, and gets the token `list.indent` (number, in average
   character widths, 0 to 8, default 2), documented in `docs/theming.md`.

9. **Wrapped lines hang at the first visible character (audit of S050–S055, 2026-12-13, defect
   D3; the user, 2026-12-13).** The hanging indent of an item, and of the lines that flow with it,
   is the left edge of the first character drawn at or after the content column. While markers at
   the start of the text are concealed (`9. **Legieren:** …`, `- **bold** …`), that is after them:
   they keep about a pixel each (ADR 0003), and the wrapped lines started that much left of the
   text. Revealed, the markers are the first visible text and the indent stays at the content
   column. Headings, which had the same fault, are S056.
10. **A child follows its parent's width (audit, defect D2; the user, 2026-12-13).** The first
    version kept a child in place when only the pixel width of its parent's prefix changed, without
    a change of the block state (the known limit "a revealed number in another font", and a ticked
    box that left a grandchild formatted for an older width). An item now restyles the lines inside
    it when the offsets they aligned to change.

## Acceptance scenarios

Lines are separated by ` / `. "Concealed" means the caret and selection are outside the item's
paragraph; "revealed" means the caret is in it. "Under the text" means the left edge of the
character, measured in the UI, is within one pixel of the left edge of the item's first text
character.

**Scenario: the reported bullet, revealed**
- Given `- … (manuell, VPN), **nie durch einen` / `  Agenten**. Kontrolle über alle` / `  Schritte
  bleiben beim Menschen.` with the caret on the second line
- Then `Agenten**.` and `Schritte` stand under the text `…` of the first line, and both lines show
  their two leading spaces (the caret stops before, between and after them)
- When the caret leaves the item
- Then the three lines flow as one paragraph at the item's hanging indent (S033, unchanged)

**Scenario: every kind of item, revealed**
- Given `1. a` / `   b`, `10. a` / `    b`, `- [ ] a` / `  b`, `-   a` / `    b` and `  - a` / `    b`,
  each with the caret on the second line
- Then `b` stands under `a`, with a proportional and with a monospace editor font
- Given `* a` / `b` (lazy) with the caret on the second line
- Then `b` starts where the dot of `*` (revealed: the `*`) starts

**Scenario: wrapped parts hang at the item's text**
- Given `- a` / `  b…` whose second line is longer than the window is wide, revealed and concealed
- Then every visual line after the first of `b…` starts under `a`
- And the same for a lazy continuation line and for the item line itself

**Scenario: continuation lines past the content column**
- Given `- a` / `     b` (five spaces), revealed
- Then the two columns up to the content column take the width of `- `, the three spaces after
  them are shown as spaces, and the window-wrapped parts of the line still hang at `a`
- When concealed, the line flows with `a` (S033: leading spaces concealed)

**Scenario: nesting by content column**
- Given `- a` / `  - b` / `    - c`
- Then the depths are 0, 1 and 2 (filled, hollow, filled dot) and `b`'s dot stands under `a`,
  `c`'s dot under `b`
- Given `- a` / ` - b`
- Then `b` is a sibling of `a` (depth 0; 1 < 2)
- Given `- a` / `   - b` or `- a` / `    - b`
- Then `b` is a child of `a` (depth 1; today 1 and 2)
- Given `-   a` / `  - b`
- Then `b` is a sibling of `a` (depth 0; 2 < 4; today depth 1)
- Given `- a` / `   - b` / `  - c`
- Then `b` and `c` are children of `a` and siblings of each other

**Scenario: ordered and task items as parents and children**
- Given `1. a` / `   - b`, `10. a` / `    - b` or `- [ ] a` / `  - [x] b`
- Then `b` is a child of `a` and its marker (dot, number or box) stands under `a`
- Given `1. a` / `  - b`
- Then `b` is no child of `1. a`: it starts a bullet list after the ordered list (depth 0)
- Given `- a` / `  1. b` / `     - c`
- Then `b` is a child of `a` and `c` a child of `b`

**Scenario: deep indentation continues the text**
- Given `- a` / `      - b` (six spaces)
- Then the second line is no item: it continues the paragraph of `a` (CommonMark: `a - b`)

**Scenario: continuation lines of nested items**
- Given `- a` / `  - b` / `    c`
- Then `c` continues `b`'s paragraph: revealed it stands under `b`, concealed it flows with `b`
- Given `- a` / `  - b` / `  c`
- Then `c` is a lazy continuation of `b`'s paragraph (CommonMark): concealed it flows with `b`;
  revealed it starts where `b`'s dot starts

**Scenario: paragraphs inside an item**
- Given `- a` / (blank) / `  b`
- Then `b` is a paragraph of the item: it stands under `a`, whether the caret is on it or elsewhere
  (its two spaces take the width of the item's prefix); spaces past the content column (`   b`) are
  concealed while the caret is elsewhere and shown while it is on the paragraph
- Given `- a` / (blank) / `  b` / `  c`
- Then `b` and `c` flow as one paragraph under `a` while the caret is outside them
- Given `- a` / `  - b` / (blank) / `  c` or `- a` / `  - b` / (blank) / `    c`
- Then `c` is a paragraph of `a` (under `a`), respectively of `b` (under `b`)
- Given `- a` / (blank) / `b` or `- a` / (blank) / ` b`
- Then `b` is a top-level paragraph after the list, as today
- Given `- a` / (blank) / `  b` / (blank) / `- c`
- Then `c` is the next item of the same list (depth 0)

**Scenario: things that end an item**
- Given `- a` / `# h`, `- a` / `` ``` `` or `- a` / `---`
- Then the second line is no part of the item, as today
- Given `- a` / `  ---`
- Then `a` is a level-2 setext heading inside the item, as today (S023, S053)
- Given `- a` / `  # h`
- Then CommonMark puts the heading into the item; hitokoto keeps today's reading of the line and
  does not move it under `a` (listed under "Not in this story")

**Scenario: Tab and Shift+Tab**
- Given `- a` / `- b` with the caret anywhere on `b`
- When I press Tab — Then `- a` / `  - b`; Shift+Tab gives back `- a` / `- b`
- Given `-   a` / `- b` — When I press Tab on `b` — Then `-   a` / `    - b`
- Given `10. a` / `11. b` — When I press Tab on `b` — Then `10. a` / `    1. b` (S053 renumbering)
- Given `- a` / `1. b` — When I press Tab on `b` — Then `- a` / `  1. b`
- Given `- [ ] a` / `- [ ] b` — When I press Tab on `b` — Then `- [ ] a` / `  - [ ] b`
- Given `- a` (the first item) — When I press Tab — Then the line is unchanged
- Given `- a` / `  - b` / `    - c` with the caret on `c` — When I press Shift+Tab — Then `c` has
  the indentation of `b` (`  - c`) and is `b`'s sibling
- And in every case the caret stays at the same character of the item's text, and the change is one
  undo step

**Scenario: Enter**
- Given `1. a` / `   - ` (an empty child) with the caret at its end
- When I press Enter
- Then the line becomes `- ` at the indentation of `1. a` (outdented to its parent, as Shift+Tab);
  pressing Enter again removes the marker (S003)
- Given `1. a` / `   - b` with the caret at the end of `b`
- When I press Enter
- Then a new line `   - ` follows, at the indentation of `b` (as today)

**Scenario: wrapped lines under the first visible character**
- Given `9. **Legieren:** …`, `- **bold** …` and `- [ ] **task** …`, each wider than the window, and
  `- **bold** start` / `  …` hard-wrapped, with the caret elsewhere
- Then every wrapped line starts within half a pixel of the first visible character after the
  concealed `**`

**Scenario: a child follows its parent's width**
- Given `- [ ] a` / `  - [x] b` / `    1) c`
- When I click the box of `a`
- Then every line still equals the whole-document reference, `c` under the box of `b`

**Scenario: undo and redo keep the caret (audit, defect D1)**
- Given `- a` / `- b` with the caret at the end of `b`
- When I press Tab, Ctrl+Z and redo, and type `z`
- Then the lines are `- a` / `  - bz`, and one Ctrl+Z removes only the `z`
- And the same for Shift+Tab, and for Enter, Tab and Shift+Tab on ordered items that renumber
  other lines (S053)

**Scenario: default indent from the theme**
- Given a theme with `list.indent = 0` and one with `list.indent = 4`
- Then a top-level item starts at the paragraph margin, respectively four average character widths
  to the right of it, and every rule above (children and continuation lines under the text) still
  holds

**Scenario: concealment quality (S009)**
- Given a revealed continuation line whose leading spaces are widened to the item's prefix width
- Then the caret moves through the leading spaces one character at a time, Home and End act as in
  S009, clicking left of the text puts the caret into the spaces at the clicked position, an input
  method's preedit text on the line is not disturbed, and the accessible text is the source text
- And find in file (S028) matches the source text as before

**Scenario: the whole-document reference**
- Given any document of the scenarios above
- Then the UI's rendering of every line (depth, hidden ranges, hanging indent) equals
  `ElementRegistry::renderDocument` for the same revealed lines (ADR 0006, decision 1), also after
  edits and in idle restyling

## Differences from CommonMark

- None beyond those of S003, S052 and S053. A line four or more columns past an item's content
  column after a blank line is indented code in CommonMark; hitokoto, which has no indented code,
  keeps today's reading of it (no paragraph text).

## Not in this story

- Block elements inside an item other than paragraphs and list items: headings, fences, thematic
  breaks, tables and block quotes indented to an item's content column (`- a` / `  ``` `) keep
  today's reading. A new entry in `unrefined.md` when they are seen.
- Moving an item together with its children by Tab or Shift+Tab (decision 7).
- Loose and tight lists (CommonMark 5.3): the space between items does not change with blank lines.
- Renumbering an ordered list across a paragraph inside an item beyond what S053 does.

## Requirements for the implementation

- **Core first.** Nesting, content columns, which lines belong to which item, and the Tab, Shift+Tab
  and Enter edits are core logic (`src/core`, standard library only), specified by core tests
  against `renderDocument` and the line helpers (`indentBulletLine`, `outdentBulletLine` and their
  ordered and task counterparts take the lines above as context).
- **List context in the block state (ADR 0006).** Nesting needs the content columns of the open
  items above a line. How they travel from line to line (a bounded stack in `BlockState`, a
  separate context field, or a walk up from the line) is decided in the implementation and recorded
  as "Implementation (S055)" in ADR 0006, with the measurements that chose it. The stack is
  bounded (deeper lines count as the deepest level kept), so the per-line state stays small and the
  S007 budgets hold for any input. The element registry stays the only place that knows the
  elements (brief, section 5).
- **Widths in the UI.** `LineRender` tells the UI, for a line inside an item, up to which column its
  leading columns take the width of which item's prefix; the UI (`BlockLayout`) measures that
  prefix on the item's own line. Revealed continuation lines keep their spaces in the layout
  (no `HideMode::Collapse`); concealed ones flow as in S033.
- **Restyling.** An edit that changes an item's prefix (marker, padding, indentation) or its depth
  restyles the lines below that depend on it (children, continuation lines, paragraphs in the item)
  through the walk S023 and S033 already do (at most 2 ms on a key, then idle slices).
- **Budgets.** The benchmark gate gets a document of nested, hard-wrapped lists (depths up to 6,
  ordered and task items mixed, paragraphs in items); the keystroke, open and scrolling budgets of
  S007 hold.
- **Fuzzing.** The core fuzzer renders documents with nested lists, so that nesting never reads
  outside the document and the bounded stack agrees with `renderDocument`.
- **Expectations.** Every expectation that follows CommonMark is checked against markdown-it-py
  (mode `commonmark`, with the tasklist plugin for task items) or commonmark.js before the
  implementation starts, and the version used is named in the first commit.

## Tests

- **Core (`tests/core/test_s055_list_indentation.cpp`, suite `S055_ListIndentation`):** one test
  per scenario group: `NestingByContentColumn`, `DotsAlternateByDepth`, `OrderedAndTaskItemsNest`,
  `DeepIndentationContinuesTheText`, `ChildItemAlignsToTheParentsContentColumn`,
  `RevealedContinuationAlignsToTheItemsText`, `ConcealedContinuationFlowsAsBefore`,
  `ContinuationPastTheContentColumn`, `LazyContinuationStartsAtTheMarker`,
  `NestedContinuationLines`, `ParagraphsInsideAnItem`, `ItemParagraphUnderlinedAtTheContentColumn`,
  `ThingsThatEndAnItem`, `BoundedNestingStack`, `TabIndentsToThePreviousSiblingsContentColumn`,
  `ShiftTabOutdentsToTheParent`, `WithIndentReplacesTheLeadingBlanks`,
  `EnterOnAnEmptyChildOutdentsToTheParent`. CommonMark expectations were checked against
  markdown-it-py 4.3.0 (mode `commonmark`) with the tasklist plugin of mdit-py-plugins 0.7.0.
- **UI (`tst_s055_list_indentation`):** measured positions for "under the text" (proportional and
  monospace fonts, revealed and concealed), wrapped parts, children under the parent's text,
  paragraphs in items, `list.indent` from a theme, Tab, Shift+Tab and Enter through
  `test::keyClick`, equality with `renderDocument` after edits and idle restyling.
- **S009:** caret, Home and End, clicks, input method and accessibility on a revealed continuation
  line with widened leading spaces.
- **Theming:** `list.indent` in `docs/theming.md` and in the test that keeps that file complete.
- **Benchmarks:** `S055_*` for nested hard-wrapped lists, as described above.
- **After the audit of S050–S055 (2026-12-13):** core
  `WrappedLinesHangAtTheFirstVisibleCharacter`; UI `wrappedLinesStartUnderTheFirstVisibleCharacter`,
  `childrenFollowAParentWhosePrefixChangesWidth`, `redoOfTabAndShiftTabKeepsTheCaret` (with the
  helper `test::redoRestoresTheCaret`).
- Existing tests of S003, S052 and S053 that state a depth of indentation ÷ 2 or a Tab of two
  columns (or of the marker width) are changed to the new expectation, each named in the commit.
