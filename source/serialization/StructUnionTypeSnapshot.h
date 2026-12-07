// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "TypeSnapshot.h"

#include "slang/ast/types/AllTypes.h"

namespace slang::serialization::detail {

struct StructUnionTypeSnapshot {
    struct Packed {
        bitwidth_t bitWidth = 0;
        bool isSigned = false;
        bool isFourState = false;
        bool isTagged = false;
        bool isSoft = false;
        uint32_t tagBits = 0;
    };
    struct Unpacked {
        uint64_t selectableWidth = 0;
        uint64_t bitstreamWidth = 0;
        bool isTagged = false;
        std::vector<const ast::FieldSymbol*> fields;
    };
    TypeSnapshot type;
    uint32_t systemId = 0;
    std::variant<Packed, Unpacked> state = Packed{};
};

// Scope members and parent/index links use the shared graph fixups. Allocation
// deliberately avoids consuming new nominal IDs or performing member type queries.
struct SLANG_EXPORT StructUnionTypeSnapshotAccess {
    static nonstd::expected<StructUnionTypeSnapshot, std::string> capture(
        const ast::Compilation& compilation, const ast::Type& type);
    static nonstd::expected<ast::Type*, std::string> allocate(ast::Compilation& compilation,
                                                              ast::SymbolKind kind);
    static nonstd::expected<void, std::string> restore(ast::Compilation& compilation,
                                                       ast::Type& type,
                                                       const StructUnionTypeSnapshot& snapshot);
};

} // namespace slang::serialization::detail
