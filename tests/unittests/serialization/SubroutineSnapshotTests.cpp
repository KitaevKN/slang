// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationUnitSnapshot.h"
#include "../../../source/serialization/DeclaredTypeSnapshot.h"
#include "../../../source/serialization/ScopeSnapshot.h"
#include "../../../source/serialization/SubroutineSnapshot.h"
#include "Test.h"

#include "slang/ast/Statement.h"
#include "slang/ast/symbols/BlockSymbols.h"
#include "slang/ast/symbols/VariableSymbols.h"
#include "slang/ast/types/Type.h"

using namespace slang::serialization::detail;

TEST_CASE("Subroutine snapshots restore deferred bodies after producer destruction", "[slcu]") {
    auto tree = SyntaxTree::fromText("function void f; endfunction");
    REQUIRE(tree->diagnostics().empty());
    SubroutineSnapshot state;
    ScopeSnapshot scope;
    DeclaredTypeSnapshot returnType;
    StatementKind bodyKind;
    {
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto first = producer.getCompilationUnits()[0]->getFirstMember();
        REQUIRE(first);
        REQUIRE(first->kind == SymbolKind::Subroutine);
        auto& function = first->as<SubroutineSymbol>();
        auto captured = SubroutineSnapshotAccess::capture(producer, function);
        REQUIRE(captured);
        state = *captured;
        CHECK(state.body == nullptr);
        CHECK_FALSE(state.hasOutputArguments.has_value());
        CHECK(state.arguments.empty());
        CHECK(state.blocks.empty());
        scope = ScopeSnapshotAccess::capture(function);
        REQUIRE(scope.members.empty());
        auto type = DeclaredTypeSnapshotAccess::capture(function.declaredReturnType);
        REQUIRE(type);
        returnType = *type;
        CHECK(returnType.type == &producer.getVoidType());
        bodyKind = function.getBody().kind;
        CHECK_FALSE(function.getBody().bad());
        CHECK_FALSE(function.hasOutputArgs());
        auto cached = SubroutineSnapshotAccess::capture(producer, function);
        REQUIRE(cached);
        CHECK(cached->body == &function.getBody());
        CHECK(cached->hasOutputArguments == false);
    }
    Compilation destination;
    auto function = SubroutineSnapshotAccess::restore(destination, state);
    REQUIRE(function);
    returnType.parent = *function;
    returnType.type = &destination.getVoidType();
    REQUIRE(DeclaredTypeSnapshotAccess::restore((*function)->declaredReturnType, returnType));
    REQUIRE(ScopeSnapshotAccess::restore(**function, scope));
    auto unit = CompilationUnitSnapshotAccess::restore(destination, destination.getDefaultLibrary(),
                                                       {});
    REQUIRE(unit);
    ScopeSnapshot unitScope;
    unitScope.members = {{*function, 1}};
    unitScope.names = {{"f", *function}};
    REQUIRE(ScopeSnapshotAccess::restore(**unit, unitScope));
    auto raw = SubroutineSnapshotAccess::capture(destination, **function);
    REQUIRE(raw);
    CHECK(raw->body == nullptr);
    CHECK_FALSE(raw->hasOutputArguments.has_value());
    CHECK((*function)->getBody().kind == bodyKind);
    CHECK_FALSE((*function)->getBody().bad());
    CHECK_FALSE((*function)->hasOutputArgs());
    CHECK(&(*function)->getReturnType() == &destination.getVoidType());
}

TEST_CASE("Subroutine snapshots retain ordered references and independent caches", "[slcu]") {
    Compilation compilation;
    auto arg = compilation.emplace<FormalArgumentSymbol>("arg", SourceLocation{},
                                                         ArgumentDirection::Out,
                                                         VariableLifetime::Automatic);
    auto block = compilation.emplace<StatementBlockSymbol>(compilation, "block", SourceLocation{},
                                                           StatementBlockKind::Sequential,
                                                           VariableLifetime::Automatic);
    auto variable = compilation.emplace<VariableSymbol>("v", SourceLocation{},
                                                        VariableLifetime::Automatic);
    auto parent = compilation.emplace<SubroutineSymbol>(compilation, "base", SourceLocation{},
                                                        VariableLifetime::Automatic,
                                                        SubroutineKind::Function);
    auto prototype = compilation.emplace<MethodPrototypeSymbol>(
        compilation, "proto", SourceLocation{}, SubroutineKind::Function, Visibility::Public,
        MethodFlags::None);
    for (unsigned cache = 0; cache < 3; cache++) {
        for (bool body : {false, true}) {
            SubroutineSnapshot state;
            state.common.kind = SymbolKind::Subroutine;
            state.common.name = "f";
            state.defaultLifetime = VariableLifetime::Automatic;
            state.subroutineKind = SubroutineKind::Task;
            state.visibility = Visibility::Protected;
            state.flags = MethodFlags::Virtual | MethodFlags::Final | MethodFlags::PrePostRandomize;
            state.outOfBlockIndex = UINT32_MAX;
            state.arguments = {arg, arg};
            state.blocks = {block, block};
            state.returnVariable = variable;
            state.thisVariable = variable;
            state.overrides = parent;
            state.prototype = prototype;
            if (cache)
                state.hasOutputArguments = cache == 2;
            if (body)
                state.body = &InvalidStatement::Instance;
            auto restored = SubroutineSnapshotAccess::restore(compilation, state, 4);
            REQUIRE(restored);
            state.arguments.assign(2, nullptr);
            state.blocks.assign(2, nullptr);
            auto captured = SubroutineSnapshotAccess::capture(compilation, **restored, 4);
            REQUIRE(captured);
            CHECK(captured->arguments == std::vector<const FormalArgumentSymbol*>{arg, arg});
            CHECK(captured->blocks == std::vector<const StatementBlockSymbol*>{block, block});
            CHECK(captured->returnVariable == variable);
            CHECK(captured->thisVariable == variable);
            CHECK(captured->overrides == parent);
            CHECK(captured->prototype == prototype);
            CHECK(captured->outOfBlockIndex == UINT32_MAX);
            CHECK(captured->flags == state.flags);
            CHECK(captured->subroutineKind == state.subroutineKind);
            CHECK(captured->defaultLifetime == state.defaultLifetime);
            CHECK(captured->visibility == state.visibility);
            CHECK(captured->hasOutputArguments == state.hasOutputArguments);
            CHECK(captured->body == state.body);
            if (cache)
                CHECK((*restored)->hasOutputArgs() == (cache == 2));
            if (body)
                CHECK(&(*restored)->getBody() == &InvalidStatement::Instance);
            CHECK_FALSE(SubroutineSnapshotAccess::capture(compilation, **restored, 3));
            CHECK_FALSE(SubroutineSnapshotAccess::capture(compilation, **restored, 4, 0));
            CHECK_FALSE(SubroutineSnapshotAccess::restore(compilation, *captured, 3));
            CHECK_FALSE(SubroutineSnapshotAccess::restore(compilation, *captured, 4, 0));
            CHECK_FALSE(SubroutineSnapshotAccess::restore(compilation, **restored, *captured));
        }
    }
}

