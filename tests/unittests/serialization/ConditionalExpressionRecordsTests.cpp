// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/ConditionalExpressionRecords.h"
#include "SlcuWireEnums.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

using namespace slang::serialization::detail;

TEST_CASE("Conditional expression records retain predicate order and both branch flags", "[slcu]") {
    bool isConst = GENERATE(false, true);
    bool isTrue = GENERATE(false, true);
    bool pattern = GENERATE(false, true);
    ConditionalExpressionPayload value;
    value.common.kind = *WireEnum<ExpressionKind>::encode(ExpressionKind::ConditionalOp);
    value.common.type = localReference(ObjectId{1});
    value.left = localReference(ObjectId{2});
    value.right = localReference(ObjectId{3});
    value.opLocation = LocationId{7};
    value.isConst = isConst;
    value.isTrue = isTrue;
    value.conditions = {{localReference(ObjectId{4}), {}},
                        {localReference(ObjectId{5}),
                         pattern ? localReference(ObjectId{6}) : Reference{}},
                        {localReference(ObjectId{4}), {}}};
    auto bytes = encodeConditionalExpressionPayload(value);
    if (pattern && isConst) {
        CHECK_FALSE(bytes);
        return;
    }
    REQUIRE(bytes);
    REQUIRE(bytes->size() == 224);
    CHECK(validateConditionalExpressionPayload(*bytes));
    auto decoded = decodeConditionalExpressionPayload(*bytes);
    REQUIRE(decoded);
    CHECK(decoded->common == value.common);
    CHECK(decoded->left == value.left);
    CHECK(decoded->right == value.right);
    CHECK(decoded->opLocation == value.opLocation);
    CHECK(decoded->isConst == isConst);
    CHECK(decoded->isTrue == isTrue);
    CHECK(decoded->conditions == value.conditions);
    CHECK_FALSE(decodeConditionalExpressionPayload(*bytes, {}, 0, 2));
    CHECK(decodeConditionalExpressionPayload(*bytes, {}, 0, 3));
    for (size_t size = 0; size < bytes->size(); size++)
        CHECK_FALSE(validateConditionalExpressionPayload(std::span(*bytes).first(size)));
    for (size_t offset : {112, 116}) {
        auto bad = *bytes;
        bad[offset] = byte{4};
        CHECK_FALSE(validateConditionalExpressionPayload(bad));
    }
    auto bad = *bytes;
    for (size_t i = 120; i < 128; i++)
        bad[i] = byte{255};
    CHECK_FALSE(validateConditionalExpressionPayload(bad));
    bytes->push_back(byte{0});
    CHECK_FALSE(validateConditionalExpressionPayload(*bytes));
    value.common.kind = *WireEnum<ExpressionKind>::encode(ExpressionKind::BinaryOp);
    CHECK_FALSE(encodeConditionalExpressionPayload(value));
    value.common.kind = *WireEnum<ExpressionKind>::encode(ExpressionKind::ConditionalOp);
    value.conditions[0].expression = {};
    CHECK_FALSE(encodeConditionalExpressionPayload(value));
    value.conditions.clear();
    bytes = encodeConditionalExpressionPayload(value);
    REQUIRE(bytes);
    CHECK(bytes->size() == 128);
    decoded = decodeConditionalExpressionPayload(*bytes, {}, 0, 0);
    REQUIRE(decoded);
    CHECK(decoded->conditions.empty());
}
