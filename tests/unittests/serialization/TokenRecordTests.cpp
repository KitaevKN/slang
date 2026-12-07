// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/PrimitiveRecords.h"
#include "../../../source/serialization/TokenRecords.h"
#include "SlcuWireEnums.h"
#include "Test.h"

using namespace slang::serialization::detail;

namespace {
void put(std::vector<byte>& bytes, size_t offset, uint64_t value, size_t width = 8) {
    for (size_t i = 0; i < width; i++)
        bytes[offset + i] = byte((value >> (i * 8)) & 255);
}
void checkFraming(std::vector<byte> bytes, bool (*validate)(std::span<const byte>)) {
    REQUIRE(validate(bytes));
    for (size_t i = 0; i < bytes.size(); i++)
        CHECK_FALSE(validate(std::span(bytes).first(i)));
    bytes.push_back(byte{0});
    CHECK_FALSE(validate(bytes));
}
} // namespace

TEST_CASE("Token wire records have explicit layout and bounded ordered references", "[slcu]") {
    std::vector<byte> fixture(88);
    put(fixture, 0, 128, 4); // Identifier schema code, not C++ ordinal.
    put(fixture, 4, 3, 4);   // Valid, missing.
    put(fixture, 16, 5);
    put(fixture, 24, 7);
    put(fixture, 64, 2);
    put(fixture, 72, 4);
    put(fixture, 80, 2);
    auto result = decodeToken(fixture, 2);
    REQUIRE(result);
    CHECK(result->kind == *WireEnum<TokenKind>::encode(TokenKind::Identifier));
    CHECK(result->flags == 3);
    CHECK(result->rawText == StringId{5});
    CHECK(result->location == LocationId{7});
    CHECK(result->trivia == std::vector<TriviaId>{{4}, {2}});
    CHECK(encodeToken(*result) == fixture);
    CHECK_FALSE(decodeToken(fixture, 1));
    checkFraming(fixture, validateTokenPayload);
    for (size_t offset : {size_t(0), size_t(16), size_t(72)}) {
        auto invalid = fixture;
        put(invalid, offset, 0);
        CHECK_FALSE(validateTokenPayload(invalid));
    }
    for (size_t offset :
         {size_t(8), size_t(12), size_t(32), size_t(40), size_t(48), size_t(56), size_t(60)}) {
        auto invalid = fixture;
        put(invalid, offset, 1, 4);
        CHECK_FALSE(validateTokenPayload(invalid));
    }
    auto invalid = fixture;
    put(invalid, 4, 0x10, 4);
    CHECK_FALSE(validateTokenPayload(invalid));
    put(invalid, 64, UINT64_MAX);
    CHECK_FALSE(decodeToken(invalid));
}

TEST_CASE("Token records validate every kind and active semantic payload", "[slcu]") {
    for (auto kind : TokenKind_traits::values) {
        TokenPayload value;
        value.kind = *WireEnum<TokenKind>::encode(kind);
        value.flags = 1;
        value.rawText = {1};
        switch (kind) {
            case TokenKind::StringLiteral:
                value.stringValue = {2};
                break;
            case TokenKind::IntegerLiteral:
                value.integerValue = {3};
                break;
            case TokenKind::RealLiteral:
                value.realBits = 0x7ff8000000000123;
                break;
            case TokenKind::TimeLiteral:
                value.unit = *WireEnum<TimeUnit>::encode(TimeUnit::Femtoseconds);
                value.realBits = 0x8000000000000000;
                value.flags |= 8;
                break;
            case TokenKind::IntegerBase:
                value.base = *WireEnum<LiteralBase>::encode(LiteralBase::Hex);
                value.flags |= 4;
                break;
            case TokenKind::UnbasedUnsizedLiteral:
                value.logicValue = 3;
                break;
            case TokenKind::Directive:
            case TokenKind::MacroUsage:
                value.enumValue = *WireEnum<syntax::SyntaxKind>::encode(
                    syntax::SyntaxKind::Unknown);
                break;
            case TokenKind::SystemIdentifier:
                value.enumValue = *WireEnum<KnownSystemName>::encode(KnownSystemName::Unknown);
                break;
            default:
                break;
        }
        auto bytes = encodeToken(value);
        REQUIRE(validateTokenPayload(bytes));
        auto result = decodeToken(bytes);
        REQUIRE(result);
        CHECK(*result == value);
        value.logicValue = 4;
        CHECK_FALSE(validateTokenPayload(encodeToken(value)));
    }
    TokenPayload absent;
    absent.kind = *WireEnum<TokenKind>::encode(TokenKind::Unknown);
    CHECK(validateTokenPayload(encodeToken(absent)));
    absent.flags = 2;
    CHECK_FALSE(validateTokenPayload(encodeToken(absent)));
    for (auto kind : {TokenKind::IntegerBase, TokenKind::TimeLiteral, TokenKind::Directive,
                      TokenKind::SystemIdentifier}) {
        TokenPayload invalid;
        invalid.kind = *WireEnum<TokenKind>::encode(kind);
        invalid.flags = 1;
        invalid.rawText = {1};
        // All of these kinds require a nonzero, registered semantic enum code.
        CHECK_FALSE(decodeToken(encodeToken(invalid)));
        if (kind == TokenKind::IntegerBase)
            invalid.base = UINT32_MAX;
        else if (kind == TokenKind::TimeLiteral)
            invalid.unit = UINT32_MAX;
        else
            invalid.enumValue = UINT32_MAX;
        CHECK_FALSE(decodeToken(encodeToken(invalid)));
    }
}

TEST_CASE("Trivia records distinguish text syntax and ordered skipped tokens", "[slcu]") {
    std::vector<byte> fixture(56);
    put(fixture, 0, 7, 4); // SkippedTokens schema code.
    put(fixture, 32, 2);
    put(fixture, 40, 9);
    put(fixture, 48, 3);
    auto result = decodeTrivia(fixture, 2);
    REQUIRE(result);
    CHECK(result->tokens == std::vector<TokenId>{{9}, {3}});
    CHECK(encodeTrivia(*result) == fixture);
    CHECK_FALSE(decodeTrivia(fixture, 1));
    checkFraming(fixture, validateTriviaPayload);
    for (size_t offset : {size_t(4), size_t(8), size_t(16), size_t(24)}) {
        auto invalid = fixture;
        put(invalid, offset, 1, 4);
        CHECK_FALSE(validateTriviaPayload(invalid));
    }
    for (auto kind : TriviaKind_traits::values) {
        TriviaPayload value;
        value.kind = *WireEnum<TriviaKind>::encode(kind);
        switch (kind) {
            case TriviaKind::Directive:
            case TriviaKind::SkippedSyntax:
                value.syntax = {1};
                break;
            case TriviaKind::SkippedTokens:
                value.tokens = {{2}};
                break;
            default:
                value.rawText = {3};
                value.location = {4};
                break;
        }
        auto bytes = encodeTrivia(value);
        REQUIRE(validateTriviaPayload(bytes));
        auto decoded = decodeTrivia(bytes);
        REQUIRE(decoded);
        CHECK(*decoded == value);
        checkFraming(bytes, validateTriviaPayload);
        value.kind = UINT32_MAX;
        CHECK_FALSE(validateTriviaPayload(encodeTrivia(value)));
    }
    auto schemas = getRecordSchemas();
    CHECK(std::ranges::count_if(schemas, [](const auto& schema) {
              return schema.domain == RecordDomain::Token || schema.domain == RecordDomain::Trivia;
          }) == 2);
}
