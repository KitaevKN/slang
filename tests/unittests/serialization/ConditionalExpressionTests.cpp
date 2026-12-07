// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/ConditionalExpressionCodec.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/EvalContext.h"
#include "slang/ast/Patterns.h"
#include "slang/ast/expressions/LiteralExpressions.h"
#include "slang/ast/symbols/CompilationUnitSymbols.h"
#include "slang/ast/types/Type.h"

using namespace slang::serialization::detail;

TEST_CASE("Conditional codecs preserve private flags shared branches and predicate storage",
          "[slcu]") {
    bool isConst = GENERATE(false, true);
    bool isTrue = GENERATE(false, true);
    bool patterned = GENERATE(false, true);
    bool shared = GENERATE(false, true);
    bool cached = GENERATE(false, true);
    auto opLocation = SourceLocation(BufferID::getPlaceholder(), 7);
    std::vector<byte> bytes;
    std::optional<ConstantValue> constant;
    auto expected = shared || patterned || isTrue ? 6 : 9;
    {
        Compilation producer;
        auto literal = [&](uint64_t value) {
            return producer.emplace<IntegerLiteral>(producer, producer.getIntType(),
                                                    SVInt(32, value, true), false, SourceRange{});
        };
        auto left = literal(6);
        auto right = shared ? left : literal(9);
        auto predicate = literal(isTrue);
        auto wildcard = producer.emplace<WildcardPattern>(SourceRange{});
        ConditionalExpression::Condition conditions[] = {
            {predicate, patterned ? wildcard : nullptr}};
        auto expression = producer.emplace<ConditionalExpression>(producer.getIntType(), conditions,
                                                                  opLocation, *left, *right,
                                                                  SourceRange{}, isConst, isTrue);
        auto snapshot = ConditionalExpressionSnapshotAccess::capture(producer, *expression);
        if (patterned && isConst) {
            CHECK_FALSE(snapshot);
            return;
        }
        REQUIRE(snapshot);
        if (cached) {
            EvalContext eval(ASTContext(producer.getRootNoFinalize(), LookupLocation::max),
                             EvalFlags::CacheResults);
            CHECK(expression->eval(eval).integer() == expected);
        }
        auto string = [](std::string_view) -> nonstd::expected<StringId, std::string> {
            FAIL("unexpected conditional string");
            return StringId{};
        };
        auto location = [](SourceLocation loc) -> nonstd::expected<LocationId, std::string> {
            return loc == SourceLocation{} ? LocationId{} : LocationId{loc.offset() + 1};
        };
        auto syntax = [](const SyntaxNode&) -> nonstd::expected<SyntaxId, std::string> {
            FAIL("unexpected conditional syntax");
            return SyntaxId{};
        };
        auto symbol = [&](const Symbol& value) -> nonstd::expected<Reference, std::string> {
            CHECK(&value == &producer.getIntType());
            return localReference(ObjectId{1});
        };
        auto reference = [&](const Expression& value) -> nonstd::expected<Reference, std::string> {
            if (&value == left)
                return localReference(ObjectId{2});
            if (&value == right)
                return localReference(ObjectId{3});
            CHECK(&value == predicate);
            return localReference(ObjectId{4});
        };
        auto pattern = [&](const Pattern& value) -> nonstd::expected<Reference, std::string> {
            CHECK(&value == wildcard);
            return localReference(ObjectId{5});
        };
        auto value = [&](const ConstantValue& cv) -> nonstd::expected<ValueId, std::string> {
            constant = cv;
            return ValueId{1};
        };
        auto payload = captureConditionalExpression(producer, *expression,
                                                    {string, location, syntax, symbol}, reference,
                                                    pattern, value);
        REQUIRE(payload);
        auto encoded = encodeConditionalExpressionPayload(*payload);
        REQUIRE(encoded);
        bytes = std::move(*encoded);
    }
    Compilation destination;
    auto literal = [&](uint64_t value) {
        return destination.emplace<IntegerLiteral>(destination, destination.getIntType(),
                                                   SVInt(32, value, true), false, SourceRange{});
    };
    auto left = literal(6);
    auto right = shared ? left : literal(9);
    auto predicate = literal(isTrue);
    auto wildcard = destination.emplace<WildcardPattern>(SourceRange{});
    auto saved = constant ? destination.allocConstant(std::move(*constant)) : nullptr;
    auto string = [](StringId) -> nonstd::expected<std::string_view, std::string> { return ""sv; };
    auto location = [](LocationId id) -> nonstd::expected<SourceLocation, std::string> {
        if (id.value > 8)
            return nonstd::make_unexpected("missing conditional test location"s);
        return id.value ? SourceLocation(BufferID::getPlaceholder(), id.value - 1)
                        : SourceLocation{};
    };
    auto syntax = [](SyntaxId) -> const SyntaxNode* { return nullptr; };
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        return ref == localReference(ObjectId{1}) ? &destination.getIntType() : nullptr;
    };
    auto reference = [&](const Reference& ref) -> Expression* {
        if (ref == localReference(ObjectId{2}))
            return left;
        if (ref == localReference(ObjectId{3}))
            return right;
        return ref == localReference(ObjectId{4}) ? predicate : nullptr;
    };
    auto pattern = [&](const Reference& ref) -> const Pattern* {
        return ref == localReference(ObjectId{5}) ? wildcard : nullptr;
    };
    auto value = [&](ValueId id) -> const ConstantValue* {
        return id == ValueId{1} ? saved : nullptr;
    };
    auto payload = decodeConditionalExpressionPayload(bytes);
    REQUIRE(payload);
    SymbolRestoreContext context{string, location, syntax, symbol};
    auto expression = restoreConditionalExpression(destination, *payload, context, reference,
                                                   pattern, value);
    REQUIRE(expression);
    CHECK(&(*expression)->left() == left);
    CHECK(&(*expression)->right() == right);
    CHECK((*expression)->opLoc == opLocation);
    auto state = ConditionalExpressionSnapshotAccess::capture(destination, **expression);
    REQUIRE(state);
    CHECK(state->isConst == isConst);
    CHECK(state->isTrue == isTrue);
    CHECK(bool((*expression)->getConstant()) == cached);
    auto bad = *payload;
    bad.conditions.front().expression = localReference(ObjectId{999});
    CHECK_FALSE(restoreConditionalExpression(destination, bad, context, reference, pattern, value));
    bad = *payload;
    bad.isConst = false;
    bad.conditions.front().pattern = localReference(ObjectId{999});
    CHECK_FALSE(restoreConditionalExpression(destination, bad, context, reference, pattern, value));
    bytes.clear();
    bytes.shrink_to_fit();
    payload->conditions.clear();
    state->conditions.clear();
    REQUIRE((*expression)->conditions.size() == 1);
    CHECK((*expression)->conditions.front().expr.get() == predicate);
    CHECK((*expression)->conditions.front().pattern == (patterned ? wildcard : nullptr));
    EvalContext eval(ASTContext(destination.getRootNoFinalize(), LookupLocation::max));
    CHECK((*expression)->eval(eval).integer() == expected);
}
