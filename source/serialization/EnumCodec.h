// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "EnumRecords.h"
#include "EnumSnapshot.h"
#include "ValueSymbolCodec.h"

namespace slang::serialization::detail {

SLANG_EXPORT nonstd::expected<EnumValuePayload, std::string> captureEnumValue(
    const ast::Compilation& compilation, const ast::EnumValueSymbol& symbol,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::DeclaredType&)> declaredType,
    function_ref<nonstd::expected<Reference, std::string>(const ast::EnumDeclaration&)> declaration,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxEntries = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);

SLANG_EXPORT nonstd::expected<EnumValueSnapshot, std::string> decodeEnumValueSnapshot(
    const EnumValuePayload& value, const SymbolRestoreContext& context,
    function_ref<const ast::EnumDeclaration*(const Reference&)> declaration,
    function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxEntries = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);

SLANG_EXPORT nonstd::expected<EnumDeclarationPayload, std::string> captureEnumDeclaration(
    const ast::Compilation& compilation, const ast::EnumDeclaration& declaration,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::DeclaredType&)> declaredType,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxEntries = 1'000'000);

// Called after enum value fields and both embedded / shared DeclaredTypes have
// been fixed up. This verifies the shared identity instead of constructing it.
SLANG_EXPORT nonstd::expected<EnumDeclarationSnapshot, std::string> decodeEnumDeclarationSnapshot(
    const EnumDeclarationPayload& value, const SymbolRestoreContext& context,
    function_ref<const ast::DeclaredType*(ObjectId)> declaredType,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxEntries = 1'000'000);

} // namespace slang::serialization::detail
