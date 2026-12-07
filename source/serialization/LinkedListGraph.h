// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include <expected.hpp>
#include <span>
#include <string>
#include <string_view>

#include "slang/slang_export.h"

namespace slang::serialization::detail {

// Each index has at most one successor; SIZE_MAX terminates a chain. Shared tails
// are valid. Check cycles and longest depth without recursion or repeated traversal.
SLANG_EXPORT nonstd::expected<void, std::string> validateLinkedListGraph(
    std::span<const size_t> successors, uint64_t maxDepth, std::string_view name);

} // namespace slang::serialization::detail
