// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/ClassTypeSnapshot.h"
#include "../../../source/serialization/ScopeSnapshot.h"
#include "Test.h"

#include "slang/ast/Expression.h"
#include "slang/ast/symbols/SubroutineSymbols.h"
#include "slang/ast/types/AllTypes.h"

using namespace slang::serialization::detail;

TEST_CASE("Class snapshots restore preallocated identity and owned cache storage", "[slcu]") {
    struct Referents {
        ClassType* base;
        ClassType* iface;
        GenericClassDefSymbol* generic;
        VariableSymbol* thisVar;
        SubroutineSymbol* constructor;
        ForwardingTypedefSymbol* forward;
    };
    auto allocate = [](Compilation& compilation) {
        auto iface = compilation.emplace<ClassType>(compilation, "I", SourceLocation{});
        iface->isInterface = true;
        return Referents{compilation.emplace<ClassType>(compilation, "Base", SourceLocation{}),
                         iface,
                         compilation.allocGenericClass("G", SourceLocation{}),
                         compilation.emplace<VariableSymbol>("this", SourceLocation{},
                                                             VariableLifetime::Automatic),
                         compilation.emplace<SubroutineSymbol>(compilation, "new", SourceLocation{},
                                                               VariableLifetime::Automatic,
                                                               SubroutineKind::Function),
                         compilation.emplace<ForwardingTypedefSymbol>(
                             "C", SourceLocation{}, ForwardTypeRestriction::Class)};
    };
    for (unsigned cache = 0; cache < 3; cache++) {
        ClassTypeSnapshot state;
        {
            Compilation producer;
            auto refs = allocate(producer);
            auto type = producer.emplace<ClassType>(producer, "", SourceLocation{});
            auto initial = ClassTypeSnapshotAccess::capture(producer, *type);
            REQUIRE(initial);
            CHECK(initial->headerIndex == 0);
            state.type.common.kind = SymbolKind::ClassType;
            state.type.common.name = "C";
            state.type.canonical = type;
            state.genericClass = refs.generic;
            state.genericParameters = {refs.thisVar, refs.thisVar};
            state.thisVar = refs.thisVar;
            state.isAbstract = state.isFinal = state.isUninstantiated = true;
            state.baseClass = refs.base;
            state.baseConstructor = refs.constructor;
            state.firstForward = refs.forward;
            state.implementsIfaces = {refs.iface, refs.iface};
            state.declaredIfaces = {refs.iface};
            state.specializationDepth = UINT32_MAX;
            state.headerIndex = UINT32_MAX;
            if (cache) {
                state.baseConstructorCall = cache == 1 ? nullptr : &InvalidExpression::Instance;
                state.cachedBitstreamWidth = cache == 1 ? 0 : UINT64_MAX;
                state.cachedHasCycles = cache == 2;
            }
            REQUIRE(ClassTypeSnapshotAccess::restore(producer, *type, state, 5));
            auto captured = ClassTypeSnapshotAccess::capture(producer, *type, 5);
            REQUIRE(captured);
            CHECK_FALSE(ClassTypeSnapshotAccess::capture(producer, *type, 4));
            CHECK_FALSE(ClassTypeSnapshotAccess::capture(producer, *type, 5, 0));
            CHECK(captured->type.canonical == type);
            CHECK(captured->genericParameters == state.genericParameters);
            CHECK(captured->baseClass == refs.base);
            CHECK(captured->thisVar == refs.thisVar);
            state = std::move(*captured);
        }
        Compilation destination;
        auto refs = allocate(destination);
        auto type = destination.emplace<ClassType>(destination, "", SourceLocation{});
        state.type.canonical = type;
        state.genericClass = refs.generic;
        state.genericParameters = {refs.thisVar, refs.thisVar};
        state.thisVar = refs.thisVar;
        state.baseClass = refs.base;
        state.baseConstructor = refs.constructor;
        state.firstForward = refs.forward;
        state.implementsIfaces = {refs.iface, refs.iface};
        state.declaredIfaces = {refs.iface};
        REQUIRE(ClassTypeSnapshotAccess::restore(destination, *type, state, 5));
        state.genericParameters.clear();
        state.implementsIfaces.clear();
        state.declaredIfaces.clear();
        auto captured = ClassTypeSnapshotAccess::capture(destination, *type);
        REQUIRE(captured);
        CHECK(captured->type.common.name == "C");
        CHECK(captured->type.canonical == type);
        CHECK(captured->genericClass == refs.generic);
        CHECK(captured->genericParameters ==
              std::vector<const Symbol*>{refs.thisVar, refs.thisVar});
        CHECK(captured->implementsIfaces == std::vector<const Type*>{refs.iface, refs.iface});
        CHECK(captured->declaredIfaces == std::vector<const Type*>{refs.iface});
        CHECK(captured->baseConstructor == refs.constructor);
        CHECK(captured->firstForward == refs.forward);
        CHECK(captured->baseConstructorCall.has_value() == (cache != 0));
        CHECK(captured->cachedBitstreamWidth.has_value() == (cache != 0));
        CHECK(captured->cachedHasCycles.has_value() == (cache != 0));
        CHECK(captured->headerIndex == UINT32_MAX);
        CHECK(captured->specializationDepth == UINT32_MAX);
        CHECK(type->isAbstract);
        CHECK(type->isFinal);
        CHECK(type->isUninstantiated);
        if (cache) {
            CHECK(type->getBaseConstructorCall() ==
                  (cache == 1 ? nullptr : &InvalidExpression::Instance));
            CHECK(type->getBitstreamWidth() == (cache == 1 ? 0 : UINT64_MAX));
            CHECK(type->hasCycles() == (cache == 2));
        }
        CHECK_FALSE(ClassTypeSnapshotAccess::restore(destination, *type, state));
    }
}

