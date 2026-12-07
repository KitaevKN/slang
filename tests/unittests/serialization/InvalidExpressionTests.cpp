// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/InvalidExpressionCodec.h"
#include "SlcuWireEnums.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/ASTContext.h"
#include "slang/ast/EvalContext.h"
#include "slang/ast/expressions/LiteralExpressions.h"
#include "slang/ast/symbols/CompilationUnitSymbols.h"
#include "slang/ast/types/Type.h"

using namespace slang::serialization::detail;

TEST_CASE("Invalid expression codec preserves optional children and cached errors", "[slcu]") {
    bool hasChild = GENERATE(false, true);
    bool cached = GENERATE(false, true);
    std::vector<byte> bytes;
    {
        Compilation producer;
        auto child = producer.emplace<RealLiteral>(producer.getRealType(), 3.25, SourceRange{});
        auto expression = producer.emplace<InvalidExpression>(hasChild ? child : nullptr,
                                                              producer.getErrorType());
        if (cached) {
            EvalContext eval(ASTContext(producer.getRootNoFinalize(), LookupLocation::max),
                             EvalFlags::CacheResults);
            CHECK_FALSE(expression->eval(eval));
            REQUIRE(expression->getConstant());
        }
        auto string = [](std::string_view) -> nonstd::expected<StringId, std::string> {
            FAIL("unexpected string reference");
            return StringId{};
        };
        auto location = [](SourceLocation loc) -> nonstd::expected<LocationId, std::string> {
            CHECK(loc == SourceLocation{});
            return LocationId{};
        };
        auto syntax = [](const SyntaxNode&) -> nonstd::expected<SyntaxId, std::string> {
            FAIL("unexpected syntax reference");
            return SyntaxId{};
        };
        auto symbol = [&](const Symbol& value) -> nonstd::expected<Reference, std::string> {
            CHECK(&value == &producer.getErrorType());
            return localReference(ObjectId{1});
        };
        auto reference = [&](const Expression& value) -> nonstd::expected<Reference, std::string> {
            CHECK(&value == child);
            return localReference(ObjectId{2});
        };
        auto value = [](const ConstantValue& constant) -> nonstd::expected<ValueId, std::string> {
            CHECK_FALSE(constant);
            return ValueId{1};
        };
        auto payload = captureInvalidExpression(producer, *expression,
                                                {string, location, syntax, symbol}, reference,
                                                value);
        REQUIRE(payload);
        auto encoded = encodeInvalidExpressionPayload(*payload);
        REQUIRE(encoded);
        bytes = std::move(*encoded);
    }
    REQUIRE(validateInvalidExpressionPayload(bytes));
    for (size_t size = 0; size < bytes.size(); size++)
        CHECK_FALSE(validateInvalidExpressionPayload(std::span(bytes).first(size)));
    auto payload = decodeInvalidExpressionPayload(bytes);
    REQUIRE(payload);
    CHECK(payload->child == (hasChild ? localReference(ObjectId{2}) : Reference{}));
    CHECK(payload->common.constant == (cached ? ValueId{1} : ValueId{}));
    auto bad = *payload;
    bad.common.kind = *WireEnum<ExpressionKind>::encode(ExpressionKind::RealLiteral);
    CHECK_FALSE(encodeInvalidExpressionPayload(bad));
    bad = *payload;
    bad.child = localReference(SyntaxId{2});
    CHECK_FALSE(encodeInvalidExpressionPayload(bad));
    bytes.push_back(byte{0});
    CHECK_FALSE(validateInvalidExpressionPayload(bytes));
    Compilation destination;
    auto child = destination.emplace<RealLiteral>(destination.getRealType(), 3.25, SourceRange{});
    auto constant = destination.allocConstant(ConstantValue{});
    auto string = [](StringId) -> nonstd::expected<std::string_view, std::string> {
        return std::string_view{};
    };
    auto location = [](LocationId) -> nonstd::expected<SourceLocation, std::string> {
        return SourceLocation{};
    };
    auto syntax = [](SyntaxId) -> const SyntaxNode* { return nullptr; };
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        return ref == localReference(ObjectId{1}) ? &destination.getErrorType() : nullptr;
    };
    bool missingChild = false;
    auto reference = [&](const Reference& ref) -> const Expression* {
        return !missingChild && ref == localReference(ObjectId{2}) ? child : nullptr;
    };
    bool missingValue = false;
    auto value = [&](ValueId id) -> const ConstantValue* {
        return !missingValue && id == ValueId{1} ? constant : nullptr;
    };
    SymbolRestoreContext context{string, location, syntax, symbol};
    auto snapshot = decodeInvalidExpressionSnapshot(*payload, context, reference, value);
    REQUIRE(snapshot);
    CHECK(snapshot->child == (hasChild ? child : nullptr));
    CHECK(snapshot->common.constant == (cached ? constant : nullptr));
    if (hasChild) {
        missingChild = true;
        CHECK_FALSE(decodeInvalidExpressionSnapshot(*payload, context, reference, value));
        missingChild = false;
    }
    if (cached) {
        *constant = SVInt(1);
        CHECK_FALSE(decodeInvalidExpressionSnapshot(*payload, context, reference, value));
        *constant = ConstantValue{};
        missingValue = true;
        CHECK_FALSE(decodeInvalidExpressionSnapshot(*payload, context, reference, value));
    }
    auto expression = destination.emplace<InvalidExpression>(snapshot->child,
                                                             *snapshot->common.type);
    REQUIRE(ExpressionSnapshotAccess::restore(destination, *expression, snapshot->common));
    bytes.clear();
    bytes.shrink_to_fit();
    CHECK(expression->child == (hasChild ? child : nullptr));
    if (hasChild)
        CHECK(expression->child->as<RealLiteral>().getValue() == 3.25);
    EvalContext eval(ASTContext(destination.getRootNoFinalize(), LookupLocation::max));
    CHECK_FALSE(expression->eval(eval));
}
