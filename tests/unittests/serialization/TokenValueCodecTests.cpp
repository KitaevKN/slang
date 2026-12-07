// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/PrimitiveRecords.h"
#include "../../../source/serialization/TokenValueCodec.h"
#include "Test.h"
#include <bit>

#include "slang/serialization/CompiledUnitFormat.h"
#include "slang/util/BumpAllocator.h"

using namespace slang::serialization;
using namespace slang::serialization::detail;

namespace {
struct Values {
    std::vector<std::string> strings;
    std::vector<std::vector<byte>> integers;

    nonstd::expected<TokenPayload, std::string> encode(const TokenSnapshot& snapshot) {
        return encodeTokenValue(
            snapshot, {}, {},
            [&](std::string_view text) -> nonstd::expected<StringId, std::string> {
                strings.emplace_back(text);
                return StringId{strings.size()};
            },
            [&](const SVInt& integer) -> nonstd::expected<ValueId, std::string> {
                integers.push_back(encodeInteger(integer));
                return ValueId{integers.size()};
            });
    }

    nonstd::expected<TokenSnapshot, std::string> decode(const TokenPayload& value,
                                                        uint64_t maxTextBytes = 1 << 20) {
        return decodeTokenValue(
            value,
            [&](StringId id) -> nonstd::expected<std::string_view, std::string> {
                if (!id.value || id.value > strings.size())
                    return nonstd::make_unexpected("missing string"s);
                return strings[size_t(id.value - 1)];
            },
            [&](ValueId id) -> nonstd::expected<SVInt, std::string> {
                if (!id.value || id.value > integers.size())
                    return nonstd::make_unexpected("missing integer"s);
                SVInt result;
                if (decodeInteger(integers[size_t(id.value - 1)], result) !=
                    IntegerDecodeError::None)
                    return nonstd::make_unexpected("invalid integer"s);
                return result;
            },
            maxTextBytes);
    }
};

void compare(const TokenSnapshot& a, const TokenSnapshot& b) {
    CHECK(a.kind == b.kind);
    CHECK(a.valid == b.valid);
    CHECK(a.missing == b.missing);
    CHECK(a.numericFlags.raw == b.numericFlags.raw);
    CHECK(a.rawText == b.rawText);
    REQUIRE(a.value.index() == b.value.index());
    std::visit(
        [&](const auto& value) {
            using T = std::decay_t<decltype(value)>;
            const auto& other = std::get<T>(b.value);
            if constexpr (std::is_same_v<T, SVInt>)
                CHECK(exactlyEqual(value, other));
            else if constexpr (std::is_same_v<T, double>)
                CHECK(std::bit_cast<uint64_t>(value) == std::bit_cast<uint64_t>(other));
            else if constexpr (std::is_same_v<T, logic_t>)
                CHECK(value.value == other.value);
            else
                CHECK(value == other);
        },
        a.value);
}
} // namespace

TEST_CASE("Token value records restore every missing token kind through wire mappings", "[slcu]") {
    for (auto kind : TokenKind_traits::values) {
        BumpAllocator producer;
        auto expected = TokenSnapshotAccess::capture(Token::createMissing(producer, kind, {}));
        Values values;
        auto payload = values.encode(expected);
        REQUIRE(payload);
        auto decoded = decodeToken(encodeToken(*payload));
        REQUIRE(decoded);
        auto snapshot = values.decode(*decoded);
        REQUIRE(snapshot);
        compare(expected, *snapshot);
        BumpAllocator receiver;
        auto restored = TokenSnapshotAccess::restore(receiver, *snapshot, {}, {});
        REQUIRE(restored);
        compare(expected, TokenSnapshotAccess::capture(*restored));
    }
}

TEST_CASE("Token value codec preserves semantic values independently of record storage", "[slcu]") {
    std::vector<TokenSnapshot> originals;
    {
        BumpAllocator arena;
        auto save = [&](Token token) { originals.push_back(TokenSnapshotAccess::capture(token)); };
        std::string text("a\0b", 3);
        save(Token(arena, TokenKind::StringLiteral, {}, "raw", {}, std::string_view(text)));
        save(Token(arena, TokenKind::IntegerLiteral, {}, "raw", {},
                   SVInt::fromString("130'sh1xz123456789abcdef")));
        for (auto base : LiteralBase_traits::values) {
            for (bool sign : {false, true})
                save(Token(arena, TokenKind::IntegerBase, {}, "raw", {}, base, sign));
        }
        for (auto bit : {logic_t(0), logic_t(1), logic_t::x, logic_t::z})
            save(Token(arena, TokenKind::UnbasedUnsizedLiteral, {}, "raw", {}, bit));
        for (auto bits : {uint64_t(0x8000000000000000), uint64_t(0x7ff0000000000000),
                          uint64_t(0x7ff8000000000123)})
            save(Token(arena, TokenKind::RealLiteral, {}, "raw", {}, std::bit_cast<double>(bits),
                       true, std::nullopt));
        for (auto unit : TimeUnit_traits::values)
            save(Token(arena, TokenKind::TimeLiteral, {}, "raw", {}, 2.5, true, unit));
        for (auto name : KnownSystemName_traits::values)
            save(Token(arena, TokenKind::SystemIdentifier, {}, "$raw", {}, name));
    }
    std::vector<TokenSnapshot> snapshots;
    {
        Values values;
        for (const auto& original : originals) {
            auto payload = values.encode(original);
            REQUIRE(payload);
            auto bytes = encodeToken(*payload);
            auto decoded = decodeToken(bytes);
            REQUIRE(decoded);
            auto snapshot = values.decode(*decoded);
            REQUIRE(snapshot);
            snapshots.push_back(std::move(*snapshot));
        }
    }
    BumpAllocator receiver;
    std::vector<Token> tokens;
    for (size_t i = 0; i < snapshots.size(); i++) {
        compare(originals[i], snapshots[i]);
        auto token = TokenSnapshotAccess::restore(receiver, snapshots[i], {}, {});
        REQUIRE(token);
        tokens.push_back(*token);
    }
    snapshots.clear();
    for (size_t i = 0; i < tokens.size(); i++)
        compare(originals[i], TokenSnapshotAccess::capture(tokens[i]));
}

