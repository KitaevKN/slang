// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/ArrayTypeRecords.h"
#include "../../../source/serialization/BuiltinDeclaredTypes.h"
#include "../../../source/serialization/CompilationRegistrationSnapshot.h"
#include "../../../source/serialization/EnumSnapshot.h"
#include "../../../source/serialization/EnumTypeRecords.h"
#include "../../../source/serialization/SemanticGraphCapture.h"
#include "../../../source/serialization/SemanticGraphRestore.h"
#include "../../../source/serialization/SubroutineSnapshot.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/ASTSerializer.h"
#include "slang/ast/symbols/VariableSymbols.h"
#include "slang/diagnostics/DiagnosticEngine.h"
#include "slang/text/Json.h"

using namespace slang::serialization::detail;

namespace {
std::string dumpMaterializedEnums(Compilation& compilation) {
    JsonWriter writer;
    ASTSerializer serializer(compilation, writer);
    serializer.setIncludeAddresses(false);
    serializer.setIncludeSourceInfo(true);
    serializer.setDetailedTypeInfo(true);
    serializer.setTryConstantFold(false);
    serializer.serialize(compilation.getRoot());
    return std::string(writer.view());
}
} // namespace

TEST_CASE("Registered graph retains materialized enums and unused nominal identities", "[slcu]") {
    bool arrays = GENERATE(false, true);
    bool aggregates = GENERATE(false, true);
    std::vector<byte> image;
    std::string expectedAst;
    std::string expectedDiagnostics;
    {
        SourceManager source;
        source.setDisableProximatePaths(true);
        Compilation producer;
        producer.addSyntaxTree(SyntaxTree::fromText(R"(
enum { A, B } e;
package p; enum { C, D } f; endpackage
module top; endmodule
)",
                                                    source, "materialized.sv"));
        auto declarations = CompilationRegistrationSnapshotAccess::captureEnums(producer);
        REQUIRE(declarations);
        REQUIRE(declarations->declarations.size() == 2);
        // Exercise the internal graph adapter with real cached native objects.
        // This is not authorization for the public checkpoint API to accept
        // arbitrary lazy semantic work performed by a caller.
        for (auto declaration : declarations->declarations) {
            REQUIRE(declaration->values.size() == 2);
            CHECK(declaration->values.front()->getValue().integer() == 0);
            CHECK(declaration->values.back()->getValue().integer() == 1);
        }
        if (arrays) {
            producer.addSyntaxTree(SyntaxTree::fromText(R"(
typedef logic signed [7:0] Packed;
typedef int Fixed[-1:1];
typedef int Dynamic[];
typedef int Assoc[string];
typedef int Wild[*];
typedef int Queue[$:3];
import "DPI-C" function void dpi(input int data[]);
)",
                                                        source, "arrays.sv"));
            auto& names = producer.getCompilationUnits().back()->getUnelaboratedNameMap();
            for (auto name : {"Packed", "Fixed", "Dynamic", "Assoc", "Wild", "Queue"}) {
                auto& alias = names.at(name)->as<TypeAliasType>();
                CHECK(getArrayRecordKind(alias.targetType.getType().kind).has_value());
            }
            auto& dpi = names.at("dpi")->as<SubroutineSymbol>();
            auto state = SubroutineSnapshotAccess::capture(producer, dpi);
            REQUIRE(state);
            REQUIRE(state->arguments.size() == 1);
            CHECK(state->arguments.front()->getType().kind == SymbolKind::DPIOpenArrayType);
        }
        if (aggregates) {
            producer.addSyntaxTree(SyntaxTree::fromText(R"(
typedef struct packed { logic [3:0] a; bit b; } SP;
typedef struct { int a; bit b; } SU;
typedef union packed { logic [7:0] a; bit [7:0] b; } UP;
typedef union { int a; integer b; } UU;
)",
                                                        source, "aggregates.sv"));
            auto& names = producer.getCompilationUnits().back()->getUnelaboratedNameMap();
            for (auto name : {"SP", "SU", "UP", "UU"}) {
                auto& alias = names.at(name)->as<TypeAliasType>();
                CHECK((alias.targetType.getType().isStruct() ||
                       alias.targetType.getType().isUnion()));
            }
        }
        CHECK(producer.getNextEnumSystemId() == 3);
        CHECK(producer.getNextStructSystemId() == (aggregates ? 3 : 1));
        CHECK(producer.getNextUnionSystemId() == (aggregates ? 3 : 1));
        CHECK(producer.getNextUnionSystemId() == (aggregates ? 4 : 2));
        auto symbols = BuiltinSymbols::create(producer);
        REQUIRE(symbols);
        auto types = BuiltinDeclaredTypes::create(*symbols);
        REQUIRE(types);
        std::vector<BuiltinReference> codes(symbols->getCodes().begin(), symbols->getCodes().end());
        codes.insert(codes.end(), types->getCodes().begin(), types->getCodes().end());
        ObjectTable objects(10000, codes);
        REQUIRE(symbols->bind(objects));
        REQUIRE(types->bind(objects));
        auto captured = captureRegisteredGraph(producer, source, objects, codes);
        if (!captured)
            FAIL(captured.error());
        CHECK(std::ranges::count(captured->records, RecordKind::EnumType, &OwnedRecord::kind) == 2);
        if (arrays) {
            for (auto kind : {RecordKind::PackedArrayType, RecordKind::FixedSizeUnpackedArrayType,
                              RecordKind::DynamicArrayType, RecordKind::DPIOpenArrayType,
                              RecordKind::AssociativeArrayType, RecordKind::QueueType})
                CHECK(std::ranges::count(captured->records, kind, &OwnedRecord::kind) > 0);
        }
        std::vector<RecordInput> records;
        for (auto& record : captured->records)
            records.push_back({record.kind, record.id, record.payload});
        auto encoded = writeRecordTables(records, {});
        REQUIRE(encoded);
        image = std::move(*encoded);
        expectedDiagnostics = DiagnosticEngine::reportAll(source, producer.getAllDiagnostics());
        expectedAst = dumpMaterializedEnums(producer);
    }
    SourceManager manager;
    manager.setDisableProximatePaths(true);
    Compilation destination;
    {
        auto symbols = BuiltinSymbols::create(destination);
        REQUIRE(symbols);
        auto types = BuiltinDeclaredTypes::create(*symbols);
        REQUIRE(types);
        std::vector<BuiltinReference> codes(symbols->getCodes().begin(), symbols->getCodes().end());
        codes.insert(codes.end(), types->getCodes().begin(), types->getCodes().end());
        auto symbol = [&](const Reference& ref) { return symbols->resolve(ref); };
        auto type = [&](const Reference& ref) { return types->resolve(ref); };
        auto view = RecordTableView::read(image);
        REQUIRE(view);
        SyntaxGraphLimits limits;
        limits.maxNominalIds = 2;
        auto limited = restoreRegisteredGraph(destination, manager, *view, {symbol, type, codes},
                                              limits);
        REQUIRE_FALSE(limited);
        CHECK(limited.error() == "nominal type allocation history limit exceeded");
        CHECK(destination.getCompilationUnits().empty());
        for (bool duplicate : {false, true}) {
            std::vector<std::vector<byte>> storage;
            std::vector<RecordInput> records;
            for (size_t i = 0; i < view->getRecords().size(); i++) {
                auto& record = view->getRecords()[i];
                auto kind = RecordKind(record.kind);
                auto payload = view->getPayload(i);
                if (!duplicate && kind == RecordKind::CompilationTypeState) {
                    auto encoded = encodeCompilationTypes({1, 2, 3});
                    REQUIRE(encoded);
                    storage.push_back(std::move(*encoded));
                    payload = storage.back();
                }
                else if (duplicate && kind == RecordKind::EnumType) {
                    auto saved = decodeEnumTypePayload(payload, codes);
                    REQUIRE(saved);
                    saved->systemId = 1;
                    auto encoded = encodeEnumTypePayload(*saved, codes);
                    REQUIRE(encoded);
                    storage.push_back(std::move(*encoded));
                    payload = storage.back();
                }
                records.push_back({kind, record.id, payload});
            }
            auto invalid = writeRecordTables(records, {});
            REQUIRE(invalid);
            auto invalidView = RecordTableView::read(*invalid);
            REQUIRE(invalidView);
            CHECK_FALSE(
                restoreRegisteredGraph(destination, manager, *invalidView, {symbol, type, codes}));
            CHECK(destination.getCompilationUnits().empty());
            CHECK(destination.getSyntaxTrees().empty());
        }
        limits.maxNominalIds = aggregates ? 5 : 3;
        auto imported = restoreRegisteredGraph(destination, manager, *view, {symbol, type, codes},
                                               limits);
        if (!imported)
            FAIL(imported.error());
    }
    image.clear();
    image.shrink_to_fit();
    CHECK(DiagnosticEngine::reportAll(manager, destination.getAllDiagnostics()) ==
          expectedDiagnostics);
    CHECK(dumpMaterializedEnums(destination) == expectedAst);
    CHECK(destination.getNextEnumSystemId() == 4);
    CHECK(destination.getNextStructSystemId() == (aggregates ? 4 : 2));
    CHECK(destination.getNextUnionSystemId() == (aggregates ? 5 : 3));
}
