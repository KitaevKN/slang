// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationUnitSnapshot.h"
#include "../../../source/serialization/DeclaredTypeSnapshot.h"
#include "../../../source/serialization/EnumCodec.h"
#include "../../../source/serialization/ObjectTable.h"
#include "Test.h"

#include "slang/ast/symbols/MemberSymbols.h"
#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;

TEST_CASE("Enum codecs relocate descriptor and shared declared type identities", "[slcu]") {
    auto tree = SyntaxTree::fromText("enum { A, B = 3 } e;");
    Compilation producer;
    producer.addSyntaxTree(tree);
    auto unit = producer.getCompilationUnits()[0];
    auto first = unit->getFirstMember();
    REQUIRE(first);
    REQUIRE(first->kind == SymbolKind::TransparentMember);
    auto& original = first->as<TransparentMemberSymbol>().wrapped.as<EnumValueSymbol>();
    REQUIRE(original.declaration);
    auto& declaration = *original.declaration;
    REQUIRE(declaration.values.size() == 2);
    auto shared = original.getDeclaredType()->getLinkTarget();
    REQUIRE(shared);

    ObjectTable objects;
    std::vector<std::string> strings;
    std::vector<SourceLocation> locations;
    std::vector<const SyntaxNode*> syntaxNodes;
    auto string = [&](std::string_view text) -> nonstd::expected<StringId, std::string> {
        strings.emplace_back(text);
        return StringId{strings.size()};
    };
    auto location = [&](SourceLocation loc) -> nonstd::expected<LocationId, std::string> {
        locations.push_back(loc);
        return LocationId{locations.size()};
    };
    auto syntax = [&](const SyntaxNode& node) -> nonstd::expected<SyntaxId, std::string> {
        syntaxNodes.push_back(&node);
        return SyntaxId{syntaxNodes.size()};
    };
    auto symbol = [&](const Symbol& value) { return objects.reference(&value); };
    auto type = [&](const DeclaredType& value) { return objects.reference(&value); };
    auto descriptor =
        [&](const EnumDeclaration& value) -> nonstd::expected<Reference, std::string> {
        REQUIRE(&value == &declaration);
        return objects.reference(&value);
    };
    auto cached = [](const ConstantValue&) -> nonstd::expected<ValueId, std::string> {
        FAIL("unresolved enum value was evaluated");
        return ValueId{};
    };
    SymbolCaptureContext capture{string, location, syntax, symbol};
    std::vector<EnumValuePayload> values;
    for (auto value : declaration.values) {
        auto payload = captureEnumValue(producer, *value, capture, type, descriptor, cached);
        REQUIRE(payload);
        CHECK(payload->value.value == 0);
        values.push_back(*payload);
    }
    auto payload = captureEnumDeclaration(producer, declaration, capture, type);
    REQUIRE(payload);
    CHECK_FALSE(captureEnumDeclaration(producer, declaration, capture, type, {}, 1));
    auto sharedSnapshot = DeclaredTypeSnapshotAccess::capture(*shared);
    REQUIRE(sharedSnapshot);

    Compilation receiver;
    auto receiverUnit = CompilationUnitSnapshotAccess::restore(receiver,
                                                               receiver.getDefaultLibrary(), {});
    REQUIRE(receiverUnit);
    auto receiverDeclaration = EnumDeclarationSnapshotAccess::allocate(receiver, declaration.syntax,
                                                                       **receiverUnit);
    REQUIRE(receiverDeclaration);
    std::vector<EnumValueSymbol*> received;
    for (size_t i = 0; i < values.size(); i++)
        received.push_back(receiver.emplace<EnumValueSymbol>("", SourceLocation{}));
    auto resolveString = [&](StringId id) -> nonstd::expected<std::string_view, std::string> {
        if (!id.value || id.value > strings.size())
            return nonstd::make_unexpected("missing test string"s);
        return strings[id.value - 1];
    };
    auto resolveLocation = [&](LocationId id) -> nonstd::expected<SourceLocation, std::string> {
        if (!id.value || id.value > locations.size())
            return nonstd::make_unexpected("missing test location"s);
        return locations[id.value - 1];
    };
    auto resolveSyntax = [&](SyntaxId id) -> const SyntaxNode* {
        return id.value && id.value <= syntaxNodes.size() ? syntaxNodes[id.value - 1] : nullptr;
    };
    auto resolveSymbol = [&](const Reference& ref) -> const Symbol* {
        if (ref == payload->scope)
            return *receiverUnit;
        for (size_t i = 0; i < received.size(); i++) {
            if (ref == localReference(payload->values[i]))
                return received[i];
        }
        return nullptr;
    };
    auto resolveDeclaration = [&](const Reference& ref) -> const EnumDeclaration* {
        return ref == values[0].declaration ? *receiverDeclaration : nullptr;
    };
    auto resolveCached = [](ValueId) -> const ConstantValue* { return nullptr; };
    SymbolRestoreContext restore{resolveString, resolveLocation, resolveSyntax, resolveSymbol};
    for (size_t i = 0; i < received.size(); i++) {
        auto snapshot = decodeEnumValueSnapshot(values[i], restore, resolveDeclaration,
                                                resolveCached);
        REQUIRE(snapshot);
        REQUIRE(EnumValueSnapshotAccess::restore(receiver, *received[i], *snapshot));
        CHECK(received[i]->name == declaration.values[i]->name);
        CHECK(received[i]->location == declaration.values[i]->location);
        CHECK(received[i]->declaration == *receiverDeclaration);
    }
    auto receivedType = receiver.emplace<DeclaredType>(*received[0], DeclaredTypeFlags::EnumValues);
    sharedSnapshot->parent = received[0];
    REQUIRE(DeclaredTypeSnapshotAccess::restore(*receivedType, *sharedSnapshot));
    for (size_t i = 0; i < received.size(); i++) {
        auto snapshot = DeclaredTypeSnapshotAccess::capture(
            *declaration.values[i]->getDeclaredType());
        REQUIRE(snapshot);
        snapshot->parent = received[i];
        snapshot->link = receivedType;
        REQUIRE(DeclaredTypeSnapshotAccess::restore(*received[i]->getDeclaredType(), *snapshot));
    }
    auto resolveType = [&](ObjectId id) -> const DeclaredType* {
        return id == payload->sharedType ? receivedType : nullptr;
    };
    auto snapshot = decodeEnumDeclarationSnapshot(*payload, restore, resolveType);
    REQUIRE(snapshot);
    REQUIRE(EnumDeclarationSnapshotAccess::restore(receiver, **receiverDeclaration, *snapshot));
    CHECK((*receiverDeclaration)->values[0] == received[0]);
    CHECK((*receiverDeclaration)->values[1] == received[1]);
    CHECK_FALSE(receiver.isFinalized());
    CHECK_FALSE(producer.isFinalized());

    auto invalid = *payload;
    invalid.sharedType = ObjectId{UINT64_MAX};
    CHECK_FALSE(decodeEnumDeclarationSnapshot(invalid, restore, resolveType));
    invalid = *payload;
    invalid.values[0] = ObjectId{UINT64_MAX};
    CHECK_FALSE(decodeEnumDeclarationSnapshot(invalid, restore, resolveType));
    auto wrongType = [&](ObjectId) { return received[0]->getDeclaredType().get(); };
    CHECK_FALSE(decodeEnumDeclarationSnapshot(*payload, restore, wrongType));
    auto invalidValue = values[0];
    invalidValue.value = ValueId{1};
    CHECK_FALSE(decodeEnumValueSnapshot(invalidValue, restore, resolveDeclaration, resolveCached));
    invalidValue = values[0];
    invalidValue.declaration = localReference(ObjectId{UINT64_MAX - 1});
    CHECK_FALSE(decodeEnumValueSnapshot(invalidValue, restore, resolveDeclaration, resolveCached));
}
