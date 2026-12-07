// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/UnaryExpressionCodec.h"
#include "SlcuWireEnums.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/EvalContext.h"
#include "slang/ast/expressions/LiteralExpressions.h"
#include "slang/ast/expressions/OperatorExpressions.h"
#include "slang/ast/symbols/CompilationUnitSymbols.h"
#include "slang/ast/types/Type.h"

using namespace slang::serialization::detail;

TEST_CASE("Unary expression records validate every operator and exact operand framing", "[slcu]") {
    UnaryExpressionPayload payload;
    payload.common.kind = *WireEnum<ExpressionKind>::encode(ExpressionKind::UnaryOp);
    payload.common.type = localReference(ObjectId{1});
    payload.operand = localReference(ObjectId{2});
    payload.opStart = LocationId{11};
    payload.opEnd = LocationId{12};
    for (auto op : UnaryOperator_traits::values) {
        auto code = WireEnum<UnaryOperator>::encode(op);
        REQUIRE(code);
        payload.op = *code;
        auto bytes = encodeUnaryExpressionPayload(payload);
        REQUIRE(bytes);
        REQUIRE(bytes->size() == 112);
        REQUIRE(validateUnaryExpressionPayload(*bytes));
        auto decoded = decodeUnaryExpressionPayload(*bytes);
        REQUIRE(decoded);
        CHECK(decoded->common == payload.common);
        CHECK(WireEnum<UnaryOperator>::decode(decoded->op) == op);
        CHECK(decoded->operand == payload.operand);
        CHECK(decoded->opStart == payload.opStart);
        CHECK(decoded->opEnd == payload.opEnd);
        for (size_t size = 0; size < bytes->size(); size++)
            CHECK_FALSE(validateUnaryExpressionPayload(std::span(*bytes).first(size)));
        auto bad = *bytes;
        bad[76] = byte{1};
        CHECK_FALSE(validateUnaryExpressionPayload(bad));
        bytes->push_back(byte{0});
        CHECK_FALSE(validateUnaryExpressionPayload(*bytes));
    }
    auto bad = payload;
    bad.op = UINT32_MAX;
    CHECK_FALSE(encodeUnaryExpressionPayload(bad));
    bad = payload;
    bad.operand = {};
    CHECK_FALSE(encodeUnaryExpressionPayload(bad));
    bad = payload;
    bad.operand = localReference(SyntaxId{3});
    CHECK_FALSE(encodeUnaryExpressionPayload(bad));
    bad = payload;
    bad.common.kind = *WireEnum<ExpressionKind>::encode(ExpressionKind::NamedValue);
    CHECK_FALSE(encodeUnaryExpressionPayload(bad));
}

TEST_CASE("Unary expression codec preserves operand identity operator ranges and cached values",
          "[slcu]") {
    bool cached = GENERATE(false, true);
    std::vector<byte> bytes;
    std::optional<ConstantValue> constant;
    SourceRange opRange(SourceLocation(BufferID::getPlaceholder(), 4),
                        SourceLocation(BufferID::getPlaceholder(), 5));
    {
        Compilation producer;
        auto left = producer.emplace<IntegerLiteral>(producer, producer.getIntType(),
                                                     SVInt(32, 6, true), false, SourceRange{});
        auto expression = producer.emplace<UnaryExpression>(UnaryOperator::Minus,
                                                            producer.getIntType(), *left,
                                                            SourceRange{}, opRange);
        if (cached) {
            EvalContext eval(ASTContext(producer.getRootNoFinalize(), LookupLocation::max),
                             EvalFlags::CacheResults);
            CHECK(expression->eval(eval).integer() == -6);
        }
        auto string = [](std::string_view) -> nonstd::expected<StringId, std::string> {
            FAIL("unexpected string reference");
            return StringId{};
        };
        auto location = [](SourceLocation loc) -> nonstd::expected<LocationId, std::string> {
            return loc == SourceLocation{} ? LocationId{} : LocationId{loc.offset() + 1};
        };
        auto syntax = [](const SyntaxNode&) -> nonstd::expected<SyntaxId, std::string> {
            FAIL("unexpected syntax reference");
            return SyntaxId{};
        };
        auto symbol = [&](const Symbol& value) -> nonstd::expected<Reference, std::string> {
            CHECK(&value == &producer.getIntType());
            return localReference(ObjectId{1});
        };
        auto reference = [&](const Expression& value) -> nonstd::expected<Reference, std::string> {
            CHECK(&value == left);
            return localReference(ObjectId{2});
        };
        auto value = [&](const ConstantValue& cv) -> nonstd::expected<ValueId, std::string> {
            constant = cv;
            return ValueId{1};
        };
        auto payload = captureUnaryExpression(producer, *expression,
                                              {string, location, syntax, symbol}, reference, value);
        REQUIRE(payload);
        auto encoded = encodeUnaryExpressionPayload(*payload);
        REQUIRE(encoded);
        bytes = std::move(*encoded);
    }
    Compilation destination;
    auto left = destination.emplace<IntegerLiteral>(destination, destination.getIntType(),
                                                    SVInt(32, 6, true), false, SourceRange{});
    auto saved = constant ? destination.allocConstant(std::move(*constant)) : nullptr;
    auto string = [](StringId) -> nonstd::expected<std::string_view, std::string> { return ""sv; };
    auto location = [](LocationId id) -> nonstd::expected<SourceLocation, std::string> {
        if (id.value > 6)
            return nonstd::make_unexpected("missing test location"s);
        return id.value ? SourceLocation(BufferID::getPlaceholder(), id.value - 1)
                        : SourceLocation{};
    };
    auto syntax = [](SyntaxId) -> const SyntaxNode* { return nullptr; };
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        return ref == localReference(ObjectId{1}) ? &destination.getIntType() : nullptr;
    };
    auto reference = [&](const Reference& ref) -> Expression* {
        return ref == localReference(ObjectId{2}) ? left : nullptr;
    };
    auto value = [&](ValueId id) -> const ConstantValue* {
        return id == ValueId{1} ? saved : nullptr;
    };
    auto payload = decodeUnaryExpressionPayload(bytes);
    REQUIRE(payload);
    SymbolRestoreContext context{string, location, syntax, symbol};
    auto expression = restoreUnaryExpression(destination, *payload, context, reference, value);
    REQUIRE(expression);
    CHECK(&(*expression)->operand() == left);
    CHECK((*expression)->opRange == opRange);
    CHECK(bool((*expression)->getConstant()) == cached);
    bytes.clear();
    bytes.shrink_to_fit();
    EvalContext eval(ASTContext(destination.getRootNoFinalize(), LookupLocation::max));
    CHECK((*expression)->eval(eval).integer() == -6);
    auto bad = *payload;
    bad.operand = localReference(ObjectId{999});
    CHECK_FALSE(restoreUnaryExpression(destination, bad, context, reference, value));
    bad = *payload;
    bad.opStart = LocationId{999};
    CHECK_FALSE(restoreUnaryExpression(destination, bad, context, reference, value));
    destination.freeze();
    CHECK_FALSE(restoreUnaryExpression(destination, *payload, context, reference, value));
}
