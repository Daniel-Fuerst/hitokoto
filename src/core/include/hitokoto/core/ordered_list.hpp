// SPDX-License-Identifier: GPL-3.0-or-later
// Ordered list items as lines (S053): the prefix of an item, its indentation, and renumbering the
// list an item belongs to.
#pragma once

#include "hitokoto/core/markdown.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace hitokoto::core {

struct OrderedLineInfo {
    std::uint32_t column = 0;        ///< column of the first digit (a tab advances to the next multiple of 4)
    Span digits;                     ///< the number as written
    std::uint32_t number = 0;        ///< its value (at most 9 digits, CommonMark 5.2)
    char16_t delimiter = 0;          ///< '.' or ')'
    std::uint32_t prefixLength = 0;  ///< up to the content, blanks after the delimiter included
    bool isEmpty = false;            ///< nothing but blanks after the delimiter
    friend bool operator==(const OrderedLineInfo&, const OrderedLineInfo&) = default;
};

/// If `line` is an ordered list item, returns its prefix information; else nullopt.
[[nodiscard]] std::optional<OrderedLineInfo> parseOrderedLine(std::u16string_view line);

/// The prefix Enter writes for the item after `info` on `line`: the same indentation, the next
/// number, the same delimiter and the same blanks after it (at least one).
[[nodiscard]] std::u16string nextOrderedPrefix(std::u16string_view line, const OrderedLineInfo& info);

/// One number to rewrite: replace `digits` on line `line` by `text`.
struct NumberEdit {
    std::size_t line = 0;
    Span digits;
    std::u16string text;
    friend bool operator==(const NumberEdit&, const NumberEdit&) = default;
};

/// The edits that number the list holding the item on line `index` without gaps: its first item
/// keeps its number (the start), each next item gets one more (S053, decision 4). A list is the run
/// of items at the item's column with its delimiter, and the blank or further indented lines
/// between them. With `restart`, the first item gets the number 1. Empty if `index` is no item.
[[nodiscard]] std::vector<NumberEdit> renumberOrderedList(const LineAt& lineAt, std::size_t index,
                                                          bool restart = false);

/// What happened to the item on line `index` before the lists around it are renumbered.
enum class ReindentKind : std::uint8_t {
    Indented,   ///< moved to a deeper column (Tab): it starts at 1 if it is the first of its new list
    Outdented,  ///< moved to a shallower column (Shift+Tab, Enter on an empty nested item): the items
                ///< that followed it at the old column start a nested list at 1
    Removed,    ///< its marker was removed (Enter on an empty top-level item)
};

/// The edits that renumber the list the item on line `index` is in now and the list it left at
/// `oldColumn` with `delimiter` (S053, decisions 4 and 5).
[[nodiscard]] std::vector<NumberEdit> renumberAfterReindent(const LineAt& lineAt, std::size_t index,
                                                            std::uint32_t oldColumn, char16_t delimiter,
                                                            ReindentKind kind);

/// The items of one list (decision 4) and the width of its widest number (decision 8).
struct OrderedListExtent {
    std::vector<std::size_t> items;  ///< its item lines, top to bottom
    std::uint32_t column = 0;        ///< column of the first digit of every item
    char16_t delimiter = 0;
    std::uint8_t digits = 0;  ///< digits of its widest number
};

/// The list that holds the item on line `index`; nullopt if that line is no ordered item.
[[nodiscard]] std::optional<OrderedListExtent> orderedListExtent(const LineAt& lineAt, std::size_t index);

/// The lists an edit of lines `first` to `last` may have changed (decision 8): the edited lines
/// that are items, and above and below the edit, at each column, the nearest item whose list the
/// lines between do not end, within `limit` lines each way. Sorted, each line once.
[[nodiscard]] std::vector<std::size_t> orderedListsAround(const LineAt& lineAt, std::size_t first, std::size_t last,
                                                          std::size_t limit);

}  // namespace hitokoto::core
