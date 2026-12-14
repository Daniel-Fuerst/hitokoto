# MVP story backlog

- **Status:** Confirmed 2026-10-24; v0.1 implements S000–S008 and S010 (S007 partly)
- **Date:** 2026-10-24
- **Basis:** `docs/brief.md`, `docs/adr/0001-technology-stack.md` (C++20, Qt 6 Widgets, CMake)

Story IDs S001–S007 keep the numbers from the brief; S000 and S008–S012 are new. The order below
is the proposed implementation order. Each feature is one branch/PR and may hold several closely
related stories (more only after asking); stories are implemented test-first. Tests reference the
story ID (see "Conventions").

| Order | ID | Story | Depends on | Size | Status |
|---|---|---|---|---|---|
| 1 | [S000](000-repository-skeleton.md) | Repository skeleton, build and CI on three OSes | – | M | Done |
| 2 | [S001](001-open-file.md) | Opening a Markdown file shows its content | S000 | M | Done |
| 3 | [S004](004-save-byte-exact.md) | Save and Save As write the text byte for byte, atomically | S001 | M | Done |
| 4 | [S008](008-unsaved-changes.md) | Unsaved changes are never lost silently | S004 | S | Done |
| 5 | [S002](002-headings.md) | Headings render large, `#` hidden unless the cursor is on the line | S001 | L | Done |
| 6 | [S003](003-bullets.md) | Bullets render as dots, through the same element mechanism | S002 | M | Done |
| 7 | [S006](006-cold-start-budget.md) | Cold start within budget, measured in CI | S003 | M | Done |
| 8 | [S009](009-concealment-quality-gate.md) | Concealment quality gate: caret, IME, accessibility | S003 | M | Standing gate (outside the order) |
| 9 | [S010](010-click-on-concealed-line.md) | Clicking a line with hidden markers puts the caret where clicked | S009 | S | Done |
| 10 | [S005](005-theme-files.md) | A theme file changes the look; light and dark built in | S003 | L | Done |
| 14 | [S013](013-inline-emphasis.md) | Inline bold, italic and strikethrough | S003 | M | Done |
| 15 | [S014](014-fenced-code-blocks.md) | Fenced Markdown code blocks | S013 | M | Done |
| 16 | [S015](015-inline-code.md) | Inline Markdown code spans | S014 | S | Done |
| 17 | [S016](016-application-icon.md) | Show the application icon in the taskbar or dock | S000 | S | Done |
| 18 | [S017](017-save-without-stall.md) | Saving never stalls the UI (follow-up of S007) | S004, S007 | M | Done |
| 19 | [S019](019-editor-surface.md) | Editor surface with its own document layout (ADR 0003) | S017 | L | Done |
| 20 | [S018](018-tables.md) | Interactive Markdown pipe tables | S015, S019 | L | Done |
| 21 | [S020](020-backslash-escapes.md) | Backslash escapes for ASCII punctuation | S013, S015 | S | In review |
| 22 | [S021](021-code-block-fences-in-panel.md) | Code block fences inside the panel, revealed from anywhere in the block | S014, S019 | M | Confirmed |
| 23 | [S022](022-inline-links.md) | Inline Markdown links and titles | S013, S015, S020 | M | Done |
| 24 | [S023](023-thematic-breaks.md) | Thematic breaks and setext headings | S002, S003, S014, S018, S019, S021 | L | Done |
| 25 | [S024](024-front-matter.md) | Front matter shown as properties | S023 | L | Done |
| 27 | [S026](026-floating-toolbar.md) | Floating toolbar on the right-hand side | S015, S018 | S | In review |
| 28 | [S027](027-smooth-scrolling.md) | Smooth scrolling in the editor view | S019 | S | In review |
| 29 | [S028](028-find-in-file.md) | Find in the open file | S018, S022, S023, S024 | L | In review |
| 30 | [S029](029-bench-runner-classes.md) | Benchmark compared with main on the same runner | S006, S007, S017 | M | Done |
| 31 | [S030](030-automatic-versions.md) | A defined version step for every merge into main | S000 | M | Done |
| 32 | [S031](031-paste-tables.md) | Pasting a table from Outlook, Excel or a web page as a Markdown table | S018, S019, S020 | M | Done |
| 33 | [S032](032-version-label-script-from-main.md) | The check "Version label" takes its script from main | S030 | S | Done |
| 34 | [S033](033-soft-line-breaks.md) | Soft line breaks: paragraphs flow | S003, S009, S019, S020, S023, S028 | L | In review |
| 35 | [S034](034-aur-package.md) | The AUR package follows every version | S030 | S | Done |
| 36 | [S035](035-version-after-ci.md) | A version only after the CI on main is green | S030, S034 | S | Done |
| 37 | [S036](036-debian-package.md) | Every version gets a Debian package for trixie | S030, S034, S035 | M | Done |
| 38 | [S037](037-windows-msi.md) | Every version gets a Windows installer (MSI) | S030, S035, S036 | L | In review |
| 39 | [S038](038-subtle-menu-bar.md) | Subtle top menu bar without a dividing line | S005 | S | In review |
| 40 | [S039](039-settings-menu.md) | Settings menu and persistent configuration | S005, S026 | M | In review |
| 41 | [S007](007-large-files.md) | 10 MB files open within budget and type without lag | S006 | L | Partly done |
| 42 | [S011](011-reference-hardware.md) | Budgets confirmed on reference hardware | S007 | S | Open |
| 43 | [S012](012-distributable-builds.md) | Distributable builds for Linux, Windows and macOS | S000 | M | Open |
| 44 | [S025](025-edit-properties.md) | Editing properties in the properties block | S024 | M | In progress |
| 45 | [S042](042-docs-only-pull-requests.md) | Pull requests that change only documentation skip the build | S030, S032, S035 | S | Done |
| 46 | [S040](040-table-selection.md) | Selecting cells, rows and columns in a table | S018, S019, S028, S031 | L | Done |
| 47 | [S041](041-table-copy-paste.md) | Copying and pasting table cells as Markdown | S031, S040 | M | Done |
| 48 | [S043](043-smooth-scrolling-toggle.md) | Toggle switches and a "Feel" section for smooth scrolling | S027, S039 | M | In progress |
| 49 | [S044](044-latex-math.md) | Math source: `$…$` and `$$…$$` recognised and styled | S014, S015, S020, S021 | M | In review |
| 50 | [S045](045-math-layout-engine.md) | Math layout engine in the core (ADR 0014) | S044 | L | In review |
| 51 | [S046](046-typeset-inline-math.md) | Inline formulas shown typeset | S044, S045, S010, S019 | L | In review |
| 52 | [S047](047-typeset-display-math.md) | Display formulas shown typeset | S044, S045, S046 | M | In review |
| 53 | [S048](048-settings-section-headings.md) | Section headings in the settings flyout stand out | S039, S043 | S | In progress |
| 54 | [S049](049-macos-disk-image.md) | Every version gets a macOS disk image (Apple silicon) | S030, S035, S036, S037 | M | In progress |
| 55 | [S050](050-empty-bullet-after-text.md) | An empty bullet under text stays a bullet | S003, S023 | S | In progress |
| 56 | [S051](051-smaller-area-pointers.md) | Smaller pointers for the areas of rows and columns | S040 | S | Confirmed |
| 57 | [S052](052-task-checkboxes.md) | Task list items show as checkboxes that the mouse ticks | S003, S009, S010, S019 | M | In progress |
| 58 | [S053](053-numbered-lists.md) | Numbered lists | S003, S009, S023, S033, S050 | M | In progress |
| 59 | [S054](054-inline-across-line-breaks.md) | Emphasis, code spans and links across the lines of a paragraph | S013, S015, S022, S033, S053, S009 | L | Open |
| 60 | [S055](055-list-indentation.md) | List items nest and align by their content column | S003, S009, S023, S033, S050, S052, S053 | L | In review |
| 61 | [S056](056-blank-lines-paragraph-spacing.md) | Blank lines between blocks show as paragraph spacing | S005, S009, S010, S018, S019, S023, S033 | M | In progress |
| 62 | [S057](057-bundled-themes.md) | The themes in `themes/` ship with hitokoto and appear in the config folder | S005, S039 | S | In progress |

