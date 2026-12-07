// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/ScopeCodec.h"
#include "Test.h"

#include "slang/ast/symbols/CompilationUnitSymbols.h"
#include "slang/ast/symbols/MemberSymbols.h"
#include "slang/ast/symbols/VariableSymbols.h"
#include "slang/ast/types/AllTypes.h"

using namespace slang::serialization::detail;

TEST_CASE("Scope codec restores mapped members names and import caches atomically", "[slcu]") {
    Compilation destination;
    auto target = destination.emplace<PackageSymbol>(destination, "target", SourceLocation{},
                                                     destination.getWireNetType(),
                                                     VariableLifetime::Static);
    auto a = destination.emplace<VariableSymbol>("a", SourceLocation{}, VariableLifetime::Static);
    auto b = destination.emplace<VariableSymbol>("b", SourceLocation{}, VariableLifetime::Static);
    auto import = destination.emplace<WildcardImportSymbol>("std", SourceLocation::NoLocation);
    import->setPackage(destination.getStdPackage());
    std::vector<std::string> strings;
    std::vector<byte> bytes;
    {
        Compilation producer;
        auto source = producer.emplace<CompilationUnitSymbol>(producer,
                                                              producer.getDefaultLibrary());
        auto oldA = producer.emplace<VariableSymbol>("a", SourceLocation{},
                                                     VariableLifetime::Static);
        auto oldB = producer.emplace<VariableSymbol>("b", SourceLocation{},
                                                     VariableLifetime::Static);
        source->addMember(*oldA);
        source->addMember(*oldB);
        oldA->setIndex(SymbolIndex(0));
        oldB->setIndex(SymbolIndex(9));
        auto imports = source->getWildcardImportData();
        REQUIRE(imports);
        auto oldImport = imports->wildcardImports[0];
        imports->importedSymbols.emplace("alias", oldA);
        imports->hasForceElaborated = true;
        size_t callbacks = 0;
        auto symbol = [&](const Symbol& value) -> nonstd::expected<Reference, std::string> {
            callbacks++;
            uint64_t id = &value == source ? 1 : &value == oldA ? 2 : &value == oldB ? 3 : 4;
            if (id == 4)
                CHECK(&value == oldImport);
            return Reference{ReferenceTag::Local, RecordDomain::Object, id};
        };
        auto string = [&](std::string_view value) -> nonstd::expected<StringId, std::string> {
            strings.emplace_back(value);
            return StringId{strings.size()};
        };
        ScopeCaptureContext context{symbol, string, {}};
        CHECK_FALSE(captureScope(*source, context, 5));
        CHECK(callbacks == 0);
        CHECK_FALSE(captureScope(*source, context, 6, 1));
        CHECK(callbacks == 0);
        auto payload = captureScope(*source, context, 6);
        REQUIRE(payload);
        auto encoded = encodeScopePayload(*payload);
        REQUIRE(encoded);
        bytes = std::move(*encoded);
    }
    auto payload = decodeScopePayload(bytes);
    REQUIRE(payload);
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        switch (ref.value) {
            case 1:
                return target;
            case 2:
                return a;
            case 3:
                return b;
            case 4:
                return import;
            default:
                return nullptr;
        }
    };
    auto string = [&](StringId id) -> nonstd::expected<std::string_view, std::string> {
        return strings.at(size_t(id.value - 1));
    };
    ScopeRestoreContext context{symbol, string, {}};
    CHECK_FALSE(restoreScope(*target, *payload, context, 5));
    auto invalid = *payload;
    invalid.names[0].name = invalid.names[1].name;
    CHECK_FALSE(restoreScope(*target, invalid, context));
    invalid = *payload;
    invalid.imports[0].value = 2;
    CHECK_FALSE(restoreScope(*target, invalid, context));
    invalid = *payload;
    invalid.members[1].symbol = invalid.members[0].symbol;
    CHECK_FALSE(restoreScope(*target, invalid, context));
    CHECK(target->getFirstMember() == nullptr);
    CHECK(a->getParentScope() == nullptr);
    CHECK_FALSE(restoreScope(*target, *payload, context, 6, 1));
    REQUIRE(restoreScope(*target, *payload, context));
    strings.clear();
    CHECK(target->getFirstMember() == a);
    CHECK(target->getLastMember() == b);
    CHECK(a->getNextSibling() == b);
    CHECK(a->getParentScope() == target);
    CHECK(uint32_t(a->getIndex()) == 0);
    CHECK(uint32_t(b->getIndex()) == 9);
    CHECK(target->find("a") == a);
    CHECK(target->find("b") == b);
    auto imports = target->getWildcardImportData();
    REQUIRE(imports);
    CHECK(imports->hasForceElaborated);
    CHECK(imports->importedSymbols.at("alias") == a);
    CHECK(imports->wildcardImports[0] == import);
}

