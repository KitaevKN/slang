// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/SelectExpressionSnapshot.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/EvalContext.h"
#include "slang/ast/expressions/LiteralExpressions.h"
#include "slang/ast/expressions/SelectExpressions.h"
#include "slang/ast/symbols/CompilationUnitSymbols.h"
#include "slang/ast/types/Type.h"

using namespace slang::serialization::detail;

TEST_CASE("Select expression snapshots preserve selection modes and warning state", "[slcu]") {
    auto scenario = GENERATE(0, 1, 2, 3);
    bool warned = GENERATE(false, true);
    bool cached = GENERATE(false, true);
    Compilation compilation;
    auto value = compilation.emplace<IntegerLiteral>(
        compilation, compilation.getType(8, IntegralFlags::FourState), SVInt(8, 0xac, false), false,
        SourceRange{});
    auto integer = [&](uint32_t val) {
        return compilation.emplace<IntegerLiteral>(compilation, compilation.getIntType(),
                                                   SVInt(32, val, true), false, SourceRange{});
    };
    auto left = integer(scenario == 0 || scenario == 2 ? 2 : 5);
    auto right = integer(scenario == 1 ? 2 : 4);
    SelectExpressionSnapshot input;
    input.common.kind = scenario ? ExpressionKind::RangeSelect : ExpressionKind::ElementSelect;
    input.common.type = scenario ? &compilation.getType(4, IntegralFlags::FourState)
                                 : &compilation.getLogicType();
    input.value = value;
    input.left = left;
    input.right = scenario ? right : nullptr;
    input.selectionKind = scenario == 2   ? RangeSelectionKind::IndexedUp
                          : scenario == 3 ? RangeSelectionKind::IndexedDown
                                          : RangeSelectionKind::Simple;
    input.warned = warned;
    if (cached)
        input.common.constant = compilation.allocConstant(
            SVInt(scenario ? 4 : 1, scenario ? 11 : 1, false));
    auto restored = SelectExpressionSnapshotAccess::restore(compilation, input, *value);
    REQUIRE(restored);
    auto captured = SelectExpressionSnapshotAccess::capture(compilation, **restored);
    REQUIRE(captured);
    CHECK(captured->value == value);
    CHECK(captured->left == left);
    CHECK(captured->right == input.right);
    CHECK(captured->selectionKind == input.selectionKind);
    CHECK(captured->warned == warned);
    CHECK(captured->common.constant == input.common.constant);
    EvalContext eval(ASTContext(compilation.getRootNoFinalize(), LookupLocation::max));
    auto result = (*restored)->eval(eval);
    REQUIRE(result.isInteger());
    CHECK(result.integer() == (scenario ? 11 : 1));
    CHECK_FALSE(SelectExpressionSnapshotAccess::restore(compilation, input, *left));
    auto invalid = input;
    invalid.left = nullptr;
    CHECK_FALSE(SelectExpressionSnapshotAccess::restore(compilation, invalid, *value));
    invalid = input;
    if (scenario)
        invalid.right = nullptr;
    else
        invalid.right = right;
    CHECK_FALSE(SelectExpressionSnapshotAccess::restore(compilation, invalid, *value));
    invalid = input;
    invalid.selectionKind = RangeSelectionKind(255);
    CHECK_FALSE(SelectExpressionSnapshotAccess::restore(compilation, invalid, *value));
    CHECK_FALSE(SelectExpressionSnapshotAccess::capture(compilation, *value));
    compilation.freeze();
    CHECK_FALSE(SelectExpressionSnapshotAccess::restore(compilation, input, *value));
}
