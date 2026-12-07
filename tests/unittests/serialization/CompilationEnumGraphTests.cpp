// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/BuiltinDeclaredTypes.h"
#include "../../../source/serialization/CompilationEnumState.h"
#include "../../../source/serialization/ConstructionCounters.h"
#include "../../../source/serialization/SemanticGraphCapture.h"
#include "../../../source/serialization/SemanticGraphRestore.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/ASTSerializer.h"
#include "slang/diagnostics/DiagnosticEngine.h"
#include "slang/text/Json.h"

using namespace slang::serialization::detail;

namespace {
std::string dumpEnums(Compilation& compilation) {
    JsonWriter writer;
    ASTSerializer serializer(compilation, writer);
    serializer.setIncludeAddresses(false);
    serializer.setIncludeSourceInfo(true);
    serializer.setDetailedTypeInfo(true);
    serializer.setTryConstantFold(false);
    serializer.serialize(compilation.getRoot());
    return std::string(writer.view());
}

std::vector<byte> makeImage(const std::vector<OwnedRecord>& owned) {
    std::vector<RecordInput> records;
    for (auto& record : owned)
        records.push_back({record.kind, record.id, record.payload});
    auto bytes = writeRecordTables(records, {});
    REQUIRE(bytes);
    return *bytes;
}

nonstd::expected<void, std::string> importEnums(Compilation& compilation, SourceManager& manager,
                                                std::span<const byte> bytes) {
    auto view = RecordTableView::read(bytes);
    if (!view)
        return nonstd::make_unexpected(view.error());
    auto symbols = BuiltinSymbols::create(compilation);
    if (!symbols)
        return nonstd::make_unexpected(symbols.error());
    auto types = BuiltinDeclaredTypes::create(*symbols);
    if (!types)
        return nonstd::make_unexpected(types.error());
    std::vector<BuiltinReference> codes(symbols->getCodes().begin(), symbols->getCodes().end());
    codes.insert(codes.end(), types->getCodes().begin(), types->getCodes().end());
    auto symbol = [&](const Reference& ref) { return symbols->resolve(ref); };
    auto type = [&](const Reference& ref) { return types->resolve(ref); };
    return restoreRegisteredGraph(compilation, manager, *view, {symbol, type, codes});
}

void checkNoEnumBuilders() {
    auto counts = takeConstructionCounts();
    for (auto event : {ConstructionEvent::SourceRead, ConstructionEvent::Lexer,
                       ConstructionEvent::Preprocessor, ConstructionEvent::Parser,
                       ConstructionEvent::ParserMetadata, ConstructionEvent::AddSyntaxTree,
                       ConstructionEvent::EnumDeclaration, ConstructionEvent::EnumValue})
        CHECK(counts[size_t(event)] == 0);
}
} // namespace

TEST_CASE("Registered enum graph preserves native index after producer and image release",
          "[slcu]") {
    bool empty = GENERATE(false, true);
    std::vector<OwnedRecord> records;
    std::string expectedAst;
    std::string expectedDiagnostics;
    {
        SourceManager source;
        source.setDisableProximatePaths(true);
        Compilation producer;
        takeConstructionCounts();
        auto text = empty ? "enum { Bad[0] } bad; module top; endmodule"sv : R"(
typedef enum logic [2:0] { Idle, Busy = 3 } state_t;
state_t state = Busy;
package p;
    enum { Ready = 2, Done } flag = Done;
endpackage
module top; endmodule
)"sv;
        producer.addSyntaxTree(SyntaxTree::fromText(text, source, "enum.sv"));
        auto ordinary = takeConstructionCounts();
        CHECK(ordinary[size_t(ConstructionEvent::EnumDeclaration)] > 0);
        CHECK((ordinary[size_t(ConstructionEvent::EnumValue)] == 0) == empty);
        auto symbols = BuiltinSymbols::create(producer);
        REQUIRE(symbols);
        auto types = BuiltinDeclaredTypes::create(*symbols);
        REQUIRE(types);
        std::vector<BuiltinReference> codes(symbols->getCodes().begin(), symbols->getCodes().end());
        codes.insert(codes.end(), types->getCodes().begin(), types->getCodes().end());
        ObjectTable objects(1'000'000, codes);
        REQUIRE(symbols->bind(objects));
        REQUIRE(types->bind(objects));
        auto captured = captureRegisteredGraph(producer, source, objects, codes);
        if (!captured)
            FAIL(captured.error());
        records = std::move(captured->records);
        checkNoEnumBuilders();
        expectedDiagnostics = DiagnosticEngine::reportAll(source, producer.getAllDiagnostics());
        expectedAst = dumpEnums(producer);
        checkNoEnumBuilders();
    }
    SourceManager manager;
    manager.setDisableProximatePaths(true);
    Compilation destination;
    takeConstructionCounts();
    {
        auto image = makeImage(records);
        auto imported = importEnums(destination, manager, image);
        if (!imported)
            FAIL(imported.error());
    }
    checkNoEnumBuilders();
    CHECK(DiagnosticEngine::reportAll(manager, destination.getAllDiagnostics()) ==
          expectedDiagnostics);
    CHECK(dumpEnums(destination) == expectedAst);
    checkNoEnumBuilders();

    auto invalidRecords = records;
    auto index = std::ranges::find(invalidRecords, RecordKind::CompilationEnumState,
                                   &OwnedRecord::kind);
    REQUIRE(index != invalidRecords.end());
    auto invalidIndex = decodeCompilationEnums(index->payload);
    REQUIRE(invalidIndex);
    REQUIRE_FALSE(invalidIndex->declarations.empty());
    invalidIndex->declarations.back() = ObjectId{UINT64_MAX};
    auto invalidPayload = encodeCompilationEnums(*invalidIndex);
    REQUIRE(invalidPayload);
    index->payload = std::move(*invalidPayload);
    Compilation invalid;
    SourceManager invalidManager;
    auto invalidImage = makeImage(invalidRecords);
    CHECK_FALSE(importEnums(invalid, invalidManager, invalidImage));

    // Both omission and a validly framed but incomplete index fail, rather than
    // falling back to reconstructing a descriptor from its syntax.
    std::erase_if(records,
                  [](auto& record) { return record.kind == RecordKind::CompilationEnumState; });
    Compilation missing;
    SourceManager missingManager;
    auto image = makeImage(records);
    CHECK_FALSE(importEnums(missing, missingManager, image));
    auto omitted = encodeCompilationEnums({});
    REQUIRE(omitted);
    records.push_back({RecordKind::CompilationEnumState, 0, std::move(*omitted)});
    image = makeImage(records);
    Compilation incomplete;
    SourceManager incompleteManager;
    CHECK_FALSE(importEnums(incomplete, incompleteManager, image));
}
