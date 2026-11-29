# S054 — Emphasis, code spans and links across the lines of a paragraph

- **Status:** Open (refined with the user on 2026-11-29; not confirmed for implementation yet) ·
  **Order:** 59 · **Size:** L · **Depends on:** S013, S015, S022, S033, S053, S009 · **Decision:**
  ADR 0006
- **Basis:** `docs/stories/unrefined.md` ("Emphasis across a line break"). Armin, 2026-11-04,
  Windows release on main 6c67e67, a bullet list with hard-wrapped items, confirmed as a bug by
  Daniel: `- … (manuell, VPN), **nie durch einen` followed by `  Agenten**. Kontrolle …` shows both
  `**` as text and nothing bold; Obsidian shows "nie durch einen Agenten" bold. Since S033 the two
  lines flow as one paragraph, so the literal `**` stand inside what reads as one sentence.
- **CommonMark 0.31.2** (sections 4.8, 6, 6.7, 6.8): inline content belongs to the whole paragraph,
  so delimiters pair across soft and hard line breaks; nothing pairs across a block boundary. GFM
  strikethrough does the same. Every expectation below was checked on 2026-11-29 with
  markdown-it-py 4.3.0 (mode `commonmark`) and, for strikethrough and tables, cmark-gfm (cmarkgfm
  2025.10.22).
