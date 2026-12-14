# Theming

hitokoto's look comes entirely from a theme: colours, fonts, heading sizes, radii and spacing.
A theme is a plain text file you can edit, share and keep in version control. No recompiling.

## Where the theme file lives

hitokoto reads `hitokoto/theme.toml` from your configuration folder:

| System | Path |
|---|---|
| Linux | `~/.config/hitokoto/theme.toml` |
| Windows | `%LOCALAPPDATA%\hitokoto\theme.toml` |
| macOS | `~/Library/Preferences/hitokoto/theme.toml` |

Start with `--theme path/to/file.toml` to use another file. **View › Reload Theme**
(Ctrl+Shift+R) applies changes without restarting. Without a theme file, hitokoto uses the
built-in light or dark theme, following the system colour scheme.

## Themes that ship with hitokoto

The themes of the repository's `themes/` folder (Catppuccin, Gruvbox, Kurenai and others) are
built into the program. At every start, hitokoto writes each one that is missing into
`hitokoto/themes/` in the configuration folder (`~/.config/hitokoto/themes/` on Linux), where
**Settings › Appearance** lists them (S057). A file already there is never overwritten, so you can
edit one in place; delete it to get the shipped version back at the next start.

## Format

The format is a small subset of TOML:

- `key = value`, one per line; `# comment` anywhere outside a string.
- `[section]` starts a section; `name` and `base` come before the first section.
- Strings in double quotes (`\"` and `\\` escape a quote and a backslash).
- Numbers like `12`, `1.5`, `-3` (always with a dot, regardless of language settings).
- Colours as strings: `"#rgb"`, `"#rrggbb"` or `"#rrggbbaa"` (alpha last).

A theme only needs the values it changes. Everything else comes from the built-in theme named
by `base` (`"light"` or `"dark"`; default: the system colour scheme).

```toml
# ~/.config/hitokoto/theme.toml - warm dark variant
name = "Ember"
base = "dark"

[colors]
accent = "#ff8a3d"
primary = "#ff8a3d"
bullet = "#ff8a3d"
selection = "#5a3a22"

[fonts]
editor-family = "Iosevka"
editor-size = 13

[code-block]
font-family = "Iosevka Term"
radius = 8

[headings]
h1-scale = 2.2

[layout]
editor-max-width = 900
radius = 4
```

## Errors

hitokoto checks every value. If the file has any error, the whole file is ignored, the built-in
theme is used, and a message lists each problem with line and column, for example
`line 4, column 10: colors.accent: invalid colour "orange" (use #rgb, #rrggbb or #rrggbbaa)`.
A broken theme never prevents startup.

## Tokens

All tokens with their type and meaning. Sizes in `pt` follow the system's font scaling; `px`
values are device-independent pixels. Hairlines (1 px separators) are fixed.

| Token | Type | Meaning |
|---|---|---|
| `name` | string | Display name of the theme |
| `base` | "light" or "dark" | Built-in theme that supplies every token not set in this file; default: the system colour scheme |
| `colors.primary` | color | Main brand colour (focus rings, default buttons) |
| `colors.secondary` | color | Second brand colour for less prominent highlights |
| `colors.accent` | color | Accent colour (links, checked states, scroll handles on hover) |
| `colors.background` | color | Editor and window background |
| `colors.surface` | color | Menus, dialogs and other raised surfaces |
| `colors.border` | color | Separators and outlines |
| `colors.text` | color | Main text |
| `colors.text-muted` | color | Secondary text (disabled items, hints) |
| `colors.selection` | color | Selection background |
| `colors.selection-text` | color | Selected text |
| `colors.marker` | color | Markdown syntax markers when revealed (e.g. '#') |
| `colors.bullet` | color | Bullet dots of list items |
| `fonts.ui-family` | string | Font family for menus and dialogs; "" = system default |
| `fonts.ui-size` | number (pt) | Font size for menus and dialogs; 0 = system default, else 6 to 72 |
| `fonts.editor-family` | string | Font family of the editor text; "" = system default |
| `fonts.editor-size` | number (pt) | Font size of the editor text, 6 to 72 |
| `headings.h1-scale` | number | Size of level-1 headings relative to the editor font, 0.5 to 4 |
| `headings.h2-scale` | number | Same for level 2 |
| `headings.h3-scale` | number | Same for level 3 |
| `headings.h4-scale` | number | Same for level 4 |
| `headings.h5-scale` | number | Same for level 5 |
| `headings.h6-scale` | number | Same for level 6 |
| `headings.weight` | number | Font weight of headings, 100 to 900 |
| `layout.radius` | number (px) | Corner radius of buttons, menus, scroll handles, 0 to 32 |
| `layout.spacing` | number (px) | Base spacing; paddings in menus and buttons derive from it, 0 to 64 |
| `layout.editor-padding` | number (px) | Space around the editor text, 0 to 256 |
| `layout.editor-max-width` | number (px) | Maximum width of the text column (centred); 0 = full width, else 200 to 10000 |
| `buttons.style` | "flat" or "outlined" or "filled" | Look of push buttons in dialogs |

