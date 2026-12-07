// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once
#include "ClassPropertyRecords.h"
#include "VariableCodec.h"

#include "slang/ast/symbols/ClassSymbols.h"
namespace slang::serialization::detail {
SLANG_EXPORT nonstd::expected<ClassPropertyPayload, std::string> captureClassProperty(
    const ast::Compilation& compilation, const ast::ClassPropertySymbol& property,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::DeclaredType&)> declaredType,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxEntries = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);
// Embedded declared type, ports, parent and index are restored by shared graph fixups.
SLANG_EXPORT nonstd::expected<ast::ClassPropertySymbol*, std::string> restoreClassProperty(
    ast::Compilation& compilation, const ClassPropertyPayload& value,
    const SymbolRestoreContext& context, std::span<const BuiltinReference> builtins = {},
    uint64_t maxEntries = 1'000'000, uint64_t maxNameBytes = uint64_t(1) << 30);

SLANG_EXPORT nonstd::expected<void, std::string> restoreClassProperty(
    ast::Compilation& compilation, ast::ClassPropertySymbol& target,
    const ClassPropertyPayload& value, const SymbolRestoreContext& context,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxEntries = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);
} // namespace slang::serialization::detail
