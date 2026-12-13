// SPDX-License-Identifier: GPL-3.0-or-later
#include "hitokoto/core/theme.hpp"

#include <cstdio>
#include <cstdlib>
#include <set>
#include <variant>

namespace hitokoto::core {
namespace {

using Value = std::variant<std::string, double>;
using Apply = std::optional<std::string> (*)(Theme&, const Value&);

std::optional<Color> parseColor(std::string_view s) {
    if (s.empty() || s.front() != '#') {
        return std::nullopt;
    }
    s.remove_prefix(1);
    const auto hex = [](char c) -> int {
        if (c >= '0' && c <= '9')
            return c - '0';
        if (c >= 'a' && c <= 'f')
            return c - 'a' + 10;
        if (c >= 'A' && c <= 'F')
            return c - 'A' + 10;
        return -1;
    };
    for (char c : s) {
        if (hex(c) < 0) {
            return std::nullopt;
        }
    }
    const auto byte = [&](std::size_t i) { return static_cast<std::uint8_t>(hex(s[i]) * 16 + hex(s[i + 1])); };
    const auto nibble = [&](std::size_t i) { return static_cast<std::uint8_t>(hex(s[i]) * 17); };
    switch (s.size()) {
        case 3:
            return Color{nibble(0), nibble(1), nibble(2), 255};
        case 6:
            return Color{byte(0), byte(2), byte(4), 255};
        case 8:
            return Color{byte(0), byte(2), byte(4), byte(6)};
        default:
            return std::nullopt;
    }
}

std::optional<std::string> colorValue(const Value& v, Color& out) {
    const auto* s = std::get_if<std::string>(&v);
    if (!s) {
        return "expected a colour string like \"#7c5cff\"";
    }
    const auto c = parseColor(*s);
    if (!c) {
        return "invalid colour \"" + *s + "\" (use #rgb, #rrggbb or #rrggbbaa)";
    }
    out = *c;
    return std::nullopt;
}

template <Color Theme::* Member>
std::optional<std::string> applyColor(Theme& t, const Value& v) {
    return colorValue(v, t.*Member);
}

// Element tokens (ADR 0004): `Group` is the element's section in Theme, `Member` the token.
template <auto Group, auto Member>
std::optional<std::string> applyOptColor(Theme& t, const Value& v) {
    Color c;
    if (auto err = colorValue(v, c)) {
        return err;
    }
    (t.*Group).*Member = c;
    return std::nullopt;
}

template <auto Group, auto Member>
std::optional<std::string> applyOptString(Theme& t, const Value& v) {
    const auto* s = std::get_if<std::string>(&v);
    if (!s) {
        return "expected a string in double quotes";
    }
    (t.*Group).*Member = *s;
    return std::nullopt;
}

template <std::string Theme::* Member>
std::optional<std::string> applyString(Theme& t, const Value& v) {
    const auto* s = std::get_if<std::string>(&v);
    if (!s) {
        return "expected a string in double quotes";
    }
    t.*Member = *s;
    return std::nullopt;
}

std::optional<std::string> numberIn(const Value& v, double lo, double hi, double& out) {
    const auto* d = std::get_if<double>(&v);
    if (!d) {
        return "expected a number";
    }
    if (*d < lo || *d > hi) {
        char buf[96];
        std::snprintf(buf, sizeof buf, "value out of range (allowed %g to %g)", lo, hi);
        return std::string(buf);
    }
    out = *d;
    return std::nullopt;
}

template <double Theme::* Member, int Lo, int Hi>
std::optional<std::string> applyNumber(Theme& t, const Value& v) {
    return numberIn(v, Lo, Hi, t.*Member);
}

/// Range in tenths, so that bounds like 0.5 need no floating-point template arguments.
template <auto Group, auto Member, int LoTenths, int HiTenths>
std::optional<std::string> applyOptNumber(Theme& t, const Value& v) {
    double d = 0;
    if (auto err = numberIn(v, LoTenths / 10.0, HiTenths / 10.0, d)) {
        return err;
    }
    (t.*Group).*Member = d;
    return std::nullopt;
}

std::optional<std::string> applyEditorFontSize(Theme& t, const Value& v) {
    return numberIn(v, 6, 72, t.editorFontSize);
}
std::optional<std::string> applyUiFontSize(Theme& t, const Value& v) {
    double d = 0;
    if (auto err = numberIn(v, 0, 72, d)) {
        return err;
    }
    if (d != 0 && d < 6) {
        return "value out of range (0 = system default, otherwise 6 to 72)";
    }
    t.uiFontSize = d;
    return std::nullopt;
}

template <std::size_t Level>
std::optional<std::string> applyHeadingScale(Theme& t, const Value& v) {
    return numberIn(v, 0.5, 4.0, t.headingScale[Level]);
}

std::optional<std::string> applyHeadingWeight(Theme& t, const Value& v) {
    double d = 0;
    if (auto err = numberIn(v, 100, 900, d)) {
        return err;
    }
    t.headingWeight = static_cast<int>(d);
    return std::nullopt;
}

std::optional<std::string> applyMaxWidth(Theme& t, const Value& v) {
    double d = 0;
    if (auto err = numberIn(v, 0, 10000, d)) {
        return err;
    }
    if (d != 0 && d < 200) {
        return "value out of range (0 = full width, otherwise 200 to 10000)";
    }
    t.editorMaxWidth = d;
    return std::nullopt;
}

std::optional<std::string> applyButtonStyle(Theme& t, const Value& v) {
    const auto* s = std::get_if<std::string>(&v);
    if (s && *s == "flat") {
        t.buttonStyle = ButtonStyle::Flat;
    } else if (s && *s == "outlined") {
        t.buttonStyle = ButtonStyle::Outlined;
    } else if (s && *s == "filled") {
        t.buttonStyle = ButtonStyle::Filled;
    } else {
        return "expected \"flat\", \"outlined\" or \"filled\"";
    }
    return std::nullopt;
}

std::optional<std::string> applyBase(Theme& t, const Value& v) {
    const auto* s = std::get_if<std::string>(&v);
    if (s && *s == "light") {
        t.scheme = ColorScheme::Light;
    } else if (s && *s == "dark") {
        t.scheme = ColorScheme::Dark;
    } else {
        return "expected \"light\" or \"dark\"";
    }
    return std::nullopt;
}

struct Token {
    ThemeTokenInfo info;
    Apply apply;
};

// clang-format off
const Token kTokens[] = {
    {{"", "name", "string", "Display name of the theme", ""}, &applyString<&Theme::name>},
    {{"", "base", "\"light\" | \"dark\"", "Built-in theme that supplies every token not set in this file; default: the system colour scheme", ""}, &applyBase},
    {{"colors", "primary", "color", "Main brand colour (focus rings, default buttons)", ""}, &applyColor<&Theme::primary>},
    {{"colors", "secondary", "color", "Second brand colour for less prominent highlights", ""}, &applyColor<&Theme::secondary>},
    {{"colors", "accent", "color", "Accent colour (links, checked states, scroll handles on hover)", ""}, &applyColor<&Theme::accent>},
    {{"colors", "background", "color", "Editor and window background", ""}, &applyColor<&Theme::background>},
    {{"colors", "surface", "color", "Menus, dialogs and other raised surfaces", ""}, &applyColor<&Theme::surface>},
    {{"colors", "border", "color", "Separators and outlines", ""}, &applyColor<&Theme::border>},
    {{"colors", "text", "color", "Main text", ""}, &applyColor<&Theme::text>},
    {{"colors", "text-muted", "color", "Secondary text (disabled items, hints)", ""}, &applyColor<&Theme::textMuted>},
    {{"colors", "selection", "color", "Selection background", ""}, &applyColor<&Theme::selection>},
    {{"colors", "selection-text", "color", "Selected text", ""}, &applyColor<&Theme::selectionText>},
    {{"colors", "marker", "color", "Markdown syntax markers when revealed (e.g. '#')", ""}, &applyColor<&Theme::marker>},
    {{"colors", "bullet", "color", "Bullet dots of list items", ""}, &applyColor<&Theme::bullet>},
    {{"fonts", "ui-family", "string", "Font family for menus and dialogs; \"\" = system default", ""}, &applyString<&Theme::uiFontFamily>},
    {{"fonts", "ui-size", "number (pt)", "Font size for menus and dialogs; 0 = system default, else 6 to 72", ""}, &applyUiFontSize},
    {{"fonts", "editor-family", "string", "Font family of the editor text; \"\" = system default", ""}, &applyString<&Theme::editorFontFamily>},
    {{"fonts", "editor-size", "number (pt)", "Font size of the editor text, 6 to 72", ""}, &applyEditorFontSize},
    {{"headings", "h1-scale", "number", "Size of level-1 headings relative to the editor font, 0.5 to 4", ""}, &applyHeadingScale<0>},
    {{"headings", "h2-scale", "number", "Same for level 2", ""}, &applyHeadingScale<1>},
    {{"headings", "h3-scale", "number", "Same for level 3", ""}, &applyHeadingScale<2>},
    {{"headings", "h4-scale", "number", "Same for level 4", ""}, &applyHeadingScale<3>},
    {{"headings", "h5-scale", "number", "Same for level 5", ""}, &applyHeadingScale<4>},
    {{"headings", "h6-scale", "number", "Same for level 6", ""}, &applyHeadingScale<5>},
    {{"headings", "weight", "number", "Font weight of headings, 100 to 900", ""}, &applyHeadingWeight},
    {{"layout", "radius", "number (px)", "Corner radius of buttons, menus, scroll handles, 0 to 32", ""}, &applyNumber<&Theme::radius, 0, 32>},
    {{"layout", "spacing", "number (px)", "Base spacing; paddings in menus and buttons derive from it, 0 to 64", ""}, &applyNumber<&Theme::spacing, 0, 64>},
    {{"layout", "editor-padding", "number (px)", "Space around the editor text, 0 to 256", ""}, &applyNumber<&Theme::editorPadding, 0, 256>},
    {{"layout", "editor-max-width", "number (px)", "Maximum width of the text column (centred); 0 = full width, else 200 to 10000", ""}, &applyMaxWidth},
    {{"buttons", "style", "\"flat\" | \"outlined\" | \"filled\"", "Look of push buttons in dialogs", ""}, &applyButtonStyle},
    {{"code-block", "background", "color", "Background of the code block panel", "colors.surface"}, &applyOptColor<&Theme::codeBlock, &CodeTokens::background>},
    {{"code-block", "text", "color", "Code text", "colors.text"}, &applyOptColor<&Theme::codeBlock, &CodeTokens::text>},
    {{"code-block", "border", "color", "Border of the code block panel", "colors.border"}, &applyOptColor<&Theme::codeBlock, &CodeTokens::border>},
    {{"code-block", "border-width", "number (px)", "Border width of the panel, 0 to 8", "0"}, &applyOptNumber<&Theme::codeBlock, &CodeTokens::borderWidth, 0, 80>},
    {{"code-block", "radius", "number (px)", "Corner radius of the panel, 0 to 32", "layout.radius"}, &applyOptNumber<&Theme::codeBlock, &CodeTokens::radius, 0, 320>},
    {{"code-block", "padding", "number (px)", "Space between the panel edge and the code on the left and right, 0 to 64; above and below, the fence lines give the space", "layout.spacing"}, &applyOptNumber<&Theme::codeBlock, &CodeTokens::padding, 0, 640>},
    {{"code-block", "margin", "number (px)", "Space above and below the panel, 0 to 64", "3"}, &applyOptNumber<&Theme::codeBlock, &CodeTokens::margin, 0, 640>},
    {{"code-block", "font-family", "string", "Font family of the code; \"\" = system fixed-width font", "\"\""}, &applyOptString<&Theme::codeBlock, &CodeTokens::fontFamily>},
    {{"code-block", "font-scale", "number", "Font size relative to the editor font, 0.5 to 2", "1"}, &applyOptNumber<&Theme::codeBlock, &CodeTokens::fontScale, 5, 20>},
    {{"code-block", "marker", "color", "Fence lines (fence characters and info string) when revealed", "colors.marker"}, &applyOptColor<&Theme::codeBlock, &CodeTokens::marker>},
    {{"code-block", "badge-text", "color", "Language badge on the opening fence while it is concealed", "code-block.marker"}, &applyOptColor<&Theme::codeBlock, &CodeTokens::badgeText>},
    {{"code-block", "badge-font-family", "string", "Font family of the language badge; \"\" = editor font", "\"\""}, &applyOptString<&Theme::codeBlock, &CodeTokens::badgeFontFamily>},
    {{"code-block", "badge-font-scale", "number", "Size of the language badge relative to the editor font, 0.5 to 2", "1"}, &applyOptNumber<&Theme::codeBlock, &CodeTokens::badgeFontScale, 5, 20>},
    {{"inline-code", "background", "color", "Background of inline code", "code-block.background"}, &applyOptColor<&Theme::inlineCode, &CodeTokens::background>},
    {{"inline-code", "text", "color", "Inline code text", "code-block.text"}, &applyOptColor<&Theme::inlineCode, &CodeTokens::text>},
    {{"inline-code", "border", "color", "Border of the inline code background", "code-block.border"}, &applyOptColor<&Theme::inlineCode, &CodeTokens::border>},
    {{"inline-code", "border-width", "number (px)", "Border width, 0 to 8", "0"}, &applyOptNumber<&Theme::inlineCode, &CodeTokens::borderWidth, 0, 80>},
    {{"inline-code", "radius", "number (px)", "Corner radius of the background, 0 to 32", "code-block.radius"}, &applyOptNumber<&Theme::inlineCode, &CodeTokens::radius, 0, 320>},
    {{"inline-code", "padding", "number (px)", "Horizontal space inside the background on each side, 0 to 16; moves the following text", "2"}, &applyOptNumber<&Theme::inlineCode, &CodeTokens::padding, 0, 160>},
    {{"inline-code", "font-family", "string", "Font family; \"\" = system fixed-width font", "code-block.font-family"}, &applyOptString<&Theme::inlineCode, &CodeTokens::fontFamily>},
    {{"inline-code", "font-scale", "number", "Font size relative to the surrounding text, 0.5 to 2", "1"}, &applyOptNumber<&Theme::inlineCode, &CodeTokens::fontScale, 5, 20>},
    {{"inline-code", "marker", "color", "Backticks when revealed", "colors.marker"}, &applyOptColor<&Theme::inlineCode, &CodeTokens::marker>},
    {{"emphasis", "bold-weight", "number", "Font weight of bold text, 100 to 900", "700"}, &applyOptNumber<&Theme::emphasis, &EmphasisTokens::boldWeight, 1000, 9000>},
    {{"emphasis", "bold-text", "color", "Colour of bold text (takes precedence over italic and strikethrough)", "text colour of the surrounding element"}, &applyOptColor<&Theme::emphasis, &EmphasisTokens::boldText>},
    {{"emphasis", "italic-text", "color", "Colour of italic text (takes precedence over strikethrough)", "text colour of the surrounding element"}, &applyOptColor<&Theme::emphasis, &EmphasisTokens::italicText>},
    {{"emphasis", "strikethrough-text", "color", "Colour of struck-through text", "text colour of the surrounding element"}, &applyOptColor<&Theme::emphasis, &EmphasisTokens::strikethroughText>},
    {{"emphasis", "marker", "color", "Delimiters (* _ ~~) when revealed", "colors.marker"}, &applyOptColor<&Theme::emphasis, &EmphasisTokens::marker>},
    {{"table", "background", "color", "Background of table body rows", "colors.background"}, &applyOptColor<&Theme::table, &TableTokens::background>},
    {{"table", "header-background", "color", "Background of the table header row", "colors.surface"}, &applyOptColor<&Theme::table, &TableTokens::headerBackground>},
    {{"table", "stripe-background", "color", "Background of alternating (even-numbered) body rows", "table.background"}, &applyOptColor<&Theme::table, &TableTokens::stripeBackground>},
    {{"table", "text", "color", "Text colour of table body cells", "colors.text"}, &applyOptColor<&Theme::table, &TableTokens::text>},
    {{"table", "header-text", "color", "Text colour of table header cells", "table.text"}, &applyOptColor<&Theme::table, &TableTokens::headerText>},
    {{"table", "header-weight", "number", "Font weight of table header cells, 100 to 900", "headings.weight"}, &applyOptNumber<&Theme::table, &TableTokens::headerWeight, 1000, 9000>},
    {{"table", "border", "color", "Outer border, cell grid lines and add-row/column controls", "colors.border"}, &applyOptColor<&Theme::table, &TableTokens::border>},
    {{"table", "border-width", "number (px)", "Width of table and cell borders, 0 to 8", "1"}, &applyOptNumber<&Theme::table, &TableTokens::borderWidth, 0, 80>},
    {{"table", "radius", "number (px)", "Corner radius of the outer table border, 0 to 32", "layout.radius"}, &applyOptNumber<&Theme::table, &TableTokens::radius, 0, 320>},
    {{"table", "padding", "number (px)", "Horizontal and vertical space inside cells, 0 to 64", "layout.spacing"}, &applyOptNumber<&Theme::table, &TableTokens::padding, 0, 640>},
    {{"table", "font-family", "string", "Font family of table cells; \"\" = editor font", "\"\""}, &applyOptString<&Theme::table, &TableTokens::fontFamily>},
    {{"table", "font-scale", "number", "Font size of table cells relative to the editor font, 0.5 to 2", "1"}, &applyOptNumber<&Theme::table, &TableTokens::fontScale, 5, 20>},
    {{"table", "selection-background", "color", "Background of cells selected as cells, and of every cell of a table a selection in the editor covers", "colors.selection"}, &applyOptColor<&Theme::table, &TableTokens::selectionBackground>},
    {{"table", "selection-text", "color", "Text of selected cells", "colors.selection-text"}, &applyOptColor<&Theme::table, &TableTokens::selectionText>},
    {{"table", "current-background", "color", "Background of the cell with the caret while no cell is selected", "colors.selection at an alpha of 60 of 255"}, &applyOptColor<&Theme::table, &TableTokens::currentBackground>},
    {{"table", "select-pointer-fill", "color", "Fill of the pointers over the areas that select rows and columns", "#000000"}, &applyOptColor<&Theme::table, &TableTokens::selectPointerFill>},
    {{"table", "select-pointer-outline", "color", "Outline of those pointers, 1 px at 1x", "#ffffff"}, &applyOptColor<&Theme::table, &TableTokens::selectPointerOutline>},
    {{"escape", "marker", "color", "Backslash when revealed", "colors.marker"}, &applyOptColor<&Theme::escape, &EscapeTokens::marker>},
    {{"link", "text", "color", "Colour of link text", "colors.accent"}, &applyOptColor<&Theme::link, &LinkTokens::text>},
    {{"link", "marker", "color", "Delimiters and destination when revealed", "colors.marker"}, &applyOptColor<&Theme::link, &LinkTokens::marker>},
    {{"math", "text", "color", "Colour of formulas, typeset (S046) or as source (S044)", "colors.text"}, &applyOptColor<&Theme::math, &MathTokens::text>},
    {{"math", "marker", "color", "Math delimiters ($ and $$) when revealed", "colors.marker"}, &applyOptColor<&Theme::math, &MathTokens::marker>},
    {{"math", "error", "color", "Source of a formula that cannot be typeset (S046)", "colors.accent"}, &applyOptColor<&Theme::math, &MathTokens::error>},
    {{"math", "font-family", "string", "Font family of formula source; \"\" = editor font", "\"\""}, &applyOptString<&Theme::math, &MathTokens::fontFamily>},
    {{"math", "font-scale", "number", "Size of formulas (typeset or source) relative to the text around them, 0.5 to 2", "1"}, &applyOptNumber<&Theme::math, &MathTokens::fontScale, 5, 20>},
    {{"math", "display-background", "color", "Background of a display formula's panel (S047)", "colors.background"}, &applyOptColor<&Theme::math, &MathTokens::displayBackground>},
    {{"math", "display-border", "color", "Border of a display formula's panel", "colors.border"}, &applyOptColor<&Theme::math, &MathTokens::displayBorder>},
    {{"math", "display-border-width", "number (px)", "Border width of the panel, 0 to 8", "0"}, &applyOptNumber<&Theme::math, &MathTokens::displayBorderWidth, 0, 80>},
    {{"math", "display-radius", "number (px)", "Corner radius of the panel, 0 to 32", "layout.radius"}, &applyOptNumber<&Theme::math, &MathTokens::displayRadius, 0, 320>},
    {{"math", "display-padding", "number (px)", "Space between the panel's edge and the formula, 0 to 64", "layout.spacing"}, &applyOptNumber<&Theme::math, &MathTokens::displayPadding, 0, 640>},
    {{"math", "display-margin", "number (px)", "Space above and below the panel, 0 to 64", "3"}, &applyOptNumber<&Theme::math, &MathTokens::displayMargin, 0, 640>},
    {{"thematic-break", "border", "color", "Colour of the horizontal line", "colors.border"}, &applyOptColor<&Theme::thematicBreak, &ThematicBreakTokens::border>},
    {{"thematic-break", "border-width", "number (px)", "Thickness of the line, 0 to 8; drawn as max(1, round(width x device pixel ratio)) device pixels", "1"}, &applyOptNumber<&Theme::thematicBreak, &ThematicBreakTokens::borderWidth, 0, 80>},
    {{"thematic-break", "margin", "number (px)", "Space above and below the line, 0 to 64; part of the line's geometry, the same when revealed", "0"}, &applyOptNumber<&Theme::thematicBreak, &ThematicBreakTokens::margin, 0, 640>},
    {{"thematic-break", "marker", "color", "Characters of the break when revealed", "colors.marker"}, &applyOptColor<&Theme::thematicBreak, &ThematicBreakTokens::marker>},
    {{"paragraph", "spacing", "number (px)", "Height of the blank line after a block while the caret is not on it (S056), 0 to 64; any further blank lines show as empty lines", "half the line height of the editor font"}, &applyOptNumber<&Theme::paragraph, &ParagraphTokens::spacing, 0, 640>},
    {{"ordered-list", "text", "color", "Number and delimiter of an ordered list item", "colors.bullet"}, &applyOptColor<&Theme::orderedList, &OrderedListTokens::text>},
    {{"ordered-list", "marker", "color", "Number and delimiter when revealed", "colors.marker"}, &applyOptColor<&Theme::orderedList, &OrderedListTokens::marker>},
    {{"ordered-list", "weight", "number", "Font weight of the number, 100 to 900", "400"}, &applyOptNumber<&Theme::orderedList, &OrderedListTokens::weight, 1000, 9000>},
    {{"ordered-list", "font-family", "string", "Font family of the number; \"\" = editor font", "fonts.editor-family"}, &applyOptString<&Theme::orderedList, &OrderedListTokens::fontFamily>},
    {{"ordered-list", "right-align", "number", "1 = the numbers of a list end in one column (right-aligned), 0 = each starts at the left", "1"}, &applyOptNumber<&Theme::orderedList, &OrderedListTokens::rightAlign, 0, 10>},
    {{"properties", "background", "color", "Background of the block", "colors.background"}, &applyOptColor<&Theme::properties, &PropertiesTokens::background>},
    {{"properties", "text", "color", "Values", "colors.text"}, &applyOptColor<&Theme::properties, &PropertiesTokens::text>},
    {{"properties", "key-text", "color", "Keys", "colors.text-muted"}, &applyOptColor<&Theme::properties, &PropertiesTokens::keyText>},
    {{"properties", "title-text", "color", "The title \"Properties\"", "colors.text-muted"}, &applyOptColor<&Theme::properties, &PropertiesTokens::titleText>},
    {{"properties", "icon", "color", "Type icons", "colors.text-muted"}, &applyOptColor<&Theme::properties, &PropertiesTokens::icon>},
    {{"properties", "unsupported-text", "color", "JSON of unsupported values", "colors.accent"}, &applyOptColor<&Theme::properties, &PropertiesTokens::unsupportedText>},
    {{"properties", "badge-text", "color", "Badge of invalid or unsupported YAML on the first line", "properties.unsupported-text"}, &applyOptColor<&Theme::properties, &PropertiesTokens::badgeText>},
    {{"properties", "badge-font-family", "string", "Font family of the badge; \"\" = editor font", "\"\""}, &applyOptString<&Theme::properties, &PropertiesTokens::badgeFontFamily>},
    {{"properties", "badge-font-scale", "number", "Size of the badge relative to the editor font, 0.5 to 2", "1"}, &applyOptNumber<&Theme::properties, &PropertiesTokens::badgeFontScale, 5, 20>},
    {{"properties", "checkbox", "color", "Tick and border of a checkbox", "colors.accent"}, &applyOptColor<&Theme::properties, &PropertiesTokens::checkbox>},
    {{"properties", "checkbox-background", "color", "Fill of a checkbox", "properties.background"}, &applyOptColor<&Theme::properties, &PropertiesTokens::checkboxBackground>},
    {{"properties", "chip-background", "color", "Background of a list item or tag", "colors.surface"}, &applyOptColor<&Theme::properties, &PropertiesTokens::chipBackground>},
    {{"properties", "chip-text", "color", "Text of a list item or tag", "properties.text"}, &applyOptColor<&Theme::properties, &PropertiesTokens::chipText>},
    {{"properties", "chip-border", "color", "Border of a list item or tag", "colors.border"}, &applyOptColor<&Theme::properties, &PropertiesTokens::chipBorder>},
    {{"properties", "chip-border-width", "number (px)", "Border width of a list item or tag, 0 to 8", "0"}, &applyOptNumber<&Theme::properties, &PropertiesTokens::chipBorderWidth, 0, 80>},
    {{"properties", "chip-radius", "number (px)", "Corner radius of a list item or tag, 0 to 32", "layout.radius"}, &applyOptNumber<&Theme::properties, &PropertiesTokens::chipRadius, 0, 320>},
    {{"properties", "chip-padding", "number (px)", "Horizontal space inside a list item or tag, 0 to 32", "4"}, &applyOptNumber<&Theme::properties, &PropertiesTokens::chipPadding, 0, 320>},
    {{"properties", "editor-background", "color", "Background of an inline property editor", "properties.background"}, &applyOptColor<&Theme::properties, &PropertiesTokens::editorBackground>},
    {{"properties", "editor-text", "color", "Text of an inline property editor", "properties.text"}, &applyOptColor<&Theme::properties, &PropertiesTokens::editorText>},
    {{"properties", "editor-border", "color", "Border of an inline property editor", "colors.border"}, &applyOptColor<&Theme::properties, &PropertiesTokens::editorBorder>},
    {{"properties", "editor-focus-border", "color", "Focused border of an inline property editor", "colors.accent"}, &applyOptColor<&Theme::properties, &PropertiesTokens::editorFocusBorder>},
    {{"properties", "editor-border-width", "number (px)", "Border width of an inline property editor, 0 to 8", "1"}, &applyOptNumber<&Theme::properties, &PropertiesTokens::editorBorderWidth, 0, 80>},
    {{"properties", "editor-radius", "number (px)", "Corner radius of an inline property editor, 0 to 32", "layout.radius"}, &applyOptNumber<&Theme::properties, &PropertiesTokens::editorRadius, 0, 320>},
    {{"properties", "editor-padding", "number (px)", "Padding inside an inline property editor, 0 to 32", "4"}, &applyOptNumber<&Theme::properties, &PropertiesTokens::editorPadding, 0, 320>},
    {{"properties", "border", "color", "Border of the block", "colors.border"}, &applyOptColor<&Theme::properties, &PropertiesTokens::border>},
    {{"properties", "border-width", "number (px)", "Border width, 0 to 8", "0"}, &applyOptNumber<&Theme::properties, &PropertiesTokens::borderWidth, 0, 80>},
    {{"properties", "radius", "number (px)", "Corner radius of the block, 0 to 32", "layout.radius"}, &applyOptNumber<&Theme::properties, &PropertiesTokens::radius, 0, 320>},
    {{"properties", "padding", "number (px)", "Space inside the block, 0 to 64", "layout.spacing"}, &applyOptNumber<&Theme::properties, &PropertiesTokens::padding, 0, 640>},
    {{"properties", "margin", "number (px)", "Space above and below the block, 0 to 64", "3"}, &applyOptNumber<&Theme::properties, &PropertiesTokens::margin, 0, 640>},
    {{"properties", "row-spacing", "number (px)", "Space between rows, 0 to 32", "2"}, &applyOptNumber<&Theme::properties, &PropertiesTokens::rowSpacing, 0, 320>},
    {{"properties", "key-width", "number (px)", "Width of the key column, 40 to 1000", "160"}, &applyOptNumber<&Theme::properties, &PropertiesTokens::keyWidth, 400, 10000>},
    {{"properties", "font-family", "string", "Font family of the block; \"\" = editor font", "\"\""}, &applyOptString<&Theme::properties, &PropertiesTokens::fontFamily>},
    {{"properties", "font-scale", "number", "Font size relative to the editor font, 0.5 to 2", "1"}, &applyOptNumber<&Theme::properties, &PropertiesTokens::fontScale, 5, 20>},
    {{"toolbar", "background", "color", "Background of the floating toolbar", "colors.surface"}, &applyOptColor<&Theme::toolbar, &ToolbarTokens::background>},
    {{"toolbar", "border", "color", "Border of the floating toolbar", "colors.border"}, &applyOptColor<&Theme::toolbar, &ToolbarTokens::border>},
    {{"toolbar", "border-width", "number (px)", "Border width of the floating toolbar, 0 to 8", "1"}, &applyOptNumber<&Theme::toolbar, &ToolbarTokens::borderWidth, 0, 80>},
    {{"toolbar", "radius", "number (px)", "Corner radius of the floating toolbar, 0 to 32", "layout.radius"}, &applyOptNumber<&Theme::toolbar, &ToolbarTokens::radius, 0, 320>},
    {{"toolbar", "padding", "number (px)", "Space inside the floating toolbar around its buttons, 0 to 32", "4"}, &applyOptNumber<&Theme::toolbar, &ToolbarTokens::padding, 0, 320>},
    {{"toolbar", "spacing", "number (px)", "Space between buttons in the floating toolbar, 0 to 32", "4"}, &applyOptNumber<&Theme::toolbar, &ToolbarTokens::spacing, 0, 320>},
    {{"toolbar", "margin", "number (px)", "Space between the floating toolbar and the right edge of the editor, 0 to 64", "12"}, &applyOptNumber<&Theme::toolbar, &ToolbarTokens::margin, 0, 640>},
    {{"toolbar", "icon", "color", "Icon colour of buttons in the floating toolbar", "colors.text"}, &applyOptColor<&Theme::toolbar, &ToolbarTokens::icon>},
    {{"toolbar", "button-size", "number (px)", "Width and height of each button in the floating toolbar, 16 to 64", "28"}, &applyOptNumber<&Theme::toolbar, &ToolbarTokens::buttonSize, 160, 640>},
    {{"toolbar", "button-radius", "number (px)", "Corner radius of buttons in the floating toolbar, 0 to 32", "layout.radius"}, &applyOptNumber<&Theme::toolbar, &ToolbarTokens::buttonRadius, 0, 320>},
    {{"toolbar", "hover-background", "color", "Background of a button in the floating toolbar when hovered", "colors.border"}, &applyOptColor<&Theme::toolbar, &ToolbarTokens::hoverBackground>},
    {{"toolbar", "active-background", "color", "Background of a button in the floating toolbar while pressed", "colors.accent"}, &applyOptColor<&Theme::toolbar, &ToolbarTokens::activeBackground>},
    {{"toolbar", "active-icon", "color", "Icon colour of a button in the floating toolbar while pressed", "colors.background"}, &applyOptColor<&Theme::toolbar, &ToolbarTokens::activeIcon>},
    {{"find", "background", "color", "Background of the find bar", "colors.surface"}, &applyOptColor<&Theme::find, &FindTokens::background>},
    {{"find", "border", "color", "Line between the editor and the find bar", "colors.border"}, &applyOptColor<&Theme::find, &FindTokens::border>},
    {{"find", "border-width", "number (px)", "Width of that line, 0 to 8", "1"}, &applyOptNumber<&Theme::find, &FindTokens::borderWidth, 0, 80>},
    {{"find", "padding", "number (px)", "Space inside the find bar, 0 to 32", "layout.spacing"}, &applyOptNumber<&Theme::find, &FindTokens::padding, 0, 320>},
    {{"find", "spacing", "number (px)", "Space between the find bar's controls, 0 to 32", "layout.spacing"}, &applyOptNumber<&Theme::find, &FindTokens::spacing, 0, 320>},
    {{"find", "text", "color", "Count and labels of the find bar", "colors.text-muted"}, &applyOptColor<&Theme::find, &FindTokens::text>},
    {{"find", "font-family", "string", "Font of the search field and count; \"\" = UI font", "\"\""}, &applyOptString<&Theme::find, &FindTokens::fontFamily>},
    {{"find", "font-scale", "number", "Size of the search field and count relative to the UI font, 0.5 to 2", "1"}, &applyOptNumber<&Theme::find, &FindTokens::fontScale, 5, 20>},
    {{"find", "field-background", "color", "Search field", "colors.background"}, &applyOptColor<&Theme::find, &FindTokens::fieldBackground>},
    {{"find", "field-text", "color", "Text in the search field", "colors.text"}, &applyOptColor<&Theme::find, &FindTokens::fieldText>},
    {{"find", "field-border", "color", "Border of the search field", "colors.border"}, &applyOptColor<&Theme::find, &FindTokens::fieldBorder>},
    {{"find", "field-focus-border", "color", "Border of the focused search field", "colors.primary"}, &applyOptColor<&Theme::find, &FindTokens::fieldFocusBorder>},
    {{"find", "field-border-width", "number (px)", "Border width of the search field, 0 to 8", "1"}, &applyOptNumber<&Theme::find, &FindTokens::fieldBorderWidth, 0, 80>},
    {{"find", "field-radius", "number (px)", "Corner radius of the search field, 0 to 32", "layout.radius"}, &applyOptNumber<&Theme::find, &FindTokens::fieldRadius, 0, 320>},
    {{"find", "no-match-background", "color", "Search field when nothing matches", "#f8d7da (light), #5c2b2e (dark)"}, &applyOptColor<&Theme::find, &FindTokens::noMatchBackground>},
    {{"find", "icon", "color", "Icons of the find bar's buttons and toggles", "colors.text"}, &applyOptColor<&Theme::find, &FindTokens::icon>},
    {{"find", "button-size", "number (px)", "Width and height of the find bar's buttons and toggles, 16 to 64", "24"}, &applyOptNumber<&Theme::find, &FindTokens::buttonSize, 160, 640>},
    {{"find", "button-radius", "number (px)", "Corner radius of the find bar's buttons and toggles, 0 to 32", "layout.radius"}, &applyOptNumber<&Theme::find, &FindTokens::buttonRadius, 0, 320>},
    {{"find", "hover-background", "color", "Button or toggle of the find bar under the mouse", "colors.border"}, &applyOptColor<&Theme::find, &FindTokens::hoverBackground>},
    {{"find", "active-background", "color", "Pressed button or toggle that is on", "colors.selection"}, &applyOptColor<&Theme::find, &FindTokens::activeBackground>},
    {{"find", "active-icon", "color", "Icon of a pressed button or a toggle that is on", "colors.selection-text"}, &applyOptColor<&Theme::find, &FindTokens::activeIcon>},
    {{"find", "current-background", "color", "Current match", "#ffd43b (light), #c99a06 (dark)"}, &applyOptColor<&Theme::find, &FindTokens::currentBackground>},
    {{"find", "current-text", "color", "Text of the current match", "#1a1a1a"}, &applyOptColor<&Theme::find, &FindTokens::currentText>},
    {{"find", "match-background", "color", "Other matches (highlight all); cells, values and chips with a match", "#fff3bf (light), #5c4a12 (dark)"}, &applyOptColor<&Theme::find, &FindTokens::matchBackground>},
    {{"find", "match-text", "color", "Text of other matches", "#1a1a1a (light), #f1f1f1 (dark)"}, &applyOptColor<&Theme::find, &FindTokens::matchText>},
    {{"menu-bar", "background", "color", "Background of the top menu bar", "colors.background"}, &applyOptColor<&Theme::menuBar, &MenuBarTokens::background>},
    {{"menu-bar", "border", "color", "Line below the top menu bar", "colors.border"}, &applyOptColor<&Theme::menuBar, &MenuBarTokens::border>},
    {{"menu-bar", "border-width", "number (px)", "Width of the line below the top menu bar, 0 to 8", "0"}, &applyOptNumber<&Theme::menuBar, &MenuBarTokens::borderWidth, 0, 80>},
    {{"menu-bar", "padding", "number (px)", "Space around the menu bar items, 0 to 32", "6"}, &applyOptNumber<&Theme::menuBar, &MenuBarTokens::padding, 0, 320>},
    {{"menu-bar", "spacing", "number (px)", "Space between menu bar items, 0 to 32", "4"}, &applyOptNumber<&Theme::menuBar, &MenuBarTokens::spacing, 0, 320>},
    {{"menu-bar", "text", "color", "Text colour of idle menu bar items", "colors.text-muted"}, &applyOptColor<&Theme::menuBar, &MenuBarTokens::text>},
    {{"menu-bar", "hover-text", "color", "Text colour of a hovered menu bar item", "colors.text"}, &applyOptColor<&Theme::menuBar, &MenuBarTokens::hoverText>},
    {{"menu-bar", "active-text", "color", "Text colour of an open or pressed menu bar item", "colors.text"}, &applyOptColor<&Theme::menuBar, &MenuBarTokens::activeText>},
    {{"menu-bar", "hover-background", "color", "Pill background of a hovered menu bar item", "colors.surface"}, &applyOptColor<&Theme::menuBar, &MenuBarTokens::hoverBackground>},
    {{"menu-bar", "active-background", "color", "Pill background of an open or pressed menu bar item", "colors.border"}, &applyOptColor<&Theme::menuBar, &MenuBarTokens::activeBackground>},
    {{"menu-bar", "mnemonic", "color", "Access-key hint (letter and short underline) shown while Alt is held", "colors.accent"}, &applyOptColor<&Theme::menuBar, &MenuBarTokens::mnemonic>},
    {{"menu-bar", "item-radius", "number (px)", "Corner radius of menu bar item pills, 0 to 32", "layout.radius"}, &applyOptNumber<&Theme::menuBar, &MenuBarTokens::itemRadius, 0, 320>},
    {{"menu-bar", "item-padding-horizontal", "number (px)", "Horizontal space inside each menu bar item pill, 0 to 32", "layout.spacing"}, &applyOptNumber<&Theme::menuBar, &MenuBarTokens::itemPaddingHorizontal, 0, 320>},
    {{"menu-bar", "item-padding-vertical", "number (px)", "Vertical space inside each menu bar item pill, 0 to 32", "4"}, &applyOptNumber<&Theme::menuBar, &MenuBarTokens::itemPaddingVertical, 0, 320>},
    {{"menu-bar", "font-family", "string", "Font family of the menu bar; \"\" = UI font", "\"\""}, &applyOptString<&Theme::menuBar, &MenuBarTokens::fontFamily>},
    {{"menu-bar", "font-scale", "number", "Font size of the menu bar relative to the UI font, 0.5 to 2", "1"}, &applyOptNumber<&Theme::menuBar, &MenuBarTokens::fontScale, 5, 20>},
    {{"switch", "track", "color", "Track of a toggle switch that is off", "colors.border"}, &applyOptColor<&Theme::toggleSwitch, &SwitchTokens::track>},
    {{"switch", "checked-track", "color", "Track of a toggle switch that is on", "colors.accent"}, &applyOptColor<&Theme::toggleSwitch, &SwitchTokens::checkedTrack>},
    {{"switch", "knob", "color", "Knob of a toggle switch that is off", "colors.background"}, &applyOptColor<&Theme::toggleSwitch, &SwitchTokens::knob>},
    {{"switch", "checked-knob", "color", "Knob of a toggle switch that is on", "colors.background"}, &applyOptColor<&Theme::toggleSwitch, &SwitchTokens::checkedKnob>},
    {{"switch", "border", "color", "Border of the track of a toggle switch", "colors.border"}, &applyOptColor<&Theme::toggleSwitch, &SwitchTokens::border>},
    {{"switch", "border-width", "number (px)", "Border width of the track of a toggle switch, 0 to 8", "0"}, &applyOptNumber<&Theme::toggleSwitch, &SwitchTokens::borderWidth, 0, 80>},
    {{"switch", "width", "number (px)", "Width of a toggle switch, 16 to 128", "36"}, &applyOptNumber<&Theme::toggleSwitch, &SwitchTokens::width, 160, 1280>},
    {{"switch", "height", "number (px)", "Height of a toggle switch, 8 to 64", "20"}, &applyOptNumber<&Theme::toggleSwitch, &SwitchTokens::height, 80, 640>},
    {{"switch", "radius", "number (px)", "Corner radius of the track of a toggle switch; the knob is rounded alike, 0 to 32", "10"}, &applyOptNumber<&Theme::toggleSwitch, &SwitchTokens::radius, 0, 320>},
    {{"switch", "knob-margin", "number (px)", "Space between the knob and the edge of the track, 0 to 16", "2"}, &applyOptNumber<&Theme::toggleSwitch, &SwitchTokens::knobMargin, 0, 160>},
    {{"settings-section", "text", "color", "Section headings of the settings flyout", "colors.accent"}, &applyOptColor<&Theme::settingsSection, &SettingsSectionTokens::text>},
    {{"settings-section", "weight", "number", "Font weight of the section headings, 100 to 900", "600"}, &applyOptNumber<&Theme::settingsSection, &SettingsSectionTokens::weight, 1000, 9000>},
    {{"settings-section", "rule", "color", "Line to the right of a section heading", "colors.border"}, &applyOptColor<&Theme::settingsSection, &SettingsSectionTokens::rule>},
    {{"settings-section", "rule-width", "number (px)", "Thickness of the line, 0 to 8", "1"}, &applyOptNumber<&Theme::settingsSection, &SettingsSectionTokens::ruleWidth, 0, 80>},
    {{"settings-section", "rule-gap", "number (px)", "Space between a section heading and its line, 0 to 64", "layout.spacing"}, &applyOptNumber<&Theme::settingsSection, &SettingsSectionTokens::ruleGap, 0, 640>},
    {{"task", "background", "color", "Inside of an unchecked task box", "colors.background"}, &applyOptColor<&Theme::task, &TaskTokens::background>},
    {{"task", "border", "color", "Border of an unchecked task box", "colors.text-muted"}, &applyOptColor<&Theme::task, &TaskTokens::border>},
    {{"task", "checked-background", "color", "Inside of a checked task box", "colors.accent"}, &applyOptColor<&Theme::task, &TaskTokens::checkedBackground>},
    {{"task", "checked-border", "color", "Border of a checked task box", "task.checked-background"}, &applyOptColor<&Theme::task, &TaskTokens::checkedBorder>},
    {{"task", "check", "color", "Tick in a checked task box", "colors.background"}, &applyOptColor<&Theme::task, &TaskTokens::check>},
    {{"task", "border-width", "number (px)", "Border width of the box (and thickness of the tick), 0 to 8", "1.5"}, &applyOptNumber<&Theme::task, &TaskTokens::borderWidth, 0, 80>},
    {{"task", "radius", "number (px)", "Corner radius of the box, 0 to 16", "3"}, &applyOptNumber<&Theme::task, &TaskTokens::radius, 0, 160>},
    {{"task", "scale", "number", "Side of the box relative to the ascent of the text, 0.5 to 2", "0.9"}, &applyOptNumber<&Theme::task, &TaskTokens::scale, 5, 20>},
    {{"task", "gap", "number (px)", "Space between the box and the text, 0 to 32", "6"}, &applyOptNumber<&Theme::task, &TaskTokens::gap, 0, 320>},
    {{"task", "done-text", "color", "Text of a checked task item", "colors.text-muted"}, &applyOptColor<&Theme::task, &TaskTokens::doneText>},
    {{"task", "done-strikethrough", "number", "1 = a line through the text of a checked task item, 0 = none", "1"}, &applyOptNumber<&Theme::task, &TaskTokens::doneStrikethrough, 0, 10>},
    {{"list", "indent", "number", "Space before a top-level list item, in average character widths of the editor font, 0 to 8", "2"}, &applyOptNumber<&Theme::list, &ListTokens::indent, 0, 80>},
};
// clang-format on

const Token* findToken(std::string_view section, std::string_view key) {
    for (const auto& t : kTokens) {
        if (t.info.section == section && t.info.key == key) {
            return &t;
        }
    }
    return nullptr;
}

bool knownSection(std::string_view s) {
    for (const auto& t : kTokens) {
        if (!t.info.section.empty() && t.info.section == s) {
            return true;
        }
    }
    return false;
}

/// Locale-independent "[-+]digits[.digits]" (std::from_chars for double is missing in older libc++).
std::optional<double> parseDecimal(std::string_view t) {
    std::size_t i = 0;
    bool negative = false;
    if (i < t.size() && (t[i] == '-' || t[i] == '+')) {
        negative = t[i] == '-';
        ++i;
    }
    double value = 0;
    std::size_t digits = 0;
    while (i < t.size() && t[i] >= '0' && t[i] <= '9') {
        value = value * 10 + (t[i] - '0');
        ++i;
        ++digits;
    }
    if (i < t.size() && t[i] == '.') {
        ++i;
        double scale = 0.1;
        while (i < t.size() && t[i] >= '0' && t[i] <= '9') {
            value += (t[i] - '0') * scale;
            scale /= 10;
            ++i;
            ++digits;
        }
    }
    if (digits == 0 || i != t.size() || digits > 15) {
        return std::nullopt;
    }
    return negative ? -value : value;
}

bool isKeyChar(char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-';
}
bool isBlank(char c) {
    return c == ' ' || c == '\t';
}

class Parser {
public:
    Parser(std::string_view src, Theme& theme) : src_(src), theme_(theme) {}

