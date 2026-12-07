// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/ExpressionCodec.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/symbols/AttributeSymbol.h"
#include "slang/ast/symbols/CompilationUnitSymbols.h"
#include "slang/ast/symbols/VariableSymbols.h"
#include "slang/ast/types/Type.h"
#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;

TEST_CASE("Common expression codec resolves typed edges and preserves cached failure", "[slcu]") {
    bool cached = GENERATE(false, true);
    auto tree = SyntaxTree::fromText("int value = 7;");
    const ExpressionSyntax* savedSyntax = nullptr;
    BuiltinReference builtin{RecordDomain::Object, 103};
    auto builtins = std::span(&builtin, 1);
    std::vector<byte> bytes;
    {
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto& variable =
            producer.getCompilationUnits().front()->getFirstMember()->as<VariableSymbol>();
        auto initializer = variable.getInitializer();
        REQUIRE(initializer);
        savedSyntax = initializer->syntax;
        REQUIRE(savedSyntax);
        auto attribute = producer.emplace<AttributeSymbol>("saved", SourceLocation{},
                                                           ConstantValue::Invalid);
        ExpressionSnapshot snapshot;
        snapshot.kind = ExpressionKind::IntegerLiteral;
        snapshot.type = &producer.getIntType();
        snapshot.syntax = savedSyntax;
        snapshot.sourceRange = SourceRange(SourceLocation(BufferID::getPlaceholder(), 1),
                                           SourceLocation(BufferID::getPlaceholder(), 2));
        snapshot.constant = cached ? &ConstantValue::Invalid : nullptr;
        snapshot.attributes = {attribute, attribute};
        auto string = [](std::string_view) -> nonstd::expected<StringId, std::string> {
            FAIL("common expressions do not carry names");
            return StringId{};
        };
        auto location = [](SourceLocation loc) -> nonstd::expected<LocationId, std::string> {
            return LocationId{loc.offset()};
        };
        auto syntax = [&](const SyntaxNode& node) -> nonstd::expected<SyntaxId, std::string> {
            CHECK(&node == savedSyntax);
            return SyntaxId{3};
        };
        auto symbol = [&](const Symbol& value) -> nonstd::expected<Reference, std::string> {
            if (&value == &producer.getIntType())
                return Reference{ReferenceTag::Builtin, RecordDomain::Object, 103};
            CHECK(&value == attribute);
            return localReference(ObjectId{7});
        };
        auto constant = [](const ConstantValue& value) -> nonstd::expected<ValueId, std::string> {
            CHECK_FALSE(value);
            return ValueId{4};
        };
        SymbolCaptureContext context{string, location, syntax, symbol};
        CHECK_FALSE(captureExpressionPayload(snapshot, context, constant, builtins, 1));
        auto payload = captureExpressionPayload(snapshot, context, constant, builtins, 2);
        REQUIRE(payload);
        CHECK(payload->constant == ValueId{cached ? 4u : 0u});
        auto encoded = encodeExpressionPayload(*payload, builtins);
        REQUIRE(encoded);
        bytes = std::move(*encoded);
    }
    Compilation destination;
    auto invalid = destination.allocConstant(ConstantValue{});
    auto attribute = destination.emplace<AttributeSymbol>("saved", SourceLocation{}, *invalid);
    int corruption = 0;
    auto string = [](StringId) -> nonstd::expected<std::string_view, std::string> {
        FAIL("common expressions do not carry names");
        return "";
    };
    auto location = [](LocationId id) -> nonstd::expected<SourceLocation, std::string> {
        return SourceLocation(BufferID::getPlaceholder(), id.value + 100);
    };
    auto syntax = [&](SyntaxId id) -> const SyntaxNode* {
        CHECK(id == SyntaxId{3});
        return corruption == 3 ? &tree->root() : savedSyntax;
    };
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        if (ref.tag == ReferenceTag::Builtin)
            return corruption == 1 ? static_cast<const Symbol*>(attribute)
                                   : &destination.getIntType();
        return corruption == 2 ? &destination.getIntType() : static_cast<const Symbol*>(attribute);
    };
    auto constant = [&](ValueId id) -> const ConstantValue* {
        CHECK(id == ValueId{4});
        return corruption == 4 ? nullptr : invalid;
    };
    SymbolRestoreContext context{string, location, syntax, symbol};
    auto payload = decodeExpressionPayload(bytes, builtins);
    REQUIRE(payload);
    auto snapshot = restoreExpressionPayload(*payload, context, constant, builtins);
    REQUIRE(snapshot);
    bytes.clear();
    bytes.shrink_to_fit();
    CHECK(snapshot->type == &destination.getIntType());
    CHECK(snapshot->syntax == savedSyntax);
    CHECK(snapshot->sourceRange.start().offset() == 101);
    CHECK(snapshot->sourceRange.end().offset() == 102);
    CHECK(snapshot->constant == (cached ? invalid : nullptr));
    REQUIRE(snapshot->attributes.size() == 2);
    CHECK(snapshot->attributes[0] == attribute);
    CHECK(snapshot->attributes[1] == attribute);
    CHECK_FALSE(restoreExpressionPayload(*payload, context, constant, builtins, 1));
    for (corruption = 1; corruption <= (cached ? 4 : 3); corruption++)
        CHECK_FALSE(restoreExpressionPayload(*payload, context, constant, builtins));
}
