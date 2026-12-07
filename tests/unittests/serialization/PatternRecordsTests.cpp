// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/PatternRecords.h"
#include "SlcuWireEnums.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

using namespace slang::serialization::detail;

TEST_CASE("Pattern records preserve concrete layouts and reject malformed fields", "[slcu]") {
    auto kind = GENERATE(PatternKind::Invalid, PatternKind::Wildcard, PatternKind::Constant,
                         PatternKind::Variable, PatternKind::Tagged, PatternKind::Structure);
    bool populated = GENERATE(false, true);
    PatternPayload value;
    value.common = {*WireEnum<PatternKind>::encode(kind), SyntaxId{1}, LocationId{2},
                    LocationId{3}};
    auto ref = localReference(ObjectId{4});
    switch (kind) {
        case PatternKind::Invalid:
            value.child = populated ? ref : Reference{};
            break;
        case PatternKind::Wildcard:
            break;
        case PatternKind::Constant:
            value.expression = ref;
            break;
        case PatternKind::Variable:
            value.symbol = ref;
            break;
        case PatternKind::Tagged:
            value.symbol = ref;
            value.child = populated ? localReference(ObjectId{5}) : Reference{};
            break;
        case PatternKind::Structure:
            if (populated)
                value.fields = {{ref, localReference(ObjectId{5})},
                                {localReference(ObjectId{6}), localReference(ObjectId{5})}};
            break;
    }
    auto bytes = encodePatternPayload(value);
    REQUIRE(bytes);
    auto decoded = decodePatternPayload(*bytes, kind);
    REQUIRE(decoded);
    CHECK(*decoded == value);
    auto validate = [&](std::span<const byte> data) {
        switch (kind) {
            case PatternKind::Invalid:
                return validateInvalidPatternPayload(data);
            case PatternKind::Wildcard:
                return validateWildcardPatternPayload(data);
            case PatternKind::Constant:
                return validateConstantPatternPayload(data);
            case PatternKind::Variable:
                return validateVariablePatternPayload(data);
            case PatternKind::Tagged:
                return validateTaggedPatternPayload(data);
            case PatternKind::Structure:
                return validateStructurePatternPayload(data);
        }
        return false;
    };
    CHECK(validate(*bytes));
    for (size_t size = 0; size < bytes->size(); size++)
        CHECK_FALSE(validate(std::span(*bytes).first(size)));
    for (size_t offset : {0, 8, 12}) {
        auto bad = *bytes;
        bad[offset] = byte{255};
        CHECK_FALSE(validate(bad));
    }
    for (auto other : PatternKind_traits::values)
        if (other != kind)
            CHECK_FALSE(decodePatternPayload(*bytes, other));
    if (kind == PatternKind::Structure && populated) {
        CHECK_FALSE(decodePatternPayload(*bytes, kind, {}, 1));
        CHECK(decodePatternPayload(*bytes, kind, {}, 2));
        auto bad = *bytes;
        for (size_t i = 40; i < 48; i++)
            bad[i] = byte{255};
        CHECK_FALSE(validate(bad));
    }
    bytes->push_back(byte{0});
    CHECK_FALSE(validate(*bytes));
    auto bad = value;
    if (kind == PatternKind::Constant)
        bad.child = ref;
    else
        bad.expression = ref;
    CHECK_FALSE(encodePatternPayload(bad));
    bad = value;
    bad.common.kind = UINT32_MAX;
    CHECK_FALSE(encodePatternPayload(bad));
    bad = value;
    if (kind == PatternKind::Constant)
        bad.expression = {};
    else if (kind == PatternKind::Variable || kind == PatternKind::Tagged)
        bad.symbol = {};
    else if (kind == PatternKind::Structure)
        bad.fields.push_back({ref, {}});
    else
        bad.child = localReference(SyntaxId{4});
    CHECK_FALSE(encodePatternPayload(bad));
}
