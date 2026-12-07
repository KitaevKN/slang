// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/BinaryExpressionCodec.h"
#include "SlcuWireEnums.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/EvalContext.h"
#include "slang/ast/expressions/LiteralExpressions.h"
#include "slang/ast/expressions/OperatorExpressions.h"
#include "slang/ast/symbols/CompilationUnitSymbols.h"
#include "slang/ast/types/Type.h"

using namespace slang::serialization::detail;

TEST_CASE("Binary expression records validate every operator and exact operand framing", "[slcu]") {
    BinaryExpressionPayload payload;
    payload.common.kind = *WireEnum<ExpressionKind>::encode(ExpressionKind::BinaryOp);
    payload.common.type = localReference(ObjectId{1});
    payload.left = localReference(ObjectId{2});
    payload.right = localReference(ObjectId{3});
    payload.opStart = LocationId{11};
    payload.opEnd = LocationId{12};
    for (auto op : BinaryOperator_traits::values) {
        auto code = WireEnum<BinaryOperator>::encode(op);
        REQUIRE(code);
        payload.op = *code;
        auto bytes = encodeBinaryExpressionPayload(payload);
        REQUIRE(bytes);
        REQUIRE(bytes->size() == 128);
        REQUIRE(validateBinaryExpressionPayload(*bytes));
        auto decoded = decodeBinaryExpressionPayload(*bytes);
        REQUIRE(decoded);
        CHECK(decoded->common == payload.common);
        CHECK(WireEnum<BinaryOperator>::decode(decoded->op) == op);
        CHECK(decoded->left == payload.left);
        CHECK(decoded->right == payload.right);
        CHECK(decoded->opStart == payload.opStart);
        CHECK(decoded->opEnd == payload.opEnd);
        for (size_t size = 0; size < bytes->size(); size++)
            CHECK_FALSE(validateBinaryExpressionPayload(std::span(*bytes).first(size)));
        auto bad = *bytes;
        bad[76] = byte{1};
        CHECK_FALSE(validateBinaryExpressionPayload(bad));
        bytes->push_back(byte{0});
        CHECK_FALSE(validateBinaryExpressionPayload(*bytes));
    }
    auto bad = payload;
    bad.op = UINT32_MAX;
    CHECK_FALSE(encodeBinaryExpressionPayload(bad));
    bad = payload;
    bad.left = {};
    CHECK_FALSE(encodeBinaryExpressionPayload(bad));
    bad = payload;
    bad.right = localReference(SyntaxId{3});
    CHECK_FALSE(encodeBinaryExpressionPayload(bad));
    bad = payload;
    bad.common.kind = *WireEnum<ExpressionKind>::encode(ExpressionKind::NamedValue);
    CHECK_FALSE(encodeBinaryExpressionPayload(bad));
}

TEST_CASE("Binary expression codec preserves shared operands operator ranges and cached values",
          "[slcu]") {
    bool shared = GENERATE(false, true);
    bool cached = GENERATE(false, true);
    std::vector<byte> bytes;
    std::optional<ConstantValue> constant;
    SourceRange opRange(SourceLocation(BufferID::getPlaceholder(), 4),
                        SourceLocation(BufferID::getPlaceholder(), 5));
    {
        Compilation producer;
        auto left = producer.emplace<IntegerLiteral>(producer, producer.getIntType(),
                                                     SVInt(32, 6, true), false, SourceRange{});
        auto right = shared ? left
                            : producer.emplace<IntegerLiteral>(producer, producer.getIntType(),
                                                               SVInt(32, 3, true), false,
                                                               SourceRange{});
        auto expression = producer.emplace<BinaryExpression>(BinaryOperator::Add,
                                                             producer.getIntType(), *left, *right,
                                                             SourceRange{}, opRange);
        if (cached) {
            EvalContext eval(ASTContext(producer.getRootNoFinalize(), LookupLocation::max),
                             EvalFlags::CacheResults);
            CHECK(expression->eval(eval).integer() == (shared ? 12 : 9));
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
            CHECK((&value == left || &value == right));
            return localReference(ObjectId{&value == left ? 2u : 3u});
        };
        auto value = [&](const ConstantValue& cv) -> nonstd::expected<ValueId, std::string> {
            constant = cv;
            return ValueId{1};
        };
        auto payload = captureBinaryExpression(producer, *expression,
                                               {string, location, syntax, symbol}, reference,
                                               value);
        REQUIRE(payload);
        auto encoded = encodeBinaryExpressionPayload(*payload);
        REQUIRE(encoded);
        bytes = std::move(*encoded);
    }
    Compilation destination;
    auto left = destination.emplace<IntegerLiteral>(destination, destination.getIntType(),
                                                    SVInt(32, 6, true), false, SourceRange{});
    auto right = shared ? left
                        : destination.emplace<IntegerLiteral>(destination, destination.getIntType(),
                                                              SVInt(32, 3, true), false,
                                                              SourceRange{});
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
        if (ref == localReference(ObjectId{2}))
            return left;
        return ref == localReference(ObjectId{3}) ? right : nullptr;
    };
    auto value = [&](ValueId id) -> const ConstantValue* {
        return id == ValueId{1} ? saved : nullptr;
    };
    auto payload = decodeBinaryExpressionPayload(bytes);
    REQUIRE(payload);
    SymbolRestoreContext context{string, location, syntax, symbol};
    auto expression = restoreBinaryExpression(destination, *payload, context, reference, value);
    REQUIRE(expression);
    CHECK(&(*expression)->left() == left);
    CHECK(&(*expression)->right() == right);
    CHECK((*expression)->opRange == opRange);
    CHECK(bool((*expression)->getConstant()) == cached);
    bytes.clear();
    bytes.shrink_to_fit();
    EvalContext eval(ASTContext(destination.getRootNoFinalize(), LookupLocation::max));
    CHECK((*expression)->eval(eval).integer() == (shared ? 12 : 9));
    auto bad = *payload;
    bad.left = localReference(ObjectId{999});
    CHECK_FALSE(restoreBinaryExpression(destination, bad, context, reference, value));
    bad = *payload;
    bad.opStart = LocationId{999};
    CHECK_FALSE(restoreBinaryExpression(destination, bad, context, reference, value));
    destination.freeze();
    CHECK_FALSE(restoreBinaryExpression(destination, *payload, context, reference, value));
}
