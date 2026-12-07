// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/DeclaredTypeSnapshot.h"
#include "../../../source/serialization/TypeParameterCodec.h"
#include "SlcuWireEnums.h"
#include "Test.h"

#include "slang/ast/symbols/CompilationUnitSymbols.h"
#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;

TEST_CASE("Type parameter wire records preserve restrictions and reject malformed fields",
          "[slcu]") {
    TypeParameterPayload value;
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::TypeParameter);
    value.common.name = StringId{1};
    value.targetType = ObjectId{UINT64_MAX};
    value.typeAlias = ObjectId{2};
    for (uint32_t restriction = 1; restriction <= 6; restriction++) {
        for (unsigned flags = 0; flags < 4; flags++) {
            value.restriction = restriction;
            value.isLocal = flags & 1;
            value.isPort = flags & 2;
            auto bytes = encodeTypeParameterPayload(value);
            REQUIRE(bytes);
            auto decoded = decodeTypeParameterPayload(*bytes);
            REQUIRE(decoded);
            CHECK(decoded->restriction == restriction);
            CHECK(decoded->isLocal == value.isLocal);
            CHECK(decoded->isPort == value.isPort);
            CHECK(decoded->targetType == value.targetType);
            CHECK(decoded->typeAlias == value.typeAlias);
            for (size_t size = 0; size < bytes->size(); size++)
                CHECK_FALSE(validateTypeParameterPayload(std::span(*bytes).first(size)));
            auto malformed = *bytes;
            malformed.back() = byte{1};
            CHECK_FALSE(validateTypeParameterPayload(malformed));
            malformed = *bytes;
            malformed[malformed.size() - 3] = byte{2};
            CHECK_FALSE(validateTypeParameterPayload(malformed));
            malformed = *bytes;
            malformed.push_back(byte{0});
            CHECK_FALSE(validateTypeParameterPayload(malformed));
        }
    }
    value.restriction = 0;
    CHECK_FALSE(encodeTypeParameterPayload(value));
    value.restriction = 7;
    CHECK_FALSE(encodeTypeParameterPayload(value));
    value.restriction = 1;
    value.typeAlias = value.targetType;
    CHECK_FALSE(encodeTypeParameterPayload(value));
    value.typeAlias = ObjectId{};
    CHECK_FALSE(encodeTypeParameterPayload(value));
    value.typeAlias = ObjectId{2};
    value.common.attributes.push_back(localReference(ObjectId{9}));
    auto bytes = encodeTypeParameterPayload(value);
    REQUIRE(bytes);
    CHECK_FALSE(decodeTypeParameterPayload(*bytes, 0));
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Parameter);
    CHECK_FALSE(encodeTypeParameterPayload(value));
}

TEST_CASE("Type parameter codec restores the recorded alias identity without rebuilding it",
          "[slcu]") {
    auto tree = SyntaxTree::fromText("parameter type T = int;");
    std::vector<std::string> strings;
    std::vector<const SyntaxNode*> nodes;
    std::vector<SourceLocation> locations;
    std::vector<byte> bytes;
    {
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto source = producer.getCompilationUnits()[0]->getFirstMember();
        REQUIRE(source);
        auto& parameter = source->as<TypeParameterSymbol>();
        auto string = [&](std::string_view text) -> nonstd::expected<StringId, std::string> {
            strings.emplace_back(text);
            return StringId{strings.size()};
        };
        auto location = [&](SourceLocation value) -> nonstd::expected<LocationId, std::string> {
            locations.push_back(value);
            return LocationId{locations.size()};
        };
        auto syntax = [&](const SyntaxNode& node) -> nonstd::expected<SyntaxId, std::string> {
            nodes.push_back(&node);
            return SyntaxId{nodes.size()};
        };
        auto symbol = [&](const Symbol& value) -> nonstd::expected<Reference, std::string> {
            REQUIRE(&value == &parameter.getTypeAlias());
            return localReference(ObjectId{2});
        };
        auto declared = [&](const DeclaredType& value) -> nonstd::expected<Reference, std::string> {
            REQUIRE(&value == &parameter.targetType);
            return localReference(ObjectId{3});
        };
        SymbolCaptureContext context{string, location, syntax, symbol};
        auto payload = captureTypeParameter(producer, parameter, context, declared);
        REQUIRE(payload);
        auto encoded = encodeTypeParameterPayload(*payload);
        REQUIRE(encoded);
        bytes = std::move(*encoded);
        CHECK(DeclaredTypeSnapshotAccess::capture(parameter.targetType)->type == nullptr);
        CHECK_FALSE(captureTypeParameter(producer, parameter, context, declared, 100, 0));
        auto missing = [](const DeclaredType&) -> nonstd::expected<Reference, std::string> {
            return Reference{};
        };
        CHECK_FALSE(captureTypeParameter(producer, parameter, context, missing));
    }
    Compilation destination;
    auto alias = destination.emplace<TypeAliasType>("sentinel", SourceLocation{});
    auto string = [&](StringId id) -> nonstd::expected<std::string_view, std::string> {
        return strings.at(size_t(id.value - 1));
    };
    auto location = [&](LocationId id) -> nonstd::expected<SourceLocation, std::string> {
        return locations.at(size_t(id.value - 1));
    };
    auto syntax = [&](SyntaxId id) -> const SyntaxNode* {
        return id.value && id.value <= nodes.size() ? nodes[size_t(id.value - 1)] : nullptr;
    };
    auto symbol = [](const Reference&) -> const Symbol* { return nullptr; };
    auto local = [&](ObjectId id) -> Symbol* { return id.value == 2 ? alias : nullptr; };
    SymbolRestoreContext context{string, location, syntax, symbol};
    auto payload = decodeTypeParameterPayload(bytes);
    REQUIRE(payload);
    auto snapshot = decodeTypeParameterSnapshot(*payload, context, local);
    REQUIRE(snapshot);
    auto restored = TypeParameterSnapshotAccess::restore(destination, *snapshot);
    REQUIRE(restored);
    CHECK((*restored)->name == "T");
    CHECK(&(*restored)->getTypeAlias() == alias);
    CHECK(alias->name == "sentinel");
    CHECK(alias->getParentScope() == nullptr);
    CHECK_FALSE(DeclaredTypeSnapshotAccess::capture(alias->targetType)->hasLink);
    CHECK(DeclaredTypeSnapshotAccess::capture((*restored)->targetType)->type == nullptr);
    payload->typeAlias = ObjectId{7};
    CHECK_FALSE(decodeTypeParameterSnapshot(*payload, context, local));
    payload->typeAlias = ObjectId{2};
    auto wrong = [&](ObjectId) -> Symbol* { return *restored; };
    CHECK_FALSE(decodeTypeParameterSnapshot(*payload, context, wrong));
    payload->defaultValSyntax = SyntaxId{UINT64_MAX};
    CHECK_FALSE(decodeTypeParameterSnapshot(*payload, context, local));
    payload->defaultValSyntax = SyntaxId{1};
    CHECK_FALSE(decodeTypeParameterSnapshot(*payload, context, local));
}
