// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolRecords.h"

namespace slang::serialization::detail {

struct TypeParameterPayload {
    SymbolPayload common;
    ObjectId targetType;
    ObjectId typeAlias;
    SyntaxId defaultValSyntax;
    uint32_t restriction = 0;
    bool isLocal = false;
    bool isPort = false;
};

SLANG_EXPORT bool validateTypeParameterPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateTypeParameterState(const TypeParameterPayload& value);
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeTypeParameterPayload(
    const TypeParameterPayload& value);
SLANG_EXPORT nonstd::expected<TypeParameterPayload, std::string> decodeTypeParameterPayload(
    std::span<const byte> bytes, uint64_t maxAttributes = 1'000'000);

} // namespace slang::serialization::detail
