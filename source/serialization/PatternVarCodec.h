// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "PatternVarRecords.h"
#include "VariableCodec.h"

namespace slang::serialization::detail {

struct SLANG_EXPORT PatternVarSnapshotAccess {
    static nonstd::expected<ast::PatternVarSymbol*, std::string> allocate(
        ast::Compilation& compilation);
};

SLANG_EXPORT nonstd::expected<PatternVarPayload, std::string> capturePatternVar(
    const ast::Compilation& compilation, const ast::PatternVarSymbol& variable,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::DeclaredType&)> declaredType,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxEntries = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);
SLANG_EXPORT nonstd::expected<void, std::string> restorePatternVar(
    ast::Compilation& compilation, ast::PatternVarSymbol& target, const PatternVarPayload& value,
    const SymbolRestoreContext& context, std::span<const BuiltinReference> builtins = {},
    uint64_t maxEntries = 1'000'000, uint64_t maxNameBytes = uint64_t(1) << 30);

} // namespace slang::serialization::detail