## Element tokens

Each Markdown element has its own section (ADR 0004). An element token that is not set takes
its fallback, which is resolved when the value is used: a theme that only changes
`colors.surface` also changes the code block background, unless it sets
`code-block.background`. The built-in themes leave these tokens unset, so everything below
follows the general tokens above.

| Token | Type | Meaning | Fallback |
|---|---|---|---|
| `code-block.background` | color | Background of the code block panel | `colors.surface` |
| `code-block.text` | color | Code text | `colors.text` |
| `code-block.border` | color | Border of the code block panel | `colors.border` |
| `code-block.border-width` | number (px) | Border width of the panel, 0 to 8 | 0 |
| `code-block.radius` | number (px) | Corner radius of the panel, 0 to 32 | `layout.radius` |
| `code-block.padding` | number (px) | Space between the panel edge and the code on the left and right, 0 to 64; above and below, the fence lines give the space | `layout.spacing` |
| `code-block.margin` | number (px) | Space above and below the panel, 0 to 64 | 3 |
| `code-block.font-family` | string | Font family of the code; "" = system fixed-width font | "" |
| `code-block.font-scale` | number | Font size relative to the editor font, 0.5 to 2 | 1 |
| `code-block.marker` | color | Fence lines (fence characters and info string) when revealed | `colors.marker` |
| `code-block.badge-text` | color | Language badge on the opening fence while it is concealed | `code-block.marker` |
| `code-block.badge-font-family` | string | Font family of the language badge; "" = editor font | "" |
| `code-block.badge-font-scale` | number | Size of the language badge relative to the editor font, 0.5 to 2 | 1 |
| `inline-code.background` | color | Background of inline code | `code-block.background` |
| `inline-code.text` | color | Inline code text | `code-block.text` |
| `inline-code.border` | color | Border of the inline code background | `code-block.border` |
| `inline-code.border-width` | number (px) | Border width, 0 to 8 | 0 |
| `inline-code.radius` | number (px) | Corner radius of the background, 0 to 32 | `code-block.radius` |
| `inline-code.padding` | number (px) | Horizontal space inside the background on each side, 0 to 16; moves the following text | 2 |
| `inline-code.font-family` | string | Font family; "" = system fixed-width font | `code-block.font-family` |
| `inline-code.font-scale` | number | Font size relative to the surrounding text, 0.5 to 2 | 1 |
| `inline-code.marker` | color | Backticks when revealed | `colors.marker` |
| `emphasis.bold-weight` | number | Font weight of bold text, 100 to 900 | 700 |
| `emphasis.bold-text` | color | Colour of bold text (takes precedence over italic and strikethrough) | text colour of the surrounding element |
| `emphasis.italic-text` | color | Colour of italic text (takes precedence over strikethrough) | text colour of the surrounding element |
| `emphasis.strikethrough-text` | color | Colour of struck-through text | text colour of the surrounding element |
| `emphasis.marker` | color | Delimiters (* _ ~~) when revealed | `colors.marker` |
| `table.background` | color | Background of table body rows | `colors.background` |
| `table.header-background` | color | Background of the table header row | `colors.surface` |
| `table.stripe-background` | color | Background of alternating (even-numbered) body rows | `table.background` |
| `table.text` | color | Text colour of table body cells | `colors.text` |
| `table.header-text` | color | Text colour of table header cells | `table.text` |
| `table.header-weight` | number | Font weight of table header cells, 100 to 900 | `headings.weight` |
| `table.border` | color | Outer border, cell grid lines and add-row/column controls | `colors.border` |
| `table.border-width` | number (px) | Width of table and cell borders, 0 to 8 | 1 |
| `table.radius` | number (px) | Corner radius of the outer table border, 0 to 32 | `layout.radius` |
| `table.padding` | number (px) | Horizontal and vertical space inside cells, 0 to 64 | `layout.spacing` |
| `table.font-family` | string | Font family of table cells; "" = editor font | "" |
| `table.font-scale` | number | Font size of table cells relative to the editor font, 0.5 to 2 | 1 |
| `table.selection-background` | color | Background of cells selected as cells, and of every cell of a table a selection in the editor covers | `colors.selection` |
| `table.selection-text` | color | Text of selected cells | `colors.selection-text` |
| `table.current-background` | color | Background of the cell with the caret while no cell is selected | colors.selection at an alpha of 60 of 255 |
| `table.select-pointer-fill` | color | Fill of the pointers over the areas that select rows and columns | #000000 |
| `table.select-pointer-outline` | color | Outline of those pointers, 1 px at 1x | #ffffff |
| `escape.marker` | color | Backslash when revealed | `colors.marker` |
| `link.text` | color | Colour of link text | `colors.accent` |
| `link.marker` | color | Delimiters and destination when revealed | `colors.marker` |
| `math.text` | color | Colour of formulas, typeset (S046) or as source (S044) | `colors.text` |
| `math.marker` | color | Math delimiters ($ and $$) when revealed | `colors.marker` |
| `math.error` | color | Source of a formula that cannot be typeset (S046) | `colors.accent` |
| `math.font-family` | string | Font family of formula source; "" = editor font | "" |
| `math.font-scale` | number | Size of formulas (typeset or source) relative to the text around them, 0.5 to 2 | 1 |
| `math.display-background` | color | Background of a display formula's panel (S047) | `colors.background` |
| `math.display-border` | color | Border of a display formula's panel | `colors.border` |
| `math.display-border-width` | number (px) | Border width of the panel, 0 to 8 | 0 |
| `math.display-radius` | number (px) | Corner radius of the panel, 0 to 32 | `layout.radius` |
| `math.display-padding` | number (px) | Space between the panel's edge and the formula, 0 to 64 | `layout.spacing` |
| `math.display-margin` | number (px) | Space above and below the panel, 0 to 64 | 3 |
| `thematic-break.border` | color | Colour of the horizontal line | `colors.border` |
| `thematic-break.border-width` | number (px) | Thickness of the line, 0 to 8; drawn as max(1, round(width x device pixel ratio)) device pixels | 1 |
| `thematic-break.margin` | number (px) | Space above and below the line, 0 to 64; part of the line's geometry, the same when revealed | 0 |
| `thematic-break.marker` | color | Characters of the break when revealed | `colors.marker` |
| `paragraph.spacing` | number (px) | Height of the blank line after a block while the caret is not on it (S056), 0 to 64; any further blank lines show as empty lines | half the line height of the editor font |
| `ordered-list.text` | color | Number and delimiter of an ordered list item | `colors.bullet` |
| `ordered-list.marker` | color | Number and delimiter when revealed | `colors.marker` |
| `ordered-list.weight` | number | Font weight of the number, 100 to 900 | 400 |
| `ordered-list.font-family` | string | Font family of the number; "" = editor font | `fonts.editor-family` |
| `properties.background` | color | Background of the block | `colors.background` |
| `properties.text` | color | Values | `colors.text` |
| `properties.key-text` | color | Keys | `colors.text-muted` |
| `properties.title-text` | color | The title "Properties" | `colors.text-muted` |
| `properties.icon` | color | Type icons | `colors.text-muted` |
| `properties.unsupported-text` | color | JSON of unsupported values | `colors.accent` |
| `properties.badge-text` | color | Badge of invalid or unsupported YAML on the first line | `properties.unsupported-text` |
| `properties.badge-font-family` | string | Font family of the badge; "" = editor font | "" |
| `properties.badge-font-scale` | number | Size of the badge relative to the editor font, 0.5 to 2 | 1 |
| `properties.checkbox` | color | Tick and border of a checkbox | `colors.accent` |
| `properties.checkbox-background` | color | Fill of a checkbox | `properties.background` |
| `properties.chip-background` | color | Background of a list item or tag | `colors.surface` |
| `properties.chip-text` | color | Text of a list item or tag | `properties.text` |
| `properties.chip-border` | color | Border of a list item or tag | `colors.border` |
| `properties.chip-border-width` | number (px) | Border width of a list item or tag, 0 to 8 | 0 |
| `properties.chip-radius` | number (px) | Corner radius of a list item or tag, 0 to 32 | `layout.radius` |
| `properties.chip-padding` | number (px) | Horizontal space inside a list item or tag, 0 to 32 | 4 |
| `properties.editor-background` | color | Background of an inline property editor | `properties.background` |
| `properties.editor-text` | color | Text of an inline property editor | `properties.text` |
| `properties.editor-border` | color | Border of an inline property editor | `colors.border` |
| `properties.editor-focus-border` | color | Focused border of an inline property editor | `colors.accent` |
| `properties.editor-border-width` | number (px) | Border width of an inline property editor, 0 to 8 | 1 |
| `properties.editor-radius` | number (px) | Corner radius of an inline property editor, 0 to 32 | `layout.radius` |
| `properties.editor-padding` | number (px) | Padding inside an inline property editor, 0 to 32 | 4 |
| `properties.border` | color | Border of the block | `colors.border` |
| `properties.border-width` | number (px) | Border width, 0 to 8 | 0 |
| `properties.radius` | number (px) | Corner radius of the block, 0 to 32 | `layout.radius` |
| `properties.padding` | number (px) | Space inside the block, 0 to 64 | `layout.spacing` |
| `properties.margin` | number (px) | Space above and below the block, 0 to 64 | 3 |
| `properties.row-spacing` | number (px) | Space between rows, 0 to 32 | 2 |
| `properties.key-width` | number (px) | Width of the key column, 40 to 1000 | 160 |
| `properties.font-family` | string | Font family of the block; "" = editor font | "" |
| `properties.font-scale` | number | Font size relative to the editor font, 0.5 to 2 | 1 |
| `toolbar.background` | color | Background of the floating toolbar | `colors.surface` |
| `toolbar.border` | color | Border of the floating toolbar | `colors.border` |
| `toolbar.border-width` | number (px) | Border width of the floating toolbar, 0 to 8 | 1 |
| `toolbar.radius` | number (px) | Corner radius of the floating toolbar, 0 to 32 | `layout.radius` |
| `toolbar.padding` | number (px) | Space inside the floating toolbar around its buttons, 0 to 32 | 4 |
| `toolbar.spacing` | number (px) | Space between buttons in the floating toolbar, 0 to 32 | 4 |
| `toolbar.margin` | number (px) | Space between the floating toolbar and the right edge of the editor, 0 to 64 | 12 |
| `toolbar.icon` | color | Icon colour of buttons in the floating toolbar | `colors.text` |
| `toolbar.button-size` | number (px) | Width and height of each button in the floating toolbar, 16 to 64 | 28 |
| `toolbar.button-radius` | number (px) | Corner radius of buttons in the floating toolbar, 0 to 32 | `layout.radius` |
| `toolbar.hover-background` | color | Background of a button in the floating toolbar when hovered | `colors.border` |
| `toolbar.active-background` | color | Background of a button in the floating toolbar while pressed | `colors.accent` |
| `toolbar.active-icon` | color | Icon colour of a button in the floating toolbar while pressed | `colors.background` |
| `find.background` | color | Background of the find bar | `colors.surface` |
| `find.border` | color | Line between the editor and the find bar | `colors.border` |
| `find.border-width` | number (px) | Width of that line, 0 to 8 | 1 |
| `find.padding` | number (px) | Space inside the find bar, 0 to 32 | `layout.spacing` |
| `find.spacing` | number (px) | Space between the find bar's controls, 0 to 32 | `layout.spacing` |
| `find.text` | color | Count and labels of the find bar | `colors.text-muted` |
| `find.font-family` | string | Font of the search field and count; "" = UI font | "" |
| `find.font-scale` | number | Size of the search field and count relative to the UI font, 0.5 to 2 | 1 |
| `find.field-background` | color | Search field | `colors.background` |
| `find.field-text` | color | Text in the search field | `colors.text` |
| `find.field-border` | color | Border of the search field | `colors.border` |
| `find.field-focus-border` | color | Border of the focused search field | `colors.primary` |
| `find.field-border-width` | number (px) | Border width of the search field, 0 to 8 | 1 |
| `find.field-radius` | number (px) | Corner radius of the search field, 0 to 32 | `layout.radius` |
| `find.no-match-background` | color | Search field when nothing matches | #f8d7da (light), #5c2b2e (dark) |
| `find.icon` | color | Icons of the find bar's buttons and toggles | `colors.text` |
| `find.button-size` | number (px) | Width and height of the find bar's buttons and toggles, 16 to 64 | 24 |
| `find.button-radius` | number (px) | Corner radius of the find bar's buttons and toggles, 0 to 32 | `layout.radius` |
| `find.hover-background` | color | Button or toggle of the find bar under the mouse | `colors.border` |
| `find.active-background` | color | Pressed button or toggle that is on | `colors.selection` |
| `find.active-icon` | color | Icon of a pressed button or a toggle that is on | `colors.selection-text` |
| `find.current-background` | color | Current match | #ffd43b (light), #c99a06 (dark) |
| `find.current-text` | color | Text of the current match | #1a1a1a |
| `find.match-background` | color | Other matches (highlight all); cells, values and chips with a match | #fff3bf (light), #5c4a12 (dark) |
| `find.match-text` | color | Text of other matches | #1a1a1a (light), #f1f1f1 (dark) |
| `menu-bar.background` | color | Background of the top menu bar | `colors.background` |
| `menu-bar.border` | color | Line below the top menu bar | `colors.border` |
| `menu-bar.border-width` | number (px) | Width of the line below the top menu bar, 0 to 8 | 0 |
| `menu-bar.padding` | number (px) | Space around the menu bar items, 0 to 32 | 6 |
| `menu-bar.spacing` | number (px) | Space between menu bar items, 0 to 32 | 4 |
| `menu-bar.text` | color | Text colour of idle menu bar items | `colors.text-muted` |
| `menu-bar.hover-text` | color | Text colour of a hovered menu bar item | `colors.text` |
| `menu-bar.active-text` | color | Text colour of an open or pressed menu bar item | `colors.text` |
| `menu-bar.hover-background` | color | Pill background of a hovered menu bar item | `colors.surface` |
| `menu-bar.active-background` | color | Pill background of an open or pressed menu bar item | `colors.border` |
| `menu-bar.mnemonic` | color | Access-key hint (letter and short underline) shown while Alt is held | `colors.accent` |
| `menu-bar.item-radius` | number (px) | Corner radius of menu bar item pills, 0 to 32 | `layout.radius` |
| `menu-bar.item-padding-horizontal` | number (px) | Horizontal space inside each menu bar item pill, 0 to 32 | `layout.spacing` |
| `menu-bar.item-padding-vertical` | number (px) | Vertical space inside each menu bar item pill, 0 to 32 | 4 |
| `menu-bar.font-family` | string | Font family of the menu bar; "" = UI font | "" |
| `menu-bar.font-scale` | number | Font size of the menu bar relative to the UI font, 0.5 to 2 | 1 |
| `switch.track` | color | Track of a toggle switch that is off | `colors.border` |
| `switch.checked-track` | color | Track of a toggle switch that is on | `colors.accent` |
| `switch.knob` | color | Knob of a toggle switch that is off | `colors.background` |
| `switch.checked-knob` | color | Knob of a toggle switch that is on | `colors.background` |
| `switch.border` | color | Border of the track of a toggle switch | `colors.border` |
| `switch.border-width` | number (px) | Border width of the track of a toggle switch, 0 to 8 | 0 |
| `switch.width` | number (px) | Width of a toggle switch, 16 to 128 | 36 |
| `switch.height` | number (px) | Height of a toggle switch, 8 to 64 | 20 |
| `switch.radius` | number (px) | Corner radius of the track of a toggle switch; the knob is rounded alike, 0 to 32 | 10 |
| `switch.knob-margin` | number (px) | Space between the knob and the edge of the track, 0 to 16 | 2 |
| `settings-section.text` | color | Section headings of the settings flyout | `colors.accent` |
| `settings-section.weight` | number | Font weight of the section headings, 100 to 900 | 600 |
| `settings-section.rule` | color | Line to the right of a section heading | `colors.border` |
| `settings-section.rule-width` | number (px) | Thickness of the line, 0 to 8 | 1 |
| `settings-section.rule-gap` | number (px) | Space between a section heading and its line, 0 to 64 | `layout.spacing` |
| `task.background` | color | Inside of an unchecked task box | `colors.background` |
| `task.border` | color | Border of an unchecked task box | `colors.text-muted` |
| `task.checked-background` | color | Inside of a checked task box | `colors.accent` |
| `task.checked-border` | color | Border of a checked task box | `task.checked-background` |
| `task.check` | color | Tick in a checked task box | `colors.background` |
| `task.border-width` | number (px) | Border width of the box (and thickness of the tick), 0 to 8 | 1.5 |
| `task.radius` | number (px) | Corner radius of the box, 0 to 16 | 3 |
| `task.scale` | number | Side of the box relative to the ascent of the text, 0.5 to 2 | 0.9 |
| `task.gap` | number (px) | Space between the box and the text, 0 to 32 | 6 |
| `task.done-text` | color | Text of a checked task item | `colors.text-muted` |
| `task.done-strikethrough` | number | 1 = a line through the text of a checked task item, 0 = none | 1 |
| `list.indent` | number | Space before a top-level list item, in average character widths of the editor font, 0 to 8 | 2 |