TEST_CASE("Class snapshots preserve pending native inheritance without forcing lookups", "[slcu]") {
    auto tree = SyntaxTree::fromText("class Base; endclass class Derived extends Base; endclass");
    REQUIRE(tree->diagnostics().empty());
    ClassTypeSnapshot state;
    {
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto& names = producer.getCompilationUnits()[0]->getUnelaboratedNameMap();
        auto& type = names.at("Derived")->as<ClassType>();
        REQUIRE(ScopeSnapshotAccess::capture(type).needsElaboration);
        auto captured = ClassTypeSnapshotAccess::capture(producer, type);
        REQUIRE(captured);
        state = std::move(*captured);
        CHECK(state.baseClass == nullptr);
        CHECK_FALSE(state.baseConstructorCall.has_value());
        CHECK_FALSE(state.cachedBitstreamWidth.has_value());
        CHECK_FALSE(state.cachedHasCycles.has_value());
        CHECK(state.headerIndex == 1);
        REQUIRE(state.thisVar);
        CHECK(state.thisVar->getParentScope() == &type);
        CHECK(ScopeSnapshotAccess::capture(type).needsElaboration);
    }
    Compilation destination;
    auto type = destination.emplace<ClassType>(destination, "", SourceLocation{});
    auto thisVar = destination.emplace<VariableSymbol>("this", SourceLocation{},
                                                       VariableLifetime::Automatic);
    state.type.canonical = type;
    state.thisVar = thisVar;
    REQUIRE(ClassTypeSnapshotAccess::restore(destination, *type, state));
    ScopeSnapshot scope;
    scope.needsElaboration = true;
    REQUIRE(ScopeSnapshotAccess::restore(*type, scope));
    SymbolScopeRestore hidden{thisVar, {type, 0}};
    REQUIRE(restoreSymbolScopes(destination, std::span(&hidden, 1)));
    auto captured = ClassTypeSnapshotAccess::capture(destination, *type);
    REQUIRE(captured);
    CHECK(captured->baseClass == nullptr);
    CHECK(captured->type.common.syntax == state.type.common.syntax);
    CHECK(captured->thisVar == thisVar);
    CHECK(thisVar->getParentScope() == type);
    CHECK(type->getFirstMember() == nullptr);
    CHECK(ScopeSnapshotAccess::capture(*type).needsElaboration);
}

TEST_CASE("Class snapshot validation rejects foreign edges and invalid targets before mutation",
          "[slcu]") {
    Compilation compilation, foreign;
    auto type = compilation.emplace<ClassType>(compilation, "", SourceLocation{});
    auto foreignType = foreign.emplace<ClassType>(foreign, "F", SourceLocation{});
    ClassTypeSnapshot state;
    state.type.common.kind = SymbolKind::ClassType;
    state.type.common.name = "C";
    state.type.canonical = type;
    auto valid = state;
    state.baseClass = foreignType;
    CHECK_FALSE(ClassTypeSnapshotAccess::restore(compilation, *type, state));
    state.baseClass = type;
    CHECK_FALSE(ClassTypeSnapshotAccess::restore(compilation, *type, state));
    state.baseClass = &compilation.getIntType();
    CHECK_FALSE(ClassTypeSnapshotAccess::restore(compilation, *type, state));
    state = valid;
    state.implementsIfaces = {nullptr};
    CHECK_FALSE(ClassTypeSnapshotAccess::restore(compilation, *type, state));
    state.implementsIfaces = {foreignType};
    CHECK_FALSE(ClassTypeSnapshotAccess::restore(compilation, *type, state));
    state.implementsIfaces = {type};
    CHECK_FALSE(ClassTypeSnapshotAccess::restore(compilation, *type, state));
    state = valid;
    state.genericParameters = {nullptr};
    CHECK_FALSE(ClassTypeSnapshotAccess::restore(compilation, *type, state));
    state = valid;
    state.baseConstructor = type;
    CHECK_FALSE(ClassTypeSnapshotAccess::restore(compilation, *type, state));
    state = valid;
    state.type.canonical = foreignType;
    CHECK_FALSE(ClassTypeSnapshotAccess::restore(compilation, *type, state));
    state = valid;
    CHECK_FALSE(ClassTypeSnapshotAccess::restore(compilation, *type, state, 0, 0));
    auto wrongSyntax = SyntaxTree::fromText("int value;");
    state.type.common.syntax = &wrongSyntax->root();
    CHECK_FALSE(ClassTypeSnapshotAccess::restore(compilation, *type, state));
    state = valid;
    state.type.common.kind = SymbolKind::TypeAlias;
    CHECK_FALSE(ClassTypeSnapshotAccess::restore(compilation, *type, state));
    CHECK_FALSE(ClassTypeSnapshotAccess::capture(foreign, *type));
    CHECK(type->name.empty());
    auto snapshot = ClassTypeSnapshotAccess::capture(compilation, *type);
    REQUIRE(snapshot);
    CHECK(snapshot->baseClass == nullptr);
    CHECK(snapshot->genericParameters.empty());
    state = valid;
    state.baseClass = &compilation.getErrorType();
    state.isInterface = true;
    REQUIRE(ClassTypeSnapshotAccess::restore(compilation, *type, state));
    CHECK(type->isInterface);
    CHECK(ClassTypeSnapshotAccess::capture(compilation, *type)->baseClass ==
          &compilation.getErrorType());
}
