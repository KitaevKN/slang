// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/ScopeSnapshot.h"
#include "Test.h"

#include "slang/ast/symbols/CompilationUnitSymbols.h"
#include "slang/ast/symbols/MemberSymbols.h"
#include "slang/ast/symbols/VariableSymbols.h"
#include "slang/ast/types/AllTypes.h"

using namespace slang::serialization::detail;

TEST_CASE("Scope restore preserves member index gaps aliases and builtin imports", "[slcu]") {
    Compilation destination;
    auto target = destination.emplace<PackageSymbol>(destination, "target", SourceLocation{},
                                                     destination.getWireNetType(),
                                                     VariableLifetime::Static);
    auto a = destination.emplace<VariableSymbol>("a", SourceLocation{}, VariableLifetime::Static);
    auto b = destination.emplace<VariableSymbol>("b", SourceLocation{}, VariableLifetime::Static);
    auto c = destination.emplace<VariableSymbol>("c", SourceLocation{}, VariableLifetime::Static);
    auto import = destination.emplace<WildcardImportSymbol>("std", SourceLocation::NoLocation);
    import->setPackage(destination.getStdPackage());
    {
        Compilation producer;
        auto source = producer.emplace<CompilationUnitSymbol>(producer,
                                                              producer.getDefaultLibrary());
        auto oldA = producer.emplace<VariableSymbol>("a", SourceLocation{},
                                                     VariableLifetime::Static);
        auto oldB = producer.emplace<VariableSymbol>("b", SourceLocation{},
                                                     VariableLifetime::Static);
        auto oldC = producer.emplace<VariableSymbol>("c", SourceLocation{},
                                                     VariableLifetime::Static);
        source->addMember(*oldA);
        source->addMember(*oldB);
        source->addMember(*oldC);
        oldA->setIndex(SymbolIndex(0));
        oldB->setIndex(SymbolIndex(9));
        oldC->setIndex(SymbolIndex(9));
        auto snapshot = ScopeSnapshotAccess::capture(*source);
        REQUIRE(snapshot.members.size() == 3);
        REQUIRE(snapshot.imports);
        REQUIRE(snapshot.imports->directives.size() == 1);
        CHECK_FALSE(snapshot.needsElaboration);
        snapshot.members[0].symbol = a;
        snapshot.members[1].symbol = b;
        snapshot.members[2].symbol = c;
        for (auto& [name, symbol] : snapshot.names)
            symbol = name == "a" ? a : name == "b" ? b : c;
        snapshot.imports->directives[0] = import;
        // Resolved imported names and their key storage also belong to the snapshot.
        snapshot.imports->importedSymbols.emplace_back("alias", b);
        snapshot.imports->hasForceElaborated = true;
        auto result = ScopeSnapshotAccess::restore(*target, snapshot);
        REQUIRE(result);
    }
    CHECK(target->getFirstMember() == a);
    CHECK(target->getLastMember() == c);
    CHECK(a->getNextSibling() == b);
    CHECK(b->getNextSibling() == c);
    CHECK(c->getNextSibling() == nullptr);
    CHECK(a->getParentScope() == target);
    CHECK(uint32_t(a->getIndex()) == 0);
    CHECK(uint32_t(b->getIndex()) == 9);
    CHECK(uint32_t(c->getIndex()) == 9);
    CHECK(target->find("a") == a);
    CHECK(target->find("b") == b);
    CHECK(target->find("c") == c);
    auto imports = target->getWildcardImportData();
    REQUIRE(imports);
    CHECK(imports->hasForceElaborated);
    CHECK(imports->importedSymbols.at("alias") == b);
    CHECK(imports->wildcardImports[0]->getPackage() == &destination.getStdPackage());
    CHECK_FALSE(ScopeSnapshotAccess::restore(*target, {}));
}

