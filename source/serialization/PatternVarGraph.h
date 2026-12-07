// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "RecordReader.h"
#include "References.h"
#include "SyntaxGraph.h"

namespace slang::serialization::detail {

SLANG_EXPORT nonstd::expected<void, std::string> validatePatternVarLinks(
    const RecordTableView& view, std::span<const BuiltinReference> builtins = {},
    const SyntaxGraphLimits& limits = {});

} // namespace slang::serialization::detail
