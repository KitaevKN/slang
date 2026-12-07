// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/BuiltinSymbols.h"
#include "../../../source/serialization/CompilationUnitSnapshot.h"
#include "../../../source/serialization/ImportCodec.h"
#include "../../../source/serialization/ScopeSnapshot.h"
#include "SlcuWireEnums.h"
#include "Test.h"

#include "slang/ast/symbols/ClassSymbols.h"

using namespace slang::serialization::detail;

TEST_CASE("Import records preserve deferred successful and failed lookup states", "[slcu]") {
    SourceManager manager;
    auto buffer = manager.assignText("import std::*;");
    SourceLocation importLocation(buffer.id, 0);
    std::vector<std::string> strings;
    std::vector<std::vector<byte>> records;
    {
        Compilation producer;
        auto builtins = BuiltinSymbols::create(producer);
        REQUIRE(builtins);
        auto unit = CompilationUnitSnapshotAccess::restore(producer, producer.getDefaultLibrary(),
                                                           {});
        REQUIRE(unit);
        auto explicitImport = [&](std::string_view package, std::string_view name) {
            return producer.emplace<ExplicitImportSymbol>(package, name, importLocation);
        };
        auto wildcard = [&](std::string_view package) {
            return producer.emplace<WildcardImportSymbol>(package, importLocation);
        };
        Symbol* symbols[] = {explicitImport("std", "process"),
                             explicitImport("std", "process"),
                             explicitImport("missing", "x"),
                             explicitImport("std", "missing"),
                             wildcard("std"),
                             wildcard("std"),
                             wildcard("missing")};
        ScopeSnapshot scope;
        for (size_t i = 0; i < std::size(symbols); i++)
            scope.members.push_back({symbols[i], uint32_t(i + 1)});
        REQUIRE(ScopeSnapshotAccess::restore(**unit, scope));
        REQUIRE(symbols[1]->as<ExplicitImportSymbol>().importedSymbol());
        CHECK(symbols[2]->as<ExplicitImportSymbol>().importedSymbol() == nullptr);
        CHECK(symbols[3]->as<ExplicitImportSymbol>().importedSymbol() == nullptr);
        symbols[5]->as<WildcardImportSymbol>().setPackage(producer.getStdPackage());
        CHECK(symbols[6]->as<WildcardImportSymbol>().getPackage() == nullptr);
        auto string = [&](std::string_view text) -> nonstd::expected<StringId, std::string> {
            auto it = std::ranges::find(strings, text);
            if (it != strings.end())
                return StringId{uint64_t(it - strings.begin()) + 1};
            strings.emplace_back(text);
            return StringId{strings.size()};
        };
        auto location = [](SourceLocation) -> nonstd::expected<LocationId, std::string> {
            return LocationId{1};
        };
        auto syntax = [](const SyntaxNode&) -> nonstd::expected<SyntaxId, std::string> {
            FAIL("fixture has no syntax edges");
            return SyntaxId{};
        };
        auto symbol = [&](const Symbol& value) -> nonstd::expected<Reference, std::string> {
            auto ref = builtins->find(value);
            REQUIRE(ref);
            return *ref;
        };
        for (size_t i = 0; i < std::size(symbols); i++) {
            auto payload = captureImport(producer, *symbols[i], {string, location, syntax, symbol},
                                         builtins->getCodes());
            REQUIRE(payload);
            CHECK(payload->initialized == (i != 0 && i != 4));
            auto snapshot = ImportSnapshotAccess::capture(producer, *symbols[i]);
            REQUIRE(snapshot);
            CHECK(snapshot->initialized == payload->initialized);
            CHECK_FALSE(captureImport(producer, *symbols[i], {string, location, syntax, symbol},
                                      builtins->getCodes(), 100, 0));
            auto bytes = encodeImportPayload(*payload, builtins->getCodes());
            REQUIRE(bytes);
            for (size_t size = 0; size < bytes->size(); size++)
                CHECK_FALSE(validateImportPayload(std::span(*bytes).first(size)));
            auto invalid = *bytes;
            invalid.push_back(byte{0});
            CHECK_FALSE(validateImportPayload(invalid));
            invalid = *bytes;
            invalid[invalid.size() - 40] = byte{2};
            CHECK_FALSE(validateImportPayload(invalid));
            invalid = *bytes;
            invalid[invalid.size() - 39] = byte{1};
            CHECK_FALSE(validateImportPayload(invalid));
            records.push_back(std::move(*bytes));
        }
    }
    Compilation destination;
    auto builtins = BuiltinSymbols::create(destination);
    REQUIRE(builtins);
    auto string = [&](StringId id) -> nonstd::expected<std::string_view, std::string> {
        if (!id.value || id.value > strings.size())
            return nonstd::make_unexpected("missing import string"s);
        return strings[size_t(id.value - 1)];
    };
    auto location = [&](LocationId) -> nonstd::expected<SourceLocation, std::string> {
        return importLocation;
    };
    auto syntax = [](SyntaxId) -> const SyntaxNode* { return nullptr; };
    auto symbol = [&](const Reference& ref) -> const Symbol* { return builtins->resolve(ref); };
    std::vector<Symbol*> restored;
    for (size_t i = 0; i < records.size(); i++) {
        auto payload = decodeImportPayload(records[i], builtins->getCodes());
        REQUIRE(payload);
        auto result = restoreImport(destination, *payload, {string, location, syntax, symbol},
                                    builtins->getCodes());
        REQUIRE(result);
        restored.push_back(*result);
        CHECK((*result)->getParentScope() == nullptr);
        auto snapshot = ImportSnapshotAccess::capture(destination, **result);
        REQUIRE(snapshot);
        CHECK(snapshot->initialized == (i != 0 && i != 4));
        // A replayed lookup would require a parent and assert here. Cached failures
        // must be returned directly, just like cached successful targets.
        if (snapshot->initialized) {
            if (i < 4) {
                auto& imported = (*result)->as<ExplicitImportSymbol>();
                CHECK(imported.package() == snapshot->package);
                CHECK(imported.importedSymbol() == snapshot->imported);
            }
            else {
                CHECK((*result)->as<WildcardImportSymbol>().getPackage() == snapshot->package);
            }
        }
        CHECK_FALSE(restoreImport(destination, *payload, {string, location, syntax, symbol},
                                  builtins->getCodes(), 100, 0));
    }
    auto unit = CompilationUnitSnapshotAccess::restore(destination, destination.getDefaultLibrary(),
                                                       {});
    REQUIRE(unit);
    ScopeSnapshot scope;
    scope.members = {{restored[0], 1}, {restored[4], 2}};
    REQUIRE(ScopeSnapshotAccess::restore(**unit, scope));
    REQUIRE(restored[0]->as<ExplicitImportSymbol>().importedSymbol());
    CHECK(restored[0]->as<ExplicitImportSymbol>().package() == &destination.getStdPackage());
    CHECK(restored[4]->as<WildcardImportSymbol>().getPackage() == &destination.getStdPackage());

    auto payload = decodeImportPayload(records[1], builtins->getCodes());
    REQUIRE(payload);
    CHECK_FALSE(decodeImportPayload(records[1]));
    payload->package = payload->imported; // A class cannot stand in for its package.
    CHECK_FALSE(restoreImport(destination, *payload, {string, location, syntax, symbol},
                              builtins->getCodes()));
    auto saved = ImportSnapshotAccess::capture(destination, *restored[1]);
    REQUIRE(saved);
    saved->initialized = false;
    CHECK_FALSE(ImportSnapshotAccess::restore(destination, *saved));
}