TEST_CASE("Scope snapshot observes deferred state without elaborating members", "[slcu]") {
    auto tree = SyntaxTree::fromText("typedef int T; T a, b; typedef enum { X, Y } E;");
    Compilation compilation;
    compilation.addSyntaxTree(tree);
    auto unit = compilation.getCompilationUnits()[0];
    auto first = unit->getFirstMember();
    auto last = unit->getLastMember();
    auto snapshot = ScopeSnapshotAccess::capture(*unit);
    CHECK(snapshot.needsElaboration);
    CHECK(snapshot.needsPrepass);
    CHECK(unit->getFirstMember() == first);
    CHECK(unit->getLastMember() == last);
    auto again = ScopeSnapshotAccess::capture(*unit);
    REQUIRE(again.members.size() == snapshot.members.size());
    for (size_t i = 0; i < snapshot.members.size(); i++) {
        CHECK(snapshot.members[i].symbol == again.members[i].symbol);
        CHECK(snapshot.members[i].index == again.members[i].index);
    }
}

TEST_CASE("Scope restore validates all links before publishing state", "[slcu]") {
    Compilation compilation;
    auto target = compilation.emplace<PackageSymbol>(compilation, "target", SourceLocation{},
                                                     compilation.getWireNetType(),
                                                     VariableLifetime::Static);
    auto a = compilation.emplace<VariableSymbol>("a", SourceLocation{}, VariableLifetime::Static);
    auto b = compilation.emplace<VariableSymbol>("b", SourceLocation{}, VariableLifetime::Static);
    ScopeSnapshot snapshot;
    snapshot.members = {{a, 2}, {b, 1}};
    CHECK_FALSE(ScopeSnapshotAccess::restore(*target, snapshot));
    CHECK(target->getFirstMember() == nullptr);
    CHECK(a->getParentScope() == nullptr);
    snapshot.members = {{a, 1}, {a, 2}};
    CHECK_FALSE(ScopeSnapshotAccess::restore(*target, snapshot));
    snapshot.members = {{a, 1}, {b, 2}};
    snapshot.names = {{"a", a}, {"a", b}};
    CHECK_FALSE(ScopeSnapshotAccess::restore(*target, snapshot));
    CHECK(target->getFirstMember() == nullptr);
    CHECK(a->getParentScope() == nullptr);
    snapshot.names = {{"a", a}, {"b", b}};
    snapshot.needsElaboration = true;
    snapshot.needsPrepass = true;
    snapshot.isUncacheable = true;
    snapshot.hasModportExports = true;
    REQUIRE(ScopeSnapshotAccess::restore(*target, snapshot));
    auto restored = ScopeSnapshotAccess::capture(*target);
    CHECK(restored.needsElaboration);
    CHECK(restored.needsPrepass);
    CHECK(restored.isUncacheable);
    CHECK(restored.hasModportExports);
}

TEST_CASE("Symbol scope fixups preserve hidden aliases without inserting members", "[slcu]") {
    Compilation compilation;
    auto scope = compilation.emplace<PackageSymbol>(compilation, "p", SourceLocation{},
                                                    compilation.getWireNetType(),
                                                    VariableLifetime::Static);
    auto member = compilation.emplace<VariableSymbol>("v", SourceLocation{},
                                                      VariableLifetime::Static);
    auto alias = compilation.emplace<TypeAliasType>("T", SourceLocation{});
    ScopeSnapshot members;
    members.members = {{member, 7}};
    members.names.emplace_back("v", member);
    REQUIRE(ScopeSnapshotAccess::restore(*scope, members));
    SymbolScopeRestore fixups[] = {{member, {scope, 7}}, {alias, {scope, UINT32_MAX}}};
    REQUIRE(restoreSymbolScopes(compilation, fixups, 3, 1));
    auto saved = captureSymbolScope(*alias);
    CHECK(saved.parent == scope);
    CHECK(saved.index == UINT32_MAX);
    CHECK(scope->getFirstMember() == member);
    CHECK(scope->getLastMember() == member);
    CHECK(member->getNextSibling() == nullptr);
    CHECK(alias->getNextSibling() == nullptr);
    auto after = ScopeSnapshotAccess::capture(*scope);
    REQUIRE(after.members.size() == 1);
    REQUIRE(after.names.size() == 1);
    CHECK(after.names[0].first == "v");
    CHECK(after.names[0].second == member);
    REQUIRE(restoreSymbolScopes(compilation, fixups, 3, 1));
}

