// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolCodec.h"
#include "TypeAliasRecords.h"
#include "TypeAliasSnapshot.h"

namespace slang::serialization::detail {

SLANG_EXPORT nonstd::expected<TypeAliasPayload, std::string> captureTypeAlias(
    const ast::Compilation& compilation, const ast::TypeAliasType& type,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::DeclaredType&)> declaredType,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);

// Resolve into a snapshot for TypeAliasSnapshotAccess's allocation or fixup path.
// Register targetType as the allocation's embedded DeclaredType before applying its
// own record. Neither canonical nor declared types are resolved semantically here.
SLANG_EXPORT nonstd::expected<TypeAliasSnapshot, std::string> decodeTypeAliasSnapshot(
    const TypeAliasPayload& value, const SymbolRestoreContext& context,
    std::span<const BuiltinReference> builtins = {}, uint64_t maxAttributes = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);

} // namespace slang::serialization::detail
