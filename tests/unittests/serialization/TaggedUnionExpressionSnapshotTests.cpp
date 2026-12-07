// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/TaggedUnionExpressionSnapshot.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/EvalContext.h"
#include "slang/ast/expressions/MiscExpressions.h"
#include "slang/ast/symbols/CompilationUnitSymbols.h"
#include "slang/ast/symbols/VariableSymbols.h"

using namespace slang::serialization::detail;

TEST_CASE("Tagged union native snapshots preserve void members and cached values", "[slcu]") {
    bool voidMember = GENERATE(false, true);
    bool cached = GENERATE(false, true);
    Compilation compilation;
    auto text = voidMember ? "union tagged {int a; void b;} value = tagged b;"
                           : "union tagged {int a; void b;} value = tagged a 7;";
    compilation.addSyntaxTree(SyntaxTree::fromText(text));
    auto unit = compilation.getCompilationUnits().front();
    auto& variable = unit->find<VariableSymbol>("value");
    auto initializer = variable.getInitializer();
    REQUIRE(initializer);
    REQUIRE(initializer->kind == ExpressionKind::TaggedUnion);
    auto& expression = initializer->as<TaggedUnionExpression>();
    if (cached) {
        EvalContext eval(ASTContext(*unit, LookupLocation::max), EvalFlags::CacheResults);
        REQUIRE(expression.eval(eval).isUnion());
        REQUIRE(expression.getConstant());
    }
    auto snapshot = TaggedUnionExpressionSnapshotAccess::capture(compilation, expression);
    REQUIRE(snapshot);
    CHECK(snapshot->member == &expression.member);
    CHECK(bool(snapshot->value) == !voidMember);
    auto restored = TaggedUnionExpressionSnapshotAccess::restore(compilation, *snapshot);
    REQUIRE(restored);
    CHECK(*restored != &expression);
    CHECK(&(*restored)->member == &expression.member);
    CHECK((*restored)->valueExpr == expression.valueExpr);
    CHECK((*restored)->type == expression.type);
    CHECK((*restored)->syntax == expression.syntax);
    CHECK((*restored)->sourceRange == expression.sourceRange);
    CHECK((*restored)->getConstant() == expression.getConstant());
    EvalContext eval(ASTContext(*unit, LookupLocation::max));
    auto value = (*restored)->eval(eval);
    REQUIRE(value.isUnion());
    CHECK(value.unionVal()->activeMember == (voidMember ? 1 : 0));
    if (voidMember)
        CHECK(value.unionVal()->value.bad());
    else {
        REQUIRE(value.unionVal()->value.isInteger());
        CHECK(value.unionVal()->value.integer() == 7);
    }
    auto invalid = *snapshot;
    invalid.member = nullptr;
    CHECK_FALSE(TaggedUnionExpressionSnapshotAccess::restore(compilation, invalid));
    invalid = *snapshot;
    invalid.common.kind = ExpressionKind::Invalid;
    CHECK_FALSE(TaggedUnionExpressionSnapshotAccess::restore(compilation, invalid));
    auto wrongMember = compilation.emplace<TaggedUnionExpression>(*expression.type, variable,
                                                                  expression.valueExpr,
                                                                  SourceRange{});
    CHECK_FALSE(TaggedUnionExpressionSnapshotAccess::capture(compilation, *wrongMember));
    compilation.freeze();
    CHECK_FALSE(TaggedUnionExpressionSnapshotAccess::restore(compilation, *snapshot));
}
