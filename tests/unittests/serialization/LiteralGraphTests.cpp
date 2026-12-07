// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/BuiltinDeclaredTypes.h"
#include "../../../source/serialization/ConstructionCounters.h"
#include "../../../source/serialization/DeclaredTypeSnapshot.h"
#include "../../../source/serialization/LiteralRecords.h"
#include "../../../source/serialization/SemanticGraphCapture.h"
#include "../../../source/serialization/SemanticGraphRestore.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/ASTContext.h"
#include "slang/ast/EvalContext.h"
#include "slang/ast/expressions/LiteralExpressions.h"
#include "slang/ast/symbols/VariableSymbols.h"

using namespace slang::serialization::detail;

TEST_CASE("Registered graph restores materialized literal initializers after producer release",
          "[slcu]") {
    bool cached = GENERATE(false, true);
    auto corruption = GENERATE(0, 1, 2, 3);
    std::vector<byte> image;
    {
        SourceManager source;
        Compilation producer;
        takeConstructionCounts();
        producer.addSyntaxTree(
            SyntaxTree::fromText("int value = 42; real fraction = 1.25;", source, "literals.sv"));
        auto unit = producer.getCompilationUnits().front();
        for (auto name : {"value", "fraction"}) {
            auto& variable = unit->getUnelaboratedNameMap().at(name)->as<VariableSymbol>();
            auto initializer = variable.getInitializer();
            REQUIRE(initializer);
            REQUIRE(getLiteralRecordKind(initializer->kind));
            if (cached) {
                ASTContext context(*unit, LookupLocation::max);
                EvalContext eval(context, EvalFlags::CacheResults);
                REQUIRE(initializer->eval(eval));
                REQUIRE(initializer->getConstant());
            }
        }
        auto symbols = BuiltinSymbols::create(producer);
        auto ordinary = takeConstructionCounts();
        CHECK(ordinary[size_t(ConstructionEvent::LiteralFromSyntax)] == 2);
        CHECK(ordinary[size_t(ConstructionEvent::RestoredExpression)] == 0);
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
        auto exportCounts = takeConstructionCounts();
        CHECK(exportCounts[size_t(ConstructionEvent::LiteralFromSyntax)] == 0);
        CHECK(exportCounts[size_t(ConstructionEvent::RestoredExpression)] == 0);
        CHECK(std::ranges::count(captured->records, RecordKind::IntegerLiteral,
                                 &OwnedRecord::kind) == 1);
        CHECK(std::ranges::count(captured->records, RecordKind::RealLiteral, &OwnedRecord::kind) ==
              1);
        if (corruption) {
            for (auto& record : captured->records) {
                if (record.kind != RecordKind::IntegerLiteral)
                    continue;
                auto payload = decodeLiteralPayload(record.payload, ExpressionKind::IntegerLiteral,
                                                    codes);
                REQUIRE(payload);
                if (corruption == 1)
                    payload->common.type = localReference(ObjectId{record.id});
                else if (corruption == 2)
                    payload->integer = ValueId{UINT64_MAX};
                else
                    payload->common.attributes.push_back(localReference(ObjectId{record.id}));
                auto bytes = encodeLiteralPayload(*payload, codes);
                REQUIRE(bytes);
                record.payload = std::move(*bytes);
            }
        }
        std::vector<RecordInput> records;
        for (auto& record : captured->records)
            records.push_back({record.kind, record.id, record.payload});
        auto encoded = writeRecordTables(records, {});
        REQUIRE(encoded);
        image = std::move(*encoded);
    }
    SourceManager source;
    Compilation destination;
    takeConstructionCounts();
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
        if (corruption) {
            CHECK_FALSE(restored);
            CHECK(destination.getCompilationUnits().empty());
            return;
        }
        if (!restored)
            FAIL(restored.error());
        auto counts = takeConstructionCounts();
        for (auto event : {ConstructionEvent::SourceRead, ConstructionEvent::Lexer,
                           ConstructionEvent::Preprocessor, ConstructionEvent::Parser,
                           ConstructionEvent::ParserMetadata, ConstructionEvent::AddSyntaxTree,
                           ConstructionEvent::LiteralFromSyntax})
            CHECK(counts[size_t(event)] == 0);
        CHECK(counts[size_t(ConstructionEvent::RestoredExpression)] == 2);
    }
    image.clear();
    image.shrink_to_fit();
    REQUIRE(destination.getCompilationUnits().size() == 1);
    auto unit = destination.getCompilationUnits().front();
    for (auto name : {"value", "fraction"}) {
        auto& variable = unit->getUnelaboratedNameMap().at(name)->as<VariableSymbol>();
        auto state = DeclaredTypeSnapshotAccess::capture(*variable.getDeclaredType());
        REQUIRE(state);
        REQUIRE(state->initializerState == DeclaredTypeSnapshot::InitializerState::Expression);
        auto expression = state->initializer;
        REQUIRE(expression);
        CHECK(variable.getInitializer() == expression);
        REQUIRE(expression->syntax);
        CHECK(bool(expression->getConstant()) == cached);
        ASTContext context(*unit, LookupLocation::max);
        EvalContext eval(context);
        auto value = expression->eval(eval);
        if (expression->kind == ExpressionKind::IntegerLiteral)
            CHECK(value.integer() == 42);
        else {
            REQUIRE(expression->kind == ExpressionKind::RealLiteral);
            CHECK(value.real() == 1.25);
        }
    }
    CHECK(takeConstructionCounts()[size_t(ConstructionEvent::LiteralFromSyntax)] == 0);
}