TEST_CASE("Symbol scope batches validate conflicts and ownership before mutation", "[slcu]") {
    Compilation compilation;
    auto scope = compilation.emplace<PackageSymbol>(compilation, "p", SourceLocation{},
                                                    compilation.getWireNetType(),
                                                    VariableLifetime::Static);
    auto member = compilation.emplace<VariableSymbol>("v", SourceLocation{},
                                                      VariableLifetime::Static);
    auto hidden = compilation.emplace<TypeAliasType>("T", SourceLocation{});
    ScopeSnapshot members;
    members.members = {{member, 3}};
    REQUIRE(ScopeSnapshotAccess::restore(*scope, members));
    SymbolScopeRestore fixups[] = {{hidden, {scope, 8}}, {member, {scope, 4}}};
    CHECK_FALSE(restoreSymbolScopes(compilation, fixups));
    CHECK(hidden->getParentScope() == nullptr);
    CHECK(uint32_t(hidden->getIndex()) == 0);
    fixups[1].state.index = 3;
    CHECK_FALSE(restoreSymbolScopes(compilation, fixups, 2));
    CHECK_FALSE(restoreSymbolScopes(compilation, fixups, 3, 0));
    CHECK(hidden->getParentScope() == nullptr);
    fixups[1].symbol = hidden;
    CHECK_FALSE(restoreSymbolScopes(compilation, fixups));
    fixups[1].symbol = nullptr;
    CHECK_FALSE(restoreSymbolScopes(compilation, fixups));
    Compilation other;
    auto foreign = other.emplace<PackageSymbol>(other, "foreign", SourceLocation{},
                                                other.getWireNetType(), VariableLifetime::Static);
    fixups[1] = {member, {foreign, 3}};
    CHECK_FALSE(restoreSymbolScopes(compilation, fixups));
    CHECK(hidden->getParentScope() == nullptr);
    SymbolScopeRestore foreignOwner{foreign, {nullptr, 0}};
    CHECK_FALSE(restoreSymbolScopes(compilation, std::span(&foreignOwner, 1)));
    SymbolScopeRestore unparented{hidden, {nullptr, 123}};
    REQUIRE(restoreSymbolScopes(compilation, std::span(&unparented, 1), 1, 0));
    CHECK(hidden->getParentScope() == nullptr);
    CHECK(uint32_t(hidden->getIndex()) == 123);
}

TEST_CASE("Symbol scope fixups reject proposed cycles and account for cached ancestor depth",
          "[slcu]") {
    Compilation compilation;
    auto makeScope = [&] {
        return compilation.emplace<PackageSymbol>(compilation, "p", SourceLocation{},
                                                  compilation.getWireNetType(),
                                                  VariableLifetime::Static);
    };
    auto first = makeScope();
    auto second = makeScope();
    auto third = makeScope();
    SymbolScopeRestore cycle[] = {{first, {second, 1}}, {second, {first, 2}}};
    CHECK_FALSE(restoreSymbolScopes(compilation, cycle));
    CHECK(first->getParentScope() == nullptr);
    CHECK(second->getParentScope() == nullptr);
    cycle[0].state.parent = first;
    CHECK_FALSE(restoreSymbolScopes(compilation, cycle));
    SymbolScopeRestore chain[] = {{first, {nullptr, 0}},
                                  {second, {first, 2}},
                                  {third, {second, 3}}};
    CHECK_FALSE(restoreSymbolScopes(compilation, chain, 6, 2));
    CHECK(first->getParentScope() == nullptr);
    CHECK(second->getParentScope() == nullptr);
    CHECK(third->getParentScope() == nullptr);
    REQUIRE(restoreSymbolScopes(compilation, chain, 6, 3));
    CHECK(third->getParentScope() == second);
    CHECK(second->getParentScope() == first);
    // Existing ancestry also participates in validation, even when intermediate
    // scopes have no fixup in the current batch.
    auto hidden = compilation.emplace<TypeAliasType>("T", SourceLocation{});
    SymbolScopeRestore attachment{hidden, {third, 0}};
    CHECK_FALSE(restoreSymbolScopes(compilation, std::span(&attachment, 1), 4, 2));
    REQUIRE(restoreSymbolScopes(compilation, std::span(&attachment, 1), 4, 3));
    CHECK(hidden->getParentScope() == third);
}
