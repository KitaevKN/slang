// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "RecordReader.h"
#include "References.h"

namespace slang::serialization::detail {

// Validate local TypeAlias heads and ForwardingTypedef successors, without allocating
// native symbols or checking semantic compatibility of forward declarations. External
// edges terminate this pass and require provider kind / cross-provider cycle validation.
SLANG_EXPORT nonstd::expected<void, std::string> validateForwardingTypedefLinks(
    const RecordTableView& view, std::span<const BuiltinReference> builtins = {},
    uint64_t maxNodes = 1'000'000, uint64_t maxEntries = 8'000'000, uint64_t maxDepth = 1024);

} // namespace slang::serialization::detail
