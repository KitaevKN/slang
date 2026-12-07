// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/TokenSnapshot.h"
#include "Test.h"
#include <bit>

#include "slang/parsing/Lexer.h"
#include "slang/util/BumpAllocator.h"

using namespace slang::serialization::detail;

namespace {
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
            auto& other = std::get<T>(b.value);
            if constexpr (std::is_same_v<T, double>)
                CHECK(std::bit_cast<uint64_t>(value) == std::bit_cast<uint64_t>(other));
            else if constexpr (std::is_same_v<T, logic_t>)
                CHECK(value.value == other.value);
            else if constexpr (std::is_same_v<T, SVInt>)
                CHECK(exactlyEqual(value, other));
            else
                CHECK(value == other);
        },
        a.value);
}
} // namespace

TEST_CASE("Token snapshots restore every missing token kind without lexing", "[slcu]") {
    SourceLocation location(BufferID(1, "saved"), 7);
    for (auto kind : TokenKind_traits::values) {
        BumpAllocator original;
        auto token = Token::createMissing(original, kind, location);
        auto snapshot = TokenSnapshotAccess::capture(token);
        BumpAllocator restored;
        auto result = TokenSnapshotAccess::restore(restored, snapshot, location, {});
        REQUIRE(result);
        CHECK(result->location() == location);
        compare(snapshot, TokenSnapshotAccess::capture(*result));
    }
    BumpAllocator alloc;
    auto before = alloc.getTotalBytesAllocated();
    auto absent = TokenSnapshotAccess::capture(Token{});
    auto restored = TokenSnapshotAccess::restore(alloc, absent, SourceLocation::NoLocation, {});
    REQUIRE(restored);
    CHECK_FALSE(restored->valid());
    CHECK(alloc.getTotalBytesAllocated() == before);
}

TEST_CASE("Token literal snapshots own values and preserve floating point bits", "[slcu]") {
    std::vector<TokenSnapshot> snapshots;
    SourceLocation location(BufferID(1, "saved"), 0);
    {
        BumpAllocator original;
        std::string raw = "not reparsed";
        std::string value("a\0b", 3);
        snapshots.push_back(TokenSnapshotAccess::capture(
            Token(original, TokenKind::StringLiteral, {}, raw, location, std::string_view(value))));
        // IncludeFileName's ordinary constructor leaves its unused extra storage uninitialized.
        snapshots.push_back(TokenSnapshotAccess::capture(
            Token(original, TokenKind::IncludeFileName, {}, "<missing.svh>", location)));
        SVInt integer = SVInt::fromString("130'sh1xz123456789abcdef");
        snapshots.push_back(TokenSnapshotAccess::capture(
            Token(original, TokenKind::IntegerLiteral, {}, raw, location, integer)));
        for (auto bits : {uint64_t(0x8000000000000000), uint64_t(0x7ff0000000000000),
                          uint64_t(0x7ff8000000000123)}) {
            snapshots.push_back(TokenSnapshotAccess::capture(
                Token(original, TokenKind::RealLiteral, {}, raw, location,
                      std::bit_cast<double>(bits), true, std::nullopt)));
        }
        for (auto unit : TimeUnit_traits::values) {
            snapshots.push_back(TokenSnapshotAccess::capture(
                Token(original, TokenKind::TimeLiteral, {}, raw, location, 2.5, false, unit)));
        }
        for (auto bit : {logic_t(0), logic_t(1), logic_t::x, logic_t::z}) {
            snapshots.push_back(TokenSnapshotAccess::capture(
                Token(original, TokenKind::UnbasedUnsizedLiteral, {}, "'x", location, bit)));
        }
    }
    BumpAllocator restored;
    std::vector<Token> tokens;
    for (auto& snapshot : snapshots) {
        auto token = TokenSnapshotAccess::restore(restored, snapshot, location, {});
        REQUIRE(token);
        compare(snapshot, TokenSnapshotAccess::capture(*token));
        tokens.push_back(*token);
    }
    snapshots.clear();
    CHECK(tokens[0].rawText() == "not reparsed");
    CHECK(tokens[0].valueText() == std::string("a\0b", 3));
    CHECK(tokens[1].rawText() == "<missing.svh>");
    CHECK(tokens[2].intValue().getBitWidth() == 130);
}

