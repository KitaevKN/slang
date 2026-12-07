// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "AttributeRecords.h"
#include "AttributeSnapshot.h"
#include "SymbolCodec.h"

namespace slang::serialization::detail {

SLANG_EXPORT nonstd::expected<AttributePayload, std::string> captureAttribute(
    const ast::Compilation& compilation, const ast::AttributeSymbol& attribute,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);

// Referents must already be restored. Value pointers are destination-owned cached
// values; resolving an absent ValueID never invokes AttributeSymbol::getValue.
SLANG_EXPORT nonstd::expected<ast::AttributeSymbol*, std::string> restoreAttribute(
    ast::Compilation& compilation, const AttributePayload& value,
    const SymbolRestoreContext& context, function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);

// Fix up a previously allocated identity before scope publication.
SLANG_EXPORT nonstd::expected<void, std::string> restoreAttribute(
    ast::Compilation& compilation, ast::AttributeSymbol& target, const AttributePayload& value,
    const SymbolRestoreContext& context, function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);

} // namespace slang::serialization::detail
