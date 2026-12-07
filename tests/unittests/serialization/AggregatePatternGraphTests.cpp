// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/BuiltinDeclaredTypes.h"
#include "../../../source/serialization/PatternRecords.h"
#include "../../../source/serialization/SemanticGraphCapture.h"
#include "../../../source/serialization/SemanticGraphRestore.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/ASTSerializer.h"
#include "slang/ast/EvalContext.h"
#include "slang/ast/expressions/OperatorExpressions.h"
#include "slang/ast/symbols/VariableSymbols.h"
#include "slang/text/Json.h"

using namespace slang::serialization::detail;

namespace {
std::string dumpAggregatePatterns(Compilation& compilation) {
    JsonWriter writer;
    ASTSerializer serializer(compilation, writer);
    serializer.setIncludeAddresses(false);
    serializer.setIncludeSourceInfo(true);
    serializer.setDetailedTypeInfo(true);
    serializer.setTryConstantFold(false);
    serializer.serialize(compilation.getRoot());
    return std::string(writer.view());
}

void evaluateAggregatePattern(const CompilationUnitSymbol& unit, bool tagged) {
    auto& variable = unit.getUnelaboratedNameMap().at("value")->as<VariableSymbol>();
    EvalContext eval(ASTContext(unit, LookupLocation::max));
    if (tagged) {
        auto& input = unit.getUnelaboratedNameMap().at("u")->as<VariableSymbol>();
        eval.createLocal(&input, SVUnion{SVInt(32, 7, true), 0});
    }
    auto value = variable.getInitializer()->eval(eval);
    REQUIRE(value.isInteger());
    CHECK(value.integer() == 7);
}
} // namespace

TEST_CASE("Registered aggregate patterns retain receiving fields and nested variables", "[slcu]") {
    bool tagged = GENERATE(false, true);
    bool corrupt = GENERATE(false, true);
    CAPTURE(tagged, corrupt);
    std::vector<byte> image;
    std::string expectedAst;
    {
        SourceManager source;
        Compilation producer;
        auto text = tagged ? "union tagged {int a; void b;} u; "
                             "int value = u matches tagged a .v ? v : 9; module top; endmodule"
                           : "parameter struct packed {int a; int b;} s = 64'd7; "
                             "int value = s matches '{a: .i, b: .j} ? i + j : 9; "
                             "module top; endmodule";
        producer.addSyntaxTree(SyntaxTree::fromText(text, source, "aggregate-pattern.sv"));
        auto unit = producer.getCompilationUnits().front();
        auto initializer = unit->find<VariableSymbol>("value").getInitializer();
        REQUIRE(initializer);
        REQUIRE(initializer->kind == ExpressionKind::ConditionalOp);
        evaluateAggregatePattern(*unit, tagged);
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
        auto kind = tagged ? RecordKind::TaggedPattern : RecordKind::StructurePattern;
        REQUIRE(std::ranges::count(captured->records, kind, &OwnedRecord::kind) == 1);
        if (corrupt) {
            for (auto& record : captured->records) {
                if (record.kind != kind)
                    continue;
                auto payload = decodePatternPayload(record.payload, *getPatternKind(kind), codes);
                REQUIRE(payload);
                Reference wrong{ReferenceTag::Builtin, RecordDomain::Object, 103};
                if (tagged)
                    payload->symbol = wrong;
                else {
                    REQUIRE(payload->fields.size() == 2);
                    payload->fields.front().symbol = wrong;
                }
                auto encoded = encodePatternPayload(*payload, codes);
                REQUIRE(encoded);
                record.payload = std::move(*encoded);
            }
        }
        std::vector<RecordInput> records;
        for (auto& record : captured->records)
            records.push_back({record.kind, record.id, record.payload});
        auto encoded = writeRecordTables(records, {});
        REQUIRE(encoded);
        image = std::move(*encoded);
        if (!corrupt)
            expectedAst = dumpAggregatePatterns(producer);
    }
    SourceManager source;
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
        if (corrupt) {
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
    evaluateAggregatePattern(*destination.getCompilationUnits().front(), tagged);
    CHECK(dumpAggregatePatterns(destination) == expectedAst);
}