A thematic break (`---`, `***`, `___`) is a line across the text column, centred vertically in its block.
Setext headings (text underlined with `===` or `---`) add no tokens: their lines use the heading
tokens (`headings.*`) like ATX headings, and a revealed underline uses `colors.marker` at body size.

The number of an ordered list item (`1.`, `7)`, S053) is shown as written, never renumbered on
screen: in `ordered-list.text`, `ordered-list.weight` and `ordered-list.font-family` while the caret
is elsewhere, in `ordered-list.marker` while the line is revealed. The item's text and its wrapped
lines take the body text tokens; the lines a window wraps start under the item's text.

Front matter shown as properties (S024) is a compact table-like block embedded in place of the YAML
lines: a title, then one row per property with a type icon, key and value. The key column takes
`properties.key-width`, at most half the block; clicking a checkbox toggles it; lists and tags are
chips with individual remove controls and an inline add chip; a nested value shows its JSON in
`properties.unsupported-text`, at most three lines. Clicking a key or value edits it in place
without a dialog. The compact “+ Add property” action is text-only, like a menu-bar item; a row's
remove control appears on hover. The editor field uses `properties.editor-*` tokens. Margin and
padding are part of the block's geometry, as for a code block. Invalid YAML stays text and shows a
badge after its first line (`properties.badge-*`).

