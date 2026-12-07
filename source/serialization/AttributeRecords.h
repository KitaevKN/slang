// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolRecords.h"

namespace slang::serialization::detail {

struct AttributePayload {
    SymbolPayload common;
    Reference symbol;
    Reference scope;
    Reference lookupScope;
    SyntaxId expression;
    ValueId value;
    uint32_t lookupIndex = 0;
    bool operator==(const AttributePayload&) const = default;
};

SLANG_EXPORT bool validateAttributePayload(std::span<const byte> payload);
SLANG_EXPORT bool validateAttributeState(const AttributePayload& value,
                                         std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeAttributePayload(
    const AttributePayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<AttributePayload, std::string> decodeAttributePayload(
    std::span<const byte> payload, std::span<const BuiltinReference> builtins = {},
    uint64_t maxAttributes = 1'000'000);

} // namespace slang::serialization::detail
