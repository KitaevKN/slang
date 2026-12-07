// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/LiteralRecords.h"
#include "SlcuWireEnums.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

using namespace slang::serialization::detail;

TEST_CASE("Literal records validate concrete tails references and exact floating bits", "[slcu]") {
    auto kind = GENERATE(ExpressionKind::IntegerLiteral, ExpressionKind::RealLiteral,
                         ExpressionKind::TimeLiteral, ExpressionKind::UnbasedUnsizedIntegerLiteral,
                         ExpressionKind::NullLiteral, ExpressionKind::UnboundedLiteral,
                         ExpressionKind::StringLiteral);
    LiteralPayload payload;
    payload.common.kind = *WireEnum<ExpressionKind>::encode(kind);
    payload.common.type = localReference(ObjectId{1});
    payload.common.attributes = {localReference(ObjectId{2})};
    switch (kind) {
        case ExpressionKind::IntegerLiteral:
            payload.integer = ValueId{3};
            payload.flags = 1;
            break;
        case ExpressionKind::RealLiteral:
            payload.realBits = 0x7ff8000000000042;
            break;
        case ExpressionKind::TimeLiteral:
            payload.realBits = 0x8000000000000000;
            payload.timeScale = TimeScale{};
            break;
        case ExpressionKind::UnbasedUnsizedIntegerLiteral:
            payload.bit = 3;
            break;
        case ExpressionKind::StringLiteral:
            payload.integer = ValueId{3};
            payload.text = StringId{4};
            payload.rawText = StringId{5};
            break;
        default:
            break;
    }
    auto encoded = encodeLiteralPayload(payload);
    REQUIRE(encoded);
    auto decoded = decodeLiteralPayload(*encoded, kind);
    REQUIRE(decoded);
    CHECK(decoded->common == payload.common);
    CHECK(decoded->integer == payload.integer);
    CHECK(decoded->flags == payload.flags);
    CHECK(decoded->realBits == payload.realBits);
    CHECK(decoded->timeScale == payload.timeScale);
    CHECK(decoded->bit == payload.bit);
    CHECK(decoded->text == payload.text);
    CHECK(decoded->rawText == payload.rawText);
    CHECK_FALSE(decodeLiteralPayload(*encoded, kind, {}, 0));
    for (size_t size = 0; size < encoded->size(); size++)
        CHECK_FALSE(decodeLiteralPayload(std::span(*encoded).first(size), kind));
    auto wrong = kind == ExpressionKind::NullLiteral ? ExpressionKind::RealLiteral
                                                     : ExpressionKind::NullLiteral;
    CHECK_FALSE(decodeLiteralPayload(*encoded, wrong));
    encoded->push_back(byte{0});
    CHECK_FALSE(decodeLiteralPayload(*encoded, kind));
    auto invalid = payload;
    invalid.flags = 2;
    CHECK_FALSE(encodeLiteralPayload(invalid));
    invalid = payload;
    invalid.bit = 4;
    CHECK_FALSE(encodeLiteralPayload(invalid));
    invalid = payload;
    invalid.integer = {};
    if (kind == ExpressionKind::IntegerLiteral || kind == ExpressionKind::StringLiteral)
        CHECK_FALSE(encodeLiteralPayload(invalid));
    else {
        invalid.integer = ValueId{3};
        CHECK_FALSE(encodeLiteralPayload(invalid));
    }
    invalid = payload;
    if (kind == ExpressionKind::TimeLiteral)
        invalid.timeScale.reset();
    else
        invalid.timeScale = TimeScale{};
    CHECK_FALSE(encodeLiteralPayload(invalid));
}
