// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/BinaryExpressionCodec.h"
#include "../../../source/serialization/ExpressionGraph.h"
#include "../../../source/serialization/InvalidExpressionCodec.h"
#include "../../../source/serialization/LiteralRecords.h"
#include "../../../source/serialization/RecordWriter.h"
#include "SlcuWireEnums.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

using namespace slang::serialization::detail;

TEST_CASE("Expression graph orders shared children and rejects cycles and excessive depth",
          "[slcu]") {
    auto corruption = GENERATE(0, 1, 2, 3);
    BuiltinReference codes[] = {{RecordDomain::Object, 115}, {RecordDomain::Object, 122}};
    LiteralPayload leaf;
    leaf.common.kind = *WireEnum<ExpressionKind>::encode(ExpressionKind::NullLiteral);
    leaf.common.type = {ReferenceTag::Builtin, RecordDomain::Object, 115};
    InvalidExpressionPayload root;
    root.common.kind = *WireEnum<ExpressionKind>::encode(ExpressionKind::Invalid);
    root.common.type = {ReferenceTag::Builtin, RecordDomain::Object, 122};
    root.child = localReference(ObjectId{3});
    auto middle = root;
    middle.child = localReference(ObjectId{9});
    auto shared = middle;
    if (corruption == 1)
        middle.child = localReference(ObjectId{7});
    else if (corruption == 2)
        root.child = localReference(ObjectId{7});
    else if (corruption == 3)
        middle.child = localReference(ObjectId{999});
    auto rootBytes = encodeInvalidExpressionPayload(root, codes);
    auto middleBytes = encodeInvalidExpressionPayload(middle, codes);
    auto leafBytes = encodeLiteralPayload(leaf, codes);
    auto sharedBytes = encodeInvalidExpressionPayload(shared, codes);
    REQUIRE(rootBytes);
    REQUIRE(middleBytes);
    REQUIRE(leafBytes);
    REQUIRE(sharedBytes);
    RecordInput records[] = {{RecordKind::InvalidExpression, 7, *rootBytes},
                             {RecordKind::InvalidExpression, 3, *middleBytes},
                             {RecordKind::NullLiteral, 9, *leafBytes},
                             {RecordKind::InvalidExpression, 11, *sharedBytes}};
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
    REQUIRE(order->size() == 4);
    std::vector<uint64_t> ids;
    for (auto index : *order)
        ids.push_back(view->getRecords()[index].id);
    auto position = [&](uint64_t id) { return std::ranges::find(ids, id) - ids.begin(); };
    CHECK(position(9) < position(3));
    CHECK(position(3) < position(7));
    CHECK(position(9) < position(11));
    SyntaxGraphLimits limits;
    limits.maxDepth = 2;
    CHECK_FALSE(orderExpressionRecords(*view, codes, limits));
    limits.maxDepth = 3;
    CHECK(orderExpressionRecords(*view, codes, limits));
    limits.maxObjects = 3;
    CHECK_FALSE(orderExpressionRecords(*view, codes, limits));
    limits.maxObjects = 4;
    limits.maxEdges = 2;
    CHECK_FALSE(orderExpressionRecords(*view, codes, limits));
    limits.maxEdges = 3;
    CHECK(orderExpressionRecords(*view, codes, limits));
    limits.maxBytes = 1;
    CHECK_FALSE(orderExpressionRecords(*view, codes, limits));
}

TEST_CASE("Binary expression graph counts shared operand edges and longest paths", "[slcu]") {
    auto corruption = GENERATE(0, 1, 2);
    BuiltinReference codes[] = {{RecordDomain::Object, 103}};
    LiteralPayload leaf;
    leaf.common.kind = *WireEnum<ExpressionKind>::encode(ExpressionKind::NullLiteral);
    leaf.common.type = {ReferenceTag::Builtin, RecordDomain::Object, 103};
    BinaryExpressionPayload branch;
    branch.common.kind = *WireEnum<ExpressionKind>::encode(ExpressionKind::BinaryOp);
    branch.common.type = leaf.common.type;
    branch.op = *WireEnum<BinaryOperator>::encode(BinaryOperator::Add);
    branch.left = branch.right = localReference(ObjectId{1});
    auto root = branch;
    root.left = localReference(ObjectId{2});
    root.right = localReference(ObjectId{3});
    auto other = branch;
    other.right = localReference(ObjectId{2});
    if (corruption == 1)
        branch.left = localReference(ObjectId{4});
    else if (corruption == 2)
        branch.left = localReference(ObjectId{999});
    auto leafBytes = encodeLiteralPayload(leaf, codes);
    auto branchBytes = encodeBinaryExpressionPayload(branch, codes);
    auto otherBytes = encodeBinaryExpressionPayload(other, codes);
    auto rootBytes = encodeBinaryExpressionPayload(root, codes);
    REQUIRE(leafBytes);
    REQUIRE(branchBytes);
    REQUIRE(otherBytes);
    REQUIRE(rootBytes);
    RecordInput records[] = {{RecordKind::BinaryExpression, 4, *rootBytes},
                             {RecordKind::BinaryExpression, 3, *otherBytes},
                             {RecordKind::BinaryExpression, 2, *branchBytes},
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
