// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/BuiltinDeclaredTypes.h"
#include "../../../source/serialization/ConstructionCounters.h"
#include "../../../source/serialization/DeclaredTypeSnapshot.h"
#include "../../../source/serialization/SemanticGraphCapture.h"
#include "../../../source/serialization/SemanticGraphRestore.h"
#include "../../../source/serialization/UnaryExpressionCodec.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/ASTSerializer.h"
#include "slang/ast/EvalContext.h"
#include "slang/ast/expressions/OperatorExpressions.h"
#include "slang/ast/symbols/MemberSymbols.h"
#include "slang/ast/symbols/VariableSymbols.h"
#include "slang/text/Json.h"

using namespace slang::serialization::detail;

namespace {
std::string dumpUnaryExpressions(Compilation& compilation) {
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

TEST_CASE("Registered graph restores unary expressions without semantic rebuilding", "[slcu]") {
    bool reduction = GENERATE(false, true);
    bool cached = GENERATE(false, true);
    auto corruption = GENERATE(0, 1, 2);
    std::vector<byte> image;
    std::string expectedAst;
    {
        SourceManager source;
        Compilation producer;
        takeConstructionCounts();
        producer.addSyntaxTree(
            SyntaxTree::fromText(reduction ? "bit value = &4'b1111; module top; endmodule"
                                           : "int value = -6; module top; endmodule",
                                 source, "unary-expression.sv"));
        auto unit = producer.getCompilationUnits().front();
        // Resolve deferred producer declarations before capturing the materialized
        // initializer. Import below reads the saved map without performing lookup.
        auto& variable = unit->find<VariableSymbol>("value");
        auto initializer = variable.getInitializer();
        REQUIRE(initializer);
        REQUIRE(initializer->kind == ExpressionKind::UnaryOp);
        if (cached) {
            EvalContext eval(ASTContext(*unit, LookupLocation::max), EvalFlags::CacheResults);
            CHECK(initializer->eval(eval).integer() == (reduction ? 1 : -6));
            REQUIRE(initializer->getConstant());
        }
        auto ordinary = takeConstructionCounts();
        CHECK(ordinary[size_t(ConstructionEvent::UnaryFromSyntax)] > 0);
        CHECK(ordinary[size_t(ConstructionEvent::RestoredExpression)] == 0);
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
        auto exportCounts = takeConstructionCounts();
        CHECK(exportCounts[size_t(ConstructionEvent::UnaryFromSyntax)] == 0);
        CHECK(exportCounts[size_t(ConstructionEvent::RestoredExpression)] == 0);
        CHECK(std::ranges::count(captured->records, RecordKind::UnaryExpression,
                                 &OwnedRecord::kind) == 1);
        if (corruption) {
            for (auto& record : captured->records) {
                if (record.kind != RecordKind::UnaryExpression)
                    continue;
                auto payload = decodeUnaryExpressionPayload(record.payload, codes);
                REQUIRE(payload);
                payload->operand = corruption == 1 ? payload->common.type
                                                   : localReference(ObjectId{UINT64_MAX});
                auto bytes = encodeUnaryExpressionPayload(*payload, codes);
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
        if (!corruption)
            expectedAst = dumpUnaryExpressions(producer);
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
        auto counts = takeConstructionCounts();
        for (auto event : {ConstructionEvent::SourceRead, ConstructionEvent::Lexer,
                           ConstructionEvent::Preprocessor, ConstructionEvent::Parser,
                           ConstructionEvent::ParserMetadata, ConstructionEvent::AddSyntaxTree,
                           ConstructionEvent::UnaryFromSyntax})
            CHECK(counts[size_t(event)] == 0);
        if (corruption) {
            CHECK_FALSE(restored);
            CHECK(destination.getCompilationUnits().empty());
            return;
        }
        if (!restored)
            FAIL(restored.error());
        CHECK(counts[size_t(ConstructionEvent::RestoredExpression)] > 0);
    }
    image.clear();
    image.shrink_to_fit();
    REQUIRE(destination.getCompilationUnits().size() == 1);
    auto unit = destination.getCompilationUnits().front();
    auto& variable = unit->getUnelaboratedNameMap().at("value")->as<VariableSymbol>();
    auto state = DeclaredTypeSnapshotAccess::capture(*variable.getDeclaredType());
    REQUIRE(state);
    REQUIRE(state->initializerState == DeclaredTypeSnapshot::InitializerState::Expression);
    auto initializer = state->initializer;
    REQUIRE(initializer);
    REQUIRE(initializer->kind == ExpressionKind::UnaryOp);
    CHECK(initializer == variable.getInitializer());
    CHECK(bool(initializer->getConstant()) == cached);
    auto& unary = initializer->as<UnaryExpression>();
    CHECK(unary.operand().kind == ExpressionKind::IntegerLiteral);
    EvalContext eval(ASTContext(*unit, LookupLocation::max));
    CHECK(initializer->eval(eval).integer() == (reduction ? 1 : -6));
    CHECK(dumpUnaryExpressions(destination) == expectedAst);
    CHECK(takeConstructionCounts()[size_t(ConstructionEvent::UnaryFromSyntax)] == 0);
}
