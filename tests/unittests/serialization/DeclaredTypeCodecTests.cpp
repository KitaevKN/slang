// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/DeclaredTypeCodec.h"
#include "Test.h"

#include "slang/ast/symbols/CompilationUnitSymbols.h"
#include "slang/ast/symbols/VariableSymbols.h"
#include "slang/ast/types/Type.h"
#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;

TEST_CASE("Declared type codec remaps semantic and syntax edges without resolving", "[slcu]") {
    auto tree = SyntaxTree::fromText("int data [2] = '{1, 2};");
    Compilation producer;
    producer.addSyntaxTree(tree);
    auto source = producer.getCompilationUnits()[0]->getFirstMember();
    REQUIRE(source);
    auto native = DeclaredTypeSnapshotAccess::capture(*source->getDeclaredType());
    REQUIRE(native);
    REQUIRE(native->dimensions);
    REQUIRE(native->typeSyntax);
    REQUIRE(native->initializerSyntax);
    auto symbol = [&](const Symbol& value) -> nonstd::expected<Reference, std::string> {
        CHECK(&value == source);
        return Reference{ReferenceTag::Local, RecordDomain::Object, 1};
    };
    auto link = [](const DeclaredType&) -> nonstd::expected<Reference, std::string> {
        FAIL("unexpected declared type link");
        return Reference{};
    };
    auto expression = [](const Expression&) -> nonstd::expected<Reference, std::string> {
        FAIL("capture must not bind initializer");
        return Reference{};
    };
    auto dimensions =
        [&](const VariableDimensions& value) -> nonstd::expected<Reference, std::string> {
        CHECK(&value == native->dimensions);
        return Reference{ReferenceTag::Local, RecordDomain::Object, 2};
    };
    auto syntax = [&](const SyntaxNode& value) -> nonstd::expected<SyntaxId, std::string> {
        if (&value == native->typeSyntax)
            return SyntaxId{3};
        CHECK(&value == native->initializerSyntax);
        return SyntaxId{4};
    };
    auto location = [&](SourceLocation value) -> nonstd::expected<LocationId, std::string> {
        CHECK(value == native->initializerLocation);
        return LocationId{5};
    };
    DeclaredTypeCaptureContext capture{symbol, link, expression, dimensions, syntax, location, {}};
    auto payload = captureDeclaredType(*source->getDeclaredType(), capture);
    REQUIRE(payload);
    auto bytes = encodeDeclaredTypePayload(*payload);
    REQUIRE(bytes);
    payload = decodeDeclaredTypePayload(*bytes);
    REQUIRE(payload);
    CHECK(payload->dimensions.domain == RecordDomain::Object);
    CHECK(payload->dimensions.value == 2);
    CHECK(DeclaredTypeSnapshotAccess::capture(*source->getDeclaredType())->type == nullptr);

    Compilation destination;
    auto unit = destination.emplace<CompilationUnitSymbol>(destination,
                                                           destination.getDefaultLibrary());
    auto target = destination.emplace<VariableSymbol>("data", SourceLocation{},
                                                      VariableLifetime::Static);
    unit->addMember(*target);
    auto resolveSymbol = [&](const Reference& ref) -> const Symbol* {
        return ref.value == 1 ? target : nullptr;
    };
    auto resolveLink = [](const Reference&) -> const DeclaredType* { return nullptr; };
    auto resolveExpression = [](const Reference&) -> const Expression* { return nullptr; };
    auto resolveDimensions = [&](const Reference& ref) -> const VariableDimensions* {
        return ref.value == 2 ? native->dimensions : nullptr;
    };
    bool wrongSyntax = false;
    auto resolveSyntax = [&](SyntaxId id) -> const SyntaxNode* {
        if (wrongSyntax)
            return &tree->root();
        if (id.value == 3)
            return native->typeSyntax;
        if (id.value == 4)
            return native->initializerSyntax;
        return nullptr;
    };
    auto resolveLocation = [&](LocationId id) -> nonstd::expected<SourceLocation, std::string> {
        CHECK(id.value == 5);
        return native->initializerLocation;
    };
    DeclaredTypeRestoreContext restore{
        resolveSymbol,   resolveLink, resolveExpression, resolveDimensions, resolveSyntax,
        resolveLocation, {}};
    auto restored = decodeDeclaredTypeSnapshot(*payload, restore);
    REQUIRE(restored);
    CHECK(restored->parent == target);
    CHECK(restored->type == nullptr);
    CHECK(restored->dimensions == native->dimensions);
    REQUIRE(DeclaredTypeSnapshotAccess::restore(*target->getDeclaredType(), *restored));
    CHECK(target->getType().isUnpackedArray());
    CHECK(target->getInitializer() != nullptr);
    wrongSyntax = true;
    CHECK_FALSE(decodeDeclaredTypeSnapshot(*payload, restore));
    wrongSyntax = false;
    auto invalid = *payload;
    invalid.type = invalid.parent;
    CHECK_FALSE(decodeDeclaredTypeSnapshot(invalid, restore));
    invalid = *payload;
    invalid.dimensions.value = 999;
    CHECK_FALSE(decodeDeclaredTypeSnapshot(invalid, restore));
    auto noSyntax = [](const SyntaxNode&) -> nonstd::expected<SyntaxId, std::string> {
        return SyntaxId{};
    };
    capture.syntax = noSyntax;
    CHECK_FALSE(captureDeclaredType(*source->getDeclaredType(), capture));
}
