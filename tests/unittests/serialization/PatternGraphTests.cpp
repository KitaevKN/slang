// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/ConditionalExpressionRecords.h"
#include "../../../source/serialization/ExpressionGraph.h"
#include "../../../source/serialization/InvalidExpressionCodec.h"
#include "../../../source/serialization/LiteralRecords.h"
#include "../../../source/serialization/PatternRecords.h"
#include "../../../source/serialization/PatternVarGraph.h"
#include "../../../source/serialization/PatternVarRecords.h"
#include "../../../source/serialization/RecordWriter.h"
#include "SlcuWireEnums.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

using namespace slang::serialization::detail;

TEST_CASE("Mixed pattern and expression dependencies reject cycles and category swaps", "[slcu]") {
    auto corruption = GENERATE(0, 1, 2, 3, 4);
    BuiltinReference codes[] = {{RecordDomain::Object, 115}, {RecordDomain::Object, 122}};
    LiteralPayload leaf;
    leaf.common.kind = *WireEnum<ExpressionKind>::encode(ExpressionKind::NullLiteral);
    leaf.common.type = {ReferenceTag::Builtin, RecordDomain::Object, 115};
    InvalidExpressionPayload middle;
    middle.common.kind = *WireEnum<ExpressionKind>::encode(ExpressionKind::Invalid);
    middle.common.type = {ReferenceTag::Builtin, RecordDomain::Object, 122};
    middle.child = localReference(ObjectId{1});
    PatternPayload pattern;
    pattern.common.kind = *WireEnum<PatternKind>::encode(PatternKind::Constant);
    pattern.expression = localReference(ObjectId{2});
    ConditionalExpressionPayload root;
    root.common.kind = *WireEnum<ExpressionKind>::encode(ExpressionKind::ConditionalOp);
    root.common.type = leaf.common.type;
    root.left = root.right = localReference(ObjectId{1});
    root.conditions = {{localReference(ObjectId{1}), localReference(ObjectId{3})}};
    if (corruption == 1)
        pattern.expression = localReference(ObjectId{4});
    else if (corruption == 2)
        root.conditions[0].pattern = localReference(ObjectId{1});
    else if (corruption == 3)
        root.left = localReference(ObjectId{3});
    else if (corruption == 4)
        pattern.expression = localReference(ObjectId{999});
    auto leafBytes = encodeLiteralPayload(leaf, codes);
    auto middleBytes = encodeInvalidExpressionPayload(middle, codes);
    auto patternBytes = encodePatternPayload(pattern, codes);
    auto rootBytes = encodeConditionalExpressionPayload(root, codes);
    REQUIRE(leafBytes);
    REQUIRE(middleBytes);
    REQUIRE(patternBytes);
    REQUIRE(rootBytes);
    RecordInput records[] = {{RecordKind::ConditionalExpression, 4, *rootBytes},
                             {RecordKind::ConstantPattern, 3, *patternBytes},
                             {RecordKind::InvalidExpression, 2, *middleBytes},
                             {RecordKind::NullLiteral, 1, *leafBytes}};
    auto image = writeRecordTables(records, {});
    REQUIRE(image);
    auto view = RecordTableView::read(*image);
    REQUIRE(view);
    auto order = orderExpressionRecords(*view, codes);
    if (corruption) {
        CHECK_FALSE(order);
        return;
    }
    REQUIRE(order);
    std::vector<uint64_t> ids;
    for (auto index : *order)
        ids.push_back(view->getRecords()[index].id);
    CHECK(ids == std::vector<uint64_t>{1, 2, 3, 4});
    SyntaxGraphLimits limits;
    limits.maxDepth = 3;
    CHECK_FALSE(orderExpressionRecords(*view, codes, limits));
    limits.maxDepth = 4;
    limits.maxEdges = 5;
    CHECK_FALSE(orderExpressionRecords(*view, codes, limits));
    limits.maxEdges = 6;
    CHECK(orderExpressionRecords(*view, codes, limits));
}

TEST_CASE("Pattern variable chains validate shared tails missing targets and depth", "[slcu]") {
    auto corruption = GENERATE(0, 1, 2);
    PatternVarPayload head;
    head.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::PatternVar);
    head.common.name = StringId{1};
    head.declaredType = ObjectId{10};
    head.lifetime = *WireEnum<VariableLifetime>::encode(VariableLifetime::Automatic);
    head.nextTemp = localReference(ObjectId{2});
    auto tail = head;
    tail.declaredType = ObjectId{11};
    tail.nextTemp = {};
    if (corruption == 1)
        tail.nextTemp = localReference(ObjectId{1});
    else if (corruption == 2)
        tail.nextTemp = localReference(ObjectId{999});
    auto shared = head;
    shared.declaredType = ObjectId{12};
    auto first = encodePatternVarPayload(head);
    auto second = encodePatternVarPayload(tail);
    auto third = encodePatternVarPayload(shared);
    REQUIRE(first);
    REQUIRE(second);
    REQUIRE(third);
    RecordInput records[] = {{RecordKind::PatternVar, 3, *third},
                             {RecordKind::PatternVar, 1, *first},
                             {RecordKind::PatternVar, 2, *second}};
    auto image = writeRecordTables(records, {});
    REQUIRE(image);
    auto view = RecordTableView::read(*image);
    REQUIRE(view);
    if (corruption) {
        CHECK_FALSE(validatePatternVarLinks(*view));
        return;
    }
    CHECK(validatePatternVarLinks(*view));
    SyntaxGraphLimits limits;
    limits.maxDepth = 1;
    CHECK_FALSE(validatePatternVarLinks(*view, {}, limits));
    limits.maxDepth = 2;
    limits.maxEdges = 1;
    CHECK_FALSE(validatePatternVarLinks(*view, {}, limits));
    limits.maxEdges = 2;
    CHECK(validatePatternVarLinks(*view, {}, limits));
}
