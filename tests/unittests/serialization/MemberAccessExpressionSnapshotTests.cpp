// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/MemberAccessExpressionSnapshot.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/EvalContext.h"
#include "slang/ast/expressions/SelectExpressions.h"
#include "slang/ast/symbols/CompilationUnitSymbols.h"
#include "slang/ast/symbols/VariableSymbols.h"

using namespace slang::serialization::detail;

TEST_CASE("Member access snapshots retain resolved members and expression caches", "[slcu]") {
    auto scenario = GENERATE(0, 1, 2, 3);
    bool cached = GENERATE(false, true);
    const char* inputs[]{
        "parameter struct packed {logic [3:0] a; logic [3:0] b;} p = 8'h3a; "
        "logic [3:0] value = p.a;",
        "parameter union packed {int a; logic [31:0] b;} p = 32'd3; int value = p.a;",
        "parameter struct {int a; int b;} p = '{3, 10}; int value = p.a;",
        "class C; int a; endclass C c; int value = c.a;"};
    CAPTURE(scenario, cached);
    Compilation compilation;
    compilation.addSyntaxTree(SyntaxTree::fromText(inputs[scenario]));
    auto unit = compilation.getCompilationUnits().front();
    auto& variable = unit->find<VariableSymbol>("value");
    auto initializer = variable.getInitializer();
    REQUIRE(initializer);
    auto& expression = initializer->unwrapImplicitConversions().as<MemberAccessExpression>();
    if (cached) {
        EvalContext eval(ASTContext(*unit, LookupLocation::max), EvalFlags::CacheResults);
        auto result = expression.eval(eval);
        if (scenario == 3)
            CHECK(result.bad());
        else {
            REQUIRE(result.isInteger());
            REQUIRE(expression.getConstant());
        }
    }
    auto snapshot = MemberAccessExpressionSnapshotAccess::capture(compilation, expression);
    REQUIRE(snapshot);
    CHECK(snapshot->value == &expression.value());
    CHECK(snapshot->member == &expression.member);
    // The snapshot keeps const graph references; the receiver supplies the matching mutable node.
    auto& value = const_cast<Expression&>(expression.value());
    auto restored = MemberAccessExpressionSnapshotAccess::restore(compilation, *snapshot, value);
    REQUIRE(restored);
    CHECK(*restored != &expression);
    CHECK(&(*restored)->member == &expression.member);
    CHECK(&(*restored)->value() == &value);
    CHECK((*restored)->type == expression.type);
    CHECK((*restored)->syntax == expression.syntax);
    CHECK((*restored)->sourceRange == expression.sourceRange);
    CHECK((*restored)->getConstant() == expression.getConstant());
    CHECK(validateMemberAccessExpression(compilation, **restored));
    EvalContext eval(ASTContext(*unit, LookupLocation::max));
    auto result = (*restored)->eval(eval);
    if (scenario == 3)
        CHECK(result.bad());
    else {
        REQUIRE(result.isInteger());
        CHECK(result.integer() == 3);
    }

    auto invalid = *snapshot;
    invalid.member = nullptr;
    CHECK_FALSE(MemberAccessExpressionSnapshotAccess::restore(compilation, invalid, value));
    invalid = *snapshot;
    invalid.member = unit;
    CHECK_FALSE(MemberAccessExpressionSnapshotAccess::restore(compilation, invalid, value));
    invalid = *snapshot;
    invalid.common.kind = ExpressionKind::Invalid;
    CHECK_FALSE(MemberAccessExpressionSnapshotAccess::restore(compilation, invalid, value));
    invalid = *snapshot;
    invalid.value = nullptr;
    CHECK_FALSE(MemberAccessExpressionSnapshotAccess::restore(compilation, invalid, value));
    Compilation foreign;
    foreign.addSyntaxTree(SyntaxTree::fromText("int unrelated;"));
    invalid = *snapshot;
    invalid.member = &foreign.getCompilationUnits().front()->find<VariableSymbol>("unrelated");
    CHECK_FALSE(MemberAccessExpressionSnapshotAccess::restore(compilation, invalid, value));
    compilation.freeze();
    CHECK_FALSE(MemberAccessExpressionSnapshotAccess::restore(compilation, *snapshot, value));
}
