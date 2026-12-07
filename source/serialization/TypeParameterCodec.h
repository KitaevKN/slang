// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolCodec.h"
#include "TypeParameterRecords.h"
#include "TypeParameterSnapshot.h"

namespace slang::serialization::detail {

SLANG_EXPORT nonstd::expected<TypeParameterPayload, std::string> captureTypeParameter(
    const ast::Compilation& compilation, const ast::TypeParameterSymbol& parameter,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::DeclaredType&)> declaredType,
    uint64_t maxAttributes = 1'000'000, uint64_t maxNameBytes = uint64_t(1) << 30);

// The mutable alias resolver must return a preallocated local alias in the receiving
// compilation. Apply its own record and both embedded DeclaredTypes separately.
SLANG_EXPORT nonstd::expected<TypeParameterSnapshot, std::string> decodeTypeParameterSnapshot(
    const TypeParameterPayload& value, const SymbolRestoreContext& context,
    function_ref<ast::Symbol*(ObjectId)> localSymbol, uint64_t maxAttributes = 1'000'000,
    uint64_t maxNameBytes = uint64_t(1) << 30);

} // namespace slang::serialization::detail