    void run() {
        std::size_t lineNo = 0;
        std::size_t pos = 0;
        while (pos <= src_.size()) {
            ++lineNo;
            const std::size_t nl = src_.find('\n', pos);
            std::string_view line = src_.substr(pos, nl == std::string_view::npos ? std::string_view::npos : nl - pos);
            if (!line.empty() && line.back() == '\r') {
                line.remove_suffix(1);
            }
            parseLine(line, lineNo);
            if (nl == std::string_view::npos) {
                break;
            }
            pos = nl + 1;
        }
    }

    std::vector<ThemeDiagnostic> diagnostics;
    std::set<std::string> seen;

private:
    void error(std::size_t line, std::size_t col0, std::string msg) {
        diagnostics.push_back({line, col0 + 1, std::move(msg)});
    }

    static std::size_t skipBlanks(std::string_view l, std::size_t i) {
        while (i < l.size() && isBlank(l[i])) {
            ++i;
        }
        return i;
    }

    bool expectLineEnd(std::string_view l, std::size_t i, std::size_t lineNo) {
        i = skipBlanks(l, i);
        if (i < l.size() && l[i] != '#') {
            error(lineNo, i, "unexpected text; expected end of line or a comment");
            return false;
        }
        return true;
    }

    void parseLine(std::string_view l, std::size_t lineNo) {
        std::size_t i = skipBlanks(l, 0);
        if (i >= l.size() || l[i] == '#') {
            return;
        }
        if (l[i] == '[') {
            const std::size_t close = l.find(']', i);
            if (close == std::string_view::npos) {
                error(lineNo, i, "missing ']' after section name");
                return;
            }
            const std::string_view name = l.substr(i + 1, close - i - 1);
            if (!knownSection(name)) {
                error(lineNo, i + 1, "unknown section [" + std::string(name) + "]");
                section_ = "\x01";  // keys below are reported once via the section error
                return;
            }
            section_ = std::string(name);
            expectLineEnd(l, close + 1, lineNo);
            return;
        }
        const std::size_t keyStart = i;
        while (i < l.size() && isKeyChar(l[i])) {
            ++i;
        }
        if (i == keyStart) {
            error(lineNo, i, "expected a key, a [section] or a comment");
            return;
        }
        const std::string_view key = l.substr(keyStart, i - keyStart);
        i = skipBlanks(l, i);
        if (i >= l.size() || l[i] != '=') {
            error(lineNo, i, "expected '=' after key '" + std::string(key) + "'");
            return;
        }
        i = skipBlanks(l, i + 1);
        const std::size_t valueStart = i;
        Value value;
        if (i < l.size() && l[i] == '"') {
            std::string s;
            ++i;
            bool closed = false;
            while (i < l.size()) {
                const char c = l[i++];
                if (c == '"') {
                    closed = true;
                    break;
                }
                if (c == '\\' && i < l.size() && (l[i] == '"' || l[i] == '\\')) {
                    s.push_back(l[i++]);
                } else {
                    s.push_back(c);
                }
            }
            if (!closed) {
                error(lineNo, valueStart, "missing closing '\"'");
                return;
            }
            value = std::move(s);
        } else {
            std::size_t end = i;
            while (end < l.size() && !isBlank(l[end]) && l[end] != '#') {
                ++end;
            }
            const std::string_view text = l.substr(i, end - i);
            const auto number = parseDecimal(text);
            if (!number) {
                error(lineNo, valueStart,
                      text.empty() ? "expected a value" : "expected a number or a string in double quotes");
                return;
            }
            value = *number;
            i = end;
        }
        if (!expectLineEnd(l, i, lineNo)) {
            return;
        }
        if (section_ == "\x01") {
            return;
        }
        const Token* token = findToken(section_, key);
        const std::string full = section_.empty() ? std::string(key) : section_ + "." + std::string(key);
        if (!token) {
            error(lineNo, keyStart, "unknown key '" + full + "'");
            return;
        }
        if (!seen.insert(full).second) {
            error(lineNo, keyStart, "duplicate key '" + full + "'");
            return;
        }
        if (auto err = token->apply(theme_, value)) {
            error(lineNo, valueStart, full + ": " + *err);
        }
    }

