// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "RecordReader.h"
#include "References.h"

namespace slang::serialization::detail {

// Validate canonical self and local inheritance/interface edges. Builtin and external
// class targets require typed receiving-context and cross-provider validation separately.
SLANG_EXPORT nonstd::expected<void, std::string> validateClassTypeLinks(
    const RecordTableView& view, std::span<const BuiltinReference> builtins = {},
    uint64_t maxNodes = 1'000'000, uint64_t maxEntries = 8'000'000, uint64_t maxDepth = 1024);

} // namespace slang::serialization::detail
