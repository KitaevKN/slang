// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/TaggedUnionExpressionCodec.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

using namespace slang::serialization::detail;

TEST_CASE("Tagged union expression records have explicit member and nullable value references",
          "[slcu]") {
    bool voidMember = GENERATE(false, true);
    BuiltinReference codes[] = {{RecordDomain::Object, 103}};
    TaggedUnionExpressionPayload input;
    input.common.kind = 41;
    input.common.type = {ReferenceTag::Builtin, RecordDomain::Object, 103};
    input.member = localReference(ObjectId{2});
    if (!voidMember)
        input.value = localReference(ObjectId{3});
    auto encoded = encodeTaggedUnionExpressionPayload(input, codes);
    REQUIRE(encoded);
    // Independent wire fixture: u64 common length, 64-byte common expression,
    // required field reference and optional value-expression reference.
    std::vector<byte> expected(104);
    expected[0] = byte{64};
    expected[8] = byte{41};
    expected[16] = byte{2};
    expected[17] = byte{1};
    expected[24] = byte{103};
    expected[72] = byte{1};
    expected[73] = byte{1};
    expected[80] = byte{2};
    if (!voidMember) {
        expected[88] = byte{1};
        expected[89] = byte{1};
        expected[96] = byte{3};
    }
    CHECK(*encoded == expected);
    CHECK(validateTaggedUnionExpressionPayload(expected));
    auto decoded = decodeTaggedUnionExpressionPayload(expected, codes);
    REQUIRE(decoded);
    CHECK(decoded->common == input.common);
    CHECK(decoded->member == input.member);
    CHECK(decoded->value == input.value);
    for (size_t size = 0; size < expected.size(); size++) {
        auto prefix = std::span<const byte>(expected).first(size);
        CHECK_FALSE(validateTaggedUnionExpressionPayload(prefix));
        CHECK_FALSE(decodeTaggedUnionExpressionPayload(prefix, codes));
    }
    for (auto offset : {12, 18, 74, 90}) {
        auto bad = expected;
        bad[offset] = byte{1};
        CHECK_FALSE(validateTaggedUnionExpressionPayload(bad));
        CHECK_FALSE(decodeTaggedUnionExpressionPayload(bad, codes));
    }
    auto bad = expected;
    bad.push_back(byte{0});
    CHECK_FALSE(decodeTaggedUnionExpressionPayload(bad, codes));
    bad = expected;
    bad[8] = byte{1};
    CHECK_FALSE(decodeTaggedUnionExpressionPayload(bad, codes));
    bad = expected;
    bad[24] = byte{231};
    bad[25] = byte{3};
    CHECK(validateTaggedUnionExpressionPayload(bad));
    CHECK_FALSE(decodeTaggedUnionExpressionPayload(bad, codes));
    auto invalid = input;
    invalid.member = {};
    CHECK_FALSE(encodeTaggedUnionExpressionPayload(invalid, codes));
    invalid = input;
    invalid.value = {ReferenceTag::Local, RecordDomain::Syntax, 3};
    CHECK_FALSE(encodeTaggedUnionExpressionPayload(invalid, codes));
    input.common.attributes = {localReference(ObjectId{4}), localReference(ObjectId{5})};
    encoded = encodeTaggedUnionExpressionPayload(input, codes);
    REQUIRE(encoded);
    CHECK(decodeTaggedUnionExpressionPayload(*encoded, codes, 2));
    CHECK_FALSE(decodeTaggedUnionExpressionPayload(*encoded, codes, 1));
}
