# S056 — Wrapped lines of a heading start under its text

- **Status:** In progress (confirmed by the user on 2026-12-13) · **Order:** 61 · **Size:** S ·
  **Depends on:** S002, S009, S019
- **Basis:** `docs/stories/unrefined.md` ("Wrapped lines start left of the first line", Armin,
  2026-12-12): a heading that wraps (`Rote-` / `Vinaigrette`) shows its second line about 3 px left
  of the first. The audit of S050–S055 (2026-12-13, defect D3) measured it: the visible text of
  `## Rote-…` starts at 33.5 px, its wrapped lines at the margin, 32 px. A heading has no wrap
  indent, and its concealed `## ` keeps about a pixel per character (ADR 0001, ADR 0003). The list
  side of the entry went to S055 (decision 9). The user chose on 2026-12-13 to fix headings in the
  same branch as the list stories.
- **Changes accepted behaviour of S002** (wrapped lines of a heading started at the margin).

## Story

As a writer with long headings, I want their wrapped lines to start where the heading's text
starts, so that a heading reads as one block of text.

## Decisions

1. **Concealed: under the first visible character.** While the heading's markers are concealed, its
   wrapped lines start where its first drawn character starts: after `## ` and after markers
   concealed right after it (`## **Rote**`).
2. **Revealed: at the margin.** While the caret or a selection is on the heading, `## ` is visible
   and is the line's first visible text; the wrapped lines start at the margin, as before.
3. **The heading stays at the margin.** The wrap indent does not move the heading's first line (it
   is no list line, S055 decision 8).
4. **Theming baseline:** no new visible property; the indent follows the heading's own text.

## Acceptance scenarios

**Scenario: a concealed heading wraps under its text**
- Given `## Rote-Vinaigrette mit sehr langem Titel …`, wider than the window, and the caret elsewhere
- Then every wrapped line starts within half a pixel of the left edge of `R`
- And the first line starts at the margin, where a paragraph starts

**Scenario: a revealed heading wraps at the margin**
- When the caret is on the heading
- Then its wrapped lines start where `#` starts

**Scenario: concealment quality (S009)**
- Given the concealed heading above
- Then Down from its first line moves the caret into the second visual line

## Tests

- **Core (`tests/core/test_s056_heading_wrap_indent.cpp`, suite `S056_HeadingWrapIndent`):**
  `ConcealedHeadingWrapsUnderItsText`, `RevealedHeadingWrapsAtTheMargin`, `HeadingsAreNoListLines`.
- `S003_Bullets.WrapIndentPointsToContentStart` now expects the wrap indent 0 only for a revealed
  heading.
- **UI (`tests/ui/tst_s056_heading_wrap_indent.cpp`):** `concealedHeadingWrapsUnderItsText`,
  `revealedHeadingWrapsAtTheMargin`, `caretOnWrappedLines`.

## Implementation

- **Core:** the heading element sets `LineRender::wrapIndent` to the start of its text while
  concealed; `ElementRegistry::wrapAtTheFirstVisibleCharacter` moves every wrap indent past markers
  concealed where it points (shared with S055, decision 9).
- **UI:** `BlockLayout` puts only list lines at the list indent, not every line with a wrap indent.
