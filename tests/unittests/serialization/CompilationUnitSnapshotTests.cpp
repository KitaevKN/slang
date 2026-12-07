// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationUnitSnapshot.h"
#include "Test.h"

using namespace slang::serialization::detail;

TEST_CASE("Compilation unit restore preserves declaration state without implicit members",
          "[slcu]") {
    auto tree = SyntaxTree::fromText("timeunit 10ns; timeprecision 1ps; int value;");
    Compilation producer;
    producer.addSyntaxTree(tree);
    auto snapshot = CompilationUnitSnapshotAccess::capture(*producer.getCompilationUnits()[0]);
    REQUIRE(snapshot.timeScale);
    CHECK(snapshot.usesTimeScale);
    CHECK(snapshot.anyMembers);
    REQUIRE(snapshot.unitsRange);
    REQUIRE(snapshot.precisionRange);

    Compilation destination;
    auto restored = CompilationUnitSnapshotAccess::restore(destination,
                                                           destination.getDefaultLibrary(),
                                                           snapshot);
    REQUIRE(restored);
    CHECK((*restored)->getFirstMember() == nullptr);
    CHECK((*restored)->getWildcardImportData() == nullptr);
    auto again = CompilationUnitSnapshotAccess::capture(**restored);
    CHECK(again.timeScale == snapshot.timeScale);
    CHECK(again.unitsRange == snapshot.unitsRange);
    CHECK(again.precisionRange == snapshot.precisionRange);
    CHECK(again.anyMembers == snapshot.anyMembers);
    CHECK(again.usesTimeScale == snapshot.usesTimeScale);
    CHECK(again.syntax == snapshot.syntax);
    CHECK(destination.getCompilationUnits().empty());
}

TEST_CASE("Definition restore preserves parameter alternatives and owns names", "[slcu]") {
    auto tree = SyntaxTree::fromText(R"(
interface original #(parameter int N = 2, parameter type T = int);
    timeunit 1ns;
    timeprecision 1ps;
    logic value;
    modport mp(input value);
endinterface
)");
    Compilation destination;
    auto parent = destination.emplace<CompilationUnitSymbol>(destination,
                                                             destination.getDefaultLibrary());
    std::unique_ptr<DefinitionSymbol> restored;
    {
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto definitions = producer.getDefinitions();
        REQUIRE(definitions.size() == 1);
        auto snapshot = DefinitionSnapshotAccess::capture(definitions[0]->as<DefinitionSymbol>());
        REQUIRE(snapshot);
        REQUIRE(snapshot->parameters.size() == 2);
        CHECK(
            std::holds_alternative<ParameterSnapshot::SyntaxValue>(snapshot->parameters[0].value));
        CHECK(std::holds_alternative<ParameterSnapshot::SyntaxType>(snapshot->parameters[1].value));
        snapshot->parent = parent;
        snapshot->defaultNetType = &destination.getWireNetType();
        snapshot->sourceLibrary = &destination.getDefaultLibrary();
        // Distinct saved names prove that restore does not rediscover declarations from syntax.
        snapshot->name = "saved_definition";
        snapshot->parameters[0].name = "saved_parameter";
        snapshot->modports = {"saved_modport"};
        ParameterSnapshot value;
        value.name = "given_value";
        value.isPort = true;
        value.value = ParameterSnapshot::GivenValue{&destination.getIntType(), nullptr};
        snapshot->parameters.push_back(value);
        ParameterSnapshot type;
        type.name = "given_type";
        type.isPort = true;
        type.value = ParameterSnapshot::GivenType{nullptr};
        snapshot->parameters.push_back(type);
        auto result = DefinitionSnapshotAccess::restore(destination, *snapshot);
        REQUIRE(result);
        restored = std::move(*result);
    }
    CHECK(restored->name == "saved_definition");
    CHECK(restored->definitionKind == DefinitionKind::Interface);
    CHECK(restored->getParentScope() == parent);
    CHECK(restored->getSyntax() != nullptr);
    CHECK(restored->modports.contains("saved_modport"));
    CHECK_FALSE(restored->modports.contains("mp"));
    REQUIRE(restored->parameters.size() == 4);
    CHECK(restored->parameters[0].name == "saved_parameter");
    CHECK(restored->parameters[0].hasSyntax);
    CHECK_FALSE(restored->parameters[0].isTypeParam);
    CHECK(restored->parameters[1].hasSyntax);
    CHECK(restored->parameters[1].isTypeParam);
    CHECK_FALSE(restored->parameters[2].hasSyntax);
    CHECK(restored->parameters[2].givenType == &destination.getIntType());
    CHECK(restored->parameters[2].givenInitializer == nullptr);
    CHECK_FALSE(restored->parameters[3].hasSyntax);
    CHECK(restored->parameters[3].isTypeParam);
    CHECK(restored->parameters[3].givenType == nullptr);
    CHECK(restored->getInstanceCount() == 0);
    CHECK(destination.getDefinitions().empty());
    REQUIRE(DefinitionSnapshotAccess::capture(*restored));
}

TEST_CASE("Definition restore rejects invalid context and declaration state", "[slcu]") {
    Compilation compilation;
    auto parent = compilation.emplace<CompilationUnitSymbol>(compilation,
                                                             compilation.getDefaultLibrary());
    DefinitionSnapshot snapshot;
    snapshot.parent = parent;
    snapshot.defaultNetType = &compilation.getWireNetType();
    snapshot.sourceLibrary = &compilation.getDefaultLibrary();
    Compilation other;
    CHECK_FALSE(DefinitionSnapshotAccess::restore(other, snapshot));
    snapshot.modports = {"z", "a"};
    CHECK_FALSE(DefinitionSnapshotAccess::restore(compilation, snapshot));
    snapshot.modports = {"a", "a"};
    CHECK_FALSE(DefinitionSnapshotAccess::restore(compilation, snapshot));
    snapshot.modports.clear();
    ParameterSnapshot parameter;
    parameter.value = ParameterSnapshot::GivenType{nullptr};
    snapshot.parameters.push_back(parameter);
    CHECK_FALSE(DefinitionSnapshotAccess::restore(compilation, snapshot));
    snapshot.parameters[0].isPort = true;
    REQUIRE(DefinitionSnapshotAccess::restore(compilation, snapshot));
    snapshot.parameters[0].isLocal = true;
    CHECK_FALSE(DefinitionSnapshotAccess::restore(compilation, snapshot));
    CHECK(compilation.getDefinitions().empty());
    CHECK(parent->getFirstMember() == nullptr);
}
