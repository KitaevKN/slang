// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "RecordReader.h"
#include "References.h"
#include "SyntaxGraph.h"

namespace slang::serialization::detail {

// Validate expression and pattern child edges and return record indices in child-before-parent
// order. Symbol and type references are resolved through the shared receiving table.
SLANG_EXPORT nonstd::expected<std::vector<size_t>, std::string> orderExpressionRecords(
    const RecordTableView& view, std::span<const BuiltinReference> builtins = {},
    const SyntaxGraphLimits& limits = {});

} // namespace slang::serialization::detail
