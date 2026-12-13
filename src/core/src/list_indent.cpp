// SPDX-License-Identifier: GPL-3.0-or-later
#include "hitokoto/core/list_indent.hpp"

#include "hitokoto/core/bullet.hpp"
#include "hitokoto/core/ordered_list.hpp"

#include "block_rules.hpp"

namespace hitokoto::core {

std::optional<std::uint32_t> listIndentTarget(const BlockState& entering, std::u16string_view line, bool outdent) {
    if (entering.active() || (!parseBulletLine(line) && !parseOrderedLine(line))) {
        return std::nullopt;
    }
    const std::uint32_t indent = blocks::indentWidth(line);
    // The open items the item lies in are its ancestors; the next open one is its previous sibling
    // (its own children were closed by it), as the registry nests items (S055).
    const std::uint8_t within = entering.list.within(indent);
    std::optional<std::uint32_t> target;
    if (outdent && within > 0) {
        target = entering.list.markers[within - 1U];
    } else if (!outdent && within < entering.list.depth) {
        target = entering.list.contents[within];
    }
    if (target && *target == indent) {
        return std::nullopt;
    }
    return target;
}

std::u16string withIndent(std::u16string_view line, std::uint32_t column) {
    return std::u16string(column, u' ') + std::u16string(line.substr(blocks::firstNonBlank(line)));
}

}  // namespace hitokoto::core
