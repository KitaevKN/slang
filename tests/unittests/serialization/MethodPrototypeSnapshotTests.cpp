// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationUnitSnapshot.h"
#include "../../../source/serialization/DeclaredTypeSnapshot.h"
#include "../../../source/serialization/MethodFlagsCodec.h"
#include "../../../source/serialization/MethodPrototypeSnapshot.h"
#include "../../../source/serialization/ScopeSnapshot.h"
#include "../../../source/serialization/SubroutineSnapshot.h"
#include "Test.h"

#include "slang/ast/symbols/ClassSymbols.h"
#include "slang/ast/symbols/VariableSymbols.h"
#include "slang/ast/types/Type.h"

using namespace slang::serialization::detail;

TEST_CASE("Method prototype snapshots retain cache states and external implementation order",
          "[slcu]") {
    Compilation destination;
    auto first = destination.emplace<SubroutineSymbol>(destination, "first", SourceLocation{},
                                                       VariableLifetime::Automatic,
                                                       SubroutineKind::Function);
    auto second = destination.emplace<SubroutineSymbol>(destination, "second", SourceLocation{},
                                                        VariableLifetime::Automatic,
                                                        SubroutineKind::Function);
    auto argument = destination.emplace<FormalArgumentSymbol>("arg", SourceLocation{},
                                                              ArgumentDirection::In,
                                                              VariableLifetime::Automatic);
    auto base = destination.emplace<MethodPrototypeSymbol>(destination, "base", SourceLocation{},
                                                           SubroutineKind::Function,
                                                           Visibility::Public, MethodFlags::None);
    for (unsigned cache = 0; cache < 4; cache++) {
        MethodPrototypeSnapshot state;
        {
            Compilation producer;
            auto method = producer.emplace<SubroutineSymbol>(producer, "first", SourceLocation{},
                                                             VariableLifetime::Automatic,
                                                             SubroutineKind::Function);
            auto other = producer.emplace<SubroutineSymbol>(producer, "second", SourceLocation{},
                                                            VariableLifetime::Automatic,
                                                            SubroutineKind::Function);
            auto arg = producer.emplace<FormalArgumentSymbol>("arg", SourceLocation{},
                                                              ArgumentDirection::In,
                                                              VariableLifetime::Automatic);
            auto parent = producer.emplace<MethodPrototypeSymbol>(
                producer, "base", SourceLocation{}, SubroutineKind::Function, Visibility::Public,
                MethodFlags::None);
            state.common.kind = SymbolKind::MethodPrototype;
            state.common.name = "f";
            state.flags = MethodFlags::Virtual | MethodFlags::Pure;
            state.visibility = Visibility::Protected;
            state.arguments = {arg, arg};
            state.overrides = parent;
            state.externImplementations = {method, other, method};
            if (cache)
                state.subroutine = cache == 1 ? nullptr : method;
            state.needsMatchCheck = cache == 3;
            auto prototype = MethodPrototypeSnapshotAccess::restore(producer, state, 5);
            REQUIRE(prototype);
            state.arguments.assign(2, nullptr);
            state.externImplementations.assign(3, nullptr);
            auto captured = MethodPrototypeSnapshotAccess::capture(producer, **prototype, 5);
            REQUIRE(captured);
            CHECK(captured->arguments == std::vector<const FormalArgumentSymbol*>{arg, arg});
            CHECK(captured->externImplementations ==
                  std::vector<const SubroutineSymbol*>{method, other, method});
            state = *captured;
            CHECK_FALSE(MethodPrototypeSnapshotAccess::capture(producer, **prototype, 4));
            CHECK_FALSE(MethodPrototypeSnapshotAccess::capture(producer, **prototype, 5, 0));
        }
        state.arguments = {argument, argument};
        state.overrides = base;
        state.externImplementations = {first, second, first};
        if (cache >= 2)
            state.subroutine = first;
        auto restored = MethodPrototypeSnapshotAccess::restore(destination, state, 5);
        REQUIRE(restored);
        auto captured = MethodPrototypeSnapshotAccess::capture(destination, **restored, 5);
        REQUIRE(captured);
        CHECK(captured->arguments == state.arguments);
        CHECK(captured->subroutine == state.subroutine);
        CHECK(captured->overrides == base);
        CHECK(captured->needsMatchCheck == state.needsMatchCheck);
        CHECK(captured->flags == state.flags);
        CHECK(captured->visibility == state.visibility);
        auto node = (*restored)->getFirstExternImpl();
        for (auto expected : state.externImplementations) {
            REQUIRE(node);
            CHECK(node->impl.get() == expected);
            node = node->getNextImpl();
        }
        CHECK(node == nullptr);
        CHECK_FALSE(MethodPrototypeSnapshotAccess::restore(destination, state, 4));
        CHECK_FALSE(MethodPrototypeSnapshotAccess::restore(destination, state, 5, 0));
        CHECK_FALSE(MethodPrototypeSnapshotAccess::restore(destination, **restored, state));
        auto unit = CompilationUnitSnapshotAccess::restore(destination,
                                                           destination.getDefaultLibrary(), {});
        REQUIRE(unit);
        auto container = destination.emplace<SubroutineSymbol>(destination, "container",
                                                               SourceLocation{},
                                                               VariableLifetime::Automatic,
                                                               SubroutineKind::Function);
        ScopeSnapshot members;
        members.members = {{*restored, 1}};
        members.names = {{"f", *restored}};
        REQUIRE(ScopeSnapshotAccess::restore(*container, members));
        members.members = {{container, 1}};
        members.names = {{"container", container}};
        REQUIRE(ScopeSnapshotAccess::restore(**unit, members));
        if (cache && cache < 3)
            CHECK((*restored)->getSubroutine() == (cache == 1 ? nullptr : first));
    }
}

