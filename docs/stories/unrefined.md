# Not yet refined

Points noticed in use or during an implementation that are not specified yet, including known
failures whose cause or remedy is still open. An entry says what was seen, what CommonMark (or GFM,
where hitokoto follows it) says, and what is open. When an entry is refined, it becomes a story in
this folder and is removed here, with the story ID in the commit message. This file may be updated
on any branch; it needs no branch of its own (Armin, 2026-10-30). Expectations are checked against
commonmark.js or markdown-it-py (mode `commonmark`) before they are written here.

## Indentation of bullet lists

- **Seen:** 2026-10-28 (Armin, Windows release on main e1d011e, `docs/stories/021-code-block-fences-in-panel.md`).
  Continuation lines of a hard-wrapped bullet start with two spaces; hitokoto shows those spaces as
  indentation, so the line does not stand under the item's text. Lines the window wraps start at the
  left edge instead of under the item's text. Seen again 2026-11-04 (Armin, main 6c67e67, after
  `fix/bullet_points`; confirmed as a bug by Daniel): hard-wrapped continuation lines
  (`  Agenten**.`, `  erfassen.`) still do not stand under the item's text; Obsidian indents them
  like the item's text.
- **CommonMark:** continuation lines indented to the item's content column (marker, then 1–4
  spaces) belong to the item's paragraph; unindented ones continue it lazily. Nesting is decided by
  the content column of the parent item, not by a fixed indentation per level.
- **hitokoto:** the nesting depth is the indentation divided by 2 (`bullet.cpp`, S003); continuation
  lines are plain lines.
- **Merged:** Daniel's `fix/bullet_points` (pull request #23, cdd2d21, 2026-11-03, scenarios added
  to S003) aligns window-wrapped continuation lines with the item's text (hanging indent),
  continues and leaves lists with Enter, indents with Tab and Shift+Tab, and adds a default indent.
- **Open:** hard-wrapped continuation lines (concealing their indentation, hanging indent); nesting
  by content column. Related: S033 (soft line breaks), S054 (emphasis across a line break),
  numbered lists (S053).

## Blank lines as paragraph spacing

- **Seen:** 2026-10-27, during S018.
- **CommonMark:** a blank line only separates blocks; several blank lines render like one
  (`a`, three blank lines, `b` gives two paragraphs, no extra space). The space between paragraphs comes
  from the rendering.
- **hitokoto:** every blank line is a line of its own; S018 hides the one blank line below a table.
- **Open:** whether blank lines between paragraphs are concealed and replaced by paragraph spacing
  (a token), and what the caret does there. To decide with Daniel.

## tst_s017 fails locally on Windows

- **Seen:** 2026-10-28 (Armin, ttv-e0536, Visual Studio 2022, Qt 6.12.0 MSVC), again 2026-10-30 in the
  Test Explorer. CI (Release, Qt 6.8.3 on Windows) is green.
- **What fails:** in the Debug build (preset `win-dev`) the test runs into the ctest timeout of 300 s
  and reports a stall of 61 ms; in a Release build that inherits `ci` the test
  `savingTenMegabytesDoesNotStallTheEventLoop` reports a longest stall of 18 ms (best of three)
  against the bound `max(copyMs / 2, 16)` = 16 ms, with a one-shot copy of 16 ms; the other nine
  cases pass. On this fast machine (22 threads) the stall is longer than the whole copy, so it does
  not come from the slices.
- **Cause:** open. Guesses without evidence: the virus scanner closing the 10 MB file in the temp
  folder (outside the excluded `C:\Dev`), freeing large strings on the UI thread, Qt 6.12 instead of
  6.8.3. The 1 ms ticker is no artefact: Qt uses multimedia timers for coarse timers up to 20 ms on
  Windows (`qeventdispatcher_win.cpp`).
