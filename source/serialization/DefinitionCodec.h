// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "DefinitionRecords.h"
#include "ParameterCodec.h"

namespace slang::serialization::detail {

struct DefinitionCaptureContext {
    SymbolCaptureContext symbol;
    function_ref<nonstd::expected<Reference, std::string>(const SourceLibrary&)> library;
    function_ref<nonstd::expected<Reference, std::string>(const ast::Expression&)> expression;
    function_ref<nonstd::expected<Reference, std::string>(const syntax::SyntaxTree&)> tree;
    std::span<const BuiltinReference> builtins;
};
struct DefinitionRestoreContext {
    SymbolRestoreContext symbol;
    function_ref<const SourceLibrary*(const Reference&)> library;
    function_ref<const ast::Expression*(const Reference&)> expression;
    function_ref<const syntax::SyntaxTree*(const Reference&)> tree;
    std::span<const BuiltinReference> builtins;
};

SLANG_EXPORT nonstd::expected<DefinitionPayload, std::string> captureDefinition(
    const ast::Compilation& compilation, const ast::DefinitionSymbol& definition,
    const DefinitionCaptureContext& context, uint64_t maxEntries = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);

struct DefinitionRestoreState {
    SymbolSnapshot common;
    DefinitionSnapshot definition;
};
SLANG_EXPORT nonstd::expected<DefinitionRestoreState, std::string> decodeDefinitionSnapshot(
    ast::Compilation& compilation, const DefinitionPayload& value,
    const DefinitionRestoreContext& context, uint64_t maxEntries = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);
SLANG_EXPORT nonstd::expected<void, std::string> restoreDefinition(
    ast::Compilation& compilation, ast::DefinitionSymbol& target, const DefinitionPayload& value,
    const DefinitionRestoreContext& context, uint64_t maxEntries = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);

// Referents must already exist in the receiving graph. The returned definition is
// transferred to Compilation by DefinitionRegistrySnapshotAccess after index validation.
SLANG_EXPORT nonstd::expected<std::unique_ptr<ast::DefinitionSymbol>, std::string>
restoreDefinition(ast::Compilation& compilation, const DefinitionPayload& value,
                  const DefinitionRestoreContext& context, uint64_t maxEntries = 1'000'000,
                  uint64_t maxNameBytes = uint64_t(1) << 30);

} // namespace slang::serialization::detail
