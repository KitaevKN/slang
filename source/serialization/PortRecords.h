// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once
#include "SymbolRecords.h"

namespace slang::serialization::detail {
struct PortPayload {
    SymbolPayload common;
    Reference internalSymbol;
    Reference type;
    Reference initializer;
    Reference internalExpr;
    LocationId externalLoc;
    SyntaxId initializerSyntax;
    LocationId initializerLoc;
    uint32_t direction = 0;
    uint32_t flags = 0;
};
SLANG_EXPORT bool validatePortPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validatePortState(const PortPayload& value,
                                    std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodePortPayload(
    const PortPayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<PortPayload, std::string> decodePortPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins = {},
    uint64_t maxAttributes = 1'000'000);
} // namespace slang::serialization::detail
