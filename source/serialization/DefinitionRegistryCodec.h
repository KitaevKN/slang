// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "DefinitionRegistryRecords.h"
#include "DefinitionRegistrySnapshot.h"
#include "ScopeCodec.h"

namespace slang::serialization::detail {

struct DefinitionRegistryCaptureContext {
    ScopeCaptureContext scope;
    function_ref<nonstd::expected<SyntaxId, std::string>(const syntax::SyntaxNode&)> syntax;
};
struct DefinitionRegistryRestoreContext {
    ScopeRestoreContext scope;
    function_ref<ast::Symbol*(ObjectId)> localSymbol;
    function_ref<const syntax::SyntaxNode*(SyntaxId)> syntax;
};

SLANG_EXPORT nonstd::expected<DefinitionRegistryPayload, std::string> captureDefinitionRegistry(
    const ast::Compilation& compilation, const DefinitionRegistryCaptureContext& context,
    uint64_t maxEntries = 8'000'000, uint64_t maxNameBytes = uint64_t(1) << 30);

// Resolves indexes without transferring DefinitionSymbol ownership or publishing
// registry entries. Native adoption follows parent and member-list publication.
SLANG_EXPORT nonstd::expected<DefinitionRegistrySnapshot, std::string>
decodeDefinitionRegistrySnapshot(const ast::Compilation& compilation,
                                 const DefinitionRegistryPayload& value,
                                 const DefinitionRegistryRestoreContext& context,
                                 uint64_t maxEntries = 8'000'000,
                                 uint64_t maxNameBytes = uint64_t(1) << 30);

} // namespace slang::serialization::detail
