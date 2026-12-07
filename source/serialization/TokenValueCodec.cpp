// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "TokenValueCodec.h"

#include "SlcuWireEnums.h"
#include <bit>

namespace slang::serialization::detail {
using namespace parsing;

nonstd::expected<TokenPayload, std::string> encodeTokenValue(
    const TokenSnapshot& snapshot, LocationId location, std::span<const TriviaId> trivia,
    function_ref<nonstd::expected<StringId, std::string>(std::string_view)> internString,
    function_ref<nonstd::expected<ValueId, std::string>(const SVInt&)> internInteger) {
    auto validation = TokenSnapshotAccess::validate(snapshot);
    if (!validation)
        return nonstd::make_unexpected(validation.error());
    TokenPayload value;
    value.kind = *WireEnum<TokenKind>::encode(snapshot.kind);
    value.flags = uint32_t(snapshot.valid) | (uint32_t(snapshot.missing) << 1);
    value.location = location;
    value.trivia.assign(trivia.begin(), trivia.end());
    if (!snapshot.valid) {
        if (!validateTokenFields(value))
            return nonstd::make_unexpected("invalid absent token references"s);
        return value;
    }
    auto raw = internString(snapshot.rawText);
    if (!raw)
        return nonstd::make_unexpected(raw.error());
    value.rawText = *raw;
    switch (snapshot.kind) {
        case TokenKind::IntegerBase:
            value.base = *WireEnum<LiteralBase>::encode(snapshot.numericFlags.base());
            if (snapshot.numericFlags.isSigned())
                value.flags |= 4;
            break;
        case TokenKind::StringLiteral: {
            auto text = internString(std::get<std::string>(snapshot.value));
            if (!text)
                return nonstd::make_unexpected(text.error());
            value.stringValue = *text;
            break;
        }
        case TokenKind::IntegerLiteral: {
            auto integer = internInteger(std::get<SVInt>(snapshot.value));
            if (!integer)
                return nonstd::make_unexpected(integer.error());
            value.integerValue = *integer;
            break;
        }
        case TokenKind::TimeLiteral:
            value.unit = *WireEnum<TimeUnit>::encode(snapshot.numericFlags.unit());
            [[fallthrough]];
        case TokenKind::RealLiteral:
            value.realBits = std::bit_cast<uint64_t>(std::get<double>(snapshot.value));
            if (snapshot.numericFlags.outOfRange())
                value.flags |= 8;
            break;
        case TokenKind::UnbasedUnsizedLiteral: {
            auto bit = std::get<logic_t>(snapshot.value);
            value.logicValue = bit.value == logic_t::x.value   ? 2
                               : bit.value == logic_t::z.value ? 3
                                                               : bit.value;
            break;
        }
        case TokenKind::Directive:
        case TokenKind::MacroUsage:
            value.enumValue = *WireEnum<syntax::SyntaxKind>::encode(
                std::get<syntax::SyntaxKind>(snapshot.value));
            break;
        case TokenKind::SystemIdentifier:
            value.enumValue = *WireEnum<KnownSystemName>::encode(
                std::get<KnownSystemName>(snapshot.value));
            break;
        default:
            break;
    }
    if (!validateTokenFields(value))
        return nonstd::make_unexpected("invalid token references from record interner"s);
    return value;
}

nonstd::expected<TokenSnapshot, std::string> decodeTokenValue(
    const TokenPayload& value,
    function_ref<nonstd::expected<std::string_view, std::string>(StringId)> resolveString,
    function_ref<nonstd::expected<SVInt, std::string>(ValueId)> resolveInteger,
    uint64_t maxTextBytes) {
    if (!validateTokenFields(value))
        return nonstd::make_unexpected("invalid token fields"s);
    TokenSnapshot snapshot;
    snapshot.kind = *WireEnum<TokenKind>::decode(value.kind);
    snapshot.valid = (value.flags & 1) != 0;
    snapshot.missing = (value.flags & 2) != 0;
    if (!snapshot.valid)
        return snapshot;
    auto copyText = [&](StringId id) -> nonstd::expected<std::string, std::string> {
        auto text = resolveString(id);
        if (!text)
            return nonstd::make_unexpected(text.error());
        if (text->size() > maxTextBytes)
            return nonstd::make_unexpected("token text allocation limit exceeded"s);
        maxTextBytes -= text->size();
        return std::string(*text);
    };
    auto raw = copyText(value.rawText);
    if (!raw)
        return nonstd::make_unexpected(raw.error());
    snapshot.rawText = std::move(*raw);
    switch (snapshot.kind) {
        case TokenKind::IntegerBase:
            snapshot.numericFlags.set(*WireEnum<LiteralBase>::decode(value.base),
                                      (value.flags & 4) != 0);
            break;
        case TokenKind::StringLiteral: {
            auto text = copyText(value.stringValue);
            if (!text)
                return nonstd::make_unexpected(text.error());
            snapshot.value = std::move(*text);
            break;
        }
        case TokenKind::IntegerLiteral: {
            auto integer = resolveInteger(value.integerValue);
            if (!integer)
                return nonstd::make_unexpected(integer.error());
            snapshot.value = std::move(*integer);
            break;
        }
        case TokenKind::TimeLiteral:
            snapshot.numericFlags.set(*WireEnum<TimeUnit>::decode(value.unit));
            [[fallthrough]];
        case TokenKind::RealLiteral:
            snapshot.value = std::bit_cast<double>(value.realBits);
            snapshot.numericFlags.setOutOfRange((value.flags & 8) != 0);
            break;
        case TokenKind::UnbasedUnsizedLiteral:
            snapshot.value = value.logicValue == 2   ? logic_t::x
                             : value.logicValue == 3 ? logic_t::z
                                                     : logic_t(uint8_t(value.logicValue));
            break;
        case TokenKind::Directive:
        case TokenKind::MacroUsage:
            snapshot.value = *WireEnum<syntax::SyntaxKind>::decode(value.enumValue);
            break;
        case TokenKind::SystemIdentifier:
            snapshot.value = *WireEnum<KnownSystemName>::decode(value.enumValue);
            break;
        default:
            break;
    }
    auto validation = TokenSnapshotAccess::validate(snapshot);
    if (!validation)
        return nonstd::make_unexpected(validation.error());
    return snapshot;
}
nonstd::expected<TriviaPayload, std::string> encodeTriviaValue(
    const TriviaSnapshot& snapshot, LocationId location, SyntaxId syntax,
    std::span<const TokenId> tokens,
    function_ref<nonstd::expected<StringId, std::string>(std::string_view)> internString) {
    auto code = WireEnum<TriviaKind>::encode(snapshot.kind);
    if (!code || snapshot.rawText.size() > UINT32_MAX || tokens.size() > UINT32_MAX ||
        snapshot.hasExplicitLocation != bool(location.value))
        return nonstd::make_unexpected("invalid trivia metadata"s);
    TriviaPayload value;
    value.kind = *code;
    value.location = location;
    value.syntax = syntax;
    value.tokens.assign(tokens.begin(), tokens.end());
    bool hasEdges = snapshot.kind == TriviaKind::Directive ||
                    snapshot.kind == TriviaKind::SkippedSyntax ||
                    snapshot.kind == TriviaKind::SkippedTokens;
    if (hasEdges) {
        if (!snapshot.rawText.empty())
            return nonstd::make_unexpected("unexpected text on graph trivia"s);
    }
    else {
        auto text = internString(snapshot.rawText);
        if (!text)
            return nonstd::make_unexpected(text.error());
        value.rawText = *text;
    }
    if (!validateTriviaFields(value))
        return nonstd::make_unexpected("invalid trivia references"s);
    return value;
}

nonstd::expected<TriviaSnapshot, std::string> decodeTriviaValue(
    const TriviaPayload& value,
    function_ref<nonstd::expected<std::string_view, std::string>(StringId)> resolveString,
    uint64_t maxTextBytes) {
    if (!validateTriviaFields(value))
        return nonstd::make_unexpected("invalid trivia fields"s);
    TriviaSnapshot snapshot;
    snapshot.kind = *WireEnum<TriviaKind>::decode(value.kind);
    snapshot.hasExplicitLocation = bool(value.location.value);
    if (value.rawText.value) {
        auto text = resolveString(value.rawText);
        if (!text)
            return nonstd::make_unexpected(text.error());
        if (text->size() > maxTextBytes || text->size() > UINT32_MAX)
            return nonstd::make_unexpected("trivia text allocation limit exceeded"s);
        snapshot.rawText = *text;
    }
    return snapshot;
}
} // namespace slang::serialization::detail