    std::string_view src_;
    Theme& theme_;
    std::string section_;
};

// clang-format off
constexpr std::string_view kLight = R"(# hitokoto built-in light theme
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
)";

constexpr std::string_view kDark = R"(# hitokoto built-in dark theme
name = "hitokoto Dark"
base = "dark"

[colors]
primary        = "#8b7dff"
secondary      = "#2cc5bd"
accent         = "#8b7dff"
background     = "#1e1f22"
surface        = "#2a2c31"
border         = "#3a3d44"
text           = "#e4e5e9"
text-muted     = "#9a9ca5"
selection      = "#463d8f"
selection-text = "#ffffff"
marker         = "#7c7f88"
bullet         = "#8b7dff"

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
)";
// clang-format on

std::optional<ColorScheme> declaredBase(std::string_view source) {
    // Cheap scan for a top-level `base = "..."` line; full validation happens in parseTheme.
    std::size_t pos = 0;
    while (pos < source.size()) {
        const std::size_t nl = source.find('\n', pos);
        std::string_view l = source.substr(pos, nl == std::string_view::npos ? std::string_view::npos : nl - pos);
        std::size_t i = 0;
        while (i < l.size() && isBlank(l[i]))
            ++i;
        l.remove_prefix(i);
        if (!l.empty() && l.front() == '[') {
            return std::nullopt;  // top-level keys must come before the first section
        }
        if (l.substr(0, 4) == "base") {
            if (l.find("\"dark\"") != std::string_view::npos)
                return ColorScheme::Dark;
            if (l.find("\"light\"") != std::string_view::npos)
                return ColorScheme::Light;
        }
        if (nl == std::string_view::npos)
            break;
        pos = nl + 1;
    }
    return std::nullopt;
}

