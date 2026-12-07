// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ParameterSymbolRecords.h"
#include "ParameterSymbolSnapshot.h"
#include "ValueSymbolCodec.h"

namespace slang::serialization::detail {

SLANG_EXPORT nonstd::expected<ParameterSymbolPayload, std::string> captureParameterSymbol(
    const ast::Compilation& compilation, const ast::ParameterSymbol& parameter,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::DeclaredType&)> declaredType,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxEntries = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);

SLANG_EXPORT nonstd::expected<ParameterSymbolSnapshot, std::string> decodeParameterSymbolSnapshot(
    const ParameterSymbolPayload& value, const SymbolRestoreContext& context,
    function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxEntries = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);

// Register value.declaredType as the returned symbol's embedded DeclaredType before
// applying its record. Parent/index and port backreferences are restored separately.
// Syntax and cached values must resolve to receiving-graph storage.
SLANG_EXPORT nonstd::expected<ast::ParameterSymbol*, std::string> restoreParameterSymbol(
    ast::Compilation& compilation, const ParameterSymbolPayload& value,
    const SymbolRestoreContext& context, function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxEntries = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);

} // namespace slang::serialization::detail