- **2026-10-31** (Armin, `win-dev`, Qt 6.12.0 MSVC debug build, on `agents/s024-front-matter`
  after the merge of main with S022): `savingTenMegabytesDoesNotStallTheEventLoop` reports a one-shot
  copy of 34 ms and a longest stall of 35 ms against the bound 17 ms. The cases up to
  `pendingSaveIsWrittenWhenAnotherFileIsOpened` pass; `quitSavesSynchronouslyWhileACopyRuns` prints
  no result before the ctest timeout of 300 s, so the timeout comes from that case (or from the
  time all cases take together in the debug build), not from the stall measurement. Whether it
  hangs or only runs slowly is open: a run of that case alone
  (`tst_s017_save_without_stall.exe quitSavesSynchronouslyWhileACopyRuns`) would tell.
- **Open:** find the cause on Windows; Armin's goal is a green `win-dev`, for example by skipping
  timing assertions in unoptimised builds (`QSKIP`), without weakening the gate in CI.

## IntelliSense errors in Qt headers in Visual Studio

- **Seen:** 2026-10-31 (Armin, `win-dev`, Visual Studio 2022 17.14 with MSVC 14.44, Qt 6.12.0 MSVC)
  after a full rebuild following the merge of S022: the Error List shows two IntelliSense entries
  for `tst_s005_theme.exe`, E2422 "defaulted default constructor cannot be constexpr because the
  corresponding implicitly declared default constructor would not be constexpr" in
  `QtCore/qrunnable.h` line 26, and E0028 "expression must have a constant value" in
  `QtCore/qobjectdefs.h` line 604. The compiler (`cl`) builds the same code without error or
  warning; the test target reaches `qrunnable.h` through `document_session.hpp` (since S017).
- **Gone again:** after Armin deleted the CMake cache and built again the same day, the entries
  did not come back; probably IntelliSense worked on a state from before the merge. Open whether
  they return.
- **Not a fix:** editing the Qt headers (Copilot proposed removing `constexpr` from `QRunnable()`
  and `QAtomicInt(int)`). The headers are correct for `cl`, a changed installation is not
  reproducible on other machines or in CI, and it would change what the real compiler sees.
- **Cause:** open. IntelliSense uses its own front end (EDG), which may assume another language
  standard or compiler mode than the build, for example `/Zc:__cplusplus`, or may not yet support
  what Qt 6.12 relies on there.
- **Open:** find the IntelliSense setting (CMake presets, `CMakeSettings`, `intelliSenseMode`) that
  makes the entries go away, or a Qt or Visual Studio bug report; until then the Error List filter
  "Build Only" hides them. Armin's goal: no entries in the Error List.

## Packages and installers for every version

- **Seen:** 2026-10-31 (Armin, after building main for daily use): every update means building
  locally, copying the exe and running `windeployqt` by hand.
- **Refined so far:** the version itself is S030 (a defined version step for every merge into
  main, ADR 0010).
