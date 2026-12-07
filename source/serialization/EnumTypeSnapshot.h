// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "TypeSnapshot.h"

#include "slang/ast/types/AllTypes.h"

namespace slang::serialization::detail {

struct EnumTypeSnapshot {
    TypeSnapshot type;
    const ast::Type* baseType = nullptr;
    uint32_t systemId = 0;
    bitwidth_t bitWidth = 0;
    bool isSigned = false;
    bool isFourState = false;
};

// The immutable base reference is bound at allocation. Scope members, parent/index
// and the compilation's nominal-type counters are restored separately.
struct SLANG_EXPORT EnumTypeSnapshotAccess {
    static nonstd::expected<EnumTypeSnapshot, std::string> capture(
        const ast::Compilation& compilation, const ast::EnumType& type);
    static nonstd::expected<ast::EnumType*, std::string> allocate(ast::Compilation& compilation,
                                                                  const ast::Type& baseType);
    static nonstd::expected<void, std::string> restore(ast::Compilation& compilation,
                                                       ast::EnumType& type,
                                                       const EnumTypeSnapshot& snapshot);
};

} // namespace slang::serialization::detail
