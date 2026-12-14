# S057 — The themes in `themes/` ship with hitokoto and appear in the config folder

- **Status:** In progress (confirmed by the user on 2026-12-14) ·
  **Order:** 62 · **Size:** S · **Depends on:** S005, S039
- **Basis:** User request on 2026-12-14: the themes in the project's `themes/` folder (Catppuccin,
  Gruvbox, Berry Crush, Kurenai, …) are packaged and written to the config folder of the app on
  installation. Until now they lived only in the repository; a user had to find and copy one by
  hand.

## Decisions (the user, 2026-12-14)

1. **Inside the program, written at start, not by the installers.** The Debian and AUR packages
   install as root for every user, the MSI may install for the whole machine and the macOS disk
   image has no install step, so no installer can reliably write into a user's config folder. The
   themes are built into the program as Qt resources (`:/themes/<file>.toml`, like the math font of
   S045), and at every start hitokoto writes each one that is missing into
   `<config folder>/hitokoto/themes/`, which the theme picker of S039 already lists. All four
   packages and a developer build behave the same, and no package file list changes.
2. **Never overwritten.** A file that is already there (also one the user edited, a symbolic link or
   a folder of that name) is left as it is. A theme the user deletes comes back at the next start;
   an updated bundled theme does not reach a user who already has the old file.

## Story

As a writer, I want the themes that come with hitokoto to be in my config folder after installing
it, so that I can pick them in the settings and use them as starting points for my own.

## Acceptance scenarios

**Scenario: first start**
- Given a config folder without `themes/`
- When hitokoto starts
- Then `themes/` holds every file of the repository's `themes/` folder, byte for byte, and the theme
  picker lists them

**Scenario: edited theme kept**
- Given `themes/gruvbox.toml` that the user changed
- When hitokoto starts
- Then the file keeps the user's text; missing bundled themes are still written

**Scenario: config folder not writable**
- Given a config folder where `themes/` cannot be created or written
- When hitokoto starts
- Then it starts as usual and prints on standard error which theme was not written and why

**Scenario: every bundled theme is valid**
- Given every file in `themes/`
- Then it loads without a diagnostic

## Tests

- Core `S057_BundledThemes`: writes missing themes and creates the folder; keeps existing files and
  does not read their contents; reports what it could not write; refuses file names that are not a
  plain name. That every file in `themes/` loads without a diagnostic is already checked by
  `S005_Theme.ShippedThemesParseWithoutDiagnostics`.
- UI `tst_s057_bundled_themes`: the resources hold exactly the files of `themes/`, byte for byte;
  installing into an empty config folder makes the picker list them; an edited file stays.

## Notes

- Theming baseline: no visible element is added or changed.
- Cold start (S006): after the first start only one existence check per bundled theme; the contents
  are read from the resources only for a theme that is missing.