TEST_CASE("Pure method prototype restoration defers stub creation until ordinary lookup",
          "[slcu]") {
    auto tree = SyntaxTree::fromText("virtual class C; pure virtual task f(); endclass");
    REQUIRE(tree->diagnostics().empty());
    MethodPrototypeSnapshot state;
    DeclaredTypeSnapshot returnState;
    ScopeSnapshot scope;
    {
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto cls = producer.getCompilationUnits()[0]->getFirstMember();
        REQUIRE(cls);
        REQUIRE(cls->kind == SymbolKind::ClassType);
        auto method = cls->as<ClassType>().getUnelaboratedNameMap().at("f");
        REQUIRE(method->kind == SymbolKind::MethodPrototype);
        auto& prototype = method->as<MethodPrototypeSymbol>();
        auto captured = MethodPrototypeSnapshotAccess::capture(producer, prototype);
        REQUIRE(captured);
        state = *captured;
        CHECK_FALSE(state.subroutine.has_value());
        CHECK_FALSE(state.needsMatchCheck);
        CHECK(state.arguments.empty());
        scope = ScopeSnapshotAccess::capture(prototype);
        auto declared = DeclaredTypeSnapshotAccess::capture(prototype.declaredReturnType);
        REQUIRE(declared);
        returnState = *declared;
        CHECK(returnState.type == &producer.getVoidType());
        auto stub = prototype.getSubroutine();
        REQUIRE(stub);
        CHECK(stub->subroutineKind == SubroutineKind::Task);
        CHECK(stub->getPrototype() == &prototype);
    }
    Compilation destination;
    auto prototype = MethodPrototypeSnapshotAccess::restore(destination, state);
    REQUIRE(prototype);
    returnState.parent = *prototype;
    returnState.type = &destination.getVoidType();
    REQUIRE(DeclaredTypeSnapshotAccess::restore((*prototype)->declaredReturnType, returnState));
    REQUIRE(ScopeSnapshotAccess::restore(**prototype, scope));
    auto cls = destination.emplace<ClassType>(destination, "C", SourceLocation{});
    cls->isAbstract = true;
    ScopeSnapshot members;
    members.members = {{*prototype, 1}};
    members.names = {{"f", *prototype}};
    REQUIRE(ScopeSnapshotAccess::restore(*cls, members));
    auto unit = CompilationUnitSnapshotAccess::restore(destination, destination.getDefaultLibrary(),
                                                       {});
    REQUIRE(unit);
    members.members = {{cls, 1}};
    members.names = {{"C", cls}};
    REQUIRE(ScopeSnapshotAccess::restore(**unit, members));
    CHECK_FALSE(
        MethodPrototypeSnapshotAccess::capture(destination, **prototype)->subroutine.has_value());
    auto stub = (*prototype)->getSubroutine();
    REQUIRE(stub);
    CHECK(stub->subroutineKind == SubroutineKind::Task);
    CHECK(stub->getPrototype() == *prototype);
    CHECK(stub->getParentScope() == cls);
    CHECK(&stub->getReturnType() == &destination.getVoidType());
    CHECK((*prototype)->getSubroutine() == stub);
}