Theme mustParse(std::string_view source) {
    auto r = parseTheme(source, Theme{}, true);
    if (!r.theme) {
        std::abort();
    }
    return *r.theme;
}

}  // namespace

std::string Color::toHex() const {
    char buf[10];
    if (a == 255) {
        std::snprintf(buf, sizeof buf, "#%02x%02x%02x", r, g, b);
    } else {
        std::snprintf(buf, sizeof buf, "#%02x%02x%02x%02x", r, g, b, a);
    }
    return buf;
}

std::string ThemeDiagnostic::toString() const {
    return "line " + std::to_string(line) + ", column " + std::to_string(column) + ": " + message;
}

std::span<const ThemeTokenInfo> themeTokens() {
    static const std::vector<ThemeTokenInfo> infos = [] {
        std::vector<ThemeTokenInfo> v;
        for (const auto& t : kTokens)
            v.push_back(t.info);
        return v;
    }();
    return infos;
}

ThemeParseResult parseTheme(std::string_view source, const Theme& base, bool requireAllTokens) {
    Theme theme = base;
    Parser parser(source, theme);
    parser.run();
    ThemeParseResult result;
    result.diagnostics = std::move(parser.diagnostics);
    if (requireAllTokens) {
        for (const auto& t : kTokens) {
            if (!t.info.fallback.empty()) {
                continue;  // element tokens may stay unset (ADR 0004)
            }
            const std::string full = t.info.section.empty()
                                         ? std::string(t.info.key)
                                         : std::string(t.info.section) + "." + std::string(t.info.key);
            if (!parser.seen.contains(full)) {
                result.diagnostics.push_back({0, 0, "missing token '" + full + "'"});
            }
        }
    }
    if (result.diagnostics.empty()) {
        result.theme = std::move(theme);
    }
    return result;
}

