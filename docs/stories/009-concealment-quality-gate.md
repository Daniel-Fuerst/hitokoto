# S009 — Concealment quality gate: caret, IME, accessibility

- **Status:** Standing quality gate · **Order:** outside the backlog order · **Depends on:** S003

This is a cross-cutting condition rather than a one-off story. Its scenarios are extended whenever
an element conceals syntax, and it is checked again then; it may leave the backlog order
(decided 2026-10-25).

## Story

As the project owner, I want to know early whether hiding markers with the 1 px technique
(ADR 0001) is good enough, so that we switch to the custom text surface before more elements
depend on it.

## Acceptance scenarios

**Scenario: no visible residue**
- Given headings of levels 1–6, bullets, emphasis delimiters (S013), code-span backticks (S015),
  inline link syntax markers (S022) and code fences (S014), with the caret elsewhere
- Then the visible text starts at the same x position as an unmarked line (tolerance 0.5 px)

**Scenario: caret never inside hidden text**
- Given arbitrary sequences of Up/Down/Left/Right/Home/End/PageUp/PageDown and clicks
- Then the caret is never placed inside a concealed range

**Scenario: IME composition on a heading line**
- Given a Japanese or Chinese input method on each platform
- When I compose text on a heading line and in the middle of a bullet item
- Then the pre-edit text appears at the caret and the committed text lands at the right position

**Scenario: screen reader**
- Given NVDA (Windows), VoiceOver (macOS) and Orca (Linux)
- When I read a heading line with the caret elsewhere and on it
- Then the text is read sensibly (markers either skipped or read as Markdown, but consistently)

**Scenario: code block fences (S021)**
- Given code blocks whose fences are concealed with their space kept (transparent text), with and
  without an info string, a tilde fence and a block that runs to the end of the document
- When the caret walks with arbitrary sequences of Up/Down/Left/Right/Home/End/PageUp/PageDown
- Then whenever the caret is on a line of a block, both fences of that block are revealed, so the
  caret never stands in concealed text
- And no line of the block moves or changes height compared with the concealed state

**Scenario: thematic breaks and setext headings (S023)**
- Given thematic breaks after a heading, after text (`***`), after a list item, after a blank line
  and after another break, and setext headings of one and two lines
- When the caret walks with arbitrary sequences of Up/Down/Left/Right/Home/End/PageUp/PageDown
- Then the break the caret is on is revealed and every other break is concealed (a line); an
  underline is revealed exactly while the caret is on a line of its heading or on the underline;
  no line moves or changes height

**Scenario: front matter stays graphical (S024/S025)**
- Given front matter with several properties, followed by a heading, a code block and text
- When the caret walks with arbitrary sequences of Up/Down/Left/Right/Home/End/PageUp/PageDown
- Then valid front matter remains a properties block and its source stays concealed
- And no line other than those of the front matter changes height; the lines below stay in place
- And a screen reader reads the properties block as a title and one element per row, `key: value`

**Scenario: table cells (S018)**
- Given a table shown as a table view, with the caret moving into it from the line above and below
- When I move between cells, compose text with an input method in a cell and read the table with
  a screen reader
- Then the caret is only ever in a cell or on a visible line, the pre-edit appears in the cell and
  the committed text lands there, and the screen reader reads the cells (Qt's table view) instead
  of pipes

**Scenario: inline link syntax markers (S022)**
- Given lines with standard, titled, or badge/nested inline links with the caret elsewhere
- When the caret walks with arbitrary sequences of Up/Down/Left/Right/Home/End/PageUp/PageDown
- Then the caret is never placed inside concealed link markers (`[` and `](...)`)
- And revealing the markers on the active line positions the caret on the character clicked or navigated to without visual clipping

**Scenario: find highlights (S028)**
- Given matches of a search whose source ranges cover concealed delimiters (emphasis, link
  brackets), with "Highlight all" on, and matches in a table and in front matter
- When the caret walks with arbitrary sequences of Up/Down/Left/Right/Home/End/PageUp/PageDown and
  the current match moves
- Then no concealed marker becomes visible under a highlight and no line moves or changes height;
  only a table that switches to or from its source for the current match changes height
- And after `Escape` selects a match in a table or front matter, the table's source may show but
  front matter stays graphical

**Scenario: flowing paragraphs, soft and hard line breaks (S033)**
- Given multi-line paragraphs and bullet continuations with leading spaces, trailing spaces,
  hard line breaks (`\` and two trailing spaces) and inline markers
- When the caret walks with arbitrary sequences of Up/Down/Left/Right/Home/End/PageUp/PageDown
- Then the caret is never placed inside a concealed range, and whenever the caret is on any line of
  a flowing paragraph, all source lines of that paragraph are revealed onto their own lines

**Scenario: typeset formulas (S046/S047)**
- Given a line with two typeset inline formulas, a typeset `$$` block and a line below it with
  another formula, with the caret elsewhere
- When the caret walks with arbitrary sequences of Up/Down/Left/Right/Home/End/PageUp/PageDown
- Then the caret's line shows the source of every formula on it (none reserves a typeset width,
  the caret is never in collapsed or hidden source), and while the caret is on any line of the
  block every line of it shows its source, none reserved or hidden; off the caret, both are typeset
- And Down or Right from the line above and Up from the line below enter the block on its opening
  line; Left (and Shift+Left) from the line below lands on the end of the closing `$$`
- When an input method composes and commits inside a formula on the caret's line
- Then the pre-edit appears at the caret, the committed text lands in the formula's source, and
  the formula is typeset again once the caret leaves the line
- And the accessible text of lines with typeset formulas is their LaTeX source, dollars included,
  with the caret elsewhere and on them

**Scenario: blank lines as gaps (S056)**
- Given paragraphs separated by one blank line (one with spaces) and by several, with the caret
  elsewhere
- When the caret moves onto a gap with Up, Down, Left, Right or a click
- Then it lands on the blank line, which opens to an empty line with its spaces visible, and closes
  again when the caret leaves; a selection over it leaves it closed
- And an input method's pre-edit text on an opened gap shows and commits as on any empty line, and
  the accessible text is the source text with the blank line

**Scenario: a selection of cells (S040)**
- Given a table and the caret in one of its cells
- Then the table view's accessible table reports no selected cell
- When two cells, a row or a column are selected
- Then it reports exactly those cells as selected, and the selected row or column

## Outcome

**ADR 0003 – concealment technique**: keep the `QPlainTextEdit` adapter, or switch to the
custom `QAbstractScrollArea` + `QTextLayout` surface (plan B). Core does not change either way.
Decided on 2026-10-27 for the surface (S019): `QTextEdit` with our own document layout. The 1-px
concealment stays; this gate keeps checking it on the new surface.

## Tests

- UI: `tst_s009_concealment` – randomised caret walks (since 2026-10-28, with S021: headings,
  bullets, emphasis, inline code and code blocks; with S022 inline links; with S023 a walk over
  thematic breaks and setext headings; with S024 a walk into and out of front matter shown as
  properties; with S028 a walk with find highlights; the caret never in concealed text, code block
  fences revealed and the block still; with S046/S047 a walk over typeset inline formulas and a
  `$$` block, entering the block from above and below, an input method commit inside a formula,
  and the accessible text of typeset formulas). The S046/S047 extension found that Left from the
  line below a typeset block put the caret at the start of the hidden formula line (Qt's visual
  navigation skips to a hidden neighbour's start); `EditorWidget::handleMathBlockKey` now moves
  one character back onto the closing `$$` line.
  Residue measurement via `cursorRect` is still to come.
- IME and screen-reader checks are manual, documented with platform and version in the ADR.
