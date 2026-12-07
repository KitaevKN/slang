// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/LiteralRecords.h"
#include "../../../source/serialization/RecordWriter.h"
#include "../../../source/serialization/RestoredSymbolTable.h"
#include "SlcuWireEnums.h"
#include "Test.h"

#include "slang/ast/expressions/LiteralExpressions.h"
#include "slang/ast/symbols/VariableSymbols.h"
#include "slang/ast/types/Type.h"

using namespace slang::serialization::detail;

TEST_CASE("Receiving expression identities reject category mismatches and native aliasing",
          "[slcu]") {
    LiteralPayload payload;
    payload.common.kind = *WireEnum<ExpressionKind>::encode(ExpressionKind::RealLiteral);
    payload.common.type = localReference(ObjectId{99});
    auto encoded = encodeLiteralPayload(payload);
    REQUIRE(encoded);
    RecordInput records[] = {{RecordKind::RealLiteral, 1, *encoded},
                             {RecordKind::RealLiteral, UINT64_MAX, *encoded}};
    auto image = writeRecordTables(records, {});
    REQUIRE(image);
    auto view = RecordTableView::read(*image);
    REQUIRE(view);
    Compilation compilation;
    auto table = RestoredSymbolTable::create(compilation, *view);
    REQUIRE(table);
    REQUIRE(table->size() == 2);
    CHECK_FALSE(table->allBound());
    CHECK_FALSE(RestoredSymbolTable::create(compilation, *view, {}, 1));
    CHECK(table->getExpression(ObjectId{1}) == nullptr);
    CHECK(table->getSymbol(ObjectId{1}) == nullptr);
    CHECK(table->getDeclaredType(ObjectId{1}) == nullptr);
    auto first = compilation.emplace<RealLiteral>(compilation.getRealType(), 1.0, SourceRange{});
    auto second = compilation.emplace<RealLiteral>(compilation.getRealType(), 2.0, SourceRange{});
    auto null = compilation.emplace<NullLiteral>(compilation.getNullType(), SourceRange{});
    auto variable = compilation.emplace<VariableSymbol>("v", SourceLocation{},
                                                        VariableLifetime::Static);
    CHECK_FALSE(table->bind(ObjectId{1}, *variable));
    CHECK_FALSE(table->bind(ObjectId{1}, *variable->getDeclaredType()));
    CHECK_FALSE(table->bind(ObjectId{1}, *null));
    CHECK_FALSE(table->bind(ObjectId{0}, *first));
    REQUIRE(table->bind(ObjectId{1}, *first));
    REQUIRE(table->bind(ObjectId{1}, *first));
    CHECK_FALSE(table->bind(ObjectId{1}, *second));
    CHECK_FALSE(table->bind(ObjectId{UINT64_MAX}, *first));
    CHECK_FALSE(table->allBound());
    REQUIRE(table->bind(ObjectId{UINT64_MAX}, *second));
    CHECK(table->allBound());
    CHECK(table->getExpression(ObjectId{1}) == first);
    CHECK(table->getExpression(ObjectId{UINT64_MAX}) == second);
    CHECK(table->getExpression(ObjectId{99}) == nullptr);
    auto moved = std::move(*table);
    CHECK(moved.allBound());
    CHECK(moved.getExpression(ObjectId{1}) == first);
    compilation.freeze();
    CHECK_FALSE(moved.bind(ObjectId{1}, *first));
}
