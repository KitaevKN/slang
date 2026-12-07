// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SourceRecords.h"

namespace slang::serialization::detail {

using TokenId = LocalId<RecordDomain::Token>;
using TriviaId = LocalId<RecordDomain::Trivia>;
using SyntaxId = LocalId<RecordDomain::Syntax>;
using ValueId = LocalId<RecordDomain::Value>;

struct TokenPayload {
    uint32_t kind = 0;
    // Schema bits: valid=1, missing=2, signed base=4, out of range=8.
    uint32_t flags = 0;
    uint32_t base = 0;
    uint32_t unit = 0;
    StringId rawText;
    LocationId location;
    StringId stringValue;
    ValueId integerValue;
    uint64_t realBits = 0;
    uint32_t enumValue = 0;
    // Schema logic codes: 0, 1, X=2, Z=3.
    uint32_t logicValue = 0;
    std::vector<TriviaId> trivia;
    bool operator==(const TokenPayload&) const = default;
};

struct TriviaPayload {
    uint32_t kind = 0;
    StringId rawText;
    LocationId location;
    SyntaxId syntax;
    std::vector<TokenId> tokens;
    bool operator==(const TriviaPayload&) const = default;
};

SLANG_EXPORT bool validateTokenPayload(std::span<const byte> payload);
SLANG_EXPORT bool validateTokenFields(const TokenPayload& value);
SLANG_EXPORT bool validateTriviaPayload(std::span<const byte> payload);
SLANG_EXPORT bool validateTriviaFields(const TriviaPayload& value);
SLANG_EXPORT std::vector<byte> encodeToken(const TokenPayload& value);
SLANG_EXPORT std::vector<byte> encodeTrivia(const TriviaPayload& value);
SLANG_EXPORT nonstd::expected<TokenPayload, std::string> decodeToken(std::span<const byte> payload,
                                                                     uint64_t maxItems = 1'000'000);
SLANG_EXPORT nonstd::expected<TriviaPayload, std::string> decodeTrivia(
    std::span<const byte> payload, uint64_t maxItems = 1'000'000);

} // namespace slang::serialization::detail
