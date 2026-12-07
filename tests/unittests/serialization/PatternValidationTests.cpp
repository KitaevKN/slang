// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/ExpressionSnapshot.h"
#include "../../../source/serialization/PatternSnapshot.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/expressions/LiteralExpressions.h"
#include "slang/ast/types/Type.h"

using namespace slang::serialization::detail;

TEST_CASE("Constant pattern restoration requires its saved successful constant", "[slcu]") {
    auto state = GENERATE(0, 1, 2);
    Compilation compilation;
    auto expression = compilation.emplace<IntegerLiteral>(compilation, compilation.getIntType(),
                                                          SVInt(32, 7, true), false, SourceRange{});
    auto common = ExpressionSnapshotAccess::capture(compilation, *expression);
    REQUIRE(common);
    if (state) {
        common->constant = compilation.allocConstant(
            state == 1 ? ConstantValue{} : ConstantValue(SVInt(32, 7, true)));
        REQUIRE(ExpressionSnapshotAccess::restore(compilation, *expression, *common));
    }
    auto pattern = compilation.emplace<ConstantPattern>(*expression, SourceRange{});
    auto captured = PatternSnapshotAccess::capture(*pattern);
    PatternSnapshot input;
    input.kind = PatternKind::Constant;
    input.value = PatternSnapshot::Constant{expression};
    auto restored = PatternSnapshotAccess::restore(compilation, input);
    if (state == 2) {
        REQUIRE(captured);
        REQUIRE(restored);
        CHECK(&(*restored)->as<ConstantPattern>().expr == expression);
    }
    else {
        CHECK_FALSE(captured);
        CHECK_FALSE(restored);
    }
}
