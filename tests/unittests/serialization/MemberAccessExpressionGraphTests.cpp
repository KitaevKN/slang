// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/BuiltinDeclaredTypes.h"
#include "../../../source/serialization/ConstructionCounters.h"
#include "../../../source/serialization/MemberAccessExpressionCodec.h"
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
constexpr ConstructionEvent builders[]{ConstructionEvent::MemberAccessFromSyntax,
                                       ConstructionEvent::MemberAccessFromSelector};

std::string dumpMemberAccess(Compilation& compilation) {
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

TEST_CASE("Registered member access graphs preserve resolved members and values", "[slcu]") {
    auto scenario = GENERATE(0, 1, 2, 3);
    bool cached = GENERATE(false, true);
    auto corruption = GENERATE(0, 1, 2, 3);
    CAPTURE(scenario, cached, corruption);
    std::vector<byte> image;
    std::string expectedAst, expectedDiagnostics;
    ConstantValue expectedValue;
    bool expectedCached = false;
    auto kind = RecordKind::MemberAccessExpression;
    {
        SourceManager source;
        Compilation producer;
        takeConstructionCounts();
        constexpr std::string_view inputs[]{
            "parameter struct packed {logic [3:0] a; logic [3:0] b;} p = 8'h3a; "
            "logic [3:0] value = p.a;",
            "parameter union packed {int a; logic [31:0] b;} p = 32'd3; int value = p.a;",
            "class C; int a; endclass C c; int value = c.a;",
            "parameter struct packed {logic [3:0] a; logic [3:0] b;} p = 8'h3a; "
            "logic [3:0] value = (p).a;"};
        producer.addSyntaxTree(SyntaxTree::fromText(
            std::string(inputs[scenario]) + " module top; endmodule", source, "member-access.sv"));
        auto unit = producer.getCompilationUnits().front();
        auto initializer = unit->find<VariableSymbol>("value").getInitializer();
        REQUIRE(initializer);
        EvalContext eval(ASTContext(*unit, LookupLocation::max),
                         cached ? EvalFlags::CacheResults : bitmask<EvalFlags>{});
        expectedValue = initializer->eval(eval);
        if (scenario != 2)
            REQUIRE(expectedValue);
        expectedCached = bool(initializer->getConstant());
        auto ordinary = takeConstructionCounts();
        CHECK(ordinary[size_t(ConstructionEvent::MemberAccessFromSelector)] > 0);
        if (scenario == 3)
            CHECK(ordinary[size_t(ConstructionEvent::MemberAccessFromSyntax)] > 0);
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
                auto payload = decodeMemberAccessExpressionPayload(record.payload, codes);
                REQUIRE(payload);
                if (corruption == 1)
                    payload->member = {ReferenceTag::Builtin, RecordDomain::Object, 103};
                else if (corruption == 2)
                    payload->value = localReference(ObjectId{record.id});
                else
                    payload->value = payload->member;
                auto bytes = encodeMemberAccessExpressionPayload(*payload, codes);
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
            expectedAst = dumpMemberAccess(producer);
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
    CHECK(dumpMemberAccess(destination) == expectedAst);
    CHECK(DiagnosticEngine::reportAll(source, destination.getAllDiagnostics()) ==
          expectedDiagnostics);
    auto counts = takeConstructionCounts();
    for (auto event : builders)
        CHECK(counts[size_t(event)] == 0);
}
