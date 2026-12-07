// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "RecordReader.h"
#include "References.h"

namespace slang::serialization::detail {

// Validate saved local alias targets. Pending syntax has no alias edge and remains
// available for normal compiler diagnostics. Builtin / external referent kinds and
// provider graph boundaries must also be validated by the receiving resolver.
SLANG_EXPORT nonstd::expected<void, std::string> validateNetTypeAliases(
    const RecordTableView& view, std::span<const BuiltinReference> builtins = {},
    uint64_t maxNodes = 1'000'000, uint64_t maxAttributes = 8'000'000, uint64_t maxDepth = 1024);

} // namespace slang::serialization::detail
