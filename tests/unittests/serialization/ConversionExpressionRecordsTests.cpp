// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/ConversionExpressionRecords.h"
#include "SlcuWireEnums.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/EvalContext.h"
#include "slang/ast/expressions/LiteralExpressions.h"
#include "slang/ast/expressions/OperatorExpressions.h"
#include "slang/ast/symbols/CompilationUnitSymbols.h"
#include "slang/ast/types/Type.h"

using namespace slang::serialization::detail;

TEST_CASE("Conversion expression records validate every conversion kind and exact operand framing",
          "[slcu]") {
    bool constCast = GENERATE(false, true);
    ConversionExpressionPayload payload;
    payload.isConstCast = constCast;
    payload.common.kind = *WireEnum<ExpressionKind>::encode(ExpressionKind::Conversion);
    payload.common.type = localReference(ObjectId{1});
    payload.operand = localReference(ObjectId{2});
    payload.implicitOpStart = LocationId{11};
    payload.implicitOpEnd = LocationId{12};
    for (auto op : ConversionKind_traits::values) {
        auto code = WireEnum<ConversionKind>::encode(op);
        REQUIRE(code);
        payload.conversionKind = *code;
        auto bytes = encodeConversionExpressionPayload(payload);
        REQUIRE(bytes);
        REQUIRE(bytes->size() == 112);
        REQUIRE(validateConversionExpressionPayload(*bytes));
        auto decoded = decodeConversionExpressionPayload(*bytes);
        REQUIRE(decoded);
        CHECK(decoded->common == payload.common);
        CHECK(decoded->isConstCast == constCast);
        CHECK(WireEnum<ConversionKind>::decode(decoded->conversionKind) == op);
        CHECK(decoded->operand == payload.operand);
        CHECK(decoded->implicitOpStart == payload.implicitOpStart);
        CHECK(decoded->implicitOpEnd == payload.implicitOpEnd);
        for (size_t size = 0; size < bytes->size(); size++)
            CHECK_FALSE(validateConversionExpressionPayload(std::span(*bytes).first(size)));
        auto bad = *bytes;
        bad[76] = byte{2};
        CHECK_FALSE(validateConversionExpressionPayload(bad));
        bytes->push_back(byte{0});
        CHECK_FALSE(validateConversionExpressionPayload(*bytes));
    }
    auto bad = payload;
    bad.conversionKind = UINT32_MAX;
    CHECK_FALSE(encodeConversionExpressionPayload(bad));
    bad = payload;
    bad.operand = {};
    CHECK_FALSE(encodeConversionExpressionPayload(bad));
    bad = payload;
    bad.operand = localReference(SyntaxId{3});
    CHECK_FALSE(encodeConversionExpressionPayload(bad));
    bad = payload;
    bad.common.kind = *WireEnum<ExpressionKind>::encode(ExpressionKind::NamedValue);
    CHECK_FALSE(encodeConversionExpressionPayload(bad));
}