The find bar (S028) sits below the editor. "(light)" and "(dark)" name the fallbacks of the
built-in light and dark bases; the highlight text colours fall back to fixed values, so the text on a
highlight keeps its contrast whatever a theme sets for `colors.text`. With "Highlight all", a table
cell, a property key or value, or a chip that contains a match takes `find.match-background` as its
background while its element shows cells or rows.

Toggle switches in the settings flyout (S043, such as "Smooth scrolling" in the section Feel) are a
track with a knob. When a switch is flipped, the knob slides to the other end with an ease-in-out
motion while the track and knob blend from their off colours (`switch.track`, `switch.knob`) to
their on colours (`switch.checked-track`, `switch.checked-knob`). The knob keeps
`switch.knob-margin` from the edge of the track; its corner radius is `switch.radius` less that
margin, so the default track is a pill and the knob a circle, and `radius = 0` gives square ones.
The labels beside a switch are those of the flyout (`colors.text-muted`, UI font).

A task item (S052, `- [ ] milk`, `- [x] bread`) shows a box in place of its marker and brackets,
with or without the caret on the line. The box's side is `task.scale` times the ascent of the
text; it sits on the text's x-height centre, and the text follows after `task.gap`. An unchecked box
is drawn in `task.background` with a `task.border` border, a checked one in `task.checked-background`
and `task.checked-border` with a tick in `task.check` as thick as the border (at least 1.5 px). The
text of a checked item takes `task.done-text` and, unless `task.done-strikethrough` is 0, a line
through it.

