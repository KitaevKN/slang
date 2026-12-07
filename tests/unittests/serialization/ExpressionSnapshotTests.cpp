// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/ExpressionSnapshot.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/EvalContext.h"
#include "slang/ast/expressions/LiteralExpressions.h"
#include "slang/ast/symbols/AttributeSymbol.h"
#include "slang/ast/symbols/CompilationUnitSymbols.h"

using namespace slang::serialization::detail;

TEST_CASE("Common expression snapshots distinguish deferred successful and failed caches",
          "[slcu]") {
    auto state = GENERATE(0, 1, 2);
    ExpressionSnapshot snapshot;
    std::optional<ConstantValue> constant;
    {
        Compilation producer;
        Expression* expression;
        if (state == 2)
            expression = producer.emplace<InvalidExpression>(nullptr, producer.getErrorType());
        else
            expression = producer.emplace<RealLiteral>(producer.getRealType(), 1.5, SourceRange{});
        if (state) {
            EvalContext context(ASTContext(producer.getRootNoFinalize(), LookupLocation::max),
                                EvalFlags::CacheResults);
            auto result = expression->eval(context);
            CHECK(bool(result) == (state == 1));
        }
        auto captured = ExpressionSnapshotAccess::capture(producer, *expression);
        REQUIRE(captured);
        snapshot = std::move(*captured);
        CHECK(bool(snapshot.constant) == (state != 0));
        if (snapshot.constant)
            constant = *snapshot.constant;
    }
    Compilation destination;
    snapshot.type = state == 2 ? &destination.getErrorType() : &destination.getRealType();
    snapshot.constant = constant ? destination.allocConstant(std::move(*constant)) : nullptr;
    Expression* expression;
    if (state == 2)
        expression = destination.emplace<InvalidExpression>(nullptr, *snapshot.type);
    else
        expression = destination.emplace<RealLiteral>(*snapshot.type, 1.5, SourceRange{});
    REQUIRE(ExpressionSnapshotAccess::restore(destination, *expression, snapshot));
    CHECK(expression->getConstant() == snapshot.constant);
    auto captured = ExpressionSnapshotAccess::capture(destination, *expression);
    REQUIRE(captured);
    CHECK(captured->constant == snapshot.constant);
    if (state == 2) {
        REQUIRE(expression->getConstant());
        CHECK_FALSE(*expression->getConstant());
    }
    destination.freeze();
    EvalContext context(ASTContext(destination.getRootNoFinalize(), LookupLocation::max));
    auto result = expression->eval(context);
    CHECK(bool(result) == (state != 2));
    if (result)
        CHECK(result.real() == 1.5);
    CHECK_FALSE(ExpressionSnapshotAccess::restore(destination, *expression, snapshot));
}

TEST_CASE("Common expression snapshots retain shared attribute identities", "[slcu]") {
    Compilation compilation;
    auto value = compilation.allocConstant(SVInt(32, 7, true));
    auto attribute = compilation.emplace<AttributeSymbol>("saved", SourceLocation{}, *value);
    auto expression = compilation.emplace<NullLiteral>(compilation.getNullType(), SourceRange{});
    ExpressionSnapshot snapshot;
    snapshot.kind = ExpressionKind::NullLiteral;
    snapshot.type = &compilation.getNullType();
    snapshot.attributes = {attribute, attribute};
    REQUIRE(ExpressionSnapshotAccess::restore(compilation, *expression, snapshot));
    auto attributes = compilation.getAttributes(*expression);
    REQUIRE(attributes.size() == 2);
    CHECK(attributes[0] == attribute);
    CHECK(attributes[1] == attribute);
    CHECK_FALSE(ExpressionSnapshotAccess::restore(compilation, *expression, snapshot));
    auto wrong = compilation.emplace<NullLiteral>(compilation.getNullType(), SourceRange{});
    snapshot.kind = ExpressionKind::UnboundedLiteral;
    CHECK_FALSE(ExpressionSnapshotAccess::restore(compilation, *wrong, snapshot));
    snapshot.kind = ExpressionKind::NullLiteral;
    snapshot.type = &compilation.getIntType();
    CHECK_FALSE(ExpressionSnapshotAccess::restore(compilation, *wrong, snapshot));
}
