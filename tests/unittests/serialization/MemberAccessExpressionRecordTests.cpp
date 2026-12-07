// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/MemberAccessExpressionCodec.h"
#include "Test.h"

using namespace slang::serialization::detail;

TEST_CASE("Member access expression wire records require value and member identities", "[slcu]") {
    BuiltinReference codes[] = {{RecordDomain::Object, 103}};
    MemberAccessExpressionPayload input;
    input.common.kind = 21;
    input.common.type = {ReferenceTag::Builtin, RecordDomain::Object, 103};
    input.value = localReference(ObjectId{2});
    input.member = localReference(ObjectId{3});
    auto encoded = encodeMemberAccessExpressionPayload(input, codes);
    REQUIRE(encoded);
    // Independent wire fixture: common length and payload, value reference, member reference.
    std::vector<byte> expected(104);
    expected[0] = byte{64};
    expected[8] = byte{21};
    expected[16] = byte{2};
    expected[17] = byte{1};
    expected[24] = byte{103};
    expected[72] = byte{1};
    expected[73] = byte{1};
    expected[80] = byte{2};
    expected[88] = byte{1};
    expected[89] = byte{1};
    expected[96] = byte{3};
    CHECK(*encoded == expected);
    CHECK(validateMemberAccessExpressionPayload(expected));
    auto decoded = decodeMemberAccessExpressionPayload(expected, codes);
    REQUIRE(decoded);
    CHECK(decoded->common == input.common);
    CHECK(decoded->member == input.member);
    CHECK(decoded->value == input.value);
    for (size_t size = 0; size < expected.size(); size++) {
        auto prefix = std::span<const byte>(expected).first(size);
        CHECK_FALSE(validateMemberAccessExpressionPayload(prefix));
        CHECK_FALSE(decodeMemberAccessExpressionPayload(prefix, codes));
    }
    for (auto offset : {12, 18, 74, 90}) {
        auto bad = expected;
        bad[offset] = byte{1};
        CHECK_FALSE(validateMemberAccessExpressionPayload(bad));
        CHECK_FALSE(decodeMemberAccessExpressionPayload(bad, codes));
    }
    for (auto offset : {72, 88}) {
        auto bad = expected;
        std::fill_n(bad.begin() + offset, 16, byte{0});
        CHECK_FALSE(validateMemberAccessExpressionPayload(bad));
        CHECK_FALSE(decodeMemberAccessExpressionPayload(bad, codes));
    }
    auto bad = expected;
    bad.push_back(byte{0});
    CHECK_FALSE(decodeMemberAccessExpressionPayload(bad, codes));
    bad = expected;
    bad[8] = byte{1};
    CHECK_FALSE(decodeMemberAccessExpressionPayload(bad, codes));
    bad = expected;
    bad[24] = byte{231};
    bad[25] = byte{3};
    CHECK(validateMemberAccessExpressionPayload(bad));
    CHECK_FALSE(decodeMemberAccessExpressionPayload(bad, codes));
    auto invalid = input;
    invalid.member = {};
    CHECK_FALSE(encodeMemberAccessExpressionPayload(invalid, codes));
    invalid = input;
    invalid.value = {ReferenceTag::Local, RecordDomain::Syntax, 2};
    CHECK_FALSE(encodeMemberAccessExpressionPayload(invalid, codes));
    input.common.attributes = {localReference(ObjectId{4}), localReference(ObjectId{5})};
    encoded = encodeMemberAccessExpressionPayload(input, codes);
    REQUIRE(encoded);
    CHECK(decodeMemberAccessExpressionPayload(*encoded, codes, 2));
    CHECK_FALSE(decodeMemberAccessExpressionPayload(*encoded, codes, 1));
}