TEST_CASE("Import payloads reject impossible cache and kind combinations", "[slcu]") {
    ImportPayload value;
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::ExplicitImport);
    value.common.name = StringId{1};
    value.packageName = StringId{2};
    value.importName = StringId{3};
    REQUIRE(encodeImportPayload(value));
    value.package = localReference(ObjectId{1});
    CHECK_FALSE(encodeImportPayload(value));
    value.initialized = true;
    REQUIRE(encodeImportPayload(value));
    value.imported = localReference(ObjectId{2});
    REQUIRE(encodeImportPayload(value));
    value.package = {};
    CHECK_FALSE(encodeImportPayload(value));
    value.imported = {};
    REQUIRE(encodeImportPayload(value));
    value.importName = {};
    CHECK_FALSE(encodeImportPayload(value));
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::WildcardImport);
    REQUIRE(encodeImportPayload(value));
    value.importName = StringId{3};
    CHECK_FALSE(encodeImportPayload(value));
    value.importName = {};
    value.packageName = {};
    CHECK_FALSE(encodeImportPayload(value));
    value.packageName = StringId{2};
    value.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Variable);
    CHECK_FALSE(encodeImportPayload(value));
}

TEST_CASE("Preallocated imports reject foreign unparented scopes without mutation", "[slcu]") {
    Compilation destination, foreign;
    auto imported = foreign.emplace<ClassType>(foreign, "foreign", SourceLocation{});
    REQUIRE(imported->getParentScope() == nullptr);
    ImportSnapshot state;
    state.common.kind = SymbolKind::ExplicitImport;
    state.common.name = "C";
    state.packageName = "p";
    state.importName = "C";
    state.initialized = true;
    state.package = &destination.getStdPackage();
    state.imported = imported;
    auto target = destination.emplace<ExplicitImportSymbol>("", "", SourceLocation{});
    CHECK_FALSE(ImportSnapshotAccess::restore(destination, *target, state));
    CHECK(target->name.empty());
    CHECK(target->packageName.empty());
    auto pending = ImportSnapshotAccess::capture(destination, *target);
    REQUIRE(pending);
    CHECK_FALSE(pending->initialized);
    CHECK(pending->package == nullptr);
    CHECK(pending->imported == nullptr);
}
