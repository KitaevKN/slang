// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "TokenRecords.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"
#include <algorithm>

namespace slang::serialization::detail {
namespace {

bool readCode(BinaryReader& reader, uint32_t& result) {
    uint64_t value;
    if (!reader.read(value, 4))
        return false;
    result = uint32_t(value);
    return true;
}

bool validateTokenFields(const TokenPayload& value, uint64_t count) {
    auto kind = WireEnum<parsing::TokenKind>::decode(value.kind);
    if (!kind || value.flags & ~15u)
        return false;
    using enum parsing::TokenKind;
    if (!(value.flags & 1)) {
        if (*kind != Unknown || value.flags || value.rawText.value || value.location.value || count)
            return false;
    }
    else if (!value.rawText.value)
        return false;
    if (*kind == IntegerBase) {
        if (!WireEnum<LiteralBase>::decode(value.base))
            return false;
    }
    else if (value.base || (value.flags & 4))
        return false;
    if (*kind == TimeLiteral) {
        if (!WireEnum<TimeUnit>::decode(value.unit))
            return false;
    }
    else if (value.unit)
        return false;
    if (*kind != RealLiteral && *kind != TimeLiteral && (value.realBits || (value.flags & 8)))
        return false;
    if ((*kind == StringLiteral) != bool(value.stringValue.value) ||
        (*kind == IntegerLiteral) != bool(value.integerValue.value))
        return false;
    if (*kind == Directive || *kind == MacroUsage) {
        if (!WireEnum<syntax::SyntaxKind>::decode(value.enumValue))
            return false;
    }
    else if (*kind == SystemIdentifier) {
        if (!WireEnum<parsing::KnownSystemName>::decode(value.enumValue))
            return false;
    }
    else if (value.enumValue)
        return false;
    if (*kind == UnbasedUnsizedLiteral ? value.logicValue > 3 : value.logicValue != 0)
        return false;
    return true;
}

bool readToken(std::span<const byte> payload, TokenPayload* result, uint64_t budget) {
    BinaryReader reader(payload);
    TokenPayload value;
    uint64_t count;
    if (!readCode(reader, value.kind) || !readCode(reader, value.flags) ||
        !readCode(reader, value.base) || !readCode(reader, value.unit) ||
        !readId(reader, value.rawText, true) || !readId(reader, value.location, true) ||
        !readId(reader, value.stringValue, true) || !readId(reader, value.integerValue, true) ||
        !reader.read(value.realBits, 8) || !readCode(reader, value.enumValue) ||
        !readCode(reader, value.logicValue) || !readCount(reader, count, 8, budget))
        return false;
    if (!validateTokenFields(value, count))
        return false;
    if (result)
        value.trivia.reserve(size_t(count));
    for (uint64_t i = 0; i < count; i++) {
        TriviaId id;
        if (!readId(reader, id))
            return false;
        if (result)
            value.trivia.push_back(id);
    }
    if (reader.remaining())
        return false;
    if (result)
        *result = std::move(value);
    return true;
}

bool validateTriviaFields(const TriviaPayload& value, uint64_t count) {
    auto kind = WireEnum<parsing::TriviaKind>::decode(value.kind);
    if (!kind)
        return false;
    using enum parsing::TriviaKind;
    if (*kind == Directive || *kind == SkippedSyntax) {
        if (!value.syntax.value || value.rawText.value || value.location.value || count)
            return false;
    }
    else if (*kind == SkippedTokens) {
        if (!count || value.rawText.value || value.location.value || value.syntax.value)
            return false;
    }
    else if (!value.rawText.value || value.syntax.value || count)
        return false;
    return true;
}

bool readTrivia(std::span<const byte> payload, TriviaPayload* result, uint64_t budget) {
    BinaryReader reader(payload);
    TriviaPayload value;
    uint64_t count;
    if (!readCode(reader, value.kind) || !reader.readZeros(4) ||
        !readId(reader, value.rawText, true) || !readId(reader, value.location, true) ||
        !readId(reader, value.syntax, true) || !readCount(reader, count, 8, budget))
        return false;
    if (!validateTriviaFields(value, count))
        return false;
    if (result)
        value.tokens.reserve(size_t(count));
    for (uint64_t i = 0; i < count; i++) {
        TokenId id;
        if (!readId(reader, id))
            return false;
        if (result)
            value.tokens.push_back(id);
    }
    if (reader.remaining())
        return false;
    if (result)
        *result = std::move(value);
    return true;
}
} // namespace

bool validateTokenFields(const TokenPayload& value) {
    return validateTokenFields(value, value.trivia.size()) &&
           std::ranges::all_of(value.trivia, [](TriviaId id) { return id.value != 0; });
}

bool validateTokenPayload(std::span<const byte> payload) {
    return readToken(payload, nullptr, UINT64_MAX);
}

bool validateTriviaFields(const TriviaPayload& value) {
    return validateTriviaFields(value, value.tokens.size()) &&
           std::ranges::all_of(value.tokens, [](TokenId id) { return id.value != 0; });
}

bool validateTriviaPayload(std::span<const byte> payload) {
    return readTrivia(payload, nullptr, UINT64_MAX);
}

std::vector<byte> encodeToken(const TokenPayload& value) {
    std::vector<byte> bytes;
    for (auto code : {value.kind, value.flags, value.base, value.unit})
        appendInteger(bytes, code, 4);
    writeId(bytes, value.rawText);
    writeId(bytes, value.location);
    writeId(bytes, value.stringValue);
    writeId(bytes, value.integerValue);
    appendInteger(bytes, value.realBits, 8);
    appendInteger(bytes, value.enumValue, 4);
    appendInteger(bytes, value.logicValue, 4);
    appendInteger(bytes, value.trivia.size(), 8);
    for (auto id : value.trivia)
        writeId(bytes, id);
    return bytes;
}

std::vector<byte> encodeTrivia(const TriviaPayload& value) {
    std::vector<byte> bytes;
    appendInteger(bytes, value.kind, 4);
    appendInteger(bytes, 0, 4);
    writeId(bytes, value.rawText);
    writeId(bytes, value.location);
    writeId(bytes, value.syntax);
    appendInteger(bytes, value.tokens.size(), 8);
    for (auto id : value.tokens)
        writeId(bytes, id);
    return bytes;
}

nonstd::expected<TokenPayload, std::string> decodeToken(std::span<const byte> payload,
                                                        uint64_t maxItems) {
    TokenPayload result;
    if (!readToken(payload, &result, maxItems))
        return nonstd::make_unexpected("invalid token record"s);
    return result;
}

nonstd::expected<TriviaPayload, std::string> decodeTrivia(std::span<const byte> payload,
                                                          uint64_t maxItems) {
    TriviaPayload result;
    if (!readTrivia(payload, &result, maxItems))
        return nonstd::make_unexpected("invalid trivia record"s);
    return result;
}
} // namespace slang::serialization::detail
