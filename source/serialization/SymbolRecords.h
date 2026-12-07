// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "References.h"
#include "TokenRecords.h"

namespace slang::serialization::detail {

// Attributes of symbols, expressions and statements share the same reference rules.
SLANG_EXPORT bool validateAttributeReference(const Reference& ref);

// Common prefix embedded in concrete semantic symbol records. This is not a
// standalone symbol record and does not replace kind-specific state or factories.
struct SymbolPayload {
    uint32_t kind = 0;
    StringId name;
    LocationId location;
    SyntaxId syntax;
    std::vector<Reference> attributes;
    bool operator==(const SymbolPayload&) const = default;
};

SLANG_EXPORT bool validateSymbolPayload(std::span<const byte> payload);
SLANG_EXPORT bool validateSymbolState(const SymbolPayload& value);
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeSymbolPayload(
    const SymbolPayload& value);
SLANG_EXPORT nonstd::expected<SymbolPayload, std::string> decodeSymbolPayload(
    std::span<const byte> payload, uint64_t maxAttributes = 1'000'000);

} // namespace slang::serialization::detail
