// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ScopeRecords.h"
#include "ScopeSnapshot.h"

#include "slang/util/Function.h"

namespace slang::serialization::detail {

struct ScopeCaptureContext {
    function_ref<nonstd::expected<Reference, std::string>(const ast::Symbol&)> symbol;
    function_ref<nonstd::expected<StringId, std::string>(std::string_view)> string;
    std::span<const BuiltinReference> builtins;
};
struct ScopeRestoreContext {
    function_ref<const ast::Symbol*(const Reference&)> symbol;
    function_ref<nonstd::expected<std::string_view, std::string>(StringId)> string;
    std::span<const BuiltinReference> builtins;
};

SLANG_EXPORT nonstd::expected<SymbolScopePayload, std::string> captureSymbolScopePayload(
    const ast::Symbol& symbol,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Symbol&)> reference,
    std::span<const BuiltinReference> builtins = {});

// Resolve all attachments before passing the batch to restoreSymbolScopes.
// The mutable owner callback resolves only receiving local Symbol allocations.
SLANG_EXPORT nonstd::expected<SymbolScopeRestore, std::string> decodeSymbolScopeSnapshot(
    const SymbolScopePayload& value, function_ref<ast::Symbol*(ObjectId)> owner,
    function_ref<const ast::Symbol*(const Reference&)> symbol,
    std::span<const BuiltinReference> builtins = {});

SLANG_EXPORT nonstd::expected<ScopePayload, std::string> captureScope(
    const ast::Scope& scope, const ScopeCaptureContext& context, uint64_t maxEntries = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);
SLANG_EXPORT nonstd::expected<void, std::string> restoreScope(
    ast::Scope& scope, const ScopePayload& value, const ScopeRestoreContext& context,
    uint64_t maxEntries = 1'000'000, uint64_t maxNameBytes = uint64_t(1) << 30);

// Resolve a scope without publishing members or name caches. Registration uses
// this to validate all other state before attaching compilation-unit roots.
SLANG_EXPORT nonstd::expected<ScopeSnapshot, std::string> decodeScopeSnapshot(
    const ast::Scope& scope, const ScopePayload& value, const ScopeRestoreContext& context,
    uint64_t maxEntries = 1'000'000, uint64_t maxNameBytes = uint64_t(1) << 30);

} // namespace slang::serialization::detail