- **Now:** `CMakeLists.txt` configures CPack for DEB and TGZ (pull request #15), but no CI job runs
  it; it installs only the binary (no `.desktop` file, icon or copyright file). S012 (distributable
  builds; Open in the backlog, Proposed in its file) asks for one artefact per platform from a
  release workflow for a tagged release: a Windows installer or zip, a macOS `.dmg` and a Linux
  AppImage, with the licences.
- **Wanted (Armin):** for every new version, packages and installers built automatically; on
  2026-11-08 first of all a Debian package for trixie, built by CI on main against Debian's Qt
  (6.8.2), once versions exist. On 2026-11-12 Armin added a Windows installer for every version.
- **Refined so far (2):** S034 keeps the AUR package `hitokoto` (Daniel's source recipe, pull
  requests 38 and 40) up to date with every version. The Debian package and the Windows installer
  are decided after S034 (Armin, 2026-11-12).
- **Refined so far (3):** S036 builds a Debian package for trixie for every version from 0.5.1 on
  and attaches it to a GitHub release per version, with notes generated from Git (Armin,
  2026-11-12). Open here: a build and test against Debian's Qt in the CI of every pull request, so
  that a break on trixie shows before the merge, not only in "Packaging" after the tag (S036 review
  O3, Armin, 2026-11-12).
- **Refined so far (4):** S037 builds a Windows installer (MSI) for every version and attaches it to
  the same release as the Debian package (Armin, 2026-11-13). Open here: signing, a version
  resource in `hitokoto.exe` (Explorer's file properties show no version), and the MSI build in the
  CI of every pull request.
- **Refined so far (5):** S049 builds a macOS disk image (Apple silicon, signed ad hoc, not
  notarised) for every version and attaches it to the same release (Daniel, 2026-11-25). Open
  here: a Developer ID and notarisation, Intel Macs, and opening `.md` files from Finder: macOS
  hands a file opened with "Open With" or a double click to the running program as an Apple event
  (`QFileOpenEvent`), not on the command line, and hitokoto handles no such event yet; only then
  may the bundle declare `.md` as a document type (`CFBundleDocumentTypes`).
- **Open:** the formats per platform and whether this refines S012 or becomes a story of its own
  (S012 still says the `.deb` follows separate Debian packaging conventions; for Armin, a `.deb`
  built by CI belongs to this project); signing (Windows certificate, macOS notarisation); where the
  artefacts go (GitHub releases, now that the repository is public). Tags pushed by the S030 tag
  job start no other workflow, so package builds run in the same workflow after it. A release job
  changes `ci.yml` or adds a workflow, so it needs Armin's approval. GitHub Releases with generated
  notes come with the packages, not with S030 (Armin, 2026-11-09), so that a release carries
  something to download.
- **Version of the packages (code review of S030, O6, 2026-11-09):** `CPACK_PACKAGE_VERSION` is the
  full version from S030 (`0.4.0+3.gabc1234`); DEB and TGZ take it. Windows installers (WiX, Inno
  Setup) and version resources need a numeric version: they take `HITOKOTO_VERSION_CORE`, not
  `CPACK_PACKAGE_VERSION`.

## A table copied as HTML

- **Seen:** 2026-11-27 (Armin, v0.12.0 on Windows): a Markdown table copied in hitokoto does not
  arrive in Word or Excel as a table.
- **Now:** hitokoto's own copy holds `text/plain` and `text/markdown` (S041, decision 1). Before
  S041 it also held Qt's HTML, which was the source lines as paragraphs, so a table never arrived as
  a table either. For spreadsheets there is `Copy as Tab-Separated Text` (S041, decision 4).
- **Idea:** when cells or whole tables are copied, add `text/html` with a real table (cells rendered:
  bold, links), which Word, Outlook, Excel and Obsidian read as a table. S041 names an HTML flavour
  under "Not in this story".
- **Open:** whether the brief's "No HTML" (section 2, web technology in the application) also rules
  out a format on the clipboard; hitokoto reads HTML from the clipboard since S031 (ADR 0011). A
  decision of Daniel and Armin, recorded as an ADR.

## Update check in the app

- **Seen:** 2026-11-13 (Armin, while refining S037): it would be good if hitokoto asked the GitHub
  repository whether a newer release exists and offered the update.
- **Now:** S036 and S037 publish every version as a GitHub release with the Debian package and the
  MSI; `https://api.github.com/repos/Daniel-Fuerst/hitokoto/releases/latest` names the newest
  without a token. hitokoto itself makes no network request at all.
- **Open:** whether and when hitokoto may go online (the brief says nothing about network access;
  a first request needs the user's consent or at least a setting); what is offered per platform
  (Windows: download the MSI and start it, which a per-machine installation needs administrator
  rights for; Debian: the package manager's job, so perhaps only a notice); where the address comes
  from, so that a move away from GitHub needs no new program; checking the download against
  `SHA256SUMS`; theme tokens for a notice (brief, section 8).

## Showing the version to the user

- **Seen:** 2026-11-09 (Armin, while refining S030): S030 gives every build a version, but the user
  sees it hardly anywhere.
- **Now:** the version goes to `QApplication::applicationVersion()` (S030). `hitokoto --version`
  shows it (the `QCommandLineParser` option exists since S000; on Windows a message box, because the
  program is a GUI application; found while implementing S030); S039 also shows `v<version>` as a
  subtle version hint at the bottom of `SettingsMenu`. There is still no About dialog and no
  version in the title bar.
- **Open:** where else it is shown: a dialog Help › About (with the licence and the Qt version), the
  title bar, or both; theme tokens for a dialog (brief, section 8); whether builds between tags show
  the full version (`0.4.0+3.gabc1234`) or the numeric core.

## Benchmark baselines per runner class (deferred)

- **Seen:** 2026-11-09 (Armin, code review of S029). The first version of S029 compared the Linux
  benchmark job with a baseline per runner class, recorded by CI on a branch `bench-data`, and was
  implemented and verified in CI; it was replaced before the merge by measuring main on the same
  runner in every pull request run (ADR 0009, revision of 2026-11-09).
- **Now:** every pull request run builds the base and measures four rounds; the runner class is
  only reported. The full design of the class variant, with the dispositions of the code review
  that apply to it, is in ADR 0009, "Deferred".
- **Open:** whether it is needed. Candidates: the bench job's duration becomes a burden, or drift
  over many merges within the tolerance becomes a concern (the anchor of the class variant, or a
  comparison with the last release tag on the same runner). Window, minimum and tolerance would be
  tuned on recorded data.

## Tables with more than 255 columns

- **Seen:** 2026-11-09 (S031, while implementing). S018 recognises at most 255 columns
  (`kMaxColumns` in `src/core/src/elements/table.cpp`; the column count lives in 8 bits of the
  block state). A wider table, typed or pasted (S031 writes its Markdown without a size limit),
  is shown as text.
- **GFM:** no column limit; cmark-gfm (cmarkgfm 2025.10.22) and markdown-it-py 4.2.0 (tables on)
  both render a 300-column table as a table.
- **hitokoto:** up to 255 columns a table, above that every line is text.
- **Open:** whether wider tables matter in practice; if so, more bits for the column count in the
  block state (ADR 0006) and the cost of showing such a table (S018 budgets).

## CI: fail fast on cheap checks

- **Seen:** 2026-11-10 (Armin, verification of S032 in pull request 36): a commit that breaks
  `scripts/version/NextVersion.cmake` turns the jobs "Build and test" red only at their last step.
  The `ctest` cases `S030_*` that run the script with `cmake -P` need no build, but they run in
  `ctest --preset ci` after "Install Qt", "Configure" and the full "Build", on all four platforms
  (`fail-fast: false`). The same holds for a formatting error: the job "Format" is red after a
  minute, while the expensive jobs build to the end.
- **Now:** accepted; a broken version script is rare (this one was made on purpose for the
  verification).
- **Possible:** a quick job without Qt for the cheap checks (`S030_*` cases without the build,
  `clang-format`), which "Build and test", "Lint (clang-tidy)", "Fuzz core" and "Core with
  ASan/UBSan" wait for (`needs:`): red after about a minute, at the cost of about a minute more for
  every green run. Or the `S030_*` cases without the build right after "Configure" in "Build and
  test" (needs a label for the cases that need the build). Either changes `ci.yml` and is follow-up
  work of its own.

## A theme pick that could not be saved lasts only until the next reload

- **Seen:** 2026-11-16 (rework of S039). When a theme file is picked in the settings flyout and
  saving it to `config.toml` is refused (the file is not writable, or it sets the theme in a form
  hitokoto cannot change), the theme is used and "Theme not saved" says why. The next
  `ThemeManager::reload()` (a change of the system colour scheme, or View › Reload Theme) reads the
  saved theme first and goes back to it. A built-in theme picked the same way stays
  (`builtinOverride_`). Before S039 the same happened when `config.toml` was not writable.
- **hitokoto:** a pick that was not saved holds until the next reload of the theme.
- **Open:** whether such a pick should hold for the rest of the session, as a built-in theme does,
  or whether the message should say that it lasts only until the next reload.

## Picking a theme adds a space after `=`

- **Seen:** 2026-11-16 (rework of S039). `theme="light"` in `config.toml` reads
  `theme= "ember.toml"` after Ember is picked; the rest of the file stays byte for byte.
- **hitokoto:** when the value follows `=` directly, `updateThemeInSettingsSource` puts one space
  before the new value.
- **Open:** whether the spacing of the line should stay as written; it only shows to someone who
  compares the file before and after.

## Very long lines

- **Seen:** 2026-11-16 (measured on the development VM, release build, Qt 6.12.0, while the bounds
  of S007 were derived). A key typed in a line without any Markdown syntax takes 4 ms when the
  line has 10,000 characters, 6 ms with 20,000, 13 ms with 50,000 and 43 ms (up to 53 ms) with
  200,000: `BlockLayout` lays out the whole block again on every key, and Qt's layout of one block
  costs about 0.2 µs per character. Opening such a file is quick (a line of 200,000 characters:
  95 ms until styled).
  A line without blanks is worse, because Qt lays out one long word in a time that grows with the
  square of its length: 8 ms per key with 10,000 characters `x`, 21 ms with 20,000, 45 ms with
  32,000 and 100 ms with 50,000 (the same on main 0b69199). A base64 image or a long URL in one
  line is such text.
- **hitokoto:** the bounds of S007 (`core::kInlineBounds`) keep the inline formatting from adding
  to this; they do not make the layout of the text itself cheaper. From about 70,000 characters in
  one line a key takes longer than a frame, from about 230,000 longer than the 50 ms that no key
  event may take; in text without blanks from about 17,000 and 34,000 characters. The benchmark
  gate opens a line of 200,000 characters `a*`, which is one word to Qt, and reports the time
  (`s007_200k_word_open_styled_ms`, about 3 s).
- **Open:** whether lines of this length matter in practice (minified data, a base64 image in one
  line); if so, how to lay out only the part of a block on screen, or how to show such a line
  shortened. Tables are not measured: a table row of that length goes through the table view.

## Links and emphasis that differ from CommonMark

- **Seen:** 2026-11-16 (while expectations for S013 and S022 were checked against the reference
  parsers; the same on main 0b69199). Five lines give another result than CommonMark:
  `[a](b (c(d))` is a link to `b` with the title `c(d`; `[a](b\ c)` is a link to `b\ c`;
  `***a* b**` shows `**a` italic and the closing `**` as text; `*a **b* c**` shows `a **b` italic
  and the closing `**` as text; `****a****` is text.
- **CommonMark:** a title in parentheses holds `(` or `)` only behind a backslash, so
  `[a](b (c(d))` is no link. A destination without angle brackets holds no blank, and a backslash
  escapes only ASCII punctuation, so `[a](b\ c)` is no link. `***a* b**` gives
  `<strong><em>a</em> b</strong>`, `*a **b* c**` gives `<em>a <em><em>b</em> c</em></em>`,
  `****a****` gives `<strong><strong>a</strong></strong>`. Checked with commonmark.js 0.31.2 and
  markdown-it-py 4.2.0 (mode `commonmark`); cmark-gfm (cmarkgfm 2025.10.22) agrees except for
  `****a****`, which it gives as `<strong>a</strong>`.
- **hitokoto:** a title in parentheses ends at the first `)` that is not escaped, also when a `(`
  stands before it, and a backslash before a blank keeps the blank in the destination
  (`link.cpp`). A run of one, two or three `*` or `_` opens italic, bold, or italic around bold;
  these openings are not split or regrouped to fit a closing run, and a run of four or more is
  text (`emphasis.cpp`). S013 "Scope" says that emphasis is a subset of CommonMark's delimiter
  rules; S022 does not name the two link cases.
- **Open:** whether the two link cases should follow CommonMark (a line that is a link today
  would become text); whether emphasis should resolve delimiter runs as CommonMark does (split
  runs, runs of four and more), and what that means for the markers the active line reveals.

## Cutting the blank line below a table

- **Seen:** 2026-11-15, in the rework of S028, and checked again on main `c8a167f` on 2026-11-21
  while writing S040: lines of a table are selected (in the source view, `Ctrl+Shift+M`) together
  with the blank line below the table and cut or deleted. The paragraph after the table then shows
  as a row of the table; a fresh window with the same text shows it as a paragraph, because opening
  adds a blank line before it and marks the document modified (S018, "files from other editors").
- **GFM:** a line without a pipe directly below a table's rows is another row of the table; only a
  blank line or the start of another block ends it (`| a | b |` / `|---|---|` / `middle` gives a
  table whose body row holds `middle` and an empty cell; checked with cmark-gfm 0.29.0.gfm).
- **hitokoto:** typing below a table adds a blank line first (S018, "writing below a table"), and
  opening a file adds one (S018, "files from other editors"); cutting or deleting the blank line
  does neither, so the line below joins the table. The table view shows that row with the right
  height.
- **Open:** whether cutting or deleting the blank line below a table should keep the next line a
  paragraph (a blank line added in the same undo step, as typing does) or join it to the table as
  GFM reads the text; what undo and the source view show then.

## Math accents (`\hat`, `\vec`, …)

- **Seen:** 2026-11-24, while finishing S045–S047: `$\hat{x}$`, `$\vec{v}$`, `$\bar{z}$`,
  `$\tilde{a}$`, `$\dot{x}$` and `$\widehat{AB}$` show their source in `math.error` with the
  tooltip "unknown command \hat" (and so on); S045 lists accents under "Not yet".
- **LaTeX, KaTeX, Pandoc:** LaTeX sets the accent over its base, centred on the base's skew (for
  italic letters to the right), with wide accents (`\widehat`, `\widetilde`) and `\overline`
  stretching to the base's width; with OpenType math fonts (unicode-math) the font's
  `MathTopAccentAttachment`, `AccentBaseHeight` and flattened accent forms (`flac`) place them.
  KaTeX supports the same accents. Pandoc passes the TeX on to MathJax or KaTeX for HTML and
  converts it to MathML (texmath) or keeps it for LaTeX output.
- **hitokoto:** no accent in the parser or the layout engine (`math_parse.cpp`, `math_layout.cpp`).
- **Open:** which accents (at least the ten of LaTeX's `\hat` family, `\overline`/`\underline`,
  the wide ones); attachment from the MATH table (`MathTopAccentAttachment`, `AccentBaseHeight`,
  `flac`) or a simpler centring; stretching of wide accents from variants and assemblies, as
  delimiters do.

## Math macros (`\newcommand`)

- **Seen:** 2026-11-24, while finishing S045–S047: `$\newcommand{\R}{\mathbb{R}}$` and a later
  `$\R$` both show their source in `math.error` ("unknown command").
- **LaTeX, KaTeX, Pandoc:** LaTeX defines macros with `\newcommand`, `\renewcommand` and `\def`,
  valid to the end of the group (for a formula, the formula). KaTeX keeps `\newcommand` local to one
  render call unless the caller shares a `macros` object, and `\gdef` (or `\global\def`) then
  carries over to later formulas. Pandoc (extension `latex_macros`, on by default for Markdown)
  reads `\newcommand` definitions anywhere in the document and expands them in every later formula.
- **hitokoto:** no macros; every formula is parsed alone and cached by its source (S046 decision 4).
- **Open:** whether definitions hold for one formula, for the rest of the document (as Pandoc), or
  come from a front-matter property; how the cache keys a formula whose meaning depends on
  definitions above it; what an edit of a definition re-lays out; limits against runaway
  expansion (recursion depth, output size) for the fuzzer.

## Script-style glyph variants (`ssty`) and cut-ins (MathKern)

- **Seen:** 2026-11-24, while finishing S045–S047 (S045 "Not yet"): in `$x^{y'}$` and `$f_{a}^{b}$`
  the scripts use the base glyphs scaled down, and a superscript after an italic `f` or `P` keeps
  the plain italic correction instead of following the glyph's outline.
- **LaTeX, KaTeX, Pandoc:** LuaLaTeX and XeLaTeX with unicode-math apply the font's `ssty`
  feature (script-style variants: heavier, wider glyphs and the right primes at script and
  scriptscript size) and its `MathKernInfo` cut-ins for scripts at the corners of a base. Classic
  LaTeX uses separate fonts at script sizes (cmmi7, cmmi5) and no cut-ins. KaTeX uses its own fonts
  scaled to the script sizes, with no `ssty` and no cut-ins. Pandoc leaves this to the renderer.
- **hitokoto:** scripts take the same glyph IDs at `ScriptPercentScaleDown` and
  `ScriptScriptPercentScaleDown`; scripts attach by the italic correction and the MATH constants
  (`math_layout.cpp`); STIX Two Math has both `ssty` and `MathKernInfo`.
- **Open:** whether `ssty` (a GSUB lookup, which the core does not read yet) and cut-ins are worth
  their cost; how much of GSUB the core should read (only `ssty` single substitutions?); pictures
  to compare against LuaLaTeX output.

## Left-aligned display formulas (`math.display-align`)

- **Seen:** 2026-11-24: S047 centres every display formula and leaves a `math.display-align` for
  a later story (S047, "Theme tokens").
- **LaTeX, KaTeX, Pandoc:** LaTeX centres display math by default; the class option `fleqn` sets
  it flush left, indented by `\mathindent`. KaTeX has the option `fleqn` (left, no indent). Pandoc
  keeps the TeX and lets the output decide (`fleqn` for LaTeX, `displayAlign` for MathJax, a CSS
  rule for KaTeX).
- **hitokoto:** `paintDisplayFormula` centres the formula in the panel; the panel spans the text
  column.
- **Open:** values (`center`, `left`, perhaps `right`) and an indent token for `left`; whether the
  panel then shrinks to the formula or keeps the column's width; what a formula wider than the
  column does in each alignment (today it is clipped by the viewport like an unwrapped line).

## `\(…\)` and `\[…\]` math delimiters

- **Seen:** 2026-11-24: S044 recognises `$…$` and `$$…$$` only and names `\(…\)` and `\[…\]`
  under "Out of scope"; text pasted from LaTeX or from chat assistants often uses them.
- **LaTeX, KaTeX, Pandoc:** in LaTeX `\(…\)` is inline and `\[…\]` display math (the dollars are
  TeX's older form). KaTeX's auto-render recognises `$$`, `\(` and `\[` by default (single `$`
  only when configured). Pandoc reads `\(…\)` and `\[…\]` only with the extension
  `tex_math_single_backslash` and `\\(…\\)` with `tex_math_double_backslash`, both off by
  default for its `markdown`, which uses dollars (`tex_math_dollars`). In CommonMark `\(` is an
  escaped `(` and shows as `(`, so `\(x\)` reads `(x)` in every other CommonMark renderer.
- **hitokoto:** `\(` and `\[` are backslash escapes (S020); the text shows `(x)` with the
  backslashes concealed.
- **Open:** whether to recognise them at all, given the clash with CommonMark escapes (a file
  that renders `(x)` elsewhere would show a formula here); if so, behind a setting or always; how
  `\[…\]` over several lines fits S047's block detection.

## Inline math across a line break

- **Seen:** 2026-11-29, while refining S054, which pairs emphasis, code spans and links across the
  lines of a paragraph and leaves inline math out (S054, decision 1).
- **LaTeX, KaTeX, Pandoc:** in LaTeX a line break inside `$…$` is a space. Pandoc
  (`tex_math_dollars`) reads `$a` / `b$` as one formula, as long as the opening `$` is followed and
  the closing `$` preceded by a non-blank; a blank line ends the paragraph and the formula.
  KaTeX's auto-render finds delimiters across line breaks in the text it is given.
- **hitokoto:** `$…$` is recognised within one line (S044); `$a` / `b$` shows both `$` as text.
- **Open:** whether inline formulas pair across the lines of a paragraph like the elements of S054;
  how a formula over two lines is typeset and laid out in a flowing paragraph (one box that may not
  wrap) and while the paragraph is revealed (S046 shows the source on the caret's line); the cache
  key (S046 decision 4) of a formula whose source spans lines.

## Formulas in table cells

- **Seen:** 2026-11-24, while finishing S046: a table cell holding `$x^2$` shows the formula's
  source in the table view (the cell delegate draws it as text, not typeset), while the same
  formula in a paragraph is typeset.
- **LaTeX, KaTeX, Pandoc:** Pandoc typesets inline math in pipe-table cells like anywhere else;
  a `|` inside such a formula must be written `\|` (GFM splits the row first). KaTeX-based
  Markdown renderers (markdown-it with a math plugin, GitHub) typeset formulas in cells as well.
- **hitokoto:** `TableDelegate::paint` lays out the cell through a `QTextDocument`; it knows no
  typeset formulas and paints nothing of `core::layoutMath`.
- **Open:** typesetting in the delegate (size hint from the formula's width and height, painted
  as in `paintFormulas`); what the cell editor shows (the source, as on the caret's line); how
  `\|` inside a formula in a cell is read (S018 splits cells at unescaped pipes).

## UI benchmark for a document with many formulas

- **Seen:** 2026-11-24, while finishing S046/S047: the benchmarks measure one layout in the core
  (`S045_LayoutMaxwellEquations`) and the cache hit while typing elsewhere is a UI test, but no
  UI benchmark opens, scrolls or types in a document with many formulas.
- **LaTeX, KaTeX, Pandoc:** not applicable; KaTeX documents its speed per formula, MathJax 3 lays
  out lazily for long pages.
- **hitokoto:** S007 budgets (open, first paint, keystroke, scrolling) are measured on documents
  without math (`bench/hitokoto_bench.cpp`); a cold cache lays out every formula on screen and
  within 200 lines for display blocks (`MathBlockEmbedder`).
- **Open:** a generated document (for example 5,000 inline formulas and 500 `$$` blocks, the
  sample's mix) with budgets for opening, first paint, a keystroke on a line with and without a
  formula, and scrolling page by page with a cold cache; a baseline per runner class as the other
  UI benchmarks have.

## Numbers of an ordered list in one column

- **Seen:** 2026-12-12 (Armin, screenshot of a recipe with ten steps): the numbers are aligned at
  their left edge, so the text of item 10 starts one digit further right than the text of items
  1 to 9.
- **Wanted (Armin):** the numbers right-aligned in the view only, so that the delimiters and the
  text of all items stand in one column; the file keeps the numbers as written, no padding is
  saved (Armin, 2026-12-12):

  ```text
   9. Text line 9
  10. Text line 10
  ```

- **CommonMark:** says nothing about how the numbers are laid out; `9.` and `10.` are items of one
  list. Browsers draw `<ol>` numbers outside the content, ending where the item text begins, so
  the dots line up.
- **hitokoto:** S053 (In progress) shows the number as written, in the `ordered-list` tokens, and
  starts the item text right after it; the hanging indent follows the item's own text.
- **Open:** the width of the number column (widest number of the list as S053 decision 4 defines
  it, per nesting level); what the revealed line shows; whether this belongs to S053 before it is
  Done or becomes a story of its own.

## Wrapped lines start left of the first line

- **Seen:** 2026-12-12 (Armin, screenshot): a heading that wraps (`Rote-` / `Vinaigrette`) shows
  its second line about 3 px left of the first. In an ordered list, the continuation lines of an
  item whose text starts with bold (`9. **Legieren:** …`) start about 1 px left of the bold text.
- **CommonMark:** not concerned (layout of the rendered text).
- **hitokoto:** concealed markers keep about 1 px per hidden character (ADR 0001, ADR 0003), so
  the first line of `## Rote-Vinaigrette` starts after about 3 px of hidden `## `; a heading has no
  wrap indent, so the following lines start at the margin. The hanging indent of a list item is
  the x of the item's content column, which lies before the hidden `**`. Cause presumed, not
  checked in the code.
- **Open:** whether wrapped lines should start where the visible text of the first line starts
  (wrap indent at the first visible character), or the residue of concealed markers at the start
  of a line should be removed.

## Printing and PDF export

- **Wanted:** 2026-12-12 (Armin): print the open document, or at least export it as PDF.
- **Brief:** "export" is among the later features (section 1).
- **Qt:** printing and print dialogs (`QPrinter`, `QPrintDialog`, `QPrintPreviewDialog`) are in
  the module Qt Print Support, which is not yet a dependency (brief, section 3: a new Qt module
  needs a reason); `QPdfWriter` is in Qt GUI and writes a PDF without it.
- **Open:** print, PDF or both; what the page shows (the rendered view without markers, tables,
  formulas, front matter as properties or not); page size, margins, page breaks and headers or
  footers; theme tokens for print (a light theme on paper whatever the editor uses); whether it
  paints the editor's layout or lays the document out anew for pages.
