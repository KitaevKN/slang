// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/SelectExpressionRecords.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

using namespace slang::serialization::detail;

TEST_CASE("Select expression records preserve warning flags and all range modes", "[slcu]") {
    auto mode = GENERATE(0u, 1u, 2u, 3u);
    bool warned = GENERATE(false, true);
    auto kind = mode ? ExpressionKind::RangeSelect : ExpressionKind::ElementSelect;
    BuiltinReference codes[] = {{RecordDomain::Object, 103}};
    SelectExpressionPayload input;
    input.common.kind = mode ? 20 : 19;
    input.common.type = {ReferenceTag::Builtin, RecordDomain::Object, 103};
    input.value = localReference(ObjectId{2});
    input.left = localReference(ObjectId{3});
    input.right = mode ? localReference(ObjectId{4}) : Reference{};
    input.selectionKind = mode;
    input.warned = warned;
    auto encoded = encodeSelectExpressionPayload(input, codes);
    REQUIRE(encoded);
    std::vector<byte> expected(mode ? 128 : 112);
    expected[0] = byte{64};
    expected[8] = byte(mode ? 20 : 19);
    expected[16] = byte{2};
    expected[17] = byte{1};
    expected[24] = byte{103};
    expected[72] = byte(warned);
    expected[76] = byte(mode);
    for (size_t offset = 80, id = 2; offset < expected.size(); offset += 16, id++) {
        expected[offset] = byte{1};
        expected[offset + 1] = byte{1};
        expected[offset + 8] = byte(id);
    }
    CHECK(*encoded == expected);
    auto validate = mode ? validateRangeSelectPayload : validateElementSelectPayload;
    CHECK(validate(expected));
    auto decoded = decodeSelectExpressionPayload(expected, kind, codes);
    REQUIRE(decoded);
    CHECK(decoded->common == input.common);
    CHECK(decoded->value == input.value);
    CHECK(decoded->left == input.left);
    CHECK(decoded->right == input.right);
    CHECK(decoded->selectionKind == mode);
    CHECK(decoded->warned == warned);
    for (size_t size = 0; size < expected.size(); size++) {
        auto prefix = std::span<const byte>(expected).first(size);
        CHECK_FALSE(validate(prefix));
        CHECK_FALSE(decodeSelectExpressionPayload(prefix, kind, codes));
    }
    for (auto offset : {12, 72, 82}) {
        auto bad = expected;
        bad[offset] = byte{2};
        CHECK_FALSE(validate(bad));
    }
    auto bad = expected;
    bad[76] = byte(mode ? 0 : 1);
    CHECK_FALSE(validate(bad));
    bad = expected;
    bad.push_back(byte{0});
    CHECK_FALSE(validate(bad));
    auto invalid = input;
    invalid.left = {};
    CHECK_FALSE(encodeSelectExpressionPayload(invalid, codes));
    invalid = input;
    invalid.right = mode ? Reference{} : localReference(ObjectId{4});
    CHECK_FALSE(encodeSelectExpressionPayload(invalid, codes));
    input.common.attributes = {localReference(ObjectId{6}), localReference(ObjectId{7})};
    encoded = encodeSelectExpressionPayload(input, codes);
    REQUIRE(encoded);
    CHECK(decodeSelectExpressionPayload(*encoded, kind, codes, 2));
    CHECK_FALSE(decodeSelectExpressionPayload(*encoded, kind, codes, 1));
}
