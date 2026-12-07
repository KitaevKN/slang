// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/ConcatenationRecords.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

using namespace slang::serialization::detail;

TEST_CASE("Concatenation records retain empty ordered and repeated operand lists", "[slcu]") {
    auto scenario = GENERATE(0, 1, 2, 3);
    bool replication = scenario == 3;
    auto kind = replication ? ExpressionKind::Replication : ExpressionKind::Concatenation;
    BuiltinReference codes[] = {{RecordDomain::Object, 103}};
    ConcatenationPayload input;
    input.common.kind = replication ? 17 : 16;
    input.common.type = {ReferenceTag::Builtin, RecordDomain::Object, 103};
    if (scenario)
        input.operands.push_back(localReference(ObjectId{2}));
    if (scenario == 2) {
        input.operands.push_back(localReference(ObjectId{3}));
        input.operands.push_back(localReference(ObjectId{2}));
    }
    if (replication)
        input.count = localReference(ObjectId{4});
    auto encoded = encodeConcatenationPayload(input, codes);
    REQUIRE(encoded);
    std::vector<byte> expected(replication ? 104 : 80 + input.operands.size() * 16);
    expected[0] = byte{64};
    expected[8] = byte(replication ? 17 : 16);
    expected[16] = byte{2};
    expected[17] = byte{1};
    expected[24] = byte{103};
    size_t offset = 80;
    if (replication) {
        expected[72] = byte{1};
        expected[73] = byte{1};
        expected[80] = byte{4};
        offset = 88;
    }
    else
        expected[72] = byte(input.operands.size());
    for (auto operand : input.operands) {
        expected[offset] = byte{1};
        expected[offset + 1] = byte{1};
        expected[offset + 8] = byte(operand.value);
        offset += 16;
    }
    CHECK(*encoded == expected);
    auto validate = replication ? validateReplicationPayload : validateConcatenationPayload;
    CHECK(validate(expected));
    auto decoded = decodeConcatenationPayload(expected, kind, codes, input.operands.size());
    REQUIRE(decoded);
    CHECK(decoded->common == input.common);
    CHECK(decoded->count == input.count);
    CHECK(decoded->operands == input.operands);
    for (size_t size = 0; size < expected.size(); size++) {
        auto prefix = std::span<const byte>(expected).first(size);
        CHECK_FALSE(validate(prefix));
        CHECK_FALSE(decodeConcatenationPayload(prefix, kind, codes));
    }
    if (!input.operands.empty())
        CHECK_FALSE(decodeConcatenationPayload(expected, kind, codes, input.operands.size() - 1));
    CHECK_FALSE(decodeConcatenationPayload(
        expected, replication ? ExpressionKind::Concatenation : ExpressionKind::Replication,
        codes));
    auto bad = expected;
    bad[12] = byte{1};
    CHECK_FALSE(validate(bad));
    bad = expected;
    bad.push_back(byte{0});
    CHECK_FALSE(validate(bad));
    bad = expected;
    bad[24] = byte{231};
    bad[25] = byte{3};
    CHECK(validate(bad));
    CHECK_FALSE(decodeConcatenationPayload(bad, kind, codes));
    if (!replication) {
        bad = expected;
        std::fill(bad.begin() + 72, bad.begin() + 80, byte{255});
        CHECK_FALSE(validate(bad));
    }
    auto invalid = input;
    invalid.count = replication ? Reference{} : localReference(ObjectId{4});
    CHECK_FALSE(encodeConcatenationPayload(invalid, codes));
    invalid = input;
    invalid.operands.push_back({});
    CHECK_FALSE(encodeConcatenationPayload(invalid, codes));
}
