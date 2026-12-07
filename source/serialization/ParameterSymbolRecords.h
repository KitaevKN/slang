// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolRecords.h"

namespace slang::serialization::detail {

struct ParameterSymbolPayload {
    SymbolPayload common;
    // Identity of this symbol's embedded DeclaredType, not a separately allocated type.
    ObjectId declaredType;
    SyntaxId defaultValSyntax;
    ValueId value;
    // Bits 0..5: isLocal, isPort, fromStringLit, needsCoercion, isFromConfig,
    // isFromGenvar. Cached failure is a nonzero ValueID, distinct from absence.
    uint32_t flags = 0;
    std::vector<Reference> portBackrefs;
};

SLANG_EXPORT bool validateParameterSymbolPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateParameterSymbolState(const ParameterSymbolPayload& value,
                                               std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeParameterSymbolPayload(
    const ParameterSymbolPayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<ParameterSymbolPayload, std::string> decodeParameterSymbolPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins = {},
    uint64_t maxEntries = 1'000'000);

} // namespace slang::serialization::detail
