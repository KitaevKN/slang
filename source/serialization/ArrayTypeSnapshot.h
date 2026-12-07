// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "TypeSnapshot.h"

#include "slang/ast/types/AllTypes.h"

namespace slang::serialization::detail {

struct ArrayTypeSnapshot {
    struct Packed {
        ConstantRange range{0, 0};
        bitwidth_t bitWidth = 0;
        bool isSigned = false;
        bool isFourState = false;
    };
    struct Fixed {
        ConstantRange range{0, 0};
        uint64_t selectableWidth = 0;
        uint64_t bitstreamWidth = 0;
    };
    struct Dynamic {};
    struct Open {
        bool isPacked = false;
    };
    struct Associative {
        const ast::Type* indexType = nullptr;
    };
    struct Queue {
        uint32_t maxBound = 0;
    };

    TypeSnapshot type;
    const ast::Type* elementType = nullptr;
    std::variant<Packed, Fixed, Dynamic, Open, Associative, Queue> state{Packed{}};
};

struct SLANG_EXPORT ArrayTypeSnapshotAccess {
    static bool isKind(ast::SymbolKind kind);
    static nonstd::expected<ArrayTypeSnapshot, std::string> capture(
        const ast::Compilation& compilation, const ast::Type& type);
    // Element type is an immutable constructor prerequisite. Canonical self,
    // mutable index type, dimensions and cached widths are fixed up separately.
    static nonstd::expected<ast::Type*, std::string> allocate(ast::Compilation& compilation,
                                                              ast::SymbolKind kind,
                                                              const ast::Type& elementType);
    static nonstd::expected<void, std::string> restore(ast::Compilation& compilation,
                                                       ast::Type& type,
                                                       const ArrayTypeSnapshot& snapshot);
};

} // namespace slang::serialization::detail
