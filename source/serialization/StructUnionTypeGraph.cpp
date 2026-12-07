// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "StructUnionTypeGraph.h"

#include "slang/ast/symbols/VariableSymbols.h"
#include "slang/ast/types/AllTypes.h"

namespace slang::serialization::detail {

bool validateStructUnionMembers(const ast::Type& type, uint64_t maxMembers) {
    using namespace ast;
    std::span<const FieldSymbol* const> fields;
    bool unpacked = false;
    switch (type.kind) {
        case SymbolKind::UnpackedStructType:
            fields = type.as<UnpackedStructType>().fields;
            unpacked = true;
            break;
        case SymbolKind::UnpackedUnionType:
            fields = type.as<UnpackedUnionType>().fields;
            unpacked = true;
            break;
        case SymbolKind::PackedStructType:
        case SymbolKind::PackedUnionType:
            break;
        default:
            return false;
    }
    auto& scope = type.as<Scope>();
    size_t index = 0;
    for (auto member = scope.getFirstMember(); member; member = member->getNextSibling()) {
        if (!maxMembers-- || member->getParentScope() != &scope)
            return false;
        auto field = member->as_if<FieldSymbol>();
        if (!field)
            continue;
        if (field->fieldIndex != index ||
            (unpacked && (index >= fields.size() || fields[index] != field)))
            return false;
        index++;
    }
    return !unpacked || fields.size() == index;
}

} // namespace slang::serialization::detail
