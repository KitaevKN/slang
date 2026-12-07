// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolRecords.h"

namespace slang::serialization::detail {

// Embedded DefinitionSymbol::ParameterDecl; this is not a ParameterSymbol.
struct ParameterPayload {
    enum class Kind : uint8_t { SyntaxValue = 1, SyntaxType = 2, GivenValue = 3, GivenType = 4 };
    Kind kind = Kind::SyntaxValue;
    bool isLocal = false;
    bool isPort = false;
    StringId name;
    LocationId location;
    SyntaxId syntax;
    SyntaxId declaration;
    Reference type;
    Reference initializer;
    std::vector<SyntaxId> attributes;
    bool operator==(const ParameterPayload&) const = default;
};

SLANG_EXPORT bool validateParameterPayload(std::span<const byte> bytes);
SLANG_EXPORT bool validateParameterState(const ParameterPayload& value,
                                         std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<std::vector<byte>, std::string> encodeParameterPayload(
    const ParameterPayload& value, std::span<const BuiltinReference> builtins = {});
SLANG_EXPORT nonstd::expected<ParameterPayload, std::string> decodeParameterPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins = {},
    uint64_t maxAttributes = 1'000'000);

} // namespace slang::serialization::detail
