// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/TypeExpressionCodec.h"
#include "../../../source/serialization/TypeExpressionSnapshot.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/EvalContext.h"
#include "slang/ast/expressions/MiscExpressions.h"
#include "slang/ast/symbols/CompilationUnitSymbols.h"
#include "slang/ast/types/Type.h"

using namespace slang::serialization::detail;

namespace {
std::vector<byte> captureTypeImage(Compilation& compilation, const Expression& expression) {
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
        if (&value == expression.type)
            return localReference(ObjectId{1});
        REQUIRE(expression.kind == ExpressionKind::TypeReference);
        CHECK(&value == &expression.as<TypeReferenceExpression>().targetType);
        return localReference(ObjectId{2});
    };
    auto value = [](const ConstantValue& constant) -> nonstd::expected<ValueId, std::string> {
        CHECK_FALSE(constant);
        return ValueId{1};
    };
    auto payload = captureTypeExpression(compilation, expression,
                                         {string, location, syntax, symbol}, value);
    REQUIRE(payload);
    auto encoded = encodeTypeExpressionPayload(*payload);
    REQUIRE(encoded);
    return std::move(*encoded);
}

nonstd::expected<TypeExpressionSnapshot, std::string> decodeTypeImage(
    Compilation& compilation, std::span<const byte> bytes, ExpressionKind kind, const Type& type,
    bool wrongTarget = false, bool wrongValue = false) {
    auto payload = decodeTypeExpressionPayload(bytes, kind);
    if (!payload)
        return nonstd::make_unexpected(payload.error());
    auto string = [](StringId) -> nonstd::expected<std::string_view, std::string> {
        return std::string_view{};
    };
    auto location = [](LocationId) -> nonstd::expected<SourceLocation, std::string> {
        return SourceLocation{};
    };
    auto syntax = [](SyntaxId) -> const SyntaxNode* { return nullptr; };
    const Symbol* target = wrongTarget
                               ? static_cast<const Symbol*>(compilation.emplace<VariableSymbol>(
                                     "wrong", SourceLocation{}, VariableLifetime::Static))
                               : &compilation.getStringType();
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        if (ref == localReference(ObjectId{1}))
            return &type;
        return ref == localReference(ObjectId{2}) ? target : nullptr;
    };
    auto constant = compilation.allocConstant(wrongValue ? ConstantValue(SVInt(1))
                                                         : ConstantValue{});
    auto value = [&](ValueId id) -> const ConstantValue* {
        return id == ValueId{1} ? constant : nullptr;
    };
    return decodeTypeExpressionSnapshot(*payload, {string, location, syntax, symbol}, value);
}
} // namespace

TEST_CASE("Type expression snapshots preserve distinct result and target type identities",
          "[slcu]") {
    bool reference = GENERATE(false, true);
    bool cached = GENERATE(false, true);
    bool wire = GENERATE(false, true);
    std::vector<byte> bytes;
    TypeExpressionSnapshot snapshot;
    {
        Compilation producer;
        // A common error type caches failure before evalImpl; a normal
        // unsuccessful evalImpl does not cache a value.
        auto& type = cached      ? producer.getErrorType()
                     : reference ? producer.getTypeRefType()
                                 : producer.getIntType();
        Expression* expression;
        if (reference)
            expression = producer.emplace<TypeReferenceExpression>(type, producer.getStringType(),
                                                                   SourceRange{});
        else
            expression = producer.emplace<DataTypeExpression>(type, SourceRange{});
        if (cached) {
            EvalContext eval(ASTContext(producer.getRootNoFinalize(), LookupLocation::max),
                             EvalFlags::CacheResults);
            CHECK_FALSE(expression->eval(eval));
            REQUIRE(expression->getConstant());
        }
        auto captured = TypeExpressionSnapshotAccess::capture(producer, *expression);
        REQUIRE(captured);
        snapshot = std::move(*captured);
        CHECK(snapshot.targetType == (reference ? &producer.getStringType() : nullptr));
        if (wire)
            bytes = captureTypeImage(producer, *expression);
    }
    Compilation destination;
    snapshot.common.type = cached      ? &destination.getErrorType()
                           : reference ? &destination.getTypeRefType()
                                       : &destination.getIntType();
    snapshot.targetType = reference ? &destination.getStringType() : nullptr;
    snapshot.common.constant = cached ? destination.allocConstant(ConstantValue{}) : nullptr;
    if (wire) {
        for (size_t size = 0; size < bytes.size(); size++)
            CHECK_FALSE(
                decodeTypeExpressionPayload(std::span(bytes).first(size), snapshot.common.kind));
        CHECK_FALSE(decodeTypeExpressionPayload(bytes, ExpressionKind::NamedValue));
        CHECK_FALSE(decodeTypeExpressionPayload(bytes, reference ? ExpressionKind::DataType
                                                                 : ExpressionKind::TypeReference));
        auto payload = decodeTypeExpressionPayload(bytes, snapshot.common.kind);
        REQUIRE(payload);
        payload->targetType = reference ? Reference{} : localReference(ObjectId{2});
        CHECK_FALSE(encodeTypeExpressionPayload(*payload));
        auto trailing = bytes;
        trailing.push_back(byte{0});
        CHECK_FALSE(decodeTypeExpressionPayload(trailing, snapshot.common.kind));
        if (reference)
            CHECK_FALSE(decodeTypeImage(destination, bytes, snapshot.common.kind,
                                        *snapshot.common.type, true));
        if (cached)
            CHECK_FALSE(decodeTypeImage(destination, bytes, snapshot.common.kind,
                                        *snapshot.common.type, false, true));
        auto decoded = decodeTypeImage(destination, bytes, snapshot.common.kind,
                                       *snapshot.common.type);
        REQUIRE(decoded);
        snapshot = std::move(*decoded);
    }
    auto restored = TypeExpressionSnapshotAccess::restore(destination, snapshot);
    REQUIRE(restored);
    bytes.clear();
    bytes.shrink_to_fit();
    CHECK((*restored)->type == snapshot.common.type);
    CHECK((*restored)->getConstant() == snapshot.common.constant);
    if (reference)
        CHECK(&(*restored)->as<TypeReferenceExpression>().targetType ==
              &destination.getStringType());
    else
        CHECK((*restored)->kind == ExpressionKind::DataType);
    auto bad = snapshot;
    bad.targetType = reference ? nullptr : &destination.getStringType();
    CHECK_FALSE(TypeExpressionSnapshotAccess::restore(destination, bad));
    bad = snapshot;
    bad.common.constant = destination.allocConstant(SVInt(1));
    CHECK_FALSE(TypeExpressionSnapshotAccess::restore(destination, bad));
    bad = snapshot;
    bad.common.kind = ExpressionKind::IntegerLiteral;
    CHECK_FALSE(TypeExpressionSnapshotAccess::restore(destination, bad));
    EvalContext eval(ASTContext(destination.getRootNoFinalize(), LookupLocation::max));
    CHECK_FALSE((*restored)->eval(eval));
    destination.freeze();
    CHECK_FALSE(TypeExpressionSnapshotAccess::restore(destination, snapshot));
}
