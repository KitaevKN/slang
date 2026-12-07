// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/BuiltinDeclaredTypes.h"
#include "../../../source/serialization/DeclaredTypeSnapshot.h"
#include "../../../source/serialization/SemanticGraphCapture.h"
#include "../../../source/serialization/SemanticGraphRestore.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/symbols/VariableSymbols.h"
#include "slang/diagnostics/DiagnosticEngine.h"

using namespace slang::serialization::detail;

TEST_CASE("Registered graph retains failed native initializers and their diagnostic context",
          "[slcu]") {
    bool hasChild = GENERATE(false, true);
    std::vector<byte> image;
    std::string expectedDiagnostics;
    {
        SourceManager source;
        source.setDisableProximatePaths(true);
        Compilation producer;
        producer.addSyntaxTree(SyntaxTree::fromText(
            hasChild ? "int value = null;" : "int value = missing;", source, "invalid-init.sv"));
        auto& variable = producer.getCompilationUnits()
                             .front()
                             ->getUnelaboratedNameMap()
                             .at("value")
                             ->as<VariableSymbol>();
        auto initializer = variable.getInitializer();
        REQUIRE(initializer);
        REQUIRE(initializer->kind == ExpressionKind::Invalid);
        auto& invalid = initializer->as<InvalidExpression>();
        CHECK(bool(invalid.child) == hasChild);
        if (hasChild)
            REQUIRE(invalid.child->kind == ExpressionKind::NullLiteral);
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
        CHECK(std::ranges::count(captured->records, RecordKind::InvalidExpression,
                                 &OwnedRecord::kind) == 1);
        std::vector<RecordInput> records;
        for (auto& record : captured->records)
            records.push_back({record.kind, record.id, record.payload});
        auto encoded = writeRecordTables(records, {});
        REQUIRE(encoded);
        image = std::move(*encoded);
        expectedDiagnostics = DiagnosticEngine::reportAll(source, producer.getAllDiagnostics());
        REQUIRE_FALSE(expectedDiagnostics.empty());
    }
    SourceManager source;
    source.setDisableProximatePaths(true);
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
        auto restored = restoreRegisteredGraph(destination, source, *view, {symbol, type, codes});
        if (!restored)
            FAIL(restored.error());
    }
    image.clear();
    image.shrink_to_fit();
    REQUIRE(destination.getCompilationUnits().size() == 1);
    auto& variable = destination.getCompilationUnits()
                         .front()
                         ->getUnelaboratedNameMap()
                         .at("value")
                         ->as<VariableSymbol>();
    auto snapshot = DeclaredTypeSnapshotAccess::capture(*variable.getDeclaredType());
    REQUIRE(snapshot);
    REQUIRE(snapshot->initializerState == DeclaredTypeSnapshot::InitializerState::Expression);
    REQUIRE(snapshot->initializer);
    REQUIRE(snapshot->initializer->kind == ExpressionKind::Invalid);
    CHECK(variable.getInitializer() == snapshot->initializer);
    auto& invalid = snapshot->initializer->as<InvalidExpression>();
    CHECK(bool(invalid.child) == hasChild);
    if (hasChild)
        CHECK(invalid.child->kind == ExpressionKind::NullLiteral);
    CHECK(DiagnosticEngine::reportAll(source, destination.getAllDiagnostics()) ==
          expectedDiagnostics);
}
