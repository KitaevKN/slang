// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "CompilationUnitRecords.h"
#include "CompilationUnitSnapshot.h"
#include "SymbolCodec.h"

namespace slang::serialization::detail {

SLANG_EXPORT nonstd::expected<CompilationUnitPayload, std::string> captureCompilationUnit(
    const ast::Compilation& compilation, const ast::CompilationUnitSymbol& unit,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const SourceLibrary&)> internLibrary,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);

// Resolve the canonical receiving library and common edges before allocating the
// unit. Scope members and Compilation registration are separate graph phases.
SLANG_EXPORT nonstd::expected<ast::CompilationUnitSymbol*, std::string> restoreCompilationUnit(
    ast::Compilation& compilation, const CompilationUnitPayload& value,
    const SymbolRestoreContext& context,
    function_ref<const SourceLibrary*(const Reference&)> resolveLibrary,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);

// Fix up a previously allocated identity before scope publication.
SLANG_EXPORT nonstd::expected<void, std::string> restoreCompilationUnit(
    ast::Compilation& compilation, ast::CompilationUnitSymbol& target,
    const CompilationUnitPayload& value, const SymbolRestoreContext& context,
    function_ref<const SourceLibrary*(const Reference&)> resolveLibrary,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);

} // namespace slang::serialization::detail
