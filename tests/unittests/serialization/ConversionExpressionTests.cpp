// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/ConversionExpressionCodec.h"
#include "SlcuWireEnums.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/EvalContext.h"
#include "slang/ast/expressions/ConversionExpression.h"
#include "slang/ast/expressions/LiteralExpressions.h"
#include "slang/ast/symbols/CompilationUnitSymbols.h"
#include "slang/ast/types/Type.h"

using namespace slang::serialization::detail;

TEST_CASE("Conversion expression codec preserves private ranges and cached state", "[slcu]") {
    bool cached = GENERATE(false, true);
    bool constCast = GENERATE(false, true);
    auto kind = GENERATE(ConversionKind::Implicit, ConversionKind::Propagated,
                         ConversionKind::StreamingConcat, ConversionKind::Explicit,
                         ConversionKind::BitstreamCast);
    std::vector<byte> bytes;
    std::optional<ConstantValue> constant;
    SourceRange opRange(SourceLocation(BufferID::getPlaceholder(), 4),
                        SourceLocation(BufferID::getPlaceholder(), 5));
    {
        Compilation producer;
        auto left = producer.emplace<IntegerLiteral>(producer, producer.getIntType(),
                                                     SVInt(32, 6, true), false, SourceRange{});
        auto expression = producer.emplace<ConversionExpression>(producer.getIntType(), kind, *left,
                                                                 SourceRange{});
        expression->isConstCast = constCast;
        auto state = ConversionExpressionSnapshotAccess::capture(producer, *expression);
        REQUIRE(state);
        state->implicitOpRange = opRange;
        auto ranged = ConversionExpressionSnapshotAccess::restore(producer, *state, *left);
        REQUIRE(ranged);
        expression = *ranged;
        if (cached) {
            EvalContext eval(ASTContext(producer.getRootNoFinalize(), LookupLocation::max),
                             EvalFlags::CacheResults);
            CHECK(expression->eval(eval).integer() == 6);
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
        auto payload = captureConversionExpression(producer, *expression,
                                                   {string, location, syntax, symbol}, reference,
                                                   value);
        REQUIRE(payload);
        auto encoded = encodeConversionExpressionPayload(*payload);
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
    auto payload = decodeConversionExpressionPayload(bytes);
    REQUIRE(payload);
    SymbolRestoreContext context{string, location, syntax, symbol};
    auto expression = restoreConversionExpression(destination, *payload, context, reference, value);
    REQUIRE(expression);
    CHECK(&(*expression)->operand() == left);
    auto state = ConversionExpressionSnapshotAccess::capture(destination, **expression);
    REQUIRE(state);
    CHECK(state->implicitOpRange == opRange);
    CHECK(state->isConstCast == constCast);
    CHECK(state->conversionKind == kind);
    CHECK(bool((*expression)->getConstant()) == cached);
    bytes.clear();
    bytes.shrink_to_fit();
    EvalContext eval(ASTContext(destination.getRootNoFinalize(), LookupLocation::max));
    CHECK((*expression)->eval(eval).integer() == 6);
    auto bad = *payload;
    bad.operand = localReference(ObjectId{999});
    CHECK_FALSE(restoreConversionExpression(destination, bad, context, reference, value));
    bad = *payload;
    bad.implicitOpStart = LocationId{999};
    CHECK_FALSE(restoreConversionExpression(destination, bad, context, reference, value));
    destination.freeze();
    CHECK_FALSE(restoreConversionExpression(destination, *payload, context, reference, value));
}
