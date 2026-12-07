// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/ConcatenationSnapshot.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/EvalContext.h"
#include "slang/ast/expressions/LiteralExpressions.h"
#include "slang/ast/expressions/OperatorExpressions.h"
#include "slang/ast/symbols/CompilationUnitSymbols.h"
#include "slang/ast/types/AllTypes.h"

using namespace slang::serialization::detail;

TEST_CASE("Concatenation snapshots retain ordered shared operands and replication counts",
          "[slcu]") {
    bool replication = GENERATE(false, true);
    bool cached = GENERATE(false, true);
    Compilation compilation;
    auto& nibble = compilation.getType(4, IntegralFlags::FourState);
    auto first = compilation.emplace<IntegerLiteral>(compilation, nibble, SVInt(4, 10, false),
                                                     false, SourceRange{});
    auto second = compilation.emplace<IntegerLiteral>(compilation, nibble, SVInt(4, 3, false),
                                                      false, SourceRange{});
    Expression* children[]{first, second, first};
    auto concat = compilation.emplace<ConcatenationExpression>(
        compilation.getType(12, IntegralFlags::FourState), children, SourceRange{});
    auto count = compilation.emplace<IntegerLiteral>(compilation, compilation.getIntType(),
                                                     SVInt(32, 2, true), false, SourceRange{});
    Expression* original = concat;
    if (replication)
        original = compilation.emplace<ReplicationExpression>(
            compilation.getType(24, IntegralFlags::FourState), *count, *concat, SourceRange{});
    ASTContext context(compilation.getRootNoFinalize(), LookupLocation::max);
    EvalContext eval(context, cached ? EvalFlags::CacheResults : bitmask<EvalFlags>{});
    auto expected = original->eval(eval);
    REQUIRE(expected.isInteger());
    CHECK(expected.integer() == (replication ? 0xa3aa3a : 0xa3a));
    auto snapshot = ConcatenationSnapshotAccess::capture(compilation, *original);
    REQUIRE(snapshot);
    CHECK_FALSE(ConcatenationSnapshotAccess::capture(compilation, *original, 0));
    std::vector<Expression*> operands;
    if (replication)
        operands.push_back(concat);
    else
        operands.assign(std::begin(children), std::end(children));
    auto restored = ConcatenationSnapshotAccess::restore(compilation, *snapshot, operands);
    REQUIRE(restored);
    CHECK((*restored)->getConstant() == original->getConstant());
    CHECK_FALSE(ConcatenationSnapshotAccess::restore(compilation, *snapshot, operands, 0));
    auto invalid = *snapshot;
    invalid.operands.front() = nullptr;
    CHECK_FALSE(ConcatenationSnapshotAccess::restore(compilation, invalid, operands));
    invalid = *snapshot;
    invalid.count = replication ? nullptr : count;
    CHECK_FALSE(ConcatenationSnapshotAccess::restore(compilation, invalid, operands));
    operands.front() = second;
    CHECK_FALSE(ConcatenationSnapshotAccess::restore(compilation, *snapshot, operands));
    operands.clear();
    operands.shrink_to_fit();
    snapshot->operands.clear();
    if (replication) {
        auto& value = (*restored)->as<ReplicationExpression>();
        CHECK(&value.count() == count);
        CHECK(&value.concat() == concat);
    }
    else {
        auto values = (*restored)->as<ConcatenationExpression>().operands();
        REQUIRE(values.size() == 3);
        CHECK(values[0] == first);
        CHECK(values[1] == second);
        CHECK(values[2] == first);
    }
    EvalContext receiving(context);
    CHECK((*restored)->eval(receiving) == expected);
}

TEST_CASE("Empty queue concatenation snapshots retain an empty operand list", "[slcu]") {
    Compilation compilation;
    auto type = compilation.emplace<QueueType>(compilation.getIntType(), 0);
    auto original = compilation.emplace<ConcatenationExpression>(*type, std::span<Expression*>{},
                                                                 SourceRange{});
    auto snapshot = ConcatenationSnapshotAccess::capture(compilation, *original, 0);
    REQUIRE(snapshot);
    auto restored = ConcatenationSnapshotAccess::restore(compilation, *snapshot, {}, 0);
    REQUIRE(restored);
    CHECK((*restored)->as<ConcatenationExpression>().operands().empty());
    EvalContext eval(ASTContext(compilation.getRootNoFinalize(), LookupLocation::max));
    auto value = (*restored)->eval(eval);
    REQUIRE(value.isQueue());
    CHECK(value.queue()->empty());
    compilation.freeze();
    CHECK_FALSE(ConcatenationSnapshotAccess::restore(compilation, *snapshot, {}, 0));
}
