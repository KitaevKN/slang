// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/BuiltinDeclaredTypes.h"
#include "../../../source/serialization/DeclaredTypeSnapshot.h"
#include "../../../source/serialization/SemanticGraphCapture.h"
#include "../../../source/serialization/SemanticGraphRestore.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/symbols/InstanceSymbols.h"
#include "slang/ast/symbols/ParameterSymbols.h"
#include "slang/diagnostics/DiagnosticEngine.h"

using namespace slang::serialization::detail;

TEST_CASE("Registered graph restores AST and elaborates after image release", "[slcu]") {
    bool reverse = GENERATE(false, true);
    SourceManager manager;
    Compilation destination;
    std::string expectedDiagnostics;
    {
        auto bytes = [&]() {
            SourceManager source;
            Compilation producer;
            producer.addSyntaxTree(SyntaxTree::fromText(R"(
package p; parameter int N = 3; endpackage
module m #(parameter int W = p::N) (input logic [W-1:0] a);
    wire [W-1:0] b = a;
endmodule
)",
                                                        source, "unit.sv"));
            producer.addSyntaxTree(
                SyntaxTree::fromText("int data [2] = '{1, 2};", source, "data.sv"));
            auto symbols = BuiltinSymbols::create(producer);
            REQUIRE(symbols);
            auto types = BuiltinDeclaredTypes::create(*symbols);
            REQUIRE(types);
            std::vector<BuiltinReference> codes(symbols->getCodes().begin(),
                                                symbols->getCodes().end());
            codes.insert(codes.end(), types->getCodes().begin(), types->getCodes().end());
            ObjectTable objects(10000, codes);
            REQUIRE(symbols->bind(objects));
            REQUIRE(types->bind(objects));
            auto captured = captureRegisteredGraph(producer, source, objects, codes);
            if (!captured)
                FAIL(captured.error());
            if (reverse)
                std::ranges::reverse(captured->records);
            std::vector<RecordInput> records;
            for (auto& record : captured->records)
                records.push_back({record.kind, record.id, record.payload});
            auto image = writeRecordTables(records, {});
            REQUIRE(image);
            expectedDiagnostics = DiagnosticEngine::reportAll(source, producer.getAllDiagnostics());
            return std::move(*image);
        }();
        auto symbols = BuiltinSymbols::create(destination);
        REQUIRE(symbols);
        auto types = BuiltinDeclaredTypes::create(*symbols);
        REQUIRE(types);
        std::vector<BuiltinReference> codes(symbols->getCodes().begin(), symbols->getCodes().end());
        codes.insert(codes.end(), types->getCodes().begin(), types->getCodes().end());
        auto symbol = [&](const Reference& ref) { return symbols->resolve(ref); };
        auto type = [&](const Reference& ref) { return types->resolve(ref); };
        auto view = RecordTableView::read(bytes);
        REQUIRE(view);
        for (auto omitted : {RecordKind::CompilationRegistration, RecordKind::DefinitionRegistry,
                             RecordKind::CompilationSyntaxState, RecordKind::CompilationTypeState,
                             RecordKind::CompilationDiagnosticState, RecordKind::SyntaxTree}) {
            std::vector<RecordInput> records;
            for (size_t i = 0; i < view->getRecords().size(); i++) {
                auto& record = view->getRecords()[i];
                auto kind = RecordKind(record.kind);
                if (kind != omitted)
                    records.push_back({kind, record.id, view->getPayload(i)});
            }
            auto incomplete = writeRecordTables(records, {});
            REQUIRE(incomplete);
            auto incompleteView = RecordTableView::read(*incomplete);
            REQUIRE(incompleteView);
            CHECK_FALSE(restoreRegisteredGraph(destination, manager, *incompleteView,
                                               {symbol, type, codes}));
            CHECK(destination.getCompilationUnits().empty());
            CHECK(destination.getSyntaxTrees().empty());
        }
        SyntaxGraphLimits limits;
        limits.maxBytes = 0;
        CHECK_FALSE(
            restoreRegisteredGraph(destination, manager, *view, {symbol, type, codes}, limits));
        auto result = restoreRegisteredGraph(destination, manager, *view, {symbol, type, codes});
        if (!result)
            FAIL(result.error());
        CHECK_FALSE(destination.isFinalized());
        CHECK_FALSE(destination.isElaborated());
        CHECK_FALSE(restoreRegisteredGraph(destination, manager, *view, {symbol, type, codes}));
    }
    REQUIRE(destination.getCompilationUnits().size() == 2);
    REQUIRE(destination.getSyntaxTrees().size() == 2);
    auto variable = destination.getCompilationUnits()[1]->getFirstMember();
    REQUIRE(variable);
    CHECK(variable->name == "data");
    auto state = DeclaredTypeSnapshotAccess::capture(*variable->getDeclaredType());
    REQUIRE(state);
    CHECK_FALSE(state->type);
    REQUIRE(state->dimensions);
    CHECK(state->dimensions->size() == 1);
    REQUIRE(destination.getPackage("p"));
    auto& root = destination.getRoot();
    REQUIRE(root.topInstances.size() == 1);
    auto top = root.topInstances[0];
    CHECK(top->name == "m");
    auto parameter = top->body.find("W");
    REQUIRE(parameter);
    CHECK(parameter->as<ParameterSymbol>().getValue().integer() == SVInt(32, 3, true));
    CHECK(DiagnosticEngine::reportAll(manager, destination.getAllDiagnostics()) ==
          expectedDiagnostics);
}