TEST_CASE("Token snapshots preserve lexed data and resolved trivia", "[slcu]") {
    BumpAllocator restored;
    std::vector<Token> tokens;
    std::vector<std::string> spellings;
    {
        SourceManager source;
        auto buffer = source.assignText(
            "  foo \"a\\nb\" 123 1.25 1ns $bits `timescale 'x end /* trailing */\n");
        BumpAllocator arena;
        Diagnostics diagnostics;
        Lexer lexer(buffer, arena, diagnostics, source);
        for (;;) {
            auto original = lexer.lex();
            auto snapshot = TokenSnapshotAccess::capture(original);
            std::vector<Trivia> trivia;
            for (const auto& entry : original.trivia()) {
                auto result = TokenSnapshotAccess::restoreTrivia(
                    restored, TokenSnapshotAccess::captureTrivia(entry));
                REQUIRE(result);
                trivia.push_back(*result);
            }
            auto token = TokenSnapshotAccess::restore(restored, snapshot, original.location(),
                                                      trivia);
            REQUIRE(token);
            compare(snapshot, TokenSnapshotAccess::capture(*token));
            CHECK(token->trivia().size() == original.trivia().size());
            tokens.push_back(*token);
            spellings.push_back(original.toString());
            if (original.kind == TokenKind::EndOfFile)
                break;
        }
    }
    // Both token values and trivia must survive destruction of the producer.
    for (size_t i = 0; i < tokens.size(); i++)
        CHECK(tokens[i].toString() == spellings[i]);
}

TEST_CASE("Token snapshot rejects incompatible payloads before arena allocation", "[slcu]") {
    BumpAllocator original;
    auto valid = TokenSnapshotAccess::capture(Token(original, TokenKind::RealLiteral, {}, "1.0",
                                                    SourceLocation{}, 1.0, false, std::nullopt));
    BumpAllocator target;
    auto reject = [&](const TokenSnapshot& snapshot) {
        auto before = target.getTotalBytesAllocated();
        CHECK_FALSE(TokenSnapshotAccess::restore(target, snapshot, {}, {}));
        CHECK(target.getTotalBytesAllocated() == before);
    };
    auto invalid = valid;
    invalid.value = std::string("wrong payload");
    reject(invalid);
    invalid = valid;
    invalid.numericFlags.raw = 0xff;
    reject(invalid);
    invalid = valid;
    invalid.kind = TokenKind(65535);
    reject(invalid);
    invalid = valid;
    invalid.kind = TokenKind::TimeLiteral;
    invalid.numericFlags.raw = uint8_t(7 << 3);
    reject(invalid);
    invalid = TokenSnapshotAccess::capture(
        Token::createMissing(original, TokenKind::Semicolon, {}));
    invalid.rawText = "not a semicolon";
    reject(invalid);
}

TEST_CASE("Trivia restoration copies text and binds resolved graph edges", "[slcu]") {
    BumpAllocator original;
    SourceLocation location(BufferID(1, "saved"), 9);
    TriviaSnapshot snapshot;
    {
        std::string text = "/* hi */";
        auto trivia =
            Trivia(TriviaKind::BlockComment, text).withLocation(original, location + text.size());
        snapshot = TokenSnapshotAccess::captureTrivia(trivia);
        CHECK(snapshot.hasExplicitLocation);
        CHECK(trivia.getExplicitLocation() == location);
    }
    BumpAllocator restored;
    auto comment = TokenSnapshotAccess::restoreTrivia(restored, snapshot, location);
    REQUIRE(comment);
    snapshot.rawText.clear();
    CHECK(comment->getRawText() == "/* hi */");
    CHECK(comment->getExplicitLocation() == location);
    std::array tokens{Token(restored, TokenKind::Identifier, {}, "id", location)};
    auto skipped = TokenSnapshotAccess::restoreTrivia(restored,
                                                      {TriviaKind::SkippedTokens, "", false}, {},
                                                      tokens);
    REQUIRE(skipped);
    tokens[0] = {};
    REQUIRE(skipped->getSkippedTokens().size() == 1);
    CHECK(skipped->getSkippedTokens()[0].rawText() == "id");
    CHECK(skipped->getExplicitLocation() == location);

    auto tree = syntax::SyntaxTree::fromText("module m; endmodule");
    auto syntaxTrivia = TokenSnapshotAccess::restoreTrivia(restored,
                                                           {TriviaKind::SkippedSyntax, "", false},
                                                           {}, {}, &tree->root());
    REQUIRE(syntaxTrivia);
    CHECK(syntaxTrivia->syntax() == &tree->root());
    // The syntax node is an explicit caller-resolved edge, not copied or reparsed.
    auto before = restored.getTotalBytesAllocated();
    CHECK_FALSE(
        TokenSnapshotAccess::restoreTrivia(restored, {TriviaKind::SkippedSyntax, "", false}));
    CHECK_FALSE(
        TokenSnapshotAccess::restoreTrivia(restored, {TriviaKind::SkippedTokens, "", false}));
    CHECK_FALSE(TokenSnapshotAccess::restoreTrivia(restored, {TriviaKind::Whitespace, " ", true}));
    CHECK_FALSE(TokenSnapshotAccess::restoreTrivia(restored, {TriviaKind::Whitespace, " ", false},
                                                   {}, {}, &tree->root()));
    CHECK(restored.getTotalBytesAllocated() == before);
}
