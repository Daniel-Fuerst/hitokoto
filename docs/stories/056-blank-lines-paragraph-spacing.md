# S056 — Blank lines between blocks show as paragraph spacing

- **Status:** In progress (confirmed by the user on 2026-12-12) ·
  **Order:** 61 · **Size:** M · **Depends on:** S005, S009, S010, S018, S019, S023, S033
- **Basis:** `docs/stories/unrefined.md` ("Blank lines as paragraph spacing", seen 2026-10-27 during
  S018). Every blank line is shown as a full empty line, so the space between two paragraphs is one
  line of the editor font and not a property of the theme; only the one blank line below a table is
  hidden (S018).
- **CommonMark 0.31.2** (sections 4.9 and 4.8): a blank line, a line holding nothing or only spaces
  and tabs, separates blocks and is otherwise ignored; several blank lines render like one
  (`a`, three blank lines, `b` gives two paragraphs and no extra space). The space between
  paragraphs comes from the rendering. Checked on 2026-12-12 against markdown-it-py (mode
  `commonmark`): `a\n\n\n\nb` and `a\n\nb` give the same HTML.
- **Deliberate difference from CommonMark** (decision 1): only the first blank line of a run
  becomes spacing; further blank lines stay visible, as below a table (S018).

## Story

As a writer, I want the blank line that separates two blocks to show as a themed gap instead of a
full empty line, so that paragraphs, headings and lists are spaced as in rendered Markdown and a
theme decides how far apart they stand, while the file keeps its blank lines byte for byte.

## Decisions (the user, 2026-12-12)

