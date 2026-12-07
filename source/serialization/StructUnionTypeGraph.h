// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "slang/ast/types/Type.h"

namespace slang::serialization::detail {

// Validate the relation between the separately persisted Scope member list and
// unpacked field array, after parent links have been published. No type binding.
SLANG_EXPORT bool validateStructUnionMembers(const ast::Type& type,
                                             uint64_t maxMembers = 1'000'000);

} // namespace slang::serialization::detail