CodeStyle codeBlockStyle(const Theme& t) {
    const CodeTokens& c = t.codeBlock;
    const Color marker = c.marker.value_or(t.marker);
    return {
        .background = c.background.value_or(t.surface),
        .text = c.text.value_or(t.text),
        .border = c.border.value_or(t.border),
        .marker = marker,
        .borderWidth = c.borderWidth.value_or(0),
        .radius = c.radius.value_or(t.radius),
        .padding = c.padding.value_or(t.spacing),
        .fontScale = c.fontScale.value_or(1),
        .fontFamily = c.fontFamily.value_or(""),
        .margin = c.margin.value_or(3),
        .badgeText = c.badgeText.value_or(marker),
        .badgeFontFamily = c.badgeFontFamily.value_or(""),
        .badgeFontScale = c.badgeFontScale.value_or(1),
    };
}

CodeStyle inlineCodeStyle(const Theme& t) {
    const CodeStyle block = codeBlockStyle(t);
    const CodeTokens& c = t.inlineCode;
    return {
        .background = c.background.value_or(block.background),
        .text = c.text.value_or(block.text),
        .border = c.border.value_or(block.border),
        .marker = c.marker.value_or(t.marker),
        .borderWidth = c.borderWidth.value_or(0),
        .radius = c.radius.value_or(block.radius),
        .padding = c.padding.value_or(2),
        .fontScale = c.fontScale.value_or(1),
        .fontFamily = c.fontFamily.value_or(block.fontFamily),
        // Code block only (S021).
        .margin = 0,
        .badgeText = {},
        .badgeFontFamily = "",
        .badgeFontScale = 1,
    };
}

