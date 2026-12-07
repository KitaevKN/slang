// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationUnitSnapshot.h"
#include "../../../source/serialization/DeclaredTypeSnapshot.h"
#include "../../../source/serialization/NetTypeSnapshot.h"
#include "../../../source/serialization/ScopeSnapshot.h"
#include "Test.h"

#include "slang/ast/symbols/SubroutineSymbols.h"

using namespace slang::serialization::detail;

TEST_CASE("User net type snapshots defer alias and resolver lookup until normal use", "[slcu]") {
    auto tree = SyntaxTree::fromText("nettype int data; nettype data alias_t;");
    REQUIRE(tree->diagnostics().empty());
    NetTypeSnapshot dataState, aliasState;
    DeclaredTypeSnapshot dataType, aliasType;
    {
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto first = producer.getCompilationUnits()[0]->getFirstMember();
        REQUIRE(first);
        REQUIRE(first->kind == SymbolKind::NetType);
        auto next = first->getNextSibling();
        REQUIRE(next);
        REQUIRE(next->kind == SymbolKind::NetType);
        auto& data = first->as<NetType>();
        auto& alias = next->as<NetType>();
        auto capturedData = NetTypeSnapshotAccess::capture(producer, data);
        auto capturedAlias = NetTypeSnapshotAccess::capture(producer, alias);
        REQUIRE(capturedData);
        REQUIRE(capturedAlias);
        dataState = *capturedData;
        aliasState = *capturedAlias;
        dataType = *DeclaredTypeSnapshotAccess::capture(data.declaredType);
        aliasType = *DeclaredTypeSnapshotAccess::capture(alias.declaredType);
        CHECK_FALSE(dataState.resolver);
        CHECK_FALSE(dataState.aliasTarget);
        CHECK_FALSE(aliasState.resolver);
        CHECK_FALSE(aliasState.aliasTarget);
        CHECK(dataType.type == nullptr);
        CHECK(aliasType.type == nullptr);
        CHECK(&alias.getCanonicalNetType() == &data);
        CHECK(alias.getResolutionFunction() == nullptr);
        CHECK(&alias.getDataType() == &producer.getIntType());
    }
    Compilation destination;
    auto data = NetTypeSnapshotAccess::restore(destination, dataState);
    auto alias = NetTypeSnapshotAccess::restore(destination, aliasState);
    REQUIRE(data);
    REQUIRE(alias);
    dataType.parent = *data;
    aliasType.parent = *alias;
    REQUIRE(DeclaredTypeSnapshotAccess::restore((*data)->declaredType, dataType));
    REQUIRE(DeclaredTypeSnapshotAccess::restore((*alias)->declaredType, aliasType));
    CHECK_FALSE(NetTypeSnapshotAccess::capture(destination, **alias)->aliasTarget);
    CHECK_FALSE(NetTypeSnapshotAccess::capture(destination, **alias)->resolver);
    auto unit = CompilationUnitSnapshotAccess::restore(destination, destination.getDefaultLibrary(),
                                                       {});
    REQUIRE(unit);
    ScopeSnapshot scope;
    scope.members = {{*data, 1}, {*alias, 2}};
    scope.names = {{"alias_t", *alias}, {"data", *data}};
    REQUIRE(ScopeSnapshotAccess::restore(**unit, scope));
    CHECK(&(*alias)->getCanonicalNetType() == *data);
    CHECK((*alias)->getResolutionFunction() == nullptr);
    CHECK(&(*alias)->getDataType() == &destination.getIntType());
    auto cached = NetTypeSnapshotAccess::capture(destination, **alias);
    REQUIRE(cached);
    REQUIRE(cached->aliasTarget);
    CHECK(*cached->aliasTarget == *data);
    REQUIRE(cached->resolver);
    CHECK(*cached->resolver == nullptr);
}

