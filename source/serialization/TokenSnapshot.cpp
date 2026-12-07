// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "TokenSnapshot.h"

#include <algorithm>

#include "slang/parsing/LexerFacts.h"
#include "slang/syntax/SyntaxKind.h"
#include "slang/util/BumpAllocator.h"

namespace slang::serialization::detail {
using namespace parsing;

TriviaSnapshot TokenSnapshotAccess::captureTrivia(const Trivia& trivia) {
    TriviaSnapshot snapshot;
    snapshot.kind = trivia.kind;
    switch (trivia.kind) {
        case TriviaKind::Directive:
        case TriviaKind::SkippedSyntax:
        case TriviaKind::SkippedTokens:
            break;
        default:
            snapshot.rawText = trivia.getRawText();
            snapshot.hasExplicitLocation = trivia.getExplicitLocation().has_value();
            break;
    }
    return snapshot;
}

nonstd::expected<Trivia, std::string> TokenSnapshotAccess::restoreTrivia(
    BumpAllocator& alloc, const TriviaSnapshot& snapshot,
    std::optional<SourceLocation> explicitLocation, std::span<const Token> tokens,
    syntax::SyntaxNode* syntax) {
    auto fail = [](const char* reason) { return nonstd::make_unexpected(std::string(reason)); };
    if (std::ranges::find(TriviaKind_traits::values, snapshot.kind) ==
            TriviaKind_traits::values.end() ||
        snapshot.rawText.size() > UINT32_MAX || tokens.size() > UINT32_MAX ||
        snapshot.hasExplicitLocation != explicitLocation.has_value())
        return fail("invalid trivia metadata");
    switch (snapshot.kind) {
        case TriviaKind::Directive:
        case TriviaKind::SkippedSyntax:
            if (!syntax || !tokens.empty() || !snapshot.rawText.empty() || explicitLocation)
                return fail("invalid syntax trivia references");
            return Trivia(snapshot.kind, syntax);
        case TriviaKind::SkippedTokens:
            if (syntax || tokens.empty() || !snapshot.rawText.empty() || explicitLocation)
                return fail("invalid skipped token trivia references");
            return Trivia(snapshot.kind, std::span<const Token>(alloc.copyFrom<Token>(tokens)));
        default:
            break;
    }
    if (syntax || !tokens.empty())
        return fail("unexpected raw trivia references");
    if (explicitLocation &&
        snapshot.rawText.size() > SourceLocation::NoLocation.offset() - explicitLocation->offset())
        return fail("trivia location range is not representable");
    auto text = alloc.copyFrom<char>(std::span(snapshot.rawText));
    Trivia result(snapshot.kind, std::string_view(text.data(), text.size()));
    if (explicitLocation)
        result = result.withLocation(alloc, *explicitLocation + text.size());
    return result;
}

TokenSnapshot TokenSnapshotAccess::capture(Token token) {
    TokenSnapshot snapshot;
    snapshot.kind = token.kind;
    snapshot.valid = token.valid();
    snapshot.missing = token.isMissing();
    snapshot.numericFlags = token.numFlags;
    snapshot.rawText = token.rawText();
    switch (token.kind) {
        case TokenKind::StringLiteral:
            snapshot.value = std::string(token.valueText());
            break;
        case TokenKind::IntegerLiteral:
            snapshot.value = token.intValue();
            break;
        case TokenKind::RealLiteral:
        case TokenKind::TimeLiteral:
            snapshot.value = token.realValue();
            break;
        case TokenKind::UnbasedUnsizedLiteral:
            snapshot.value = token.bitValue();
            break;
        case TokenKind::Directive:
        case TokenKind::MacroUsage:
            snapshot.value = token.directiveKind();
            break;
        case TokenKind::SystemIdentifier:
            snapshot.value = token.systemName();
            break;
        default:
            break;
    }
    return snapshot;
}

nonstd::expected<void, std::string> TokenSnapshotAccess::validate(const TokenSnapshot& snapshot) {
    auto fail = [](const char* reason) { return nonstd::make_unexpected(std::string(reason)); };
    auto kind = snapshot.kind;
    if (std::ranges::find(TokenKind_traits::values, kind) == TokenKind_traits::values.end())
        return fail("invalid token kind");
    size_t index = 0;
    uint8_t flagMask = 0;
    size_t maxLength = 0x7fffffffu;
    switch (kind) {
        case TokenKind::StringLiteral:
            index = 1;
            break;
        case TokenKind::IntegerLiteral:
            index = 2;
            break;
        case TokenKind::RealLiteral:
            index = 3;
            flagMask = 0x40;
            break;
        case TokenKind::TimeLiteral:
            index = 3;
            flagMask = 0x78;
            break;
        case TokenKind::UnbasedUnsizedLiteral:
            index = 4;
            maxLength = UINT16_MAX - 1;
            break;
        case TokenKind::Directive:
        case TokenKind::MacroUsage:
            index = 5;
            maxLength = UINT16_MAX - 1;
            break;
        case TokenKind::SystemIdentifier:
            index = 6;
            maxLength = UINT16_MAX - 1;
            break;
        case TokenKind::IntegerBase:
            flagMask = 7;
            break;
        default:
            break;
    }
    if (snapshot.value.index() != index || snapshot.rawText.size() > maxLength ||
        (snapshot.numericFlags.raw & ~flagMask))
        return fail("invalid token payload or flags");
    if (kind == TokenKind::TimeLiteral && snapshot.numericFlags.unit() > TimeUnit::Femtoseconds)
        return fail("invalid time token unit");
    if (index == 4) {
        auto bit = std::get<logic_t>(snapshot.value);
        if (bit.value > 1 && !bit.isUnknown())
            return fail("invalid unbased literal bit");
    }
    if (index == 5) {
        auto directive = std::get<syntax::SyntaxKind>(snapshot.value);
        if (std::ranges::find(syntax::SyntaxKind_traits::values, directive) ==
            syntax::SyntaxKind_traits::values.end())
            return fail("invalid directive token kind");
    }
    if (index == 6) {
        auto name = std::get<KnownSystemName>(snapshot.value);
        if (std::ranges::find(KnownSystemName_traits::values, name) ==
            KnownSystemName_traits::values.end())
            return fail("invalid known system name");
    }
    auto fixedText = LexerFacts::getTokenKindText(kind);
    if (!fixedText.empty() && fixedText != snapshot.rawText)
        return fail("invalid fixed token spelling");
    if (!snapshot.valid &&
        (kind != TokenKind::Unknown || snapshot.missing || !snapshot.rawText.empty()))
        return fail("invalid absent token");
    return {};
}

nonstd::expected<Token, std::string> TokenSnapshotAccess::restore(BumpAllocator& alloc,
                                                                  const TokenSnapshot& snapshot,
                                                                  SourceLocation location,
                                                                  const TriviaView& trivia) {
    auto validation = validate(snapshot);
    if (!validation)
        return nonstd::make_unexpected(validation.error());
    if (!snapshot.valid) {
        if (!trivia.empty() || location != SourceLocation::NoLocation)
            return nonstd::make_unexpected("invalid absent token references"s);
        return Token{};
    }
    auto kind = snapshot.kind;
    auto fixedText = LexerFacts::getTokenKindText(kind);
    auto copy = [&](std::string_view text) {
        auto bytes = alloc.copyFrom<char>(std::span(text));
        return std::string_view(bytes.data(), bytes.size());
    };
    auto raw = fixedText.empty() ? copy(snapshot.rawText) : fixedText;
    auto result = std::visit(
        [&](const auto& value) -> Token {
            using T = std::decay_t<decltype(value)>;
            if constexpr (std::is_same_v<T, std::monostate>) {
                if (kind == TokenKind::IncludeFileName)
                    return Token(alloc, kind, trivia, raw, location, ""sv);
                if (kind == TokenKind::IntegerBase)
                    return Token(alloc, kind, trivia, raw, location, snapshot.numericFlags.base(),
                                 snapshot.numericFlags.isSigned());
                return Token(alloc, kind, trivia, raw, location);
            }
            else if constexpr (std::is_same_v<T, std::string>) {
                return Token(alloc, kind, trivia, raw, location, copy(value));
            }
            else if constexpr (std::is_same_v<T, double>) {
                auto unit = kind == TokenKind::TimeLiteral
                                ? std::optional(snapshot.numericFlags.unit())
                                : std::nullopt;
                return Token(alloc, kind, trivia, raw, location, value,
                             snapshot.numericFlags.outOfRange(), unit);
            }
            else {
                return Token(alloc, kind, trivia, raw, location, value);
            }
        },
        snapshot.value);
    result.missing = snapshot.missing;
    result.numFlags = snapshot.numericFlags;
    return result;
}
} // namespace slang::serialization::detail