TEST_CASE("Token value decoding rejects unresolved values spelling and text budget", "[slcu]") {
    BumpAllocator arena;
    auto snapshot = TokenSnapshotAccess::capture(
        Token(arena, TokenKind::StringLiteral, {}, "raw", {}, "value"sv));
    Values values;
    auto payload = values.encode(snapshot);
    REQUIRE(payload);
    CHECK(values.decode(*payload, 8));
    CHECK_FALSE(values.decode(*payload, 7));
    auto invalid = *payload;
    invalid.rawText = {99};
    CHECK_FALSE(values.decode(invalid));
    invalid = *payload;
    invalid.stringValue = {99};
    CHECK_FALSE(values.decode(invalid));
    snapshot = TokenSnapshotAccess::capture(Token::createMissing(arena, TokenKind::Semicolon, {}));
    payload = values.encode(snapshot);
    REQUIRE(payload);
    values.strings[size_t(payload->rawText.value - 1)] = "bad spelling";
    CHECK_FALSE(values.decode(*payload));
    snapshot.rawText = "bad spelling";
    auto count = values.strings.size();
    CHECK_FALSE(values.encode(snapshot));
    CHECK(values.strings.size() == count);
    auto absent = values.encode(TokenSnapshotAccess::capture(Token{}));
    REQUIRE(absent);
    CHECK(values.decode(*absent));
    CHECK(values.strings.size() == count);
}

TEST_CASE("Trivia value records own text and preserve explicit graph references", "[slcu]") {
    std::string storage;
    auto intern = [&](std::string_view text) -> nonstd::expected<StringId, std::string> {
        storage = text;
        return StringId{1};
    };
    auto resolve = [&](StringId id) -> nonstd::expected<std::string_view, std::string> {
        if (id.value != 1)
            return nonstd::make_unexpected("missing text"s);
        return storage;
    };
    auto encoded = encodeTriviaValue({TriviaKind::BlockComment, "/* text */", true}, {7}, {}, {},
                                     intern);
    REQUIRE(encoded);
    CHECK(encoded->location == LocationId{7});
    auto payload = decodeTrivia(encodeTrivia(*encoded));
    REQUIRE(payload);
    CHECK_FALSE(decodeTriviaValue(*payload, resolve, 9));
    auto snapshot = decodeTriviaValue(*payload, resolve, 10);
    REQUIRE(snapshot);
    storage.clear();
    CHECK(snapshot->rawText == "/* text */");
    CHECK(snapshot->hasExplicitLocation);
    BumpAllocator receiver;
    SourceLocation location(BufferID(1, "restored"), 4);
    auto trivia = TokenSnapshotAccess::restoreTrivia(receiver, *snapshot, location);
    REQUIRE(trivia);
    snapshot->rawText.clear();
    CHECK(trivia->getRawText() == "/* text */");
    CHECK(trivia->getExplicitLocation() == location);

    encoded = encodeTriviaValue({TriviaKind::Directive, "", false}, {}, {9}, {}, intern);
    REQUIRE(encoded);
    auto directive = decodeTriviaValue(*encoded, resolve, 0);
    REQUIRE(directive);
    CHECK(directive->kind == TriviaKind::Directive);
    CHECK(encoded->syntax == SyntaxId{9});
    CHECK_FALSE(directive->hasExplicitLocation);
    std::array<TokenId, 2> tokens{{{3}, {8}}};
    encoded = encodeTriviaValue({TriviaKind::SkippedTokens, "", false}, {}, {}, tokens, intern);
    REQUIRE(encoded);
    CHECK(encoded->tokens == std::vector<TokenId>(tokens.begin(), tokens.end()));
    CHECK(decodeTriviaValue(*encoded, resolve, 0));
    CHECK_FALSE(encodeTriviaValue({TriviaKind::Whitespace, " ", true}, {}, {}, {}, intern));
    CHECK_FALSE(encodeTriviaValue({TriviaKind::Directive, "bad", false}, {}, {9}, {}, intern));
}