TEST_CASE("User net type restore preserves independent cache states without semantic lookup",
          "[slcu]") {
    Compilation destination;
    auto resolver = destination.getStdPackage()
                        .getUnelaboratedNameMap()
                        .at("randomize")
                        ->as_if<SubroutineSymbol>();
    REQUIRE(resolver);
    NetTypeSnapshot terminal;
    terminal.common.kind = SymbolKind::NetType;
    terminal.common.name = "terminal";
    terminal.resolver = nullptr;
    terminal.aliasTarget = nullptr;
    auto target = NetTypeSnapshotAccess::restore(destination, terminal);
    REQUIRE(target);
    for (unsigned resolverState = 0; resolverState < 3; resolverState++) {
        for (unsigned aliasState = 0; aliasState < 3; aliasState++) {
            NetTypeSnapshot state;
            state.common.kind = SymbolKind::NetType;
            state.common.name = "T";
            if (resolverState)
                state.resolver = resolverState == 1 ? nullptr : resolver;
            if (aliasState)
                state.aliasTarget = aliasState == 1 ? nullptr : *target;
            auto restored = NetTypeSnapshotAccess::restore(destination, state);
            REQUIRE(restored);
            auto captured = NetTypeSnapshotAccess::capture(destination, **restored);
            REQUIRE(captured);
            CHECK(captured->resolver == state.resolver);
            CHECK(captured->aliasTarget == state.aliasTarget);
            CHECK((*restored)->netKind == NetType::UserDefined);
            CHECK((*restored)->getParentScope() == nullptr);
            CHECK(DeclaredTypeSnapshotAccess::capture((*restored)->declaredType)->type == nullptr);
            if (resolverState)
                CHECK((*restored)->getResolutionFunction() == *state.resolver);
            if (aliasState)
                CHECK((*restored)->getAliasTarget() == *state.aliasTarget);
            if (aliasState == 2)
                CHECK(&(*restored)->getCanonicalNetType() == *target);
        }
    }
}

TEST_CASE("User net type restore rejects builtin self foreign and initialized targets", "[slcu]") {
    Compilation destination, foreign;
    CHECK_FALSE(NetTypeSnapshotAccess::capture(destination, destination.getWireNetType()));
    NetTypeSnapshot state;
    state.common.kind = SymbolKind::NetType;
    state.common.name = "T";
    auto target = destination.emplace<NetType>("", SourceLocation{});
    state.aliasTarget = target;
    CHECK_FALSE(NetTypeSnapshotAccess::restore(destination, *target, state));
    state.aliasTarget.reset();
    auto builtin = destination.emplace<NetType>(NetType::Wire, "wire", destination.getLogicType());
    CHECK_FALSE(NetTypeSnapshotAccess::restore(destination, *builtin, state));
    auto foreignUnit = CompilationUnitSnapshotAccess::restore(foreign, foreign.getDefaultLibrary(),
                                                              {});
    REQUIRE(foreignUnit);
    auto foreignType = foreign.emplace<NetType>("foreign", SourceLocation{});
    foreignType->setParent(**foreignUnit);
    state.aliasTarget = foreignType;
    CHECK_FALSE(NetTypeSnapshotAccess::restore(destination, *target, state));
    state.aliasTarget.reset();
    state.resolver =
        foreign.getStdPackage().getUnelaboratedNameMap().at("randomize")->as_if<SubroutineSymbol>();
    CHECK_FALSE(NetTypeSnapshotAccess::restore(destination, *target, state));
    state.resolver.reset();
    auto tree = SyntaxTree::fromText("int x;");
    state.common.syntax = &tree->root();
    CHECK_FALSE(NetTypeSnapshotAccess::restore(destination, *target, state));
    state.common.syntax = nullptr;
    state.common.kind = SymbolKind::TypeAlias;
    CHECK_FALSE(NetTypeSnapshotAccess::restore(destination, state));
    state.common.kind = SymbolKind::NetType;
    state.resolver = nullptr;
    state.aliasTarget = nullptr;
    REQUIRE(NetTypeSnapshotAccess::restore(destination, *target, state));
    CHECK_FALSE(NetTypeSnapshotAccess::restore(destination, *target, state));
    CHECK(target->getResolutionFunction() == nullptr);
    CHECK(target->getAliasTarget() == nullptr);
}