TEST_CASE("Symbol scope codec restores hidden alias attachments after member lists", "[slcu]") {
    std::vector<byte> bytes;
    {
        Compilation producer;
        auto scope = producer.emplace<PackageSymbol>(producer, "p", SourceLocation{},
                                                     producer.getWireNetType(),
                                                     VariableLifetime::Static);
        auto alias = producer.emplace<TypeAliasType>("T", SourceLocation{});
        alias->setParent(*scope, SymbolIndex(37));
        auto reference = [&](const Symbol& symbol) -> nonstd::expected<Reference, std::string> {
            if (&symbol == alias)
                return localReference(ObjectId{1});
            REQUIRE(&symbol == &scope->asSymbol());
            return localReference(ObjectId{2});
        };
        auto captured = captureSymbolScopePayload(*alias, reference);
        REQUIRE(captured);
        CHECK(captured->owner == ObjectId{1});
        CHECK(captured->parent == localReference(ObjectId{2}));
        auto encoded = encodeSymbolScopePayload(*captured);
        REQUIRE(encoded);
        bytes = std::move(*encoded);
        auto badOwner = [](const Symbol&) -> nonstd::expected<Reference, std::string> {
            return Reference{ReferenceTag::External, RecordDomain::Object, 1};
        };
        CHECK_FALSE(captureSymbolScopePayload(*alias, badOwner));
        auto badParent = [&](const Symbol& symbol) -> nonstd::expected<Reference, std::string> {
            return &symbol == alias ? localReference(ObjectId{1}) : Reference{};
        };
        CHECK_FALSE(captureSymbolScopePayload(*alias, badParent));
    }
    Compilation destination;
    auto parent = destination.emplace<PackageSymbol>(destination, "p", SourceLocation{},
                                                     destination.getWireNetType(),
                                                     VariableLifetime::Static);
    auto alias = destination.emplace<TypeAliasType>("T", SourceLocation{});
    auto member = destination.emplace<VariableSymbol>("v", SourceLocation{},
                                                      VariableLifetime::Static);
    ScopeSnapshot members;
    members.members = {{member, 1}};
    REQUIRE(ScopeSnapshotAccess::restore(*parent, members));
    auto owner = [&](ObjectId id) -> Symbol* { return id == ObjectId{1} ? alias : nullptr; };
    auto symbol = [&](const Reference& ref) -> const Symbol* {
        if (ref == localReference(ObjectId{2}))
            return &parent->asSymbol();
        if (ref == localReference(ObjectId{3}))
            return member;
        return nullptr;
    };
    auto payload = decodeSymbolScopePayload(bytes);
    REQUIRE(payload);
    auto snapshot = decodeSymbolScopeSnapshot(*payload, owner, symbol);
    REQUIRE(snapshot);
    CHECK(alias->getParentScope() == nullptr);
    REQUIRE(restoreSymbolScopes(destination, std::span(&*snapshot, 1)));
    CHECK(alias->getParentScope() == parent);
    CHECK(uint32_t(alias->getIndex()) == 37);
    CHECK(parent->getFirstMember() == member);
    CHECK(parent->getLastMember() == member);
    CHECK(member->getNextSibling() == nullptr);
    auto invalid = *payload;
    invalid.owner = ObjectId{99};
    CHECK_FALSE(decodeSymbolScopeSnapshot(invalid, owner, symbol));
    invalid = *payload;
    invalid.parent = localReference(ObjectId{3});
    CHECK_FALSE(decodeSymbolScopeSnapshot(invalid, owner, symbol));
    invalid.parent = localReference(ObjectId{99});
    CHECK_FALSE(decodeSymbolScopeSnapshot(invalid, owner, symbol));
}
