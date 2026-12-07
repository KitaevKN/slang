// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/LiteralRecords.h"
#include "../../../source/serialization/PatternRecords.h"
#include "../../../source/serialization/RecordWriter.h"
#include "../../../source/serialization/RestoredSymbolTable.h"
#include "SlcuWireEnums.h"
#include "Test.h"

#include "slang/ast/expressions/LiteralExpressions.h"
#include "slang/ast/symbols/VariableSymbols.h"
#include "slang/ast/types/Type.h"

using namespace slang::serialization::detail;

TEST_CASE("Receiving pattern identities cannot alias expressions or other pattern IDs", "[slcu]") {
    BuiltinReference codes[] = {{RecordDomain::Object, 115}};
    PatternPayload wildcard;
    wildcard.common.kind = *WireEnum<PatternKind>::encode(PatternKind::Wildcard);
    PatternPayload invalid;
    invalid.common.kind = *WireEnum<PatternKind>::encode(PatternKind::Invalid);
    LiteralPayload literal;
    literal.common.kind = *WireEnum<ExpressionKind>::encode(ExpressionKind::NullLiteral);
    literal.common.type = {ReferenceTag::Builtin, RecordDomain::Object, 115};
    auto wildcardBytes = encodePatternPayload(wildcard);
    auto invalidBytes = encodePatternPayload(invalid);
    auto literalBytes = encodeLiteralPayload(literal, codes);
    REQUIRE(wildcardBytes);
    REQUIRE(invalidBytes);
    REQUIRE(literalBytes);
    RecordInput records[] = {{RecordKind::WildcardPattern, 1, *wildcardBytes},
                             {RecordKind::NullLiteral, 2, *literalBytes},
                             {RecordKind::InvalidPattern, 3, *invalidBytes},
                             {RecordKind::WildcardPattern, 4, *wildcardBytes}};
    auto bytes = writeRecordTables(records, {});
    REQUIRE(bytes);
    auto view = RecordTableView::read(*bytes);
    REQUIRE(view);
    Compilation compilation;
    auto table = RestoredSymbolTable::create(compilation, *view, codes);
    REQUIRE(table);
    CHECK(table->size() == 4);
    CHECK_FALSE(table->allBound());
    auto first = compilation.emplace<WildcardPattern>(SourceRange{});
    auto second = compilation.emplace<WildcardPattern>(SourceRange{});
    auto bad = compilation.emplace<InvalidPattern>(nullptr);
    auto expression = compilation.emplace<NullLiteral>(compilation.getNullType(), SourceRange{});
    auto variable = compilation.emplace<VariableSymbol>("v", SourceLocation{},
                                                        VariableLifetime::Static);
    CHECK_FALSE(table->bind(ObjectId{1}, *expression));
    CHECK_FALSE(table->bind(ObjectId{1}, *variable->getDeclaredType()));
    CHECK_FALSE(table->bind(ObjectId{2}, *first));
    CHECK_FALSE(table->bind(ObjectId{3}, *first));
    REQUIRE(table->bind(ObjectId{1}, *first));
    CHECK(table->bind(ObjectId{1}, *first));
    CHECK_FALSE(table->bind(ObjectId{1}, *second));
    CHECK_FALSE(table->bind(ObjectId{4}, *first));
    REQUIRE(table->bind(ObjectId{2}, *expression));
    REQUIRE(table->bind(ObjectId{3}, *bad));
    REQUIRE(table->bind(ObjectId{4}, *second));
    CHECK(table->allBound());
    CHECK(table->getPattern(ObjectId{1}) == first);
    CHECK(table->getPattern(ObjectId{2}) == nullptr);
    CHECK(table->getExpression(ObjectId{1}) == nullptr);
    CHECK(table->getExpression(ObjectId{2}) == expression);
    CHECK(table->getPattern(ObjectId{999}) == nullptr);
}