1. **The first blank line becomes the gap.** Of a run of blank lines after a block, the first one is
   concealed and laid out with the height of the gap (`paragraph.spacing`); every further blank line
   of the run shows as an empty line, as today, so space added on purpose stays visible. The one
   blank line below a table keeps its behaviour from S018 (hidden, the add-row bar's space).
2. **The caret stops there, and the line opens.** Keys and clicks put the caret on a concealed blank
   line as on any line: `Up` and `Down` from the neighbouring lines, `Left` at the start of the next
   line, `Right` at the end of the previous one, and a click into the gap. While the caret is on it,
   the line is revealed with the full height of an empty line (its spaces and tabs visible, S009);
   when the caret leaves, it is a gap again. The content around the caret keeps still while the line
   opens and closes (`EditorWidget::keepContentStill`, as for S033).
3. **Only the caret opens a gap, not a selection.** A selection that covers or touches a concealed
   blank line paints the gap as selected and leaves it closed, so that dragging a selection over
   several paragraphs moves nothing. This differs from the rest of the concealment (S009, S033),
   where a selection reveals like the caret.
4. **Between all blocks.** The gap applies after every block: paragraphs (also inside list items and
   between the paragraphs of one item), headings (ATX and setext), bullet, task and numbered items
   (loose lists), code blocks, display math, thematic breaks, block quote lines and front matter.
   Blank lines inside a code block, a display math block or front matter are content and stay as
   they are.
5. **Default: half a line.** The new token `paragraph.spacing` (number, px) sets the gap's height;
   unset, it is half the line height of the editor font (`fonts.editor-family`,
   `fonts.editor-size`). The built-in themes leave it unset, so paragraphs stand closer than today.
6. **Margins add up.** Next to an element with its own margin (`code-block.margin`,
   `math.display-margin`, `properties.margin`, `thematic-break.margin`), the space is the margin
   plus the gap; setting the margin to 0 leaves exactly the gap.

## Rules

- **Blank line:** a line that is empty or holds only spaces (U+0020) and tabs (CommonMark 4.9),
  outside a code block, display math block or front matter.
- **Gap line:** a blank line whose previous line is not blank and belongs to a block (any line that
  is not blank, also the closing line of a code block, a display math block or front matter). The
  first line of the document is never a gap line. A gap line at the end of the document (a run of
  blank lines that reaches the end) is still a gap line: deciding it needs only the line above, as
  the other elements do (ADR 0006).
- **The line below a table** is the gap line of the table, and S018 rules it: hidden while the caret
  is not on it, skipped by `Down`, `Right`, `Up`, `Left` and clicks, and laid out with the add-row
  bar's space, not with `paragraph.spacing`.
- **Concealed:** the gap line's characters (spaces and tabs) are hidden, and the line is laid out
  with the height `paragraph.spacing` (0 to 64 px, like the other spacing tokens); nothing is
  painted in it but the editor background, or the selection colour where a selection covers it.
- **Revealed:** only while the caret is on the line (decision 3); then it is an ordinary empty line.
- **Edits restyle the neighbours.** Typing on a line can turn the line below into a gap line or back
  (`a` / blank / blank: deleting `a` makes the first blank line a leading blank line and visible;
  typing on the second blank line splits the run). The UI re-renders the lines whose gap status
  changes in the same keystroke, through the walk it does for S023 and S033.
- **The file never changes:** the blank lines stay in the document and in the saved file (S004,
  ADR 0002); this story inserts, removes or rewrites no character.

## Acceptance scenarios

Lines are separated by ` / `; `␣` is a space. "Concealed" means the caret is not on the blank line.

**Scenario: two paragraphs**
- Given `a` / (blank) / `b`, concealed
- Then `b` stands below `a` at the distance of one line plus `paragraph.spacing`, and the blank line
  takes no more than the gap
- When the theme sets `paragraph.spacing = 0`
- Then `b` stands directly below `a`, as if it were the next line
- When the theme leaves it unset
- Then the gap is half the line height of the editor font

**Scenario: several blank lines**
- Given `a` / (blank) / (blank) / (blank) / `b`, concealed
- Then the first blank line is the gap and the second and third show as empty lines
- Given `a` / `␣␣` / `b`
- Then the line with two spaces is the gap, its spaces hidden

**Scenario: between all blocks**
- Given each of `# H` / (blank) / `a`, `H` / `===` / (blank) / `a`, `- a` / (blank) / `- b`,
  `- a` / (blank) / `  b`, `1. a` / (blank) / `2. b`, `- [ ] a` / (blank) / `b`,
  `` ``` `` / `x` / `` ``` `` / (blank) / `a`, `$$` / `x` / `$$` / (blank) / `a`,
  `***` / (blank) / `a`, `> a` / (blank) / `b`, and valid front matter followed by a blank line
  and `a`
- Then the blank line is the gap, and next to a code block, display math, a thematic break or front
  matter the space is that element's margin plus the gap
- Given `a` / (blank) / `| x |` / `|---|`
- Then the blank line above the table is the gap

**Scenario: blank lines that are content or stay visible**
- Given `` ``` `` / `x` / (blank) / `y` / `` ``` ``, the same in `$$` … `$$`, and a blank line
  between two properties of front matter
- Then those blank lines are unchanged (content of their block)
- Given a document that starts with two blank lines and then `a`
- Then both show as empty lines (no block above them)
- Given a table, a blank line and `a`
- Then the blank line behaves as in S018 (hidden, the add-row bar's space), and a second blank line
  after it shows as an empty line

**Scenario: the caret on a gap**
- Given `a` / (blank) / `b` with the caret in `b`
- When I press `Up`
- Then the caret is on the blank line, which shows as a full empty line, and `a` and `b` stay where
  they were on the screen as far as the line's new height allows (content kept still)
- When I press `Up` again
- Then the caret is in `a` and the blank line is a gap again
- And `Left` at the start of `b`, `Right` at the end of `a`, `Down` from `a` and a click into the
  gap put the caret on the blank line in the same way

**Scenario: a selection over a gap**
- Given `a` / (blank) / `b`
- When I select from the middle of `a` to the middle of `b`, with the mouse or `Shift+Down`
- Then the gap stays closed and is painted in the selection colour, and nothing on the screen moves
  while I drag
- And deleting the selection removes the blank line like any text

**Scenario: writing between paragraphs**
- Given `a` with the caret at its end, followed by (blank) / `b`
- When I press `Enter` twice and type `c`
- Then the document is `a` / (blank) / `c` / (blank) / `b`; after the caret leaves, both blank lines
  are gaps
- Given the caret at the start of `b` in `a` / (blank) / `b`
- When I press `Backspace`
- Then the blank line is removed, as in any text, and `a` / `b` flow as one paragraph (S033)

**Scenario: edits change which line is a gap**
- Given `a` / (blank) / (blank) / `b` with the caret in `a`
- When I delete `a`, leaving an empty first line
- Then all three blank lines at the start show as empty lines, in the same keystroke
- When I type `c` on the second blank line of `a` / (blank) / (blank) / `b`
- Then the first blank line stays the gap and `c` / `b` is one paragraph (S033)

**Scenario: the file stays as it was**
- Given a file with runs of blank lines, some holding spaces
- When I open, move the caret over all lines and save
- Then the file is unchanged byte for byte (S004)

**Scenario: concealment quality (S009)**
- Given `a` / (blank) / `b`, concealed
- Then the accessible text is the source text with the blank line; find (S028) and its matches are
  unchanged; an input method's preedit text typed on the opened blank line is shown and committed as
  on any empty line

**Scenario: the whole-document reference**
- Given any document of the scenarios above
- Then the UI's rendering of every line equals `ElementRegistry::renderDocument` for the same
  revealed line (ADR 0006, decision 1), also after edits and in idle restyling

## Not in this story

- Collapsing every blank line of a run into one gap (strict CommonMark); decided against in
  decision 1.
- Spacing between blocks that no blank line separates (a heading directly above a paragraph, a list
  directly below one): only blank lines become gaps.
- The distance below a table (S018) and the margins of other elements: unchanged, they only add to
  the gap (decision 6).
- Tight and loose lists as CommonMark tells them apart (a loose list spaces all its items): only
  the blank lines that are there become gaps.

## Requirements for the implementation

- **Core first.** Whether a line is a gap line is core logic (`src/core`, standard library only),
  decided from the line and the block state of the line above (`LineContext::blockState`), and
  specified by core tests against `renderDocument`: for example a new `LineRender` field for the
  gap, and the line's spaces and tabs in `hidden` while it is not revealed. The element registry
  stays the only place that knows the elements (brief, section 5).
- **Reveal by caret only.** The UI reveals a gap line only for the caret's line, not for the
  selection's lines (decision 3); the other elements keep their reveal by caret and selection.
- **Layout.** `BlockLayout` (ADR 0003) lays out a concealed gap line with the height of
  `paragraph.spacing`; the caret is never drawn on a concealed gap line, since putting the caret
  there reveals it.
- **Theming baseline.** The new section `[paragraph]` with `spacing` (number, px, 0 to 64,
  fallback half the line height of the editor font) is added to the theme reader, validated with a
  clear error like the other number tokens, and documented in `docs/theming.md` (the test that
  keeps it complete). The gap has no other visible property: its background is the editor's, its
  selection the selection colour.
- **Budgets.** The keystroke, open and scrolling budgets of S007 hold; the benchmark gate's
  documents already hold many blank lines, and a `S056_*` case measures typing on a line above a
  run of blank lines.

## Tests

- **Core (`tests/core/test_s056_blank_lines_paragraph_spacing.cpp`, suite
  `S056_BlankLinesParagraphSpacing`):** one test per rule and scenario group, for example
  `FirstBlankLineAfterAParagraphIsAGap`, `FurtherBlankLinesStayVisible`,
  `BlankLineWithSpacesIsAGap`, `GapAfterEveryKindOfBlock`, `BlankLinesInsideBlocksAreContent`,
  `LeadingBlankLinesAreNoGap`, `GapAtTheEndOfTheDocument`, `LineBelowATableIsItsGap`,
  `CaretAloneOpensTheGap`, `SelectionLeavesTheGapClosed`, `EditsChangeWhichLineIsAGap`,
  `LineContextDecidesTheGap`, `ThemeTokenAndFallback`.
- **UI (`tst_s056_blank_lines_paragraph_spacing`):** the gap's height with and without the token,
  margins adding up, caret moves and clicks onto a gap and away (keys through `test::keyClick`),
  content kept still, a selection that leaves the gap closed, restyling in the same keystroke, the
  file unchanged after saving, equality with `renderDocument`.
- **S009:** caret, input method and accessibility on a concealed and an opened gap line.
- **Benchmarks:** `S056_*` as described above.
- Existing UI tests that measure the distance between two paragraphs or count a blank line's height
  are changed to the new expectation, each named in the commit.

## Implementation

- **Core:** `LineRender::gap` marks a concealed gap line; its spaces and tabs are hidden
  (`HideMode::Collapse`). `ElementRegistry::render` makes a blank line no element claims a gap when
  `LineContext::afterBlock` (the line above is not blank) and not `LineContext::revealedAlone` (the
  revealed lines are this one alone). `renderDocument` sets both. The block state is unchanged: the
  line above is all the rule needs, so no state has to carry it.
- **Theme:** `[paragraph]` `spacing` (`ParagraphTokens`, `paragraphStyle()`); the core leaves it
  unset when the theme does, and `BlockLayout::gapHeight()` takes half the line height of the
  document's default font then.
- **Layout:** a gap keeps its laid-out line, so keys, clicks and the input method work on it as on
  any line, but `BlockLayout` gives the block the gap's height and clips its painting (a selection,
  the caret of a selection's end) to it. The gap is recorded in the user state as both bits of how
  a line ends (soft or hard break), which no other line can have, so blank lines carry no
  `BlockData` (the bits 0 to 30 were all taken).
- **Styler:** a blank line is rendered with `afterBlock` from the line above and `revealedAlone`
  from the revealed range. Edits restyle the line below already (S018); a line that stays revealed
  but changes between the caret alone and a selection is restyled in `setRevealed`.
- **The caret on a gap:** the gap opens downwards, so the line above and the gap's top stay where
  they were and the text below moves by the difference between a line and the gap.
- **Known consequence:** a file that ends in a line ending has an empty last block in the editor;
  after a block it is a gap like any blank line, so the document ends half a line shorter, and the
  line opens when the caret goes there (Ctrl+End, Down from the last line).
- **Existing tests changed:** `tst_s009_concealment` (`thematicBreaksAndSetextHeadingsWhileWalking`,
  `frontMatterWhileWalking`, `flowingParagraphsWhileWalking`: their blank lines and empty last line
  are gaps that open under the caret), `tst_s019_editor_surface` (`layoutErrors` knows a gap's
  height), `test_s005_theme` (the fallback "half the line height of the editor font" resolves to
  nothing in the core).
- **Benchmark:** `s056_gap_typing_*` types a character and Backspace in turn on an opened gap in
  the middle of the 10 MB document (p95 16 ms, maximum 50 ms hard).
  Release build on the development machine (Linux, offscreen), 2026-12-12: gap typing median
  0.67 ms, p95 0.70 ms, highest 0.98 ms; typing in the 10 MB document p95 0.83 ms, highest 2.8 ms;
  every budget of the run ok. Not compared with main on the same machine; the gate in CI does that.
- **Cost of styling (benchmark gate, first run):** the gate on the CI runner found the first
  screen of the S023 and S024 documents 20 ms later (one more step of its 10 ms polling) and the
  10 MB document styled a fifth slower. Three causes, all fixed: every blank line looked up the
  line above in the document (now remembered from the line styled just before), a gap on screen
  laid out itself and the line below again (a gap now changes only its own height), and an
  unstyled empty line was estimated as a full line, so each one changed height once styled (an
  empty line below text is now estimated as a gap). Measured pinned to one core on the development
  machine: styling the 10 MB document is within noise of main again; the first screen lays out the
  extra lines that now fit on it and no more.