List items (bullets, ordered and task items, S055) start `list.indent` average character widths of
the editor font to the right of a paragraph. A line inside an item stands under the item's text: its
leading spaces up to the item's content column take the width of the item's prefix (indentation,
dot, number or box and the space after it), whether the caret is on it or not; a nested item's
marker stands under its parent's content column. These widths come from the item's own line, so the
tokens of the bullet, the number and the box decide them; no further tokens.

The sections of the settings flyout (S048, such as **Appearance** and **Feel**) start with a heading
row: the heading in `settings-section.text` and `settings-section.weight` (UI font), then, after
`settings-section.rule-gap`, a line in `settings-section.rule` that runs to the right edge of the
content, centred vertically on the heading; `rule-width = 0` hides the line.

Bold text is never lighter than the text around it: inside a heading the weight is the larger of
`headings.weight` and `emphasis.bold-weight`. The built-in themes set both to 700, so bold inside a
heading looks like the heading, as it does in Obsidian with its default settings; a theme that
wants it visible sets `emphasis.bold-weight` above `headings.weight` (or lowers the heading weight).

## The built-in light theme

The complete built-in light theme, a good starting point for your own:

```toml
# hitokoto built-in light theme
name = "hitokoto Light"
base = "light"

[colors]
primary        = "#6d5dfc"
secondary      = "#0f9d9a"
accent         = "#6d5dfc"
background     = "#ffffff"
surface        = "#f5f5f7"
border         = "#e2e2e8"
text           = "#1f2328"
text-muted     = "#6b6f76"
selection      = "#dcd8fe"
selection-text = "#1f2328"
marker         = "#9a9ca5"
bullet         = "#6d5dfc"

[fonts]
ui-family     = ""
ui-size       = 0
editor-family = ""
editor-size   = 12

[headings]
h1-scale = 1.9
h2-scale = 1.55
h3-scale = 1.3
h4-scale = 1.15
h5-scale = 1.05
h6-scale = 1.0
weight   = 700

[layout]
radius           = 6
spacing          = 8
editor-padding   = 32
editor-max-width = 760

[buttons]
style = "filled"
```

## How it works

The theme file is the single styling source. hitokoto maps the tokens onto Qt's own styling:
the Fusion style, the application palette, a style sheet generated from the tokens, and the
editor's text formats. Users never write Qt style sheets, so the native style engine and the
theme never pull in different directions (ADR 0001). UI code must not contain styling values;
a test (`S005_NoStylingLiteralsInUi`) enforces that.

Code blocks are drawn as one panel behind their lines, inline code as a box behind the span;
both are painted by the editor, because character formats can neither round corners nor pad.
The panel spans the fence lines too; while the caret is outside the block they are concealed but
keep their height, and the opening fence shows the language, the first word of its info string,
at the right (S021). The margin above and below the panel belongs to the first and last line, so
the text below moves by it, as margins do in CSS.
The first blank line after a block is a gap of `paragraph.spacing` while the caret is not on it
alone; further blank lines show as empty lines, and a selection paints a gap without opening it
(S056). Margins of code blocks, display formulas, front matter and thematic breaks add to the gap.
Inline code padding is reserved after the concealed backticks, so the following text moves by
it; on a revealed line the box covers the backticks instead.
