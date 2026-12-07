// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "PatternVarCodec.h"

#include "slang/ast/Compilation.h"

namespace slang::ast {
PatternVarSymbol::PatternVarSymbol(RestoreTag) :
    TempVarSymbol(SymbolKind::PatternVar, "", {}, VariableLifetime::Automatic) {
}
} // namespace slang::ast

namespace slang::serialization::detail {

nonstd::expected<ast::PatternVarSymbol*, std::string> PatternVarSnapshotAccess::allocate(
    ast::Compilation& compilation) {
    if (compilation.isFrozen())
        return nonstd::make_unexpected("cannot allocate pattern variable in frozen compilation"s);
    void* memory = compilation.allocate(sizeof(ast::PatternVarSymbol),
                                        alignof(ast::PatternVarSymbol));
    return new (memory) ast::PatternVarSymbol(ast::PatternVarSymbol::RestoreTag{});
}

nonstd::expected<PatternVarPayload, std::string> capturePatternVar(
    const ast::Compilation& compilation, const ast::PatternVarSymbol& variable,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::DeclaredType&)> declaredType,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries, uint64_t maxNameBytes) {
    auto fields = captureVariableFields(compilation, variable, ast::SymbolKind::PatternVar, context,
                                        declaredType, builtins, maxEntries, maxNameBytes);
    if (!fields)
        return nonstd::make_unexpected(fields.error());
    PatternVarPayload result;
    static_cast<VariablePayload&>(result) = std::move(*fields);
    if (variable.nextTemp) {
        if (variable.nextTemp == &variable)
            return nonstd::make_unexpected("self-linked pattern variable"s);
        auto next = context.symbol(*variable.nextTemp);
        if (!next)
            return nonstd::make_unexpected(next.error());
        if (next->tag == ReferenceTag::Null)
            return nonstd::make_unexpected("missing next temporary variable reference"s);
        result.nextTemp = *next;
    }
    if (!validatePatternVarState(result, builtins))
        return nonstd::make_unexpected("invalid pattern variable capture references"s);
    return result;
}

nonstd::expected<void, std::string> restorePatternVar(ast::Compilation& compilation,
                                                      ast::PatternVarSymbol& target,
                                                      const PatternVarPayload& value,
                                                      const SymbolRestoreContext& context,
                                                      std::span<const BuiltinReference> builtins,
                                                      uint64_t maxEntries, uint64_t maxNameBytes) {
    if (compilation.isFrozen() || target.nextTemp || !validatePatternVarState(value, builtins))
        return nonstd::make_unexpected("invalid pattern variable restore state"s);
    const ast::TempVarSymbol* next = nullptr;
    if (value.nextTemp.tag != ReferenceTag::Null) {
        auto symbol = context.symbol(value.nextTemp);
        if (!symbol || symbol == &target)
            return nonstd::make_unexpected("invalid next temporary variable target"s);
        if (auto pattern = symbol->as_if<ast::PatternVarSymbol>())
            next = pattern;
        else if (auto iterator = symbol->as_if<ast::IteratorSymbol>())
            next = iterator;
        else
            return nonstd::make_unexpected("next temporary target has wrong symbol kind"s);
    }
    auto state = decodeVariableFieldsSnapshot(value, ast::SymbolKind::PatternVar, context, builtins,
                                              maxEntries, maxNameBytes);
    if (!state)
        return nonstd::make_unexpected(state.error());
    auto restored = restoreVariableFields(compilation, target, *state);
    if (!restored)
        return nonstd::make_unexpected(restored.error());
    target.nextTemp = next;
    return {};
}

} // namespace slang::serialization::detail
