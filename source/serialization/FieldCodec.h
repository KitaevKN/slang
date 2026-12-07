// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "FieldRecords.h"
#include "VariableCodec.h"

namespace slang::serialization::detail {

SLANG_EXPORT nonstd::expected<FieldPayload, std::string> captureField(
    const ast::Compilation& compilation, const ast::FieldSymbol& field,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::DeclaredType&)> declaredType,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxEntries = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);

// The shared graph allocates the field and registers its embedded DeclaredType.
// Parent, index, declared type and port links are applied by the normal fixups.
SLANG_EXPORT nonstd::expected<void, std::string> restoreField(
    ast::Compilation& compilation, ast::FieldSymbol& target, const FieldPayload& value,
    const SymbolRestoreContext& context, std::span<const BuiltinReference> builtins = {},
    uint64_t maxEntries = 1'000'000, uint64_t maxNameBytes = uint64_t(1) << 30);

} // namespace slang::serialization::detail