TEST_CASE("Subroutine fixup rejects foreign references and malformed state before publication",
          "[slcu]") {
    Compilation compilation, foreign;
    auto allocate = [](Compilation& comp) {
        return comp.emplace<SubroutineSymbol>(comp, "", SourceLocation{}, VariableLifetime::Static,
                                              SubroutineKind::Function);
    };
    auto target = allocate(compilation);
    auto foreignMethod = allocate(foreign);
    SubroutineSnapshot state;
    state.common.kind = SymbolKind::Subroutine;
    state.common.name = "f";
    state.overrides = foreignMethod;
    CHECK_FALSE(SubroutineSnapshotAccess::restore(compilation, *target, state));
    CHECK(target->name.empty());
    state.overrides = target;
    CHECK_FALSE(SubroutineSnapshotAccess::restore(compilation, *target, state));
    state.overrides = nullptr;
    CHECK_FALSE(SubroutineSnapshotAccess::capture(compilation, *foreignMethod));
    CHECK_FALSE(SubroutineSnapshotAccess::restore(compilation, *foreignMethod, state));
    state.arguments = {nullptr};
    CHECK_FALSE(SubroutineSnapshotAccess::restore(compilation, *target, state));
    state.arguments.clear();
    state.blocks = {nullptr};
    CHECK_FALSE(SubroutineSnapshotAccess::restore(compilation, *target, state));
    state.blocks.clear();
    state.flags = MethodFlags(1 << 20);
    CHECK_FALSE(SubroutineSnapshotAccess::restore(compilation, *target, state));
    state.flags = {};
    state.visibility = Visibility(255);
    CHECK_FALSE(SubroutineSnapshotAccess::restore(compilation, *target, state));
    state.visibility = Visibility::Public;
    state.subroutineKind = SubroutineKind(255);
    CHECK_FALSE(SubroutineSnapshotAccess::restore(compilation, *target, state));
    state.subroutineKind = SubroutineKind::Function;
    state.defaultLifetime = VariableLifetime(255);
    CHECK_FALSE(SubroutineSnapshotAccess::restore(compilation, *target, state));
    state.defaultLifetime = VariableLifetime::Static;
    state.common.kind = SymbolKind::Variable;
    CHECK_FALSE(SubroutineSnapshotAccess::restore(compilation, *target, state));
    state.common.kind = SymbolKind::Subroutine;
    REQUIRE(SubroutineSnapshotAccess::restore(compilation, *target, state));
    CHECK(target->name == "f");
    CHECK(target->getFirstMember() == nullptr);
    auto declared = DeclaredTypeSnapshotAccess::capture(target->declaredReturnType);
    REQUIRE(declared);
    CHECK(declared->parent == target);
    CHECK(declared->type == nullptr);
}

TEST_CASE("Subroutine capture retains early arguments and blocks without elaborating the scope",
          "[slcu]") {
    auto tree = SyntaxTree::fromText(
        "function int f(input int value); begin : inner return value; end endfunction");
    REQUIRE(tree->diagnostics().empty());
    Compilation compilation;
    compilation.addSyntaxTree(tree);
    auto first = compilation.getCompilationUnits()[0]->getFirstMember();
    REQUIRE(first);
    REQUIRE(first->kind == SymbolKind::Subroutine);
    auto& function = first->as<SubroutineSymbol>();
    auto before = ScopeSnapshotAccess::capture(function);
    auto state = SubroutineSnapshotAccess::capture(compilation, function);
    REQUIRE(state);
    REQUIRE(state->arguments.size() == 1);
    CHECK(state->arguments[0]->name == "value");
    REQUIRE(state->returnVariable);
    CHECK(state->returnVariable->name == "f");
    CHECK(state->returnVariable == function.returnValVar);
    REQUIRE(state->blocks.size() == 1);
    CHECK(state->blocks[0]->name == "inner");
    CHECK(state->body == nullptr);
    CHECK_FALSE(state->hasOutputArguments.has_value());
    auto after = ScopeSnapshotAccess::capture(function);
    CHECK(before.needsElaboration == after.needsElaboration);
    CHECK(before.needsPrepass == after.needsPrepass);
    CHECK(before.members.size() == after.members.size());
    CHECK(before.names == after.names);
    auto returnType = DeclaredTypeSnapshotAccess::capture(function.declaredReturnType);
    REQUIRE(returnType);
    CHECK(returnType->type == nullptr);
}
