// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/ConcatenationCodec.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/EvalContext.h"
#include "slang/ast/expressions/LiteralExpressions.h"
#include "slang/ast/expressions/OperatorExpressions.h"
#include "slang/ast/symbols/CompilationUnitSymbols.h"
#include "slang/ast/types/Type.h"

using namespace slang::serialization::detail;

namespace {
struct ConcatenationFixture {
    Expression* first;
    Expression* second;
    Expression* concat;
    Expression* count;
    Expression* root;
};

ConcatenationFixture makeConcatenation(Compilation& compilation, bool replication) {
    auto& nibble = compilation.getType(4, IntegralFlags::FourState);
    auto first = compilation.emplace<IntegerLiteral>(compilation, nibble, SVInt(4, 3, false), false,
                                                     SourceRange{});
    auto second = compilation.emplace<IntegerLiteral>(compilation, nibble, SVInt(4, 10, false),
                                                      false, SourceRange{});
    Expression* values[]{first, second};
    auto operands = compilation.copyFrom(std::span<Expression* const>(values));
    auto concat = compilation.emplace<ConcatenationExpression>(
        compilation.getType(8, IntegralFlags::FourState), operands, SourceRange{});
    auto count = compilation.emplace<IntegerLiteral>(compilation, compilation.getIntType(),
                                                     SVInt(32, 2, true), false, SourceRange{});
    Expression* root = concat;
    if (replication)
        root = compilation.emplace<ReplicationExpression>(
            compilation.getType(16, IntegralFlags::FourState), *count, *concat, SourceRange{});
    return {first, second, concat, count, root};
}
} // namespace

TEST_CASE("Concatenation codecs resolve receiving identities after producer destruction",
          "[slcu]") {
    bool replication = GENERATE(false, true);
    bool cached = GENERATE(false, true);
    std::vector<byte> bytes;
    std::optional<ConstantValue> constant;
    {
        Compilation producer;
        auto fixture = makeConcatenation(producer, replication);
        if (cached) {
            EvalContext eval(ASTContext(producer.getRootNoFinalize(), LookupLocation::max),
                             EvalFlags::CacheResults);
            REQUIRE(fixture.root->eval(eval));
        }
        auto string = [](std::string_view) -> nonstd::expected<StringId, std::string> {
            FAIL("unexpected string reference");
            return StringId{};
        };
        auto location = [](SourceLocation loc) -> nonstd::expected<LocationId, std::string> {
            CHECK(loc == SourceLocation{});
            return LocationId{};
        };
        auto syntax = [](const SyntaxNode&) -> nonstd::expected<SyntaxId, std::string> {
            FAIL("unexpected syntax reference");
            return SyntaxId{};
        };
        auto symbol = [&](const Symbol& value) -> nonstd::expected<Reference, std::string> {
            CHECK(&value == fixture.root->type);
            return localReference(ObjectId{1});
        };
        auto expression = [&](const Expression& value) -> nonstd::expected<Reference, std::string> {
            if (&value == fixture.first)
                return localReference(ObjectId{2});
            if (&value == fixture.second)
                return localReference(ObjectId{3});
            if (&value == fixture.concat)
                return localReference(ObjectId{4});
            REQUIRE(&value == fixture.count);
            return localReference(ObjectId{5});
        };
        auto value = [&](const ConstantValue& item) -> nonstd::expected<ValueId, std::string> {
            constant = item;
            return ValueId{1};
        };
        auto payload = captureConcatenation(producer, *fixture.root,
                                            {string, location, syntax, symbol}, expression, value);
        REQUIRE(payload);
        auto encoded = encodeConcatenationPayload(*payload);
        REQUIRE(encoded);
        bytes = std::move(*encoded);
    }
    Compilation destination;
    auto fixture = makeConcatenation(destination, replication);
    auto string = [](StringId) -> nonstd::expected<std::string_view, std::string> { return ""sv; };
    auto location = [](LocationId) -> nonstd::expected<SourceLocation, std::string> {
        return SourceLocation{};
    };
    auto syntax = [](SyntaxId) -> const SyntaxNode* { return nullptr; };
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        return ref == localReference(ObjectId{1}) ? fixture.root->type : nullptr;
    };
    auto expression = [&](const Reference& ref) -> Expression* {
        if (ref == localReference(ObjectId{2}))
            return fixture.first;
        if (ref == localReference(ObjectId{3}))
            return fixture.second;
        if (ref == localReference(ObjectId{4}))
            return fixture.concat;
        return ref == localReference(ObjectId{5}) ? fixture.count : nullptr;
    };
    auto saved = constant ? destination.allocConstant(std::move(*constant)) : nullptr;
    auto value = [&](ValueId id) -> const ConstantValue* {
        return id.value == 1 ? saved : nullptr;
    };
    SymbolRestoreContext context{string, location, syntax, symbol};
    auto kind = replication ? ExpressionKind::Replication : ExpressionKind::Concatenation;
    auto payload = decodeConcatenationPayload(bytes, kind);
    REQUIRE(payload);
    auto restored = restoreConcatenation(destination, *payload, context, expression, value);
    REQUIRE(restored);
    CHECK((*restored)->getConstant() == saved);
    auto bad = *payload;
    bad.operands.front() = localReference(ObjectId{1});
    CHECK_FALSE(restoreConcatenation(destination, bad, context, expression, value));
    if (replication) {
        bad = *payload;
        bad.count = localReference(ObjectId{999});
        CHECK_FALSE(restoreConcatenation(destination, bad, context, expression, value));
        CHECK(&(*restored)->as<ReplicationExpression>().count() == fixture.count);
    }
    else {
        auto operands = (*restored)->as<ConcatenationExpression>().operands();
        REQUIRE(operands.size() == 2);
        CHECK(operands[0] == fixture.first);
        CHECK(operands[1] == fixture.second);
    }
    bytes.clear();
    bytes.shrink_to_fit();
    payload->operands.clear();
    EvalContext eval(ASTContext(destination.getRootNoFinalize(), LookupLocation::max));
    auto result = (*restored)->eval(eval);
    REQUIRE(result.isInteger());
    CHECK(result.integer() == (replication ? 0x3a3a : 0x3a));
}
