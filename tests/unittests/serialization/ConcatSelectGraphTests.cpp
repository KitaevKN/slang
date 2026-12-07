// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/BuiltinDeclaredTypes.h"
#include "../../../source/serialization/ConcatenationRecords.h"
#include "../../../source/serialization/ConstructionCounters.h"
#include "../../../source/serialization/SelectExpressionRecords.h"
#include "../../../source/serialization/SemanticGraphCapture.h"
#include "../../../source/serialization/SemanticGraphRestore.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/ASTSerializer.h"
#include "slang/ast/EvalContext.h"
#include "slang/ast/TypeProvider.h"
#include "slang/ast/expressions/LiteralExpressions.h"
#include "slang/ast/expressions/SelectExpressions.h"
#include "slang/ast/symbols/VariableSymbols.h"
#include "slang/diagnostics/DiagnosticEngine.h"
#include "slang/text/Json.h"

using namespace slang::serialization::detail;

namespace {
constexpr ConstructionEvent builders[]{
    ConstructionEvent::ConcatenationFromSyntax,   ConstructionEvent::EmptyConcatenationFromSyntax,
    ConstructionEvent::ReplicationFromSyntax,     ConstructionEvent::ElementSelectFromSyntax,
    ConstructionEvent::ElementSelectFromConstant, ConstructionEvent::RangeSelectFromSyntax,
    ConstructionEvent::RangeSelectFromConstant};

std::string dumpConcatSelect(Compilation& compilation) {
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

TEST_CASE("Registered concatenation and select graphs preserve values warnings and identity",
          "[slcu]") {
    auto scenario = GENERATE(0, 1, 2, 3, 4, 5, 6, 7, 8, 9);
    bool cached = GENERATE(false, true);
    auto corruption = GENERATE(0, 1, 2);
    CAPTURE(scenario, cached, corruption);
    std::vector<byte> image;
    std::string expectedAst, expectedDiagnostics;
    ConstantValue expectedValue;
    bool expectedCached = false;
    auto kind = scenario == 1                    ? RecordKind::ReplicationExpression
                : scenario < 4                   ? RecordKind::ConcatenationExpression
                : scenario == 4 || scenario == 8 ? RecordKind::ElementSelectExpression
                                                 : RecordKind::RangeSelectExpression;
    auto nativeKind = scenario == 1                    ? ExpressionKind::Replication
                      : scenario < 4                   ? ExpressionKind::Concatenation
                      : scenario == 4 || scenario == 8 ? ExpressionKind::ElementSelect
                                                       : ExpressionKind::RangeSelect;
    {
        SourceManager source;
        Compilation producer;
        takeConstructionCounts();
        constexpr std::string_view inputs[]{
            "logic [7:0] value = {4'h3, 4'ha};",
            "logic [15:0] value = {2{8'h3a}};",
            "int value[$] = {};",
            "string value = {\"ab\", \"cd\"};",
            "parameter logic [7:0] p = 8'hac; logic value = p[2];",
            "parameter logic [7:0] p = 8'hac; logic [3:0] value = p[5:2];",
            "parameter logic [7:0] p = 8'hac; logic [3:0] value = p[2+:4];",
            "parameter logic [7:0] p = 8'hac; logic [3:0] value = p[5-:4];",
            "parameter logic [7:0] p = 8'hac; logic value = p[12];",
            "parameter logic [7:0] p = 8'hac; logic [3:0] value = p[20+:4];"};
        producer.addSyntaxTree(SyntaxTree::fromText(
            std::string(inputs[scenario]) + " module top; endmodule", source, "concat-select.sv"));
        auto unit = producer.getCompilationUnits().front();
        auto initializer = unit->find<VariableSymbol>("value").getInitializer();
        REQUIRE(initializer);
        EvalContext eval(ASTContext(*unit, LookupLocation::max),
                         cached ? EvalFlags::CacheResults : bitmask<EvalFlags>{});
        expectedValue = initializer->eval(eval);
        REQUIRE(expectedValue);
        expectedCached = bool(initializer->getConstant());
        auto ordinary = takeConstructionCounts();
        auto builder = scenario == 1   ? ConstructionEvent::ReplicationFromSyntax
                       : scenario == 2 ? ConstructionEvent::EmptyConcatenationFromSyntax
                       : scenario < 4  ? ConstructionEvent::ConcatenationFromSyntax
                       : scenario == 4 || scenario == 8 ? ConstructionEvent::ElementSelectFromSyntax
                                                        : ConstructionEvent::RangeSelectFromSyntax;
        CHECK(ordinary[size_t(builder)] > 0);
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
        auto counts = takeConstructionCounts();
        for (auto event : builders)
            CHECK(counts[size_t(event)] == 0);
        REQUIRE(std::ranges::count(captured->records, kind, &OwnedRecord::kind) == 1);
        if (corruption) {
            for (auto& record : captured->records) {
                if (record.kind != kind)
                    continue;
                Reference bad = corruption == 1
                                    ? Reference{ReferenceTag::Builtin, RecordDomain::Object, 103}
                                    : localReference(ObjectId{record.id});
                nonstd::expected<std::vector<byte>, std::string> bytes;
                if (scenario < 4) {
                    auto payload = decodeConcatenationPayload(record.payload, nativeKind, codes);
                    REQUIRE(payload);
                    if (scenario == 1)
                        payload->count = bad;
                    else if (payload->operands.empty())
                        payload->operands.push_back(bad);
                    else
                        payload->operands.front() = bad;
                    bytes = encodeConcatenationPayload(*payload, codes);
                }
                else {
                    auto payload = decodeSelectExpressionPayload(record.payload, nativeKind, codes);
                    REQUIRE(payload);
                    payload->value = bad;
                    bytes = encodeSelectExpressionPayload(*payload, codes);
                }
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
        if (!corruption) {
            expectedAst = dumpConcatSelect(producer);
            expectedDiagnostics = DiagnosticEngine::reportAll(source, producer.getAllDiagnostics());
        }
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
        for (auto event : builders)
            CHECK(counts[size_t(event)] == 0);
        for (auto event : {ConstructionEvent::SourceRead, ConstructionEvent::Lexer,
                           ConstructionEvent::Preprocessor, ConstructionEvent::Parser,
                           ConstructionEvent::ParserMetadata, ConstructionEvent::AddSyntaxTree})
            CHECK(counts[size_t(event)] == 0);
        if (corruption) {
            CHECK_FALSE(restored);
            CHECK(destination.getCompilationUnits().empty());
            return;
        }
        if (!restored)
            FAIL(restored.error());
    }
    image.clear();
    image.shrink_to_fit();
    REQUIRE(destination.getCompilationUnits().size() == 1);
    auto unit = destination.getCompilationUnits().front();
    auto& variable = unit->getUnelaboratedNameMap().at("value")->as<VariableSymbol>();
    auto initializer = variable.getInitializer();
    REQUIRE(initializer);
    CHECK(bool(initializer->getConstant()) == expectedCached);
    EvalContext eval(ASTContext(*unit, LookupLocation::max));
    CHECK(initializer->eval(eval) == expectedValue);
    CHECK(dumpConcatSelect(destination) == expectedAst);
    CHECK(DiagnosticEngine::reportAll(source, destination.getAllDiagnostics()) ==
          expectedDiagnostics);
    auto counts = takeConstructionCounts();
    for (auto event : builders)
        CHECK(counts[size_t(event)] == 0);
}

TEST_CASE("Constant selection builder controls observe native factories", "[slcu]") {
    Compilation compilation;
    TypeProvider provider(compilation);
    ASTContext context(compilation.getRootNoFinalize(), LookupLocation::max);
    auto value = compilation.emplace<IntegerLiteral>(
        compilation, compilation.getType(8, IntegralFlags::FourState), SVInt(8, 0xac, false), false,
        SourceRange{});
    takeConstructionCounts();
    auto& element = ElementSelectExpression::fromConstant(provider, *value, 2, context);
    auto& range = RangeSelectExpression::fromConstant(provider, *value, {5, 2}, context);
    auto counts = takeConstructionCounts();
    CHECK(counts[size_t(ConstructionEvent::ElementSelectFromConstant)] == 1);
    CHECK(counts[size_t(ConstructionEvent::RangeSelectFromConstant)] == 1);
    EvalContext eval(context);
    CHECK(element.eval(eval).integer() == 1);
    CHECK(range.eval(eval).integer() == 11);
}
