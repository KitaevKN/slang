// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/BuiltinDeclaredTypes.h"
#include "../../../source/serialization/ConditionalExpressionCodec.h"
#include "../../../source/serialization/ConstructionCounters.h"
#include "../../../source/serialization/ConversionExpressionRecords.h"
#include "../../../source/serialization/DeclaredTypeSnapshot.h"
#include "../../../source/serialization/SemanticGraphCapture.h"
#include "../../../source/serialization/SemanticGraphRestore.h"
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
std::string dumpConditionalExpressions(Compilation& compilation) {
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

TEST_CASE("Registered graph restores conditional predicates and pattern variables without binding",
          "[slcu]") {
    auto scenario = GENERATE(0, 1, 2, 3, 4);
    bool preEvaluate = GENERATE(false, true);
    bool expectedCached = false;
    auto corruption = GENERATE(0, 1, 2);
    CAPTURE(scenario, preEvaluate, corruption);
    std::vector<byte> image;
    std::string expectedAst;
    {
        SourceManager source;
        Compilation producer;
        takeConstructionCounts();
        constexpr std::string_view inputs[] = {
            "int value = 1 ? 7 : 9; module top; endmodule",
            "int value = 5 matches 5 ? 7 : 9; module top; endmodule",
            "int value = 4 matches .* ? 7 : 9; module top; endmodule",
            "int value = 7 matches .v ? v : 9; module top; endmodule",
            "int value = 7 matches .v &&& v matches .w ? v + w : 9; module top; endmodule"};
        producer.addSyntaxTree(SyntaxTree::fromText(inputs[scenario], source, "conditional.sv"));
        auto unit = producer.getCompilationUnits().front();
        // Resolve deferred producer declarations before capturing the materialized
        // initializer. Import below reads the saved map without performing lookup.
        auto& variable = unit->find<VariableSymbol>("value");
        auto initializer = variable.getInitializer();
        REQUIRE(initializer);
        REQUIRE(initializer->kind == ExpressionKind::ConditionalOp);
        if (preEvaluate) {
            EvalContext eval(ASTContext(*unit, LookupLocation::max), EvalFlags::CacheResults);
            CHECK(initializer->eval(eval).integer() == (scenario == 4 ? 14 : 7));
            // Pattern variables create a local evaluation frame, which disables
            // result caching even when CacheResults was initially requested.
            CHECK(bool(initializer->getConstant()) == (scenario < 3));
        }
        expectedCached = bool(initializer->getConstant());
        auto ordinary = takeConstructionCounts();
        CHECK(ordinary[size_t(ConstructionEvent::ConditionalFromSyntax)] > 0);
        if (scenario) {
            CHECK(ordinary[size_t(ConstructionEvent::PatternBind)] > 0);
            CHECK(ordinary[size_t(ConstructionEvent::PatternVars)] > 0);
        }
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
        CHECK(exportCounts[size_t(ConstructionEvent::ConditionalFromSyntax)] == 0);
        CHECK(exportCounts[size_t(ConstructionEvent::PatternBind)] == 0);
        CHECK(exportCounts[size_t(ConstructionEvent::PatternVars)] == 0);
        CHECK(exportCounts[size_t(ConstructionEvent::RestoredExpression)] == 0);
        CHECK(std::ranges::count(captured->records, RecordKind::ConditionalExpression,
                                 &OwnedRecord::kind) == 1);
        if (scenario == 1 && corruption == 2) {
            // A constant pattern must retain the successful cached value that
            // its evaluator reads directly; import must not evaluate it again.
            size_t changed = 0;
            for (auto& record : captured->records) {
                if (record.kind != RecordKind::ConversionExpression)
                    continue;
                auto payload = decodeConversionExpressionPayload(record.payload, codes);
                REQUIRE(payload);
                REQUIRE(payload->common.constant.value);
                payload->common.constant = {};
                auto bytes = encodeConversionExpressionPayload(*payload, codes);
                REQUIRE(bytes);
                record.payload = std::move(*bytes);
                changed++;
            }
            REQUIRE(changed == 1);
        }
        else if (corruption) {
            for (auto& record : captured->records) {
                if (record.kind != RecordKind::ConditionalExpression)
                    continue;
                auto payload = decodeConditionalExpressionPayload(record.payload, codes);
                REQUIRE(payload);
                payload->left = corruption == 1 ? payload->common.type
                                                : localReference(ObjectId{UINT64_MAX});
                auto bytes = encodeConditionalExpressionPayload(*payload, codes);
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
            expectedAst = dumpConditionalExpressions(producer);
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
                           ConstructionEvent::ConditionalFromSyntax, ConstructionEvent::PatternBind,
                           ConstructionEvent::PatternVars})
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
    REQUIRE(initializer->kind == ExpressionKind::ConditionalOp);
    CHECK(initializer == variable.getInitializer());
    CHECK(bool(initializer->getConstant()) == expectedCached);
    auto& conditional = initializer->as<ConditionalExpression>();
    REQUIRE(conditional.conditions.size() == (scenario == 4 ? 2 : 1));
    CHECK(bool(conditional.conditions.front().pattern) == bool(scenario));
    EvalContext eval(ASTContext(*unit, LookupLocation::max));
    CHECK(initializer->eval(eval).integer() == (scenario == 4 ? 14 : 7));
    CHECK(dumpConditionalExpressions(destination) == expectedAst);
    auto counts = takeConstructionCounts();
    CHECK(counts[size_t(ConstructionEvent::ConditionalFromSyntax)] == 0);
    CHECK(counts[size_t(ConstructionEvent::PatternBind)] == 0);
    CHECK(counts[size_t(ConstructionEvent::PatternVars)] == 0);
}
