// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ValueSymbolCodec.h"
#include "VariableRecords.h"

#include "slang/ast/symbols/VariableSymbols.h"

namespace slang::serialization::detail {

struct VariableFieldsSnapshot {
    SymbolSnapshot common;
    ast::VariableLifetime lifetime;
    bitmask<ast::VariableFlags> flags;
};

SLANG_EXPORT nonstd::expected<VariablePayload, std::string> captureVariableFields(
    const ast::Compilation& compilation, const ast::VariableSymbol& variable, ast::SymbolKind kind,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::DeclaredType&)> declaredType,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxEntries = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);

SLANG_EXPORT nonstd::expected<VariableFieldsSnapshot, std::string> decodeVariableFieldsSnapshot(
    const VariablePayload& value, ast::SymbolKind kind, const SymbolRestoreContext& context,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxEntries = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);

SLANG_EXPORT nonstd::expected<void, std::string> restoreVariableFields(
    ast::Compilation& compilation, ast::VariableSymbol& variable,
    const VariableFieldsSnapshot& state);

SLANG_EXPORT nonstd::expected<VariablePayload, std::string> captureVariable(
    const ast::Compilation& compilation, const ast::VariableSymbol& variable,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::DeclaredType&)> declaredType,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxEntries = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);

// Allocate the variable and restore common fields without resolving its type.
// Register value.declaredType as the returned symbol's embedded DeclaredType before
// applying the declared-type record. Parent/index come from scope restoration.
SLANG_EXPORT nonstd::expected<ast::VariableSymbol*, std::string> restoreVariable(
    ast::Compilation& compilation, const VariablePayload& value,
    const SymbolRestoreContext& context, std::span<const BuiltinReference> builtins = {},
    uint64_t maxEntries = 1'000'000, uint64_t maxNameBytes = uint64_t(1) << 30);

SLANG_EXPORT nonstd::expected<void, std::string> restoreVariable(
    ast::Compilation& compilation, ast::VariableSymbol& target, const VariablePayload& value,
    const SymbolRestoreContext& context, std::span<const BuiltinReference> builtins = {},
    uint64_t maxEntries = 1'000'000, uint64_t maxNameBytes = uint64_t(1) << 30);

} // namespace slang::serialization::detail