TEST_CASE("Prototype match checking is deferred and invalid fixups are rejected", "[slcu]") {
    Compilation compilation, foreign;
    auto method = compilation.emplace<SubroutineSymbol>(compilation, "f", SourceLocation{},
                                                        VariableLifetime::Automatic,
                                                        SubroutineKind::Function);
    method->declaredReturnType.setType(compilation.getIntType());
    MethodPrototypeSnapshot state;
    state.common.kind = SymbolKind::MethodPrototype;
    state.common.name = "f";
    state.flags = MethodFlags::ModportImport;
    state.needsMatchCheck = true;
    CHECK_FALSE(MethodPrototypeSnapshotAccess::restore(compilation, state));
    state.subroutine = nullptr;
    CHECK_FALSE(MethodPrototypeSnapshotAccess::restore(compilation, state));
    state.subroutine = method;
    auto prototype = MethodPrototypeSnapshotAccess::restore(compilation, state);
    REQUIRE(prototype);
    (*prototype)->declaredReturnType.setType(compilation.getIntType());
    CHECK(MethodPrototypeSnapshotAccess::capture(compilation, **prototype)->needsMatchCheck);
    auto container = compilation.emplace<SubroutineSymbol>(compilation, "container",
                                                           SourceLocation{},
                                                           VariableLifetime::Automatic,
                                                           SubroutineKind::Function);
    ScopeSnapshot members;
    members.members = {{method, 1}, {*prototype, 2}};
    members.names = {{"f", *prototype}};
    REQUIRE(ScopeSnapshotAccess::restore(*container, members));
    auto unit = CompilationUnitSnapshotAccess::restore(compilation, compilation.getDefaultLibrary(),
                                                       {});
    REQUIRE(unit);
    members.members = {{container, 1}};
    members.names = {{"container", container}};
    REQUIRE(ScopeSnapshotAccess::restore(**unit, members));
    CHECK((*prototype)->getSubroutine() == method);
    CHECK_FALSE(MethodPrototypeSnapshotAccess::capture(compilation, **prototype)->needsMatchCheck);
    CHECK(SubroutineSnapshotAccess::capture(compilation, *method)->body == nullptr);

    auto target = compilation.emplace<MethodPrototypeSymbol>(compilation, "", SourceLocation{},
                                                             SubroutineKind::Function,
                                                             Visibility::Public, MethodFlags::None);
    auto foreignMethod = foreign.emplace<SubroutineSymbol>(foreign, "x", SourceLocation{},
                                                           VariableLifetime::Automatic,
                                                           SubroutineKind::Function);
    state.subroutine = foreignMethod;
    CHECK_FALSE(MethodPrototypeSnapshotAccess::restore(compilation, *target, state));
    CHECK(target->name.empty());
    state.subroutine = method;
    state.overrides = target;
    CHECK_FALSE(MethodPrototypeSnapshotAccess::restore(compilation, *target, state));
    state.overrides = compilation.emplace<VariableSymbol>("x", SourceLocation{},
                                                          VariableLifetime::Static);
    CHECK_FALSE(MethodPrototypeSnapshotAccess::restore(compilation, *target, state));
    state.overrides = nullptr;
    state.externImplementations = {foreignMethod};
    CHECK_FALSE(MethodPrototypeSnapshotAccess::restore(compilation, *target, state));
    state.externImplementations = {nullptr};
    CHECK_FALSE(MethodPrototypeSnapshotAccess::restore(compilation, *target, state));
    state.externImplementations.clear();
    state.arguments = {nullptr};
    CHECK_FALSE(MethodPrototypeSnapshotAccess::restore(compilation, *target, state));
    state.arguments.clear();
    state.flags = MethodFlags(1 << 20);
    CHECK_FALSE(MethodPrototypeSnapshotAccess::restore(compilation, *target, state));
    state.flags = {};
    state.visibility = Visibility(255);
    CHECK_FALSE(MethodPrototypeSnapshotAccess::restore(compilation, *target, state));
    state.visibility = Visibility::Public;
    state.subroutineKind = SubroutineKind(255);
    CHECK_FALSE(MethodPrototypeSnapshotAccess::restore(compilation, *target, state));
    state.subroutineKind = SubroutineKind::Function;
    auto wrongSyntax = SyntaxTree::fromText("int value;");
    state.common.syntax = &wrongSyntax->root();
    CHECK_FALSE(MethodPrototypeSnapshotAccess::restore(compilation, *target, state));
    state.common.syntax = nullptr;
    REQUIRE(MethodPrototypeSnapshotAccess::restore(compilation, *target, state));
    CHECK(target->name == "f");
    auto declared = DeclaredTypeSnapshotAccess::capture(target->declaredReturnType);
    REQUIRE(declared);
    CHECK(declared->parent == target);
    CHECK(declared->type == nullptr);
    CHECK(encodeMethodFlags(MethodFlags::Pure | MethodFlags::Final) == ((1u << 1) | (1u << 15)));
    CHECK(decodeMethodFlags((1u << 7) | (1u << 16)) ==
          (MethodFlags::DPIImport | MethodFlags::PrePostRandomize));
    CHECK_FALSE(encodeMethodFlags(MethodFlags(1 << 20)));
    CHECK_FALSE(decodeMethodFlags(1u << 17));
}