EmphasisStyle emphasisStyle(const Theme& t) {
    const EmphasisTokens& e = t.emphasis;
    return {
        .boldWeight = static_cast<int>(e.boldWeight.value_or(700)),
        .boldText = e.boldText,
        .italicText = e.italicText,
        .strikethroughText = e.strikethroughText,
        .marker = e.marker.value_or(t.marker),
    };
}

TableStyle tableStyle(const Theme& t) {
    const TableTokens& tb = t.table;
    const Color bg = tb.background.value_or(t.background);
    const Color txt = tb.text.value_or(t.text);
    return {
        .background = bg,
        .headerBackground = tb.headerBackground.value_or(t.surface),
        .stripeBackground = tb.stripeBackground.value_or(bg),
        .text = txt,
        .headerText = tb.headerText.value_or(txt),
        .border = tb.border.value_or(t.border),
        .selectionBackground = tb.selectionBackground.value_or(t.selection),
        .selectionText = tb.selectionText.value_or(t.selectionText),
        .currentBackground = tb.currentBackground.value_or(Color{t.selection.r, t.selection.g, t.selection.b, 60}),
        .selectPointerFill = tb.selectPointerFill.value_or(Color{0, 0, 0, 255}),
        .selectPointerOutline = tb.selectPointerOutline.value_or(Color{255, 255, 255, 255}),
        .headerWeight = static_cast<int>(tb.headerWeight.value_or(t.headingWeight)),
        .borderWidth = tb.borderWidth.value_or(1),
        .radius = tb.radius.value_or(t.radius),
        .padding = tb.padding.value_or(t.spacing),
        .fontScale = tb.fontScale.value_or(1),
        .fontFamily = tb.fontFamily.value_or(""),
    };
}

