// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/ExpressionRecords.h"
#include "SlcuWireEnums.h"
#include "Test.h"

using namespace slang::serialization::detail;

TEST_CASE("Common expression records preserve kinds caches ranges and attribute order", "[slcu]") {
    BuiltinReference builtin{RecordDomain::Object, 103};
    auto builtins = std::span(&builtin, 1);
    for (auto kind : ExpressionKind_traits::values) {
        ExpressionPayload payload;
        payload.kind = *WireEnum<ExpressionKind>::encode(kind);
        payload.type = {ReferenceTag::Builtin, RecordDomain::Object, 103};
        payload.syntax = SyntaxId{3};
        payload.start = LocationId{4};
        payload.end = LocationId{5};
        payload.attributes = {localReference(ObjectId{6}), localReference(ObjectId{6})};
        for (auto value : {0u, 7u}) {
            payload.constant = ValueId{value};
            auto encoded = encodeExpressionPayload(payload, builtins);
            REQUIRE(encoded);
            CHECK(encoded->size() == 96);
            CHECK(validateExpressionPayload(*encoded));
            auto decoded = decodeExpressionPayload(*encoded, builtins, 2);
            REQUIRE(decoded);
            CHECK(*decoded == payload);
            CHECK_FALSE(decodeExpressionPayload(*encoded, builtins, 1));
            CHECK_FALSE(decodeExpressionPayload(*encoded));
            for (size_t size = 0; size < encoded->size(); size++)
                CHECK_FALSE(validateExpressionPayload(std::span(*encoded).first(size)));
            for (auto offset : {4u, 5u, 6u, 7u, 10u, 11u, 12u, 13u, 14u, 15u}) {
                auto invalid = *encoded;
                invalid[offset] = byte{1};
                CHECK_FALSE(validateExpressionPayload(invalid));
            }
            encoded->push_back(byte{0});
            CHECK_FALSE(decodeExpressionPayload(*encoded, builtins));
        }
    }
}

TEST_CASE("Common expression records reject unknown kinds and invalid references", "[slcu]") {
    ExpressionPayload payload;
    payload.kind = *WireEnum<ExpressionKind>::encode(ExpressionKind::NullLiteral);
    payload.type = localReference(ObjectId{1});
    auto encoded = encodeExpressionPayload(payload);
    REQUIRE(encoded);
    CHECK(encoded->size() == 64);
    CHECK(decodeExpressionPayload(*encoded, {}, 0));
    auto invalid = payload;
    invalid.kind = UINT32_MAX;
    CHECK_FALSE(encodeExpressionPayload(invalid));
    invalid.kind = 0;
    CHECK_FALSE(encodeExpressionPayload(invalid));
    invalid = payload;
    invalid.type = {};
    CHECK_FALSE(encodeExpressionPayload(invalid));
    invalid.type = localReference(SyntaxId{1});
    CHECK_FALSE(encodeExpressionPayload(invalid));
    invalid = payload;
    invalid.attributes.push_back({});
    CHECK_FALSE(encodeExpressionPayload(invalid));
    invalid.attributes[0] = {ReferenceTag::Builtin, RecordDomain::Object, 103};
    CHECK_FALSE(encodeExpressionPayload(invalid));
    invalid.attributes[0] = externalReference<RecordDomain::Object>(ExternalReferenceId{2});
    CHECK(encodeExpressionPayload(invalid));
}
