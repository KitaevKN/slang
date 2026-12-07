// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/PackageSnapshot.h"
#include "Test.h"

#include "slang/ast/symbols/MemberSymbols.h"
#include "slang/ast/types/NetType.h"

using namespace slang::serialization::detail;

TEST_CASE("Package snapshots preserve pending exports and cached imported identities", "[slcu]") {
    auto tree = SyntaxTree::fromText(R"(
package automatic p;
    timeunit 10ns;
    timeprecision 1ps;
    import std::*;
    export std::process;
    export std::*;
    export *::*;
endpackage
)");
    REQUIRE(tree->diagnostics().empty());
    PackageSnapshot pending, resolved;
    {
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto package = producer.getPackage("p");
        REQUIRE(package);
        auto snapshot = PackageSnapshotAccess::capture(producer, *package);
        REQUIRE(snapshot);
        pending = *snapshot;
        REQUIRE(pending.exports);
        CHECK_FALSE(pending.exports->resolved);
        REQUIRE(pending.exports->explicitSymbols);
        REQUIRE(pending.exports->wildcardPackages);
        CHECK(pending.exports->explicitSymbols->empty());
        CHECK(pending.exports->wildcardPackages->empty());
        CHECK(pending.exports->declarations.size() == 2);
        CHECK(pending.hasExportAll);
        CHECK(pending.usesTimeScale);
        CHECK(pending.defaultLifetime == VariableLifetime::Automatic);
        CHECK_FALSE(PackageSnapshotAccess::capture(producer, *package, 0));
        CHECK_FALSE(PackageSnapshotAccess::capture(producer, *package, 100, 0));
        package->resolveExports();
        snapshot = PackageSnapshotAccess::capture(producer, *package);
        REQUIRE(snapshot);
        resolved = *snapshot;
        REQUIRE(resolved.exports);
        CHECK(resolved.exports->resolved);
        REQUIRE(resolved.exports->explicitSymbols->size() == 1);
        REQUIRE(resolved.exports->wildcardPackages->size() == 1);
        CHECK(resolved.exports->explicitSymbols->front().first == "process");
        CHECK(resolved.exports->wildcardPackages->front().first == "std");
        Compilation foreign;
        CHECK_FALSE(PackageSnapshotAccess::capture(foreign, *package));
    }
    Compilation destination;
    auto& stdPackage = destination.getStdPackage();
    auto& names = stdPackage.getUnelaboratedNameMap();
    auto processIt = names.find("process");
    REQUIRE(processIt != names.end());
    auto process = processIt->second;
    pending.defaultNetType = &destination.getWireNetType();
    resolved.defaultNetType = &destination.getWireNetType();
    resolved.exports->explicitSymbols->front().second = process;
    resolved.exports->wildcardPackages->front().second = &stdPackage;
    auto cached = PackageSnapshotAccess::restore(destination, resolved);
    REQUIRE(cached);
    CHECK((*cached)->getFirstMember() == nullptr);
    CHECK((*cached)->getParentScope() == nullptr);
    CHECK((*cached)->getWildcardImportData() == nullptr);
    CHECK(destination.getPackage("p") == nullptr);
    CHECK((*cached)->timeScale == pending.timeScale);
    CHECK((*cached)->defaultLifetime == pending.defaultLifetime);
    CHECK((*cached)->hasExportAll);
    CHECK((*cached)->usesTimeScale);
    // There are no restored imports in this scope. The saved export cache alone
    // must supply this exact receiving symbol without another validation pass.
    CHECK((*cached)->findForImport("process") == process);
    auto again = PackageSnapshotAccess::capture(destination, **cached);
    REQUIRE(again);
    CHECK(again->exports->resolved);
    CHECK(again->exports->declarations == pending.exports->declarations);
    CHECK(again->exports->explicitSymbols == resolved.exports->explicitSymbols);
    CHECK(again->exports->wildcardPackages == resolved.exports->wildcardPackages);
    auto deferred = PackageSnapshotAccess::restore(destination, pending);
    REQUIRE(deferred);
    auto state = PackageSnapshotAccess::capture(destination, **deferred);
    REQUIRE(state);
    CHECK_FALSE(state->exports->resolved);
    CHECK(state->exports->explicitSymbols->empty());
    auto imported = destination.emplace<WildcardImportSymbol>("std", SourceLocation{});
    imported->setPackage(stdPackage);
    ScopeSnapshot scope;
    scope.members.push_back({imported, 1});
    scope.imports = ScopeSnapshot::Imports{};
    scope.imports->directives.push_back(imported);
    REQUIRE(ScopeSnapshotAccess::restore(**deferred, scope));
    CHECK((*deferred)->findForImport("process") == process);
    state = PackageSnapshotAccess::capture(destination, **deferred);
    REQUIRE(state);
    CHECK(state->exports->resolved);
    CHECK(state->exports->explicitSymbols == resolved.exports->explicitSymbols);
    CHECK(state->exports->wildcardPackages == resolved.exports->wildcardPackages);

    CHECK_FALSE(PackageSnapshotAccess::restore(destination, pending, 0));
    CHECK_FALSE(PackageSnapshotAccess::restore(destination, pending, 100, 0));
    auto invalid = pending;
    invalid.exports->explicitSymbols.reset();
    CHECK_FALSE(PackageSnapshotAccess::restore(destination, invalid));
    invalid = resolved;
    invalid.exports->resolved = false;
    CHECK_FALSE(PackageSnapshotAccess::restore(destination, invalid));
    invalid = resolved;
    invalid.exports->wildcardPackages->front().second = process;
    CHECK_FALSE(PackageSnapshotAccess::restore(destination, invalid));
    invalid = resolved;
    invalid.exports->explicitSymbols->push_back(invalid.exports->explicitSymbols->front());
    CHECK_FALSE(PackageSnapshotAccess::restore(destination, invalid));
    invalid = pending;
    invalid.exports->declarations.front() = nullptr;
    CHECK_FALSE(PackageSnapshotAccess::restore(destination, invalid));
    invalid = pending;
    invalid.defaultNetType = nullptr;
    CHECK_FALSE(PackageSnapshotAccess::restore(destination, invalid));
    auto wrongTree = SyntaxTree::fromText("module wrong; endmodule");
    invalid = pending;
    invalid.common.syntax = &wrongTree->root();
    CHECK_FALSE(PackageSnapshotAccess::restore(destination, invalid));
    Compilation foreign;
    invalid = resolved;
    invalid.exports->wildcardPackages->front().second = &foreign.getStdPackage();
    CHECK_FALSE(PackageSnapshotAccess::restore(destination, invalid));
    // All map keys and the package name belong to the receiving Compilation.
    resolved = {};
    CHECK((*cached)->name == "p");
    CHECK((*cached)->findForImport("process") == process);
}

TEST_CASE("Package snapshots distinguish absent and individually allocated export maps", "[slcu]") {
    for (auto text : {"package p; endpackage", "package p; export std::process; endpackage",
                      "package p; export std::*; endpackage"}) {
        auto tree = SyntaxTree::fromText(text);
        REQUIRE(tree->diagnostics().empty());
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto package = producer.getPackage("p");
        REQUIRE(package);
        auto snapshot = PackageSnapshotAccess::capture(producer, *package);
        REQUIRE(snapshot);
        Compilation destination;
        snapshot->defaultNetType = &destination.getWireNetType();
        auto restored = PackageSnapshotAccess::restore(destination, *snapshot);
        REQUIRE(restored);
        auto again = PackageSnapshotAccess::capture(destination, **restored);
        REQUIRE(again);
        CHECK(again->exports.has_value() == snapshot->exports.has_value());
        if (snapshot->exports) {
            CHECK(again->exports->explicitSymbols.has_value() ==
                  snapshot->exports->explicitSymbols.has_value());
            CHECK(again->exports->wildcardPackages.has_value() ==
                  snapshot->exports->wildcardPackages.has_value());
            CHECK_FALSE(again->exports->resolved);
        }
    }
}