EscapeStyle escapeStyle(const Theme& t) {
    return {
        .marker = t.escape.marker.value_or(t.marker),
    };
}

LinkStyle linkStyle(const Theme& t) {
    return {
        .text = t.link.text.value_or(t.accent),
        .marker = t.link.marker.value_or(t.marker),
    };
}

MathStyle mathStyle(const Theme& t) {
    return {
        .text = t.math.text.value_or(t.text),
        .marker = t.math.marker.value_or(t.marker),
        .error = t.math.error.value_or(t.accent),
        .fontFamily = t.math.fontFamily.value_or(""),
        .fontScale = t.math.fontScale.value_or(1.0),
        .displayBackground = t.math.displayBackground.value_or(t.background),
        .displayBorder = t.math.displayBorder.value_or(t.border),
        .displayBorderWidth = t.math.displayBorderWidth.value_or(0),
        .displayRadius = t.math.displayRadius.value_or(t.radius),
        .displayPadding = t.math.displayPadding.value_or(t.spacing),
        .displayMargin = t.math.displayMargin.value_or(3),
    };
}

ThematicBreakStyle thematicBreakStyle(const Theme& t) {
    const ThematicBreakTokens& b = t.thematicBreak;
    return {
        .border = b.border.value_or(t.border),
        .borderWidth = b.borderWidth.value_or(1),
        .margin = b.margin.value_or(0),
        .marker = b.marker.value_or(t.marker),
    };
}

ParagraphStyle paragraphStyle(const Theme& t) {
    return {.spacing = t.paragraph.spacing};
}

OrderedListStyle orderedListStyle(const Theme& t) {
    const OrderedListTokens& o = t.orderedList;
    return {
        .text = o.text.value_or(t.bullet),
        .marker = o.marker.value_or(t.marker),
        .weight = static_cast<int>(o.weight.value_or(400)),
        .fontFamily = o.fontFamily.value_or(t.editorFontFamily),
        .rightAlign = o.rightAlign.value_or(1) >= 0.5,
    };
}

