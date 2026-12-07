// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/BuiltinDeclaredTypes.h"
#include "../../../source/serialization/ConstructionCounters.h"
#include "../../../source/serialization/DeclaredTypeSnapshot.h"
#include "../../../source/serialization/NamedValueCodec.h"
#include "../../../source/serialization/SemanticGraphCapture.h"
#include "../../../source/serialization/SemanticGraphRestore.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/ASTSerializer.h"
#include "slang/ast/EvalContext.h"
#include "slang/ast/expressions/MiscExpressions.h"
#include "slang/ast/symbols/MemberSymbols.h"
#include "slang/text/Json.h"

using namespace slang::serialization::detail;

namespace {
std::string dumpNamedValues(Compilation& compilation) {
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

TEST_CASE("Registered graph restores named enum and parameter references without name binding",
          "[slcu]") {
    bool enumeration = GENERATE(false, true);
    bool cached = GENERATE(false, true);
    auto corruption = GENERATE(0, 1, 2);
    std::vector<byte> image;
    std::string expectedAst;
    {
        SourceManager source;
        Compilation producer;
        takeConstructionCounts();
        producer.addSyntaxTree(SyntaxTree::fromText(
            enumeration
                ? "typedef enum { Idle, Busy } State; State value = Busy; module top; endmodule"
                : "parameter int P = 7; int value = P; module top; endmodule",
            source, "named-value.sv"));
        auto unit = producer.getCompilationUnits().front();
        // Resolve deferred producer declarations before capturing the materialized
        // initializer. Import below reads the saved map without performing lookup.
        auto& variable = unit->find<VariableSymbol>("value");
        auto initializer = variable.getInitializer();
        REQUIRE(initializer);
        REQUIRE(initializer->kind == ExpressionKind::NamedValue);
        if (cached) {
            EvalContext eval(ASTContext(*unit, LookupLocation::max), EvalFlags::CacheResults);
            CHECK(initializer->eval(eval).integer() == (enumeration ? 1 : 7));
            REQUIRE(initializer->getConstant());
        }
        auto ordinary = takeConstructionCounts();
        CHECK(ordinary[size_t(ConstructionEvent::ValueFromSymbol)] > 0);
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
        CHECK(exportCounts[size_t(ConstructionEvent::ValueFromSymbol)] == 0);
        CHECK(exportCounts[size_t(ConstructionEvent::RestoredExpression)] == 0);
        CHECK(std::ranges::count(captured->records, RecordKind::NamedValue, &OwnedRecord::kind) ==
              1);
        if (corruption) {
            for (auto& record : captured->records) {
                if (record.kind != RecordKind::NamedValue)
                    continue;
                auto payload = decodeNamedValuePayload(record.payload, codes);
                REQUIRE(payload);
                payload->symbol = corruption == 1 ? payload->common.type
                                                  : localReference(ObjectId{UINT64_MAX});
                auto bytes = encodeNamedValuePayload(*payload, codes);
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
            expectedAst = dumpNamedValues(producer);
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
                           ConstructionEvent::ValueFromSymbol})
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
    REQUIRE(initializer->kind == ExpressionKind::NamedValue);
    CHECK(initializer == variable.getInitializer());
    CHECK(bool(initializer->getConstant()) == cached);
    auto target = unit->getUnelaboratedNameMap().at(enumeration ? "Busy" : "P");
    if (auto wrapper = target->as_if<TransparentMemberSymbol>())
        target = &wrapper->wrapped;
    CHECK(&initializer->as<NamedValueExpression>().symbol == target);
    EvalContext eval(ASTContext(*unit, LookupLocation::max));
    CHECK(initializer->eval(eval).integer() == (enumeration ? 1 : 7));
    CHECK(dumpNamedValues(destination) == expectedAst);
    CHECK(takeConstructionCounts()[size_t(ConstructionEvent::ValueFromSymbol)] == 0);
}
