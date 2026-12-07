// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/BuiltinDeclaredTypes.h"
#include "../../../source/serialization/ConstructionCounters.h"
#include "../../../source/serialization/SemanticGraphCapture.h"
#include "../../../source/serialization/SemanticGraphRestore.h"
#include "../../../source/serialization/TaggedUnionExpressionCodec.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/ASTSerializer.h"
#include "slang/ast/EvalContext.h"
#include "slang/ast/expressions/MiscExpressions.h"
#include "slang/ast/symbols/VariableSymbols.h"
#include "slang/text/Json.h"

using namespace slang::serialization::detail;

namespace {
std::string dumpTaggedUnions(Compilation& compilation) {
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

TEST_CASE("Registered tagged union values restore without binding or source retention", "[slcu]") {
    bool packed = GENERATE(false, true);
    bool voidMember = GENERATE(false, true);
    bool cached = GENERATE(false, true);
    auto corruption = GENERATE(0, 1, 2, 3);
    CAPTURE(packed, voidMember, cached, corruption);
    std::vector<byte> image;
    std::string expectedAst;
    ConstantValue expectedValue;
    bool expectedCached = false;
    {
        SourceManager source;
        Compilation producer;
        takeConstructionCounts();
        std::string input = packed ? "union tagged packed " : "union tagged ";
        input += "{int a; void b;} value = ";
        input += voidMember ? "tagged b;" : "tagged a 7;";
        input += " module top; endmodule";
        producer.addSyntaxTree(SyntaxTree::fromText(input, source, "tagged-union.sv"));
        auto unit = producer.getCompilationUnits().front();
        auto initializer = unit->find<VariableSymbol>("value").getInitializer();
        REQUIRE(initializer);
        REQUIRE(initializer->kind == ExpressionKind::TaggedUnion);
        EvalContext eval(ASTContext(*unit, LookupLocation::max),
                         cached ? EvalFlags::CacheResults : bitmask<EvalFlags>{});
        expectedValue = initializer->eval(eval);
        REQUIRE(expectedValue);
        expectedCached = bool(initializer->getConstant());
        auto ordinary = takeConstructionCounts();
        CHECK(ordinary[size_t(ConstructionEvent::TaggedUnionFromSyntax)] > 0);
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
        CHECK(takeConstructionCounts()[size_t(ConstructionEvent::TaggedUnionFromSyntax)] == 0);
        REQUIRE(std::ranges::count(captured->records, RecordKind::TaggedUnionExpression,
                                   &OwnedRecord::kind) == 1);
        if (corruption) {
            for (auto& record : captured->records) {
                if (record.kind != RecordKind::TaggedUnionExpression)
                    continue;
                auto payload = decodeTaggedUnionExpressionPayload(record.payload, codes);
                REQUIRE(payload);
                Reference wrong{ReferenceTag::Builtin, RecordDomain::Object, 103};
                if (corruption == 1)
                    payload->member = wrong;
                else if (corruption == 2)
                    payload->common.type = wrong;
                else
                    payload->value = voidMember ? localReference(ObjectId{record.id}) : Reference{};
                auto encoded = encodeTaggedUnionExpressionPayload(*payload, codes);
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
        if (!corruption)
            expectedAst = dumpTaggedUnions(producer);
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
                           ConstructionEvent::TaggedUnionFromSyntax})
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
    auto initializer = variable.getInitializer();
    REQUIRE(initializer);
    REQUIRE(initializer->kind == ExpressionKind::TaggedUnion);
    CHECK(bool(initializer->getConstant()) == expectedCached);
    CHECK(bool(initializer->as<TaggedUnionExpression>().valueExpr) == !voidMember);
    EvalContext eval(ASTContext(*unit, LookupLocation::max));
    CHECK(initializer->eval(eval) == expectedValue);
    CHECK(dumpTaggedUnions(destination) == expectedAst);
    CHECK(takeConstructionCounts()[size_t(ConstructionEvent::TaggedUnionFromSyntax)] == 0);
}