PropertiesStyle propertiesStyle(const Theme& t) {
    const PropertiesTokens& p = t.properties;
    const Color background = p.background.value_or(t.background);
    const Color text = p.text.value_or(t.text);
    const Color unsupported = p.unsupportedText.value_or(t.accent);
    return {
        .background = background,
        .text = text,
        .keyText = p.keyText.value_or(t.textMuted),
        .titleText = p.titleText.value_or(t.textMuted),
        .icon = p.icon.value_or(t.textMuted),
        .unsupportedText = unsupported,
        .badgeText = p.badgeText.value_or(unsupported),
        .checkbox = p.checkbox.value_or(t.accent),
        .checkboxBackground = p.checkboxBackground.value_or(background),
        .chipBackground = p.chipBackground.value_or(t.surface),
        .chipText = p.chipText.value_or(text),
        .chipBorder = p.chipBorder.value_or(t.border),
        .border = p.border.value_or(t.border),
        .editorBackground = p.editorBackground.value_or(background),
        .editorText = p.editorText.value_or(text),
        .editorBorder = p.editorBorder.value_or(t.border),
        .editorFocusBorder = p.editorFocusBorder.value_or(t.accent),
        .badgeFontScale = p.badgeFontScale.value_or(1),
        .badgeFontFamily = p.badgeFontFamily.value_or(""),
        .chipBorderWidth = p.chipBorderWidth.value_or(0),
        .chipRadius = p.chipRadius.value_or(t.radius),
        .chipPadding = p.chipPadding.value_or(4),
        .borderWidth = p.borderWidth.value_or(0),
        .radius = p.radius.value_or(t.radius),
        .padding = p.padding.value_or(t.spacing),
        .margin = p.margin.value_or(3),
        .rowSpacing = p.rowSpacing.value_or(2),
        .keyWidth = p.keyWidth.value_or(160),
        .fontScale = p.fontScale.value_or(1),
        .fontFamily = p.fontFamily.value_or(""),
        .editorBorderWidth = p.editorBorderWidth.value_or(1),
        .editorRadius = p.editorRadius.value_or(t.radius),
        .editorPadding = p.editorPadding.value_or(4),
    };
}

ToolbarStyle toolbarStyle(const Theme& t) {
    const ToolbarTokens& tb = t.toolbar;
    return {
        .background = tb.background.value_or(t.surface),
        .border = tb.border.value_or(t.border),
        .icon = tb.icon.value_or(t.text),
        .hoverBackground = tb.hoverBackground.value_or(t.border),
        .activeBackground = tb.activeBackground.value_or(t.accent),
        .activeIcon = tb.activeIcon.value_or(t.background),
        .borderWidth = tb.borderWidth.value_or(1),
        .radius = tb.radius.value_or(t.radius),
        .padding = tb.padding.value_or(4),
        .spacing = tb.spacing.value_or(4),
        .margin = tb.margin.value_or(12),
        .buttonSize = tb.buttonSize.value_or(28),
        .buttonRadius = tb.buttonRadius.value_or(t.radius),
    };
}

FindStyle findStyle(const Theme& t) {
    const FindTokens& f = t.find;
    const bool dark = t.scheme == ColorScheme::Dark;
    // S028: fixed highlight colours per built-in base, text colours fixed so the contrast holds
    // whatever a theme sets for colors.text.
    const Color noMatch = dark ? Color{0x5c, 0x2b, 0x2e, 255} : Color{0xf8, 0xd7, 0xda, 255};
    const Color current = dark ? Color{0xc9, 0x9a, 0x06, 255} : Color{0xff, 0xd4, 0x3b, 255};
    const Color match = dark ? Color{0x5c, 0x4a, 0x12, 255} : Color{0xff, 0xf3, 0xbf, 255};
    const Color darkText{0x1a, 0x1a, 0x1a, 255};
    const Color lightText{0xf1, 0xf1, 0xf1, 255};
    return {
        .background = f.background.value_or(t.surface),
        .border = f.border.value_or(t.border),
        .text = f.text.value_or(t.textMuted),
        .fieldBackground = f.fieldBackground.value_or(t.background),
        .fieldText = f.fieldText.value_or(t.text),
        .fieldBorder = f.fieldBorder.value_or(t.border),
        .fieldFocusBorder = f.fieldFocusBorder.value_or(t.primary),
        .noMatchBackground = f.noMatchBackground.value_or(noMatch),
        .icon = f.icon.value_or(t.text),
        .hoverBackground = f.hoverBackground.value_or(t.border),
        .activeBackground = f.activeBackground.value_or(t.selection),
        .activeIcon = f.activeIcon.value_or(t.selectionText),
        .currentBackground = f.currentBackground.value_or(current),
        .currentText = f.currentText.value_or(darkText),
        .matchBackground = f.matchBackground.value_or(match),
        .matchText = f.matchText.value_or(dark ? lightText : darkText),
        .borderWidth = f.borderWidth.value_or(1),
        .padding = f.padding.value_or(t.spacing),
        .spacing = f.spacing.value_or(t.spacing),
        .fontScale = f.fontScale.value_or(1),
        .fieldBorderWidth = f.fieldBorderWidth.value_or(1),
        .fieldRadius = f.fieldRadius.value_or(t.radius),
        .buttonSize = f.buttonSize.value_or(24),
        .buttonRadius = f.buttonRadius.value_or(t.radius),
        .fontFamily = f.fontFamily.value_or(""),
    };
}

MenuBarStyle menuBarStyle(const Theme& t) {
    const MenuBarTokens& mb = t.menuBar;
    return {
        .background = mb.background.value_or(t.background),
        .border = mb.border.value_or(t.border),
        .text = mb.text.value_or(t.textMuted),
        .hoverText = mb.hoverText.value_or(t.text),
        .activeText = mb.activeText.value_or(t.text),
        .hoverBackground = mb.hoverBackground.value_or(t.surface),
        .activeBackground = mb.activeBackground.value_or(t.border),
        .mnemonic = mb.mnemonic.value_or(t.accent),
        .borderWidth = mb.borderWidth.value_or(0),
        .padding = mb.padding.value_or(6),
        .spacing = mb.spacing.value_or(4),
        .itemRadius = mb.itemRadius.value_or(t.radius),
        .itemPaddingHorizontal = mb.itemPaddingHorizontal.value_or(t.spacing),
        .itemPaddingVertical = mb.itemPaddingVertical.value_or(4),
        .fontScale = mb.fontScale.value_or(1),
        .fontFamily = mb.fontFamily.value_or(""),
    };
}

SwitchStyle switchStyle(const Theme& t) {
    const SwitchTokens& sw = t.toggleSwitch;
    return {
        .track = sw.track.value_or(t.border),
        .checkedTrack = sw.checkedTrack.value_or(t.accent),
        .knob = sw.knob.value_or(t.background),
        .checkedKnob = sw.checkedKnob.value_or(t.background),
        .border = sw.border.value_or(t.border),
        .borderWidth = sw.borderWidth.value_or(0),
        .width = sw.width.value_or(36),
        .height = sw.height.value_or(20),
        .radius = sw.radius.value_or(10),
        .knobMargin = sw.knobMargin.value_or(2),
    };
}

SettingsSectionStyle settingsSectionStyle(const Theme& t) {
    const SettingsSectionTokens& ss = t.settingsSection;
    return {
        .text = ss.text.value_or(t.accent),
        .rule = ss.rule.value_or(t.border),
        .weight = static_cast<int>(ss.weight.value_or(600)),
        .ruleWidth = ss.ruleWidth.value_or(1),
        .ruleGap = ss.ruleGap.value_or(t.spacing),
    };
}

TaskStyle taskStyle(const Theme& t) {
    const TaskTokens& k = t.task;
    const Color checkedBackground = k.checkedBackground.value_or(t.accent);
    return {
        .background = k.background.value_or(t.background),
        .border = k.border.value_or(t.textMuted),
        .checkedBackground = checkedBackground,
        .checkedBorder = k.checkedBorder.value_or(checkedBackground),
        .check = k.check.value_or(t.background),
        .doneText = k.doneText.value_or(t.textMuted),
        .borderWidth = k.borderWidth.value_or(1.5),
        .radius = k.radius.value_or(3),
        .scale = k.scale.value_or(0.9),
        .gap = k.gap.value_or(6),
        .doneStrikethrough = k.doneStrikethrough.value_or(1) >= 0.5,
    };
}

ListStyle listStyle(const Theme& t) {
    return {.indent = t.list.indent.value_or(2)};
}

std::string_view builtinThemeSource(ColorScheme scheme) {
    return scheme == ColorScheme::Dark ? kDark : kLight;
}

const Theme& builtinTheme(ColorScheme scheme) {
    // The built-in sources are part of the program; a parse failure is a bug caught by the tests.
    static const Theme light = mustParse(kLight);
    static const Theme dark = mustParse(kDark);
    return scheme == ColorScheme::Dark ? dark : light;
}

ThemeLoadResult loadTheme(std::string_view userSource, ColorScheme systemScheme) {
    const ColorScheme baseScheme = declaredBase(userSource).value_or(systemScheme);
    Theme base = builtinTheme(baseScheme);
    base.name = "Custom";
    auto parsed = parseTheme(userSource, base);
    ThemeLoadResult r;
    if (parsed.theme) {
        r.theme = std::move(*parsed.theme);
    } else {
        r.theme = builtinTheme(systemScheme);
        r.usedFallback = true;
        r.diagnostics = std::move(parsed.diagnostics);
    }
    return r;
}

}  // namespace hitokoto::core