- **Changes accepted behaviour of S013, S015 and S022** ("within one line": a delimiter without a
  partner on its own line stays text) **and of S033** (decision 1: inline markers reveal only on the
  caret's line; for a span over several lines both its markers now reveal, decision 2 below).

## Story

As a writer of hard-wrapped Markdown, I want bold, italic, strikethrough, code spans and links that
start on one line of a paragraph and end on a later one to be shown as one formatted span, as every
other CommonMark editor shows them, so that rewrapping a paragraph never changes how it looks.

## Decisions (the user, 2026-11-29)

1. **Scope: emphasis, code spans and links.** Bold, italic, bold-italic and strikethrough (S013),
   code spans (S015) and links (S022) pair across the line breaks of one paragraph: the link text
   over line breaks, and the destination and title over the single line break CommonMark allows
   there. Inline math (`$…$`, S044) stays within one line; it is a new entry in `unrefined.md`.
   Backslash escapes (S020) are per character and do not change.
2. **Reveal by span.** When the caret or a selection is on any line a span covers, from its opening
   to its closing marker, both markers of that span are revealed, also when they stand on other
   lines. Markers of spans that do not touch a revealed line stay concealed, as today. A span within
   one line behaves as before (its line is the only one it touches). The paragraph's line structure
   reveals as in S033, decision 1.
3. **Same pairing rules as on one line.** Across lines, delimiters pair by the rules hitokoto uses
   within one line today (S013 "Scope": a subset of CommonMark's delimiter rules; S015, S022), and
   the order between elements stays: a code span wins over emphasis and links, a link's text may
   hold emphasis. The known differences from CommonMark within one line (`unrefined.md`, "Links and
   emphasis that differ from CommonMark": runs are not split, runs of four or more are text) apply
   across lines as well and stay there; this story does not change them.
4. **What a paragraph is.** The run of lines S033 calls a paragraph (ADR 0006, "Flowing paragraphs
   and hard line breaks"): plain paragraph lines, a bullet item's text with its indented and lazy
   continuation lines, the same for a numbered item (S053), the lazy text after a block quote
   marker (S033, decision 4) and the lines of a setext heading. Pairing never crosses a blank line, a line that starts
   another block (heading, fence, thematic break, bullet, pipe table, ordered item starting with
   `1`, block quote, ADR 0006), or the end of a table, front matter or code block.
5. **Bounded like a line.** A paragraph pairs across its lines while it holds at most the inline
   bounds of S007 in total (`core::kInlineBounds`: 10,000 characters and 300 syntax characters);
   a longer paragraph falls back to pairing within each line, as today, so the budgets of S007 hold
   for any input. Hard-wrapped at 100 columns that is about 100 lines.
6. **Theming baseline:** no new element and no new visible property. A span over several lines uses
   the tokens of its element (`[emphasis]`, `[code]`, `[link]`) on every line it covers, and its
   revealed markers the element's marker colour.

## Acceptance scenarios

Lines are separated by ` / `. "Concealed" means the caret and selection are outside the paragraph.

**Scenario: bold over a soft line break**
- Given `**a` / `b**`
- When concealed
- Then `a` and `b` are bold and both `**` are hidden; the paragraph flows as `a b` (S033)

**Scenario: the reported bullet**
- Given `- … (manuell, VPN), **nie durch einen` / `  Agenten**. Kontrolle …`, and the same with an
  unindented (lazy) second line, and `* **a` / `  b` / `  c**` over three lines
- Then "nie durch einen" and "Agenten" are bold (in the last case `a`, `b` and `c`)
- Given `1. **a` / `   b**`, `1. **a` / `b**` or `10. **a` / `    b**` (S053)
- Then `a` and `b` are bold

**Scenario: every element pairs across lines**
- Given `*a` / `b*` or `_a` / `b_` — Then italic
- Given `***a` / `b***` — Then bold italic
- Given `~~a` / `b~~` — Then struck through
- Given `` `a `` / `` b` `` — Then one code span; its line break counts as a space (CommonMark 6.1)
- Given `[a` / `b](u)` — Then one link to `u` with the text `a b`
- Given `[a](` / `u)`, `[a](u` / `"t")` or `[a](u "t` / `t")` — Then a link to `u` (with the title
  `t`, or `t` / `t`)

**Scenario: several spans and nesting**
- Given `**a` / `b** c **d` / `e**` — Then two bold spans
- Given `**a *x*` / `b**` — Then `a x b` bold and `x` also italic
- Given `**a` / `b` / `c**` — Then all three lines bold
- Given `foo **a` / `b**` and `Foo` / `**a` / `b**` — Then only `a` and `b` are bold
- Given `**a` / `2. b**` — Then `a` / `2. b` is bold: an item numbered 2 does not interrupt a
  paragraph (S053, decision 3), so the second line continues it

**Scenario: line breaks inside a span**
- Given `**a␣␣` / `b**` or `**a\` / `b**`
- Then `a` and `b` are bold with a hard line break between them (S033, decision 2)

**Scenario: setext headings**
- Given `**a` / `b**` / `---` or `*a` / `b*` / `===`
- Then a heading of level 2 (1) whose text is bold (italic)

**Scenario: code spans win**
- Given `**a `` `x `` / `` y**` ``
- Then `**a` is text and `` `x y**` `` is a code span
- Given `` `a ** `` / `` b` c** ``
- Then `` `a ** b` `` is a code span and `c**` is text

**Scenario: nothing pairs across a block boundary**
- Given `**a` / (blank) / `b**`, `- **a` / `- b**`, `# **a` / `b**`, `a **b` / `# c**`,
  `**a` / `` ``` `` / `b**`, `**a` / `1. b**`, `1. **a` / `2. b**`, `**a` / `> b**`, `**a` / (blank) / `- b**`,
  `[a` / (blank) / `b](u)`, `` `a `` / (blank) / `` b` `` or `~~a` / (blank) / `~~b`
- Then every delimiter is text, as today
- Given `**a` / `b**` / `| x |` / `|---|`
- Then `a` and `b` are bold and the table follows (GFM)

**Scenario: reveal by span**
- Given `x **a` / `b` / `c** y` / `z`
- When the caret is on the second line
- Then both `**` are revealed (on lines 1 and 3) and the lines show as source lines (S033)
- When the caret is on line 4
- Then the paragraph is revealed as source lines, but both `**` stay concealed (the span does not
  touch line 4)
- When a selection covers lines 3 and 4
- Then both `**` are revealed

**Scenario: editing one line restyles the others**
- Given `**a` / `b` with the caret at the end of `b`
- When `**` is typed
- Then `a` becomes bold on line 1 as well, in the same keystroke
- When the closing `**` is deleted again
- Then line 1 shows `**a` as text again

**Scenario: a paragraph past the bounds**
- Given a paragraph of more than 10,000 characters or 300 syntax characters whose first line opens
  `**` and whose last line closes it
- Then both `**` are text, spans within one line are formatted as today, and typing in it stays
  within the keystroke budget of S007

**Scenario: concealment quality (S009)**
- Given `**a` / `b**`, concealed
- Then the caret moves over the hidden markers on both lines as over hidden markers within one line
  (no stop inside a hidden marker, Home and End as in S009), an input method's preedit text on
  either line is not restyled while it is composed, and the accessible text is the source text
- And find in file (S028) still matches the source text, markers included, as before

**Scenario: the whole-document reference**
- Given any document of the scenarios above
- Then the UI's rendering of every line equals `ElementRegistry::renderDocument` for the same
  revealed lines (ADR 0006, decision 1), also after edits and in idle restyling

## Not in this story

- Inline math across lines (`$a` / `b$`, as Pandoc reads it): a new entry in `unrefined.md`.
- Block quotes as an element: `> **a` / `> b**` stays text (the second marker line starts another
  block for hitokoto; CommonMark pairs it, since both lines belong to one block quote). Lazy
  continuation after a marker (`> **a` / `b**`) pairs (decision 4).
- Splitting delimiter runs and runs of four or more (`**a` / `*b**` gives `*<em>a <em>b</em></em>`
  in CommonMark): `unrefined.md`, "Links and emphasis that differ from CommonMark".
- Table cells: a cell is one line of the source; pairing inside cells is unchanged (S018).

## Requirements for the implementation

- **Core first.** Pairing over a paragraph is core logic (`src/core`, standard library only) and is
  specified by core tests against `renderDocument`. The inline elements decide spans over the
  paragraph's text (its lines with their line ends) instead of over one line; each line's
  `LineRender` takes the runs, hidden ranges and spans that fall into it. The element registry
  stays the only place that knows the elements (brief, section 5): an inline element keeps being
  added by registration alone.
- **Interface recorded in ADR 0006.** How the paragraph reaches the inline elements (a context
  field, a paragraph render call, or a cache of open delimiters per line) is decided in the
  implementation and recorded as "Implementation (S054)" in ADR 0006, with the measurements that
  chose it; a change of `InlineElement` is reviewed against the S007 budgets.
- **UI.** The UI finds the paragraph through the walk it already does for S023 and S033 (cached
  links, at most 2 ms on a key, then idle slices). An edit restyles every line of its paragraph
  within the bounds of decision 5 in the same keystroke; reveal follows decision 2 when the caret or
  selection moves, also to the lines of a span that are off screen.
- **Budgets.** The benchmark gate gets a document of hard-wrapped paragraphs with spans over two to
  five lines (and one paragraph at the bounds); the keystroke, open and scrolling budgets of S007
  hold.
- **Fuzzing.** The core fuzzer renders multi-line paragraphs, so that pairing over lines never
  reads outside the paragraph and always agrees with the bounds.

## Tests

- **Core (`tests/core/test_s054_inline_across_line_breaks.cpp`, suite
  `S054_InlineAcrossLineBreaks`):** one test per scenario group, for example
  `BoldPairsAcrossASoftLineBreak`, `ReportedBulletIsBold`, `EveryElementPairsAcrossLines`,
  `SeveralSpansAndNesting`, `HardBreakInsideASpan`, `SetextHeadingTextIsFormatted`,
  `CodeSpansWinAcrossLines`, `NothingPairsAcrossABlockBoundary`, `SpanRevealsBothMarkers`,
  `ParagraphPastTheBoundsPairsPerLine`.
- **UI (`tst_s054_inline_across_line_breaks`):** Qt formats on both lines, reveal by span when the
  caret and selection move, restyling of line 1 when typing on line 2 (keys through
  `test::keyClick`), equality with `renderDocument` after edits and idle restyling.
- **S009:** caret, input method and accessibility over hidden markers of a span over two lines.
- **Benchmarks:** `S054_*` for hard-wrapped paragraphs with spans over lines, as described above.
- Existing tests of S013, S015 and S022 that state "an unpaired delimiter on its line stays text"
  for a delimiter whose partner is on another line of the same paragraph are changed to the new
  expectation, each named in the commit.
