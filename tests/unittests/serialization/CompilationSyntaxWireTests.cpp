// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/BuiltinDeclaredTypes.h"
#include "../../../source/serialization/CompilationRegistrationSnapshot.h"
#include "../../../source/serialization/CompilationSyntaxRecords.h"
#include "../../../source/serialization/SemanticGraphCapture.h"
#include "../../../source/serialization/SemanticGraphRestore.h"
#include "Test.h"

using namespace slang::serialization::detail;

TEST_CASE("Compilation syntax wire checks framing and identities", "[slcu]") {
    CompilationSyntaxPayload value;
    value.externDefinitions = {{StringId{1}, localReference(ObjectId{9}), SyntaxId{2}}};
    value.outOfBlockDeclarations = {{StringId{3}, StringId{4}, localReference(ObjectId{5}),
                                     SyntaxId{6}, SyntaxId{7}, 12, true}};
    value.referenceUsage = {{SyntaxId{8}, true, false}, {SyntaxId{9}, true, true}};
    auto encoded = encodeCompilationSyntaxPayload(value);
    REQUIRE(encoded);
    CHECK(encoded->size() == 144);
    auto decoded = decodeCompilationSyntaxPayload(*encoded);
    REQUIRE(decoded);
    CHECK(*decoded == value);
    CHECK_FALSE(decodeCompilationSyntaxPayload(*encoded, {}, 3));
    CHECK(decodeCompilationSyntaxPayload(*encoded, {}, 4));
    CHECK_FALSE(decodeCompilationSyntaxPayload(*encoded, {}, 4, encoded->size() - 1));
    for (size_t size = 0; size < encoded->size(); size++)
        CHECK_FALSE(validateCompilationSyntaxPayload(std::span(*encoded).first(size)));
    auto bytes = *encoded;
    bytes.push_back(byte{0});
    CHECK_FALSE(validateCompilationSyntaxPayload(bytes));
    for (size_t offset : {size_t(101), size_t(121)}) {
        bytes = *encoded;
        bytes[offset] = byte{1};
        CHECK_FALSE(validateCompilationSyntaxPayload(bytes));
    }
    bytes = *encoded;
    bytes[100] = byte{2};
    CHECK_FALSE(validateCompilationSyntaxPayload(bytes));
    bytes = *encoded;
    bytes[120] = byte{4};
    CHECK_FALSE(validateCompilationSyntaxPayload(bytes));
    auto invalid = value;
    invalid.externDefinitions[0].scope = {};
    CHECK_FALSE(encodeCompilationSyntaxPayload(invalid));
    invalid = value;
    invalid.externDefinitions.push_back(value.externDefinitions[0]);
    CHECK_FALSE(encodeCompilationSyntaxPayload(invalid));
    invalid = value;
    invalid.outOfBlockDeclarations.push_back(value.outOfBlockDeclarations[0]);
    CHECK_FALSE(encodeCompilationSyntaxPayload(invalid));
    invalid = value;
    invalid.outOfBlockDeclarations[0].index = 0;
    CHECK_FALSE(encodeCompilationSyntaxPayload(invalid));
    invalid = value;
    invalid.referenceUsage.push_back(value.referenceUsage[0]);
    CHECK_FALSE(encodeCompilationSyntaxPayload(invalid));
    invalid = value;
    invalid.referenceUsage[0].read = false;
    CHECK_FALSE(encodeCompilationSyntaxPayload(invalid));
    invalid = value;
    invalid.externDefinitions[0].scope = {ReferenceTag::Builtin, RecordDomain::Object, 1};
    CHECK_FALSE(encodeCompilationSyntaxPayload(invalid));
    std::array builtins{BuiltinReference{RecordDomain::Object, 1}};
    auto builtinBytes = encodeCompilationSyntaxPayload(invalid, builtins);
    REQUIRE(builtinBytes);
    CHECK_FALSE(decodeCompilationSyntaxPayload(*builtinBytes));
    CHECK(decodeCompilationSyntaxPayload(*builtinBytes, builtins));
    std::array records{RecordInput{RecordKind::CompilationSyntaxState, 0, *encoded}};
    auto image = writeRecordTables(records, {});
    REQUIRE(image);
    CHECK(RecordTableView::read(*image));
    std::array duplicate{records[0], records[0]};
    CHECK_FALSE(writeRecordTables(duplicate, {}));
}

TEST_CASE("Registered graph retains extern out-of-block and usage state", "[slcu]") {
    auto capture = []() {
        SourceManager source;
        Compilation producer;
        auto tree = SyntaxTree::fromText(R"(
extern module m(input logic a);
function int C::f(); return 1; endfunction
constraint C::c { 1; }
)",
                                         source, "state.sv");
        producer.addSyntaxTree(tree);
        producer.noteReference(tree->root(), false);
        producer.noteReference(tree->root(), true);
        auto [node, index, used] = producer.findOutOfBlockDecl(*producer.getCompilationUnits()[0],
                                                               "C", "f");
        REQUIRE(node);
        REQUIRE(used);
        *used = true;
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
        std::vector<RecordInput> records;
        for (auto& record : captured->records)
            records.push_back({record.kind, record.id, record.payload});
        auto image = writeRecordTables(records, {});
        REQUIRE(image);
        return std::move(*image);
    };
    SourceManager manager;
    Compilation destination;
    {
        auto bytes = capture();
        CHECK(bytes == capture());
        auto symbols = BuiltinSymbols::create(destination);
        REQUIRE(symbols);
        auto types = BuiltinDeclaredTypes::create(*symbols);
        REQUIRE(types);
        std::vector<BuiltinReference> codes(symbols->getCodes().begin(), symbols->getCodes().end());
        codes.insert(codes.end(), types->getCodes().begin(), types->getCodes().end());
        auto symbol = [&](const Reference& ref) { return symbols->resolve(ref); };
        auto type = [&](const Reference& ref) { return types->resolve(ref); };
        auto view = RecordTableView::read(bytes);
        REQUIRE(view);
        auto restored = restoreRegisteredGraph(destination, manager, *view, {symbol, type, codes});
        if (!restored)
            FAIL(restored.error());
    }
    REQUIRE(destination.getCompilationUnits().size() == 1);
    REQUIRE(destination.getSyntaxTrees().size() == 1);
    auto unit = destination.getCompilationUnits()[0];
    auto snapshot = CompilationRegistrationSnapshotAccess::captureSyntaxState(destination);
    REQUIRE(snapshot);
    REQUIRE(snapshot->externDefinitions.size() == 1);
    CHECK(destination.getExternDefinition("m", *unit) == snapshot->externDefinitions[0].syntax);
    REQUIRE(snapshot->outOfBlockDeclarations.size() == 2);
    for (auto& entry : snapshot->outOfBlockDeclarations) {
        auto [node, index, used] = destination.findOutOfBlockDecl(*unit, entry.className,
                                                                  entry.declName);
        CHECK(node == entry.syntax);
        CHECK(index == entry.index);
        REQUIRE(used);
        CHECK(*used == (entry.declName == "f"));
    }
    CHECK(destination.isReferenced(destination.getSyntaxTrees()[0]->root()) ==
          std::pair{true, true});
    CHECK_FALSE(destination.isFinalized());
}