Sizes: S = up to a day, M = a few days, L = about a week of part-time work (rough).

Status: **Open** → **Confirmed** (by the user) → **In progress** → **In review** (CI green on all
three platforms, budgets hold, theming baseline met) → **Done** (the user has accepted the functionality; only the user
sets it).

"Done" in v0.1 means: all scenarios pass locally on Linux with Qt 6.12 and Qt 6.8. CI run #18
(pull request #5, 2026-10-25) confirmed them on Linux, Windows and macOS.

## Decisions (confirmed 2026-10-24)

1. **Licence:** GPL-3.0-or-later (`LICENSE`). Qt is used under LGPLv3 (dynamic linking).
2. **Minimum platforms:** Windows 10 22H2 and 11 (x64), macOS 13 or newer (since ADR 0015, 2026-11-25:
   macOS 14.4 or newer, the oldest macOS of the Qt the disk image ships), Linux with Qt 6.8 or
   newer (Debian trixie). CI builds with Qt 6.12 and, on Linux, with Qt 6.8 as the minimum.
3. **Text buffer ownership:** ADR 0002 – the editor's `QTextDocument` is the only copy of the text.
4. **Encoding and line endings:** ADR 0002 – UTF-8 only, invalid files refused; LF, CRLF and CR
   preserved; mixed files keep each line's ending, new lines take the majority.

## Conventions

- Story files: `docs/stories/NNN-title.md`, written before implementation and confirmed by the
  user. The confirmation may happen in conversation; it need not show in the commits.
- Review records (Advocatus Diaboli): `docs/reviews/NNN-title-<mode>.md`, the objections as
  delivered plus the disposition of each; the story links nothing, the file name carries the ID.
- Points that are not specified yet go to [`unrefined.md`](unrefined.md), on whatever branch they
  are noticed; a refined entry becomes a story and leaves that file.
- Scope changes: `docs/brief.md` stays the user's brief. Extensions become new stories here, with
  their reason. (The additions made to the brief together with S013–S015 stay for now.)
- S009 is a standing quality gate, not a one-off story: its scenarios are extended whenever an
  element conceals syntax, and it may leave the order.
- Core tests (GoogleTest): test suite named after the story, e.g. `TEST(S002_Headings, MarkerHiddenWhenCursorElsewhere)`.
- UI tests (Qt Test, `QT_QPA_PLATFORM=offscreen`): one test class per story, e.g. `tst_s002_headings`.
- Benchmarks (Google Benchmark and the startup/latency harness from S006): names start with the story ID.
- Theming baseline (brief, section 8): every element a story adds or changes has its own theme
  tokens for every visible property, documented in `docs/theming.md`. This applies to every story;
  it is not a story of its own.
- A story is ready for review when its scenarios pass on all three CI platforms, nothing
  regressed, the performance budgets still hold, and the theming baseline is met. It is done when the user has accepted it.

## Not in the MVP (from the brief, kept in mind)

Links, task and numbered lists, blockquotes, images, search,
spellcheck, export, wiki links, multiple documents, plugins, keybinding schemes, localisation.
The element registry (S002/S003) and theme tokens (S005) are designed so these can be added
without changing existing elements.
