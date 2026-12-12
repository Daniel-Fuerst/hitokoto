// SPDX-License-Identifier: GPL-3.0-or-later
// S055: where Tab and Shift+Tab move a list item (bullet, task or ordered item): to the content
// column of its previous sibling, or to the marker column of its parent.
#pragma once

#include "hitokoto/core/markdown.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace hitokoto::core {

/// The column Tab (or Shift+Tab, `outdent`) moves the marker of the list item `line` to, entered
/// with `entering` (the block state after the line above). Tab makes the item a child of its
/// previous sibling (the open item at its own depth), Shift+Tab a sibling of its parent. Nullopt if
/// `line` is no item, lies in a multi-line block, or has no previous sibling (Tab) or no parent
/// (Shift+Tab).
[[nodiscard]] std::optional<std::uint32_t> listIndentTarget(const BlockState& entering, std::u16string_view line,
                                                            bool outdent);

/// `line` with its leading spaces and tabs replaced by `column` spaces.
[[nodiscard]] std::u16string withIndent(std::u16string_view line, std::uint32_t column);

}  // namespace hitokoto::core
